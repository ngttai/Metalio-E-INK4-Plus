#include "assets/lang_workbuddy.h"
#include "assets/lang_config.h"
#include "workbuddy_voice_stream.h"
#include "board.h"
#include "power_policy.h"
#include "system_info.h"
#include "web_socket.h"
#include <algorithm>
#include <cstring>
#include <cstdio>
#include <utility>
#include <cJSON.h>
#include <esp_heap_caps.h>
#include <esp_log.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

namespace workbuddy {
static constexpr const char* kTag = "WorkBuddyStream";

/** @brief TCP callbacks only publish state; shared_ptr keeps storage valid for callbacks arriving late during close. */
struct ReceiveState {
    std::mutex mutex; // Protects state shared by callbacks and the recognition worker task
    bool ready = false; // Upstream has allowed sending audio
    bool final = false; // Final recognition result received
    bool disconnected = false; // Underlying connection disconnected
    const char* failure_stage = "receive"; // Safe failure stage identifier; upstream body is not logged
    int code = 0; // Business or HTTP status code
    uint32_t revision = 0; // Recognized text snapshot version
    std::string session; // Upstream session ID, used to verify message ownership
    std::string text; // Current full recognized text
    std::string error; // Error message ready for display
};

/** @param root JSON object; @param name Field name; @return String field or empty string. */
static std::string Field(const cJSON* root, const char* name) {
    const cJSON* value = cJSON_GetObjectItemCaseSensitive(root, name);
    return cJSON_IsString(value) && value->valuestring ? value->valuestring : "";
}

/** @param state Current receive state; @param data Complete message; @param size Byte count; @param binary Whether binary; @return None. */
static void Receive(const std::shared_ptr<ReceiveState>& state, const char* data, size_t size, bool binary) {
    std::lock_guard<std::mutex> lock(state->mutex);
    if (state->final || !state->error.empty()) return;
    const auto reject = [&state](const char* error, const char* stage) {
        state->error = error;
        state->failure_stage = stage;
    };
    if (binary || size == 0 || size > 8192) {
        reject(Lang::Strings::WB_VOICE_RESPONSE_FORMAT, "response_format");
        return;
    }
    std::unique_ptr<cJSON, decltype(&cJSON_Delete)> json(cJSON_ParseWithLength(data, size), cJSON_Delete);
    if (!json || !cJSON_IsObject(json.get())) { reject(Lang::Strings::WB_VOICE_RESPONSE_INVALID, "response_json"); return; }
    const std::string type = Field(json.get(), "type");
    const std::string session = Field(json.get(), "sessionId");
    if (session.empty() || session.size() > 64 || (!state->session.empty() && state->session != session)) {
        reject(Lang::Strings::WB_VOICE_SESSION_MISMATCH, "session");
        return;
    }
    state->session = session;
    if (type == "error") {
        state->failure_stage = "server";
        const cJSON* code = cJSON_GetObjectItemCaseSensitive(json.get(), "code");
        state->code = cJSON_IsNumber(code) ? code->valueint : 502;
        state->error = Field(json.get(), "message");
        if (state->error.empty() || state->error.size() > 600) state->error = Lang::Strings::WB_VOICE_RECOGNITION_FAILED;
    } else if (type == "ready") {
        state->ready = true;
    } else if (type == "partial" || type == "final") {
        std::string text = Field(json.get(), "text");
        if (!state->ready || text.size() > 2000 || (type == "final" && text.empty())) {
            reject(Lang::Strings::WB_VOICE_TEXT_INVALID, "text");
            return;
        }
        if (state->text != text || type == "final") {
            state->text = std::move(text);
            ++state->revision;
        }
        state->final = type == "final";
    } else if (type != "recognizing") {
        reject(Lang::Strings::WB_VOICE_VERSION, "protocol");
    }
}

/** @param url Configured realtime endpoint; @param token Local authorization secret; allocates a bounded Opus packet queue and send staging area in PSRAM. */
VoiceStream::VoiceStream(std::string url, std::string token) : url_(std::move(url)), token_(std::move(token)) {
    ring_ = static_cast<uint8_t*>(heap_caps_malloc(kCapacity + kMaxPacketBytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (!ring_) {
        ESP_LOGE(kTag, "ASR buffer allocation failed: requested_bytes=%u psram_free=%u psram_largest=%u",
                 static_cast<unsigned>(kCapacity + kMaxPacketBytes),
                 static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)),
                 static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)));
    }
}

/** @return None; the network worker task has exited and the recording sink has stopped before destruction. */
VoiceStream::~VoiceStream() { heap_caps_free(ring_); }

/** @return None; call only after recognition and capture have both exited; the cancel flag blocks late writes, and pointers are cleared to avoid double free. */
void VoiceStream::ReleaseAudioBuffer() {
    std::lock_guard<std::mutex> lock(mutex_);
    cancelled_.store(true);
    heap_caps_free(ring_);
    ring_ = nullptr;
    used_ = 0;
    read_ = 0;
}

