#include "assets/lang_workbuddy.h"
#include "assets/lang_config.h"
#include "workbuddy_client.h"
#include "workbuddy_voice_stream.h"

#include "api_endpoints.h"
#include "api_http.h"
#include "application.h"
#include "board.h"
#include "power_policy.h"
#include "standby_screen/standby_screen.h"

#include <cJSON.h>
#include <esp_log.h>
#include <esp_memory_utils.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <nvs.h>
#include <atomic>
#include <algorithm>
#include <cstdint>
#include <memory>
#include <mutex>
#include <new>
#include <utility>

namespace workbuddy {
namespace {
constexpr const char* kTag = "WorkBuddyHttp";
constexpr size_t kMaxResponseBytes = 32 * 1024;
std::mutex s_nvs_mutex;
using Json = std::unique_ptr<cJSON, decltype(&cJSON_Delete)>;

/** @brief Parsed HTTP result; device credentials are never stored or printed. */
struct JsonReply {
    bool ok = false; // Whether both HTTP and business codes succeeded
    int code = -1; // Business or HTTP status code
    Json root{nullptr, cJSON_Delete}; // Root object owning the parsed result
    std::string error; // Error message ready for display
};

/**
 * @brief Safely read a string from a JSON object; returns an empty string if the field is missing.
 * @param object JSON object, may be null.
 * @param key Field name.
 * @return Copy of the string field.
 */
std::string StringField(const cJSON* object, const char* key) {
    const cJSON* value = cJSON_GetObjectItemCaseSensitive(object, key);
    return cJSON_IsString(value) && value->valuestring ? value->valuestring : "";
}

/**
 * @brief Read a bounded positive integer field, preventing abnormal service responses from causing busy polling.
 * @param object JSON object.
 * @param key Field name.
 * @param fallback Default value when the field is missing.
 * @param minimum Minimum allowed value.
 * @param maximum Maximum allowed value.
 * @return Integer within range.
 */
int IntField(const cJSON* object, const char* key, int fallback, int minimum, int maximum) {
    const cJSON* value = cJSON_GetObjectItemCaseSensitive(object, key);
    if (!cJSON_IsNumber(value) || value->valuedouble < minimum || value->valuedouble > maximum) return fallback;
    return value->valueint;
}

/**
 * @brief Read an NVS string; returns an empty string if missing or on read failure, so storage faults do not reboot the device.
 * @param handle Opened NVS handle.
 * @param key Field name.
 * @return String copy, without the trailing null character.
 */
std::string ReadString(nvs_handle_t handle, const char* key) {
    size_t length = 0;
    if (nvs_get_str(handle, key, nullptr, &length) != ESP_OK || length == 0 || length > 2048) return {};
    std::string value(length, '\0');
    if (nvs_get_str(handle, key, value.data(), &length) != ESP_OK) return {};
    while (!value.empty() && value.back() == '\0') value.pop_back();
    return value;
}

enum class StorageStage {
    Queued, // Posted, NVS not yet accessed
    Running, // Internal stack has started the operation; must wait for a definite result
    Done, // Result published
    Cancelled // Queue timed out; the callback must not access NVS anymore
};

/** @brief Owns the operation result and scheduling state; does not reference the waiter's stack. */
template <typename Result>
struct StoredResult {
    std::atomic<StorageStage> stage{StorageStage::Queued}; // Cross-task handoff and timeout cancellation
    Result value{}; // Readable only after Done is published
};

/**
 * @brief Hand all NVS operations to the internal stack; locks are taken by each operation inside the internal stack.
 * @param action Operation owning its required data; must not capture references to the caller's stack.
 * @param fallback Return value on queue timeout.
 * @param error Optional scheduling error output.
 * @return Operation result; cancelled if queued over five seconds; started writes wait for the commit result; unknown success is never reported.
 */
template <typename Result, typename Action>
Result OnStorageStack(Action action, Result fallback, std::string* error = nullptr) {
    if (error) error->clear();
    uint8_t stack_marker = 0;
    if (esp_ptr_internal(&stack_marker)) return action();
    auto pending = std::make_shared<StoredResult<Result>>();
    if (!Application::GetInstance().Schedule([pending, action = std::move(action)]() {
        StorageStage expected = StorageStage::Queued;
        if (!pending->stage.compare_exchange_strong(expected, StorageStage::Running)) return;
        pending->value = action();
        pending->stage.store(StorageStage::Done, std::memory_order_release);
    }, Application::TaskDomain::Storage)) {
        if (error) *error = Lang::Strings::WB_STORAGE_TASK_BUSY;
        return fallback;
    }
    const int64_t deadline = esp_timer_get_time() + 5000000;
    while (pending->stage.load(std::memory_order_acquire) != StorageStage::Done) {
        if (esp_timer_get_time() >= deadline) {
            StorageStage expected = StorageStage::Queued;
            if (pending->stage.compare_exchange_strong(expected, StorageStage::Cancelled)) {
                ESP_LOGW(kTag, "NVS dispatch timed out: task=%s", pcTaskGetName(nullptr));
                if (error) *error = Lang::Strings::WB_STORAGE_BUSY;
                return fallback;
            }
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    return std::move(pending->value);
}

/**
 * @brief Read the device credential on the internal stack without logging its content.
 * @param error Optional storage scheduling error output.
 * @return Saved device credential, or an empty string if not saved or on read failure.
 */
std::string DeviceToken(std::string* error = nullptr) {
    return OnStorageStack([]() -> std::string {
        std::lock_guard<std::mutex> lock(s_nvs_mutex);
        nvs_handle_t handle = 0;
        if (nvs_open("workbuddy", NVS_READONLY, &handle) != ESP_OK) return {};
        auto value = ReadString(handle, "device_token");
        nvs_close(handle);
        return value;
    }, std::string{}, error);
}

/**
 * @brief Percent-encode a query parameter by UTF-8 bytes, preventing the message ID from injecting extra parameters.
 * @param value Raw parameter with validated length.
 * @return Percent-encoded parameter; the original value is not logged.
 */
std::string EncodeQuery(const std::string& value) {
    constexpr char hex[] = "0123456789ABCDEF";
    std::string encoded;
    encoded.reserve(value.size() * 3);
    for (unsigned char ch : value) {
        if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
            (ch >= '0' && ch <= '9') || ch == '-' || ch == '_' || ch == '.' || ch == '~') encoded += static_cast<char>(ch);
        else { encoded += '%'; encoded += hex[ch >> 4]; encoded += hex[ch & 15]; }
    }
    return encoded;
}

/**
 * @brief Save the pending-authorization session and temporary token without overwriting a still-usable authorized device credential.
 * @param session Session created by Java.
 * @return Whether the commit succeeded; on failure the page does not show the QR code.
 */
bool SaveSession(const AuthorizationSession& session) {
    return OnStorageStack([session]() {
        std::lock_guard<std::mutex> lock(s_nvs_mutex);
        nvs_handle_t handle = 0;
        esp_err_t error = nvs_open("workbuddy", NVS_READWRITE, &handle);
        if (error == ESP_OK) error = nvs_set_str(handle, "pending_token", session.device_token.c_str());
        if (error == ESP_OK) error = nvs_set_str(handle, "session_id", session.session_id.c_str());
        if (error == ESP_OK) error = nvs_set_str(handle, "verify_url", session.verification_url.c_str());
        if (error == ESP_OK) error = nvs_set_u8(handle, "switch_account", session.account_switch_allowed ? 1 : 0);
        if (error == ESP_OK) error = nvs_commit(handle);
        if (handle) nvs_close(handle);
        if (error != ESP_OK) ESP_LOGW(kTag, "Authorization storage failed: %s", esp_err_to_name(error));
        return error == ESP_OK;
    }, false);
}

/**
 * @brief Remove the pending marker after authorization completes or the QR code expires, keeping the device token needed for audio requests.
 * @param expected_session If non-empty, only clear the matching session so an old task does not overwrite a new one.
 * @return None; a cleanup failure does not lose the device token, and authorization status can still be queried next time.
 */
void ClearPendingSession(const std::string& expected_session = {}) {
    OnStorageStack([expected_session]() {
        std::lock_guard<std::mutex> lock(s_nvs_mutex);
        nvs_handle_t handle = 0;
        if (nvs_open("workbuddy", NVS_READWRITE, &handle) != ESP_OK) return false;
        if (!expected_session.empty() && ReadString(handle, "session_id") != expected_session) {
            nvs_close(handle);
            return false;
        }
        nvs_erase_key(handle, "session_id");
        nvs_erase_key(handle, "verify_url");
        nvs_erase_key(handle, "pending_token");
        nvs_erase_key(handle, "switch_account");
        nvs_commit(handle);
        nvs_close(handle);
        return true;
    }, false);
}

/**
 * @brief Replace the official device credential only after session authorization succeeds; refreshing the QR code does not invalidate the old authorization early.
 * @param session Session confirmed as authorized by Java.
 * @return Whether the official token was committed; on failure the pending session is kept for retry.
 */
bool PromoteSession(const AuthorizationSession& session) {
    return OnStorageStack([session]() {
        std::lock_guard<std::mutex> lock(s_nvs_mutex);
        nvs_handle_t handle = 0;
        esp_err_t error = nvs_open("workbuddy", NVS_READWRITE, &handle);
        if (error != ESP_OK) return false;
        if (ReadString(handle, "session_id") != session.session_id ||
            ReadString(handle, "pending_token") != session.device_token) {
            nvs_close(handle);
            return false;
        }
        error = nvs_set_str(handle, "device_token", session.device_token.c_str());
        if (error == ESP_OK) {
            // On device credential rotation, clear the old authorization's message cursor so the old session ID is not carried into the new authorization.
            nvs_erase_key(handle, "local_msg");
            nvs_erase_key(handle, "session_id");
            nvs_erase_key(handle, "verify_url");
            nvs_erase_key(handle, "pending_token");
            nvs_erase_key(handle, "switch_account");
            error = nvs_commit(handle);
        }
        nvs_close(handle);
        if (error != ESP_OK) ESP_LOGW(kTag, "Authorization commit failed: %s", esp_err_to_name(error));
        return error == ESP_OK;
    }, false);
}

/**
 * @brief Send JSON, parse the service response and recycle the connection.
 * @param method HTTP method.
 * @param path API path of the standalone WorkBuddy Java service.
 * @param content Request body.
 * @param token Local device token, may be empty.
 * @param gate Cancellation gate.
 * @param timeout_ms Per-request timeout.
 * @return Parsed standard Result response or user-readable error.
 */
JsonReply Request(const char* method, const std::string& path, std::string content,
                  const std::string& token, DownloadGate& gate, int timeout_ms) {
    JsonReply reply;
    if (gate.IsCancelled() || StandbyScreen::IsActive()) return reply;
    PowerNeedHold network_hold(PowerNeed::ForegroundNetwork);
    const std::string endpoint = api::WorkBuddyUrl(path.c_str());
    if (endpoint.empty()) { reply.error = Lang::Strings::WB_ENDPOINT_MISSING; return reply; }
    if (gate.IsCancelled()) return reply;
    if (!EnsureNetworkReady(gate)) {
        reply.error = Lang::Strings::WB_NETWORK_SETTINGS_HINT;
        return reply;
    }
    if (gate.IsCancelled()) return reply;
    auto* network = Board::GetInstance().GetNetwork();
    auto http = network ? network->CreateHttp(4) : nullptr;
    if (!http) { reply.error = Lang::Strings::WB_CONNECTION_CREATE_FAILED; return reply; }
    Http* raw = http.get();
    raw->SetTimeout(timeout_ms);
    api::ApplyCommonHeaders(raw);
    raw->SetHeader("Content-Type", "application/json");
    raw->SetHeader("Accept", "application/json");
    raw->SetHeader("Accept-Encoding", "identity");
    if (!token.empty()) raw->SetHeader("WorkBuddy-Device-Token", token);
    if (!content.empty()) raw->SetContent(std::move(content));
    if (!gate.BindHttp(raw)) return reply;
    /** @brief Close this request, ensuring the socket is released even on parse failure or page cancellation. */
    struct HttpScope {
        DownloadGate& gate; // Cancellation gate bound to this HTTP request
        /** @brief Close the connection on leaving the request scope; no input or output. */
        ~HttpScope() { gate.CloseHttp(); }
    } scope{gate};
    if (!raw->Open(method, endpoint)) {
        reply.error = Lang::Strings::WB_SERVICE_TIMEOUT;
        return reply;
    }
    const int status = raw->GetStatusCode();
    if (status < 0) {
        reply.error = Lang::Strings::WB_RESPONSE_TIMEOUT;
        return reply;
    }
    std::string body;
    char buffer[1024];
    while (!gate.IsCancelled()) {
        const int count = raw->Read(buffer, sizeof(buffer));
        if (count < 0) {
            reply.error = Lang::Strings::WB_RESPONSE_READ_FAILED;
            return reply;
        }
        if (count == 0) break;
        if (body.size() + count > kMaxResponseBytes) {
            reply.error = Lang::Strings::WB_RESPONSE_TOO_LONG;
            return reply;
        }
        body.append(buffer, count);
    }
    if (gate.IsCancelled()) return reply;
    reply.root.reset(cJSON_Parse(body.c_str()));
    const cJSON* code = cJSON_GetObjectItemCaseSensitive(reply.root.get(), "code");
    // HTTP auth/permission rejection takes precedence over the body code, so a gateway body cannot mask a real 401/403.
    reply.code = (status == 401 || status == 403) ? status : (cJSON_IsNumber(code) ? code->valueint : status);
    if (status < 200 || status >= 300 || reply.code != 0) {
        ESP_LOGW(kTag, "Request rejected: HTTP=%d code=%d",
                 status, reply.code);
    }
    if (status < 200 || status >= 300 || !cJSON_IsNumber(code) || code->valueint != 0) {
        reply.error = StringField(reply.root.get(), "msg");
        if (reply.error.empty()) reply.error = StringField(reply.root.get(), "message");
        if (reply.error.empty()) reply.error = Lang::Strings::WB_HTTP_ERROR_PREFIX + std::to_string(status) + ")";
        if (reply.error.size() > 600) reply.error = Lang::Strings::WB_RESPONSE_INVALID;
        return reply;
    }
    reply.ok = true;
    return reply;
}

/**
 * @brief Parse text and voice conversation results uniformly, keeping device authorization expiry and error messages consistent.
 * @param reply Fully read Java standard Result response.
 * @return Result with the original question and answer; ok is false on business failure or empty answer.
 */
TurnResult ParseTurnReply(const JsonReply& reply) {
    TurnResult result;
    if (!reply.ok) {
        result.authorization_required = reply.code == 401;
        result.permission_required = reply.code == 403;
        result.error_code = reply.code;
        result.error = reply.error;
        return result;
    }
    const cJSON* data = cJSON_GetObjectItemCaseSensitive(reply.root.get(), "data");
    result.transcript = StringField(data, "transcript");
    result.reply = StringField(data, "reply");
    result.execution_mode = StringField(data, "executionMode");
    result.message_id = StringField(data, "messageId");
    result.status = StringField(data, "status");
    if (result.reply.empty() && !(result.execution_mode == "local" && result.status == "waiting")) {
        result.error = Lang::Strings::WB_NO_REPLY;
        return result;
    }
    result.ok = true;
    return result;
}
}  // namespace

bool EnsureNetworkReady(DownloadGate& gate) {
    auto& board = Board::GetInstance();
    const int64_t deadline = esp_timer_get_time() + 30000000;
    while (!gate.IsCancelled() && !StandbyScreen::IsActive()) {
        if (board.GetNetworkErrorText(nullptr) || board.IsWifiConfigMode()) return false;
        if (board.IsNetworkReady()) return true;
        if (esp_timer_get_time() >= deadline) return false;
        if (board.EnsureNetworkReady(200)) return !gate.IsCancelled() && !StandbyScreen::IsActive();
        // Board-level interfaces may fail immediately; avoid a failure loop that keeps the CPU busy.
        vTaskDelay(pdMS_TO_TICKS(20));
    }
    return false;
}

/** @param error Failure reason; @return Realtime session with the local credential, null on failure; does not fall back to the old audio submission path. */
std::shared_ptr<VoiceStream> VoiceStream::Create(std::string& error) {
    error.clear();
    std::string url = api::WorkBuddyUrl(api::kWorkBuddyAsrStream);
    if (url.empty()) { error = Lang::Strings::WB_VOICE_ENDPOINT_MISSING; return {}; }
    const std::string token = DeviceToken(&error);
    if (!error.empty()) return {};
    if (token.empty()) { error = Lang::Strings::WB_TOKEN_MISSING_SCAN; return {}; }
    if (url.rfind("https://", 0) == 0) url.replace(0, 8, "wss://");
    else if (url.rfind("http://", 0) == 0) url.replace(0, 7, "ws://");
    else { error = Lang::Strings::WB_VOICE_ENDPOINT_INVALID; return {}; }
    auto stream = std::shared_ptr<VoiceStream>(new (std::nothrow) VoiceStream(std::move(url), token));
    if (!stream || !stream->ring_) { error = Lang::Strings::WB_RECORDING_BUFFER_MEMORY; return {}; }
    return stream;
}

/**
 * @brief Query the real status of the Tencent PC assistant with the current device credential, without inferring online from QR scan completion.
 * @param gate Cancellable request gate.
 * @return Strictly parsed online status; insufficient permission and invalid credential keep separate error codes.
 */
LocalAssistantStatus GetLocalStatus(DownloadGate& gate) {
    LocalAssistantStatus result;
    const std::string token = DeviceToken(&result.error);
    if (!result.error.empty()) return result;
    if (token.empty()) { result.code = 401; result.error = Lang::Strings::WB_TOKEN_NOT_SAVED; return result; }
    auto reply = Request("GET", api::kWorkBuddyLocalStatus, {}, token, gate, 35000);
    result.code = reply.code;
    if (!reply.ok) { result.error = std::move(reply.error); return result; }
    const cJSON* data = cJSON_GetObjectItemCaseSensitive(reply.root.get(), "data");
    const cJSON* online = cJSON_GetObjectItemCaseSensitive(data, "online");
    if (!cJSON_IsBool(online)) { result.error = Lang::Strings::WB_ONLINE_STATUS_INVALID; return result; }
    result.ok = true;
    result.online = cJSON_IsTrue(online);
    return result;
}

/**
 * @brief Query the device's own authorization, no longer relying on OTA activation or mini-program device binding records.
 * @param gate Cancellable request gate.
 * @return Whether the current user authorization is usable.
 */
AuthorizationStatus GetAuthorization(DownloadGate& gate) {
    AuthorizationStatus result;
    auto reply = Request("GET", api::kWorkBuddyAuthorization, {}, DeviceToken(), gate, 20000);
    if (!reply.ok) { result.error = std::move(reply.error); return result; }
    const cJSON* data = cJSON_GetObjectItemCaseSensitive(reply.root.get(), "data");
    const cJSON* authorized = cJSON_GetObjectItemCaseSensitive(data, "authorized");
    if (!cJSON_IsBool(authorized)) { result.error = Lang::Strings::WB_AUTH_STATUS_MISSING; return result; }
    result.ok = true;
    result.authorized = cJSON_IsTrue(authorized);
    result.status = result.authorized ? "authorized" : "pending";
    // Re-authorization may be in progress even while the old credential is valid; the query result must not delete a new credential not yet promoted.
    return result;
}

/**
 * @brief Restore an unfinished session from NVS, reading only data saved by this device.
 * @return Session that can continue polling; ok is false if none exists.
 */
AuthorizationSession LoadPendingSession() {
    return OnStorageStack([]() {
        AuthorizationSession session;
        std::lock_guard<std::mutex> lock(s_nvs_mutex);
        nvs_handle_t handle = 0;
        if (nvs_open("workbuddy", NVS_READONLY, &handle) != ESP_OK) return session;
        session.device_token = ReadString(handle, "pending_token");
        session.session_id = ReadString(handle, "session_id");
        session.verification_url = ReadString(handle, "verify_url");
        uint8_t switch_account = 0;
        nvs_get_u8(handle, "switch_account", &switch_account);
        session.account_switch_allowed = switch_account != 0;
        nvs_close(handle);
        session.ok = !session.device_token.empty() && !session.session_id.empty() && !session.verification_url.empty();
        return session;
    }, AuthorizationSession{});
}

/**
 * @brief Create a scan or rebind request; rebinding requires Java to explicitly confirm support, preventing old services that only allow the original account.
 * @param gate Cancellable request gate.
 * @param switch_account Whether to request another account to replace the current binding via QR scan.
 * @return Session and scan URL; the QR code is not shown if storage fails.
 */
AuthorizationSession CreateAuthorizationSession(DownloadGate& gate, bool switch_account) {
    AuthorizationSession session;
    const std::string path = std::string(api::kWorkBuddyAuthorizationSessions) + (switch_account ? "?switchAccount=true" : "");
    auto reply = Request("POST", path, "{}", DeviceToken(), gate, 20000);
    if (!reply.ok) { session.error = std::move(reply.error); return session; }
    if (gate.IsCancelled()) { session.error = Lang::Strings::WB_SCAN_CANCELLED; return session; }
    const cJSON* data = cJSON_GetObjectItemCaseSensitive(reply.root.get(), "data");
    session.account_switch_allowed = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(data, "accountSwitchAllowed"));
    if (switch_account && !session.account_switch_allowed) {
        session.error = Lang::Strings::WB_RELINK_UNSUPPORTED;
        return session;
    }
    session.session_id = StringField(data, "sessionId");
    session.device_token = StringField(data, "deviceToken");
    session.verification_url = StringField(data, "verificationUrl");
    session.expires_in = IntField(data, "expiresIn", 600, 30, 1800);
    session.poll_interval = IntField(data, "pollInterval", 3, 3, 30);
    if (session.session_id.empty() || session.session_id.size() > 128 ||
        session.session_id.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_") != std::string::npos ||
        session.device_token.empty() || session.device_token.size() > 512 ||
        session.verification_url.rfind("https://", 0) != 0 || session.verification_url.size() > 1024) {
        session.error = Lang::Strings::WB_QR_RESPONSE_INVALID;
        return session;
    }
    if (gate.IsCancelled()) return session;
    if (!SaveSession(session)) { session.error = Lang::Strings::WB_AUTH_SAVE_FAILED; return session; }
    session.ok = true;
    return session;
}

/**
 * @brief Poll the scan result; after authorization only the device credential is kept, the Tencent token always stays with Java.
 * @param session Session created by the current device.
 * @param gate Cancellable request gate.
 * @return Server-side session status.
 */
AuthorizationStatus PollAuthorizationSession(const AuthorizationSession& session, DownloadGate& gate) {
    AuthorizationStatus result;
    if (!session.ok || session.session_id.empty()) { result.error = Lang::Strings::WB_SCAN_SESSION_INVALID; return result; }
    auto reply = Request("GET", std::string(api::kWorkBuddyAuthorizationSessions) + "/" + session.session_id, {},
                         session.device_token, gate, 15000);
    if (!reply.ok) {
        result.error = std::move(reply.error);
        if (reply.code == 404 || reply.code == 410) { result.ok = true; result.status = "expired"; ClearPendingSession(session.session_id); }
        return result;
    }
    const cJSON* data = cJSON_GetObjectItemCaseSensitive(reply.root.get(), "data");
    result.status = StringField(data, "status");
    if (result.status != "pending" && result.status != "authorizing" && result.status != "authorized" &&
        result.status != "expired" && result.status != "failed") {
        result.error = Lang::Strings::WB_AUTH_STATUS_INVALID;
        return result;
    }
    if (gate.IsCancelled()) return result;
    result.authorized = result.status == "authorized";
    if (result.authorized && !PromoteSession(session)) {
        result.authorized = false;
        result.error = Lang::Strings::WB_TOKEN_SAVE_FAILED;
        return result;
    }
    result.ok = true;
    if (result.status == "expired" || result.status == "failed") ClearPendingSession(session.session_id);
    return result;
}

/**
 * @brief Submit the recognition result through the existing text API without creating an audio service.
 * @param text User-entered UTF-8 text, limited to 2000 bytes.
 * @param gate HTTP ownership container supporting cancel on page leave.
 * @return Question, answer or error; text and device credential are not logged, and requests are not replayed automatically.
 */
TurnResult PostText(const std::string& text, DownloadGate& gate) {
    TurnResult result;
    const size_t first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) { result.error = Lang::Strings::WB_ENTER_QUESTION; return result; }
    const size_t last = text.find_last_not_of(" \t\r\n");
    if (last - first + 1 > 2000 || text.find('\0') != std::string::npos) {
        result.error = Lang::Strings::WB_QUESTION_INVALID;
        return result;
    }
    const std::string token = DeviceToken(&result.error);
    if (!result.error.empty()) return result;
    if (token.empty()) {
        result.authorization_required = true;
        result.error = Lang::Strings::WB_AUTHORIZE_FIRST;
        return result;
    }
    Json payload(cJSON_CreateObject(), cJSON_Delete);
    const std::string question = text.substr(first, last - first + 1);
    if (!payload || !cJSON_AddStringToObject(payload.get(), "text", question.c_str())) {
        result.error = Lang::Strings::WB_TEXT_MEMORY;
        return result;
    }
    std::unique_ptr<char, decltype(&cJSON_free)> content(cJSON_PrintUnformatted(payload.get()), cJSON_free);
    if (!content) { result.error = Lang::Strings::WB_TEXT_MEMORY; return result; }
    result = ParseTurnReply(Request("POST", api::kWorkBuddyTextTurn, content.get(), token, gate, 210000));
    return result;
}

/**
 * @brief Read history messages and parse roles and all text elements, ordered oldest to newest.
 * @param gate Page cancellation gate.
 * @return List of individual messages or an explicit error; an empty array is treated as a successful empty query.
 */
TurnResult GetLocalMessages(DownloadGate& gate) {
    TurnResult result;
    const std::string token = DeviceToken(&result.error);
    if (!result.error.empty()) return result;
    if (token.empty()) {
        result.authorization_required = true;
        result.error = Lang::Strings::WB_AUTHORIZE_FIRST;
        return result;
    }
    const auto reply = Request("GET", std::string(api::kWorkBuddyLocalMessages) +
            "?mode=page&limit=20&offset=0", {}, token, gate, 35000);
    if (!reply.ok) {
        result.authorization_required = reply.code == 401;
        result.permission_required = reply.code == 403;
        result.error_code = reply.code;
        result.error = reply.error;
        return result;
    }
    const auto* data = cJSON_GetObjectItemCaseSensitive(reply.root.get(), "data");
    const auto* messages = cJSON_GetObjectItemCaseSensitive(data, "messages");
    if (!cJSON_IsArray(messages)) {
        result.error = Lang::Strings::WB_MESSAGE_INVALID;
        return result;
    }
    const cJSON* item = nullptr;
    cJSON_ArrayForEach(item, messages) {
        const auto role = StringField(item, "role");
        if (role != "user" && role != "assistant") continue;
        LocalMessage message{StringField(item, "message_id"), role == "user", {}};
        if (message.id.empty()) continue;
        const auto* content = cJSON_GetObjectItemCaseSensitive(item, "content");
        const auto append = [&message](const cJSON* value) {
            const char* text = cJSON_IsString(value) ? value->valuestring : nullptr;
            if (!text && cJSON_IsObject(value)) {
                const auto* field = cJSON_GetObjectItemCaseSensitive(value, "text");
                if (cJSON_IsString(field)) text = field->valuestring;
            }
            if (!text || !*text) return;
            if (!message.text.empty()) message.text += '\n';
            message.text += text;
        };
        if (cJSON_IsArray(content)) {
            const cJSON* part = nullptr;
            cJSON_ArrayForEach(part, content) append(part);
        } else append(content);
        if (message.text.empty()) continue;
        auto found = std::find_if(result.messages.begin(), result.messages.end(), [&message](const LocalMessage& previous) {
            return previous.id == message.id && previous.mine == message.mine;
        });
        if (found == result.messages.end()) result.messages.push_back(std::move(message));
        else found->text = std::move(message.text);
    }
    // The history API returns newest to oldest; the chat area is ordered oldest to newest, with the latest message at the end.
    std::reverse(result.messages.begin(), result.messages.end());
    result.ok = true;
    return result;
}