/** @brief Receive a single Opus packet from the shared encoder task; the length prefix in the queue is only for local framing. */
bool VoiceStream::PushOpus(const uint8_t* packet, size_t size, size_t samples, const char*& error) {
    std::unique_lock<std::mutex> lock(mutex_);
    error = nullptr;
    if (cancelled_.load() || finished_) return false;
    if (!input_error_) {
        const char* event = nullptr;
        if (!ring_) { input_error_ = Lang::Strings::WB_VOICE_BUFFER_UNAVAILABLE; event = "buffer_unavailable"; }
        else if (!packet || size == 0 || size > kMaxPacketBytes || samples == 0) {
            input_error_ = Lang::Strings::WB_VOICE_PACKET_INVALID;
            event = "packet_invalid";
        } else if (size + sizeof(uint16_t) > kCapacity - used_) {
            input_error_ = Lang::Strings::WB_VOICE_OVERFLOW;
            event = "queue_full";
        }
        if (event) {
            error = input_error_;
            lock.unlock();
            ESP_LOGW(kTag, "ASR Opus rejected: reason=%s packet_bytes=%u", event, static_cast<unsigned>(size));
            return false;
        }
    }
    if (input_error_) { error = input_error_; return false; }
    const uint8_t header[] = {static_cast<uint8_t>(size), static_cast<uint8_t>(size >> 8)};
    const auto append = [this](const uint8_t* data, size_t count) {
        const size_t write = (read_ + used_) % kCapacity;
        const size_t first = std::min(count, kCapacity - write);
        std::memcpy(ring_ + write, data, first);
        std::memcpy(ring_, data + first, count - first);
        used_ += count;
    };
    append(header, sizeof(header));
    append(packet, size);
    bytes_ += size;
    samples_ += samples;
    return true;
}

/** @return None; call only after the recording callback exits, ensuring finish comes after the last frame. */
void VoiceStream::FinishInput() {
    std::lock_guard<std::mutex> lock(mutex_);
    finished_ = true;
}

/** @return None; callable from any thread; the actual disconnect is done by the network worker task. */
void VoiceStream::Cancel() { cancelled_.store(true); }

/**
 * @param gate Page cancellation gate; @param on_ready Requests capture start; @param on_text Publishes full-text snapshots.
 * @return Success only after the server's final is received and finish has been sent locally.
 */