/**
 * @brief Query new messages with this request's acceptance ID; an automatic read failure does not replay the sent command.
 * @param message_id Acceptance ID without null characters.
 * @param gate Cancels the request on page leave or when waiting stops.
 * @param timeout_ms Remaining request time, limited to 1 to 35 seconds.
 * @return waiting means no reply yet; 404 explicitly prompts to deploy the new Java version first.
 */
TurnResult GetLocalReply(const std::string& message_id, DownloadGate& gate, int timeout_ms) {
    TurnResult result;
    if (message_id.empty() || message_id.size() > 2048 || message_id.find('\0') != std::string::npos) {
        result.error_code = 400;
        result.error = Lang::Strings::WB_REQUEST_ID_INVALID;
        return result;
    }
    const std::string token = DeviceToken(&result.error);
    if (!result.error.empty()) return result;
    if (token.empty()) {
        result.authorization_required = true;
        result.error_code = 401;
        result.error = Lang::Strings::WB_TOKEN_MISSING;
        return result;
    }
    const std::string path = std::string(api::kWorkBuddyLocalReply) + "?messageId=" + EncodeQuery(message_id);
    result = ParseTurnReply(Request("GET", path, {}, token, gate, std::clamp(timeout_ms, 1000, 35000)));
    if (result.error_code == 404) result.error = Lang::Strings::WB_AUTO_REPLY_UNAVAILABLE;
    if (result.ok && (result.execution_mode != "local" || result.message_id != message_id ||
                      (result.status != "waiting" && result.status != "messages"))) {
        result.ok = false;
        result.error_code = 502;
        result.error = Lang::Strings::WB_AUTO_REPLY_MISMATCH;
    }
    return result;
}
}  // namespace workbuddy