TurnResult VoiceStream::Recognize(DownloadGate& gate, const std::function<void()>& on_ready,
                                const std::function<void(const std::string&, bool)>& on_text) {
    TurnResult result;
    const char* failure_stage = "receive";
    PowerNeedHold network_hold(PowerNeed::ForegroundNetwork);
    if (!ring_) {
        result.error = Lang::Strings::WB_VOICE_BUFFER_FAILED;
        ESP_LOGE(kTag, "ASR start failed: stage=buffer");
        return result;
    }
    if (gate.IsCancelled() || cancelled_.load()) return result;
    if (!EnsureNetworkReady(gate)) {
        result.error = Lang::Strings::WB_VOICE_NETWORK_HINT;
        if (!gate.IsCancelled() && !cancelled_.load()) ESP_LOGW(kTag, "ASR start failed: stage=network_ready");
        return result;
    }
    if (gate.IsCancelled() || cancelled_.load()) return result;
    auto* network = Board::GetInstance().GetNetwork();
    // Isolated from connection ID 4 used by PC message HTTP, so an old query's teardown on cellular does not close the new voice connection.
    auto socket = network ? network->CreateWebSocket(5) : nullptr;
    if (!socket) {
        result.error = Lang::Strings::WB_VOICE_CONNECTION_CREATE;
        ESP_LOGE(kTag, "ASR start failed: stage=socket_create");
        return result;
    }
    auto state = std::make_shared<ReceiveState>();
    socket->SetReceiveBufferSize(8192);
    socket->SetHeader("Device-Id", SystemInfo::GetMacAddress().c_str());
    socket->SetHeader("WorkBuddy-Device-Token", token_.c_str());
    socket->OnData([state](const char* data, size_t size, bool binary) { Receive(state, data, size, binary); });
    socket->OnDisconnected([state]() {
        std::lock_guard<std::mutex> lock(state->mutex);
        state->disconnected = true;
    });
    socket->OnError([state](int code) {
        std::lock_guard<std::mutex> lock(state->mutex);
        if (!state->final && state->error.empty()) {
            state->error = Lang::Strings::WB_VOICE_TRANSFER_FAILED;
            state->failure_stage = "transport";
        }
        ESP_LOGD(kTag, "ASR transport callback: code=%d", code);
    });
    const int64_t started = esp_timer_get_time();
    ESP_LOGI(kTag, "ASR started: format=opus");
    if (!socket->Connect(url_.c_str())) {
        result.error = Lang::Strings::WB_VOICE_CONNECTION_FAILED;
        ESP_LOGW(kTag, "ASR connection failed: code=%d", socket->GetLastError());
        Cancel();
        socket->Close();
        return result;
    }
    bool notified_ready = false;
    bool finish_sent = false;
    int64_t finish_at = 0;
    uint32_t painted_revision = 0;
    uint8_t* const frame = ring_ + kCapacity;
    uint32_t audio_crc = 0xffffffffU;
    uint64_t sent_bytes = 0;
    const auto send = [&](const void* data, size_t size, bool binary) {
        if (!socket->Send(data, size, binary)) return false;
        if (binary) sent_bytes += size;
        return true;
    };
    while (!gate.IsCancelled() && !cancelled_.load()) {
        bool ready;
        bool final;
        bool disconnected;
        std::string text;
        uint32_t revision;
        {
            std::lock_guard<std::mutex> lock(state->mutex);
            ready = state->ready;
            final = state->final;
            disconnected = state->disconnected;
            text = state->text;
            revision = state->revision;
            result.error = state->error;
            result.error_code = state->code;
            failure_stage = state->failure_stage;
        }
        if (!result.error.empty()) break;
        if (final) {
            if (!finish_sent) { result.error = Lang::Strings::WB_VOICE_EARLY_END; failure_stage = "early_final"; break; }
            result.ok = true;
            result.transcript = std::move(text);
            on_text(result.transcript, true);
            break;
        }
        if (disconnected) { result.error = Lang::Strings::WB_VOICE_DISCONNECTED; failure_stage = "disconnected"; break; }
        if (revision != painted_revision) {
            on_text(text, false);
            painted_revision = revision;
        }
        if (ready && !notified_ready) {
            notified_ready = true;
            on_ready();
        }
        const int64_t now = esp_timer_get_time();
        if (!ready && now - started > 25000000) { result.error = Lang::Strings::WB_VOICE_READY_TIMEOUT; failure_stage = "ready_timeout"; break; }
        if (finish_sent && now - finish_at > 35000000) { result.error = Lang::Strings::WB_VOICE_FINAL_TIMEOUT; failure_stage = "final_timeout"; break; }
        size_t count = 0;
        bool finished;
        const char* input_error;
        uint64_t total;
        uint64_t samples;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            finished = finished_;
            input_error = input_error_;
            total = bytes_;
            samples = samples_;
            if (ready && !finish_sent && !input_error && used_ > 0) {
                count = ring_[read_] | (static_cast<size_t>(ring_[(read_ + 1) % kCapacity]) << 8);
                read_ = (read_ + sizeof(uint16_t)) % kCapacity;
                used_ -= sizeof(uint16_t);
                const size_t first = std::min(count, kCapacity - read_);
                std::memcpy(frame, ring_ + read_, first);
                std::memcpy(frame + first, ring_, count - first);
                read_ = (read_ + count) % kCapacity;
                used_ -= count;
            }
        }
        if (input_error) { result.error = input_error; failure_stage = "input"; break; }
        if (count > 0) {
            if (!send(frame, count, true)) { result.error = Lang::Strings::WB_VOICE_SEND_FAILED; failure_stage = "audio_send"; break; }
            // Consistent with Java CRC32: accumulates only Opus packet bodies in send order, excluding WebSocket frame headers.
            for (size_t i = 0; i < count; ++i) {
                audio_crc ^= frame[i];
                for (int bit = 0; bit < 8; ++bit) audio_crc = (audio_crc >> 1) ^ (0xedb88320U & (0U - (audio_crc & 1U)));
            }
        } else if (ready && finished && !finish_sent) {
            if (samples < 8000) { result.error = Lang::Strings::WB_VOICE_TOO_SHORT; failure_stage = "duration"; break; }
            if (sent_bytes != total) { result.error = Lang::Strings::WB_VOICE_INCOMPLETE; failure_stage = "audio_length"; break; }
            char control[128];
            std::snprintf(control, sizeof(control), "{\"type\":\"finish\",\"audioBytes\":%llu,\"audioCrc32\":\"%08x\"}",
                          static_cast<unsigned long long>(sent_bytes), static_cast<unsigned>(audio_crc ^ 0xffffffffU));
            if (!send(control, std::strlen(control), false)) { result.error = Lang::Strings::WB_VOICE_FINISH_FAILED; failure_stage = "finish_send"; break; }
            finish_sent = true;
            finish_at = esp_timer_get_time();
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    if (!result.ok && result.error.empty()) result.error = Lang::Strings::WB_VOICE_CANCELLED;
    result.authorization_required = result.error_code == 401;
    result.permission_required = result.error_code == 403;
    // Stop receiving samples before closing the connection, so late frames during teardown cannot overwrite the real network error.
    const bool cancelled = gate.IsCancelled() || cancelled_.load();
    Cancel();
    if (result.ok) {
        ESP_LOGI(kTag, "ASR completed: audio_bytes=%llu elapsed_ms=%lld",
                 static_cast<unsigned long long>(sent_bytes), static_cast<long long>((esp_timer_get_time() - started) / 1000));
    } else if (!cancelled) {
        ESP_LOGW(kTag, "ASR failed: stage=%s ready=%d finish_sent=%d service_code=%d elapsed_ms=%lld",
                 failure_stage, notified_ready, finish_sent, result.error_code, static_cast<long long>((esp_timer_get_time() - started) / 1000));
    }
    // Close and destruction may wait for the receive task to exit; call only from this network task, never move to LVGL or audio callbacks.
    socket->Close();
    socket.reset();
    return result;
}
}  // namespace workbuddy
