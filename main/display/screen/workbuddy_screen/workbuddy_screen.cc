#include "assets/lang_screen.h"
#include "assets/lang_workbuddy.h"
#include "assets/lang_config.h"
#include "workbuddy_screen.h"
#include "workbuddy_chat.h"
#include "metalio_audio.h"
#include "font_awesome.h"

#include "ui_scale.h"
#include "ui_qrcode.h"
#include "workbuddy/workbuddy_audio.h"

#include "application.h"
#include "boot_key_handler.h"
#include "fontpack_lvgl.h"
#include "haptic_feedback.h"
#include "lv_adapter_display.h"
#include "power_policy.h"
#include "screen_common.h"
#include "vk_key_handler.h"
#include "vk_page_repeat.h"
#include "workbuddy/workbuddy_client.h"
#include "workbuddy/workbuddy_voice_stream.h"

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <mutex>
#include <new>
#include <optional>
#include <esp_heap_caps.h>
#include <esp_log.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/idf_additions.h>
#include <freertos/queue.h>

LV_FONT_DECLARE(font_awesome_30_1);

namespace {
constexpr const char* kTag = "WorkBuddyScreen";
constexpr size_t kRate = 16000;
constexpr size_t kMinSamples = kRate / 2;
constexpr int64_t kLocalReplyWaitUs = 180LL * 1000000;
constexpr int32_t kContentPad = UiSx(8);
constexpr int32_t kTouchSlop = UiSx(24);
constexpr int64_t kMinResultPaintUs = 1500000;
constexpr int64_t kMinTranscriptPaintUs = 1000000;
constexpr uint32_t kVoiceStackBytes = 16 * 1024; // Network only; Opus encoding uses the shared codec task stack.
constexpr uint32_t kPcStackBytes = 12 * 1024;
std::atomic<unsigned> s_request_workers{0}; // Keep at most one old request finishing up plus one current request
std::atomic<unsigned> s_authorization_workers{0}; // Limit authorization tasks not yet exited when quickly leaving and re-entering the page
/** @brief Reuse the Baiwen AI waveform; lower the animation rate while live text streams in, only update a small top area, does not reflect actual volume. */
constexpr int kWaveBars = 27;
constexpr int kWaveFrames = 16;
constexpr uint32_t kWaveFrameMs = 200;
constexpr uint8_t kWaveCurve[kWaveFrames] = {12, 16, 22, 30, 38, 44, 42, 36, 28, 20, 14, 10, 12, 18, 26, 34};
const lv_style_prop_t kNoTransitionProperties[] = {LV_STYLE_PROP_INV}; // Valid empty animation property list
/**
 * @brief Valid empty transition used by this page; the descriptor and property array live until program end.
 * Current LVGL reads transition->props directly on state change; writing nullptr crashes on press.
 */
const lv_style_transition_dsc_t kNoTransition = {
    kNoTransitionProperties, nullptr, lv_anim_path_linear, 0, 0
};
enum class Phase {
    Preparing, // Preparing the live voice connection
    Recording, // Capturing and uploading audio
    Recognizing, // Waiting for the final recognition result
    Sending, // Submitting the command or reading messages
    Waiting, // Waiting for the computer's reply
    Done, // Current result is ready to read
    Error, // This turn failed
    Idle // No request yet
};
enum class AuthPhase {
    Checking, // Querying binding or creating QR code
    Waiting, // Waiting for phone to scan
    Authorizing, // Phone has submitted authorization
    Authorized, // Device binding confirmed
    Expired, // QR code expired
    Error // Authorization request failed
};

enum class ConnectionState {
    Unknown, // Connection state not yet obtained
    Querying, // Querying authorization or assistant connection
    Failed, // Network, authorization or response validation failed
    Online, // Service explicitly reports the assistant online
    Offline // Service explicitly reports the assistant offline
};

const char* ConnectionText(ConnectionState state) {
    switch (state) {
        case ConnectionState::Querying: return Lang::Strings::WB_STATUS_QUERYING;
        case ConnectionState::Failed: return Lang::Strings::WB_STATUS_FAILED;
        case ConnectionState::Online: return Lang::Strings::WB_STATUS_ONLINE;
        case ConnectionState::Offline: return Lang::Strings::WB_STATUS_OFFLINE;
        default: return Lang::Strings::WB_STATUS_UNKNOWN;
    }
}

ConnectionState ConnectionResult(const workbuddy::LocalAssistantStatus& result) {
    if (!result.ok) return ConnectionState::Failed;
    return result.online ? ConnectionState::Online : ConnectionState::Offline;
}

/** @brief Pass key intents across tasks; the input task must not read the page or call LVGL. */
enum class InputCommand {
    Home, // Return to the app home
    Back, // Cover back key: previous body page, exit the app if there is none
    Previous, // Previous body page
    Next, // Next body page
    BootLong, // BOOT long press starts recording
    BootUp, // BOOT release stops recording
    Repeat // Cover key long press for continuous paging
};

/** @brief Carries only the page ID and key, not widget pointers that may be freed on page exit. */
struct InputMessage {
    uint32_t generation; // Page ID the input belongs to
    InputCommand command; // Pending key action
    int page_delta; // Continuous paging step; 0 for other commands
};

constexpr UBaseType_t kInputQueueLength = 16;
StaticQueue_t s_input_queue_control;
uint8_t s_input_queue_storage[kInputQueueLength * sizeof(InputMessage)];
QueueHandle_t s_input_queue = nullptr;
std::atomic<uint32_t> s_active_input_generation{0};
/** @brief Expose only the page ID owning the waveform to the display driver; do not pass widget pointers across threads. */
std::atomic<uint32_t> s_wave_generation{0};
std::atomic<uint32_t> s_input_overflow_generation{0};
uint32_t s_next_input_generation = 0;  // Incremented only by the LVGL thread; 0 means the page accepts no input.

/**
 * @brief Post a key non-blockingly; the fixed queue does not allocate heap memory for continuous paging.
 * @param command Key action.
 * @param page_delta Continuous paging step; normal keys use the default 0.
 * @return None; when the queue is full, the UI thread stops recording and discards the backlog.
 */
void QueueInput(InputCommand command, int page_delta = 0) {
    const uint32_t generation = s_active_input_generation.load(std::memory_order_acquire);
    if (generation == 0) return;
    const InputMessage message{generation, command, page_delta};
    if (xQueueSend(s_input_queue, &message, 0) != pdPASS) {
        // Must not lose BOOT release and keep recording; on overflow always run the safe teardown.
        s_input_overflow_generation.store(generation, std::memory_order_release);
    }
}

/** @brief The authorization task is independent of the recording task, holds no LVGL pointers and does not pre-allocate recording buffers. */
struct Authorization {
    DownloadGate gate; // Request cancel and HTTP binding latch
    std::atomic<AuthPhase> phase{AuthPhase::Checking}; // Current processing stage
    std::atomic<bool> refresh_requested{false}; // Request refresh of the current scan session
    std::atomic<bool> switch_account{false}; // Whether this round allows changing the bound account
    std::atomic<bool> running{false}; // Whether authorization check or scanning is still running
    std::atomic<int> expires_in{600}; // Valid seconds of the current scan session
    std::atomic<ConnectionState> connection{ConnectionState::Unknown}; // Current connection query state
    std::atomic<bool> binding_changed{false}; // Old account messages must be cleared after a successful scan
    std::atomic<bool> reauthorization_required{false}; // Current credentials or permissions require rebinding
    std::mutex view_mutex; // Protects the authorization display snapshot
    uint32_t revision = 1; // Authorization display snapshot version
    std::string verification_url; // Phone authorization URL shown as QR code
    std::string message = Lang::Strings::WB_AUTH_CHECKING; // Directly displayable authorization status text
};

/** @brief Shared state of one conversation turn; audio and network tasks hold no LVGL objects. */
struct Turn {
    uint32_t ui_id = 0; // Conversation turn within the page; set only by the LVGL thread
    bool is_local_refresh = false; // Whether to read assistant messages manually only
    std::atomic<Phase> phase{Phase::Preparing}; // Current processing stage
    std::atomic<uint32_t> result_revision{0}; // Version of the recognition or reply result
    std::atomic<bool> local_accepted{false}; // Whether the computer has accepted this turn's command
    std::atomic<bool> watch_running{false}; // Whether the reply is still being read automatically
    std::atomic<bool> held{true}; // Whether screen touch or BOOT keeps the recording intent
    std::atomic<bool> finish_requested{false}; // Capture side requests ending this turn's recording
    std::atomic<bool> finish_scheduled{false}; // Whether serial teardown has been scheduled
    std::atomic<size_t> samples{0}; // Mono samples received; only counted up to the minimum recording threshold
    DownloadGate gate; // Request cancel and HTTP binding latch
    // The audio task is created first, then starts the network task; afterwards this reference is read-only, recording data is carried by an internal bounded queue.
    std::shared_ptr<workbuddy::VoiceStream> stream; // Live voice connection and bounded buffer for this turn
    std::atomic<bool> stream_running{false}; // Whether the recognition worker task still uses the audio buffer
    std::atomic<bool> transcript_final{false}; // Whether the recognized text is finalized
    std::mutex result_mutex; // Protects recognition and reply results
    workbuddy::TurnResult result; // Current recognition or computer request result
    workbuddy::AudioCapture audio; // Audio occupancy started/stopped only by the audio task

};

/** @brief Page widgets and timers; LVGL thread access only. */
struct Page {
    uint32_t input_generation = 0; // Page-specific input ID
    int64_t last_result_paint_us = 0; // Monotonic time of the last body update, microseconds
    bool touch_active = false; // Whether this screen press is still being tracked
    bool touch_ptt_held = false; // Whether screen touch has entered long-press recording
    bool touch_suppress_click = false; // Whether to suppress short-tap paging after this release
    int64_t touch_pressed_us = 0; // Screen press time, microseconds
    lv_timer_t* touch_arm_timer = nullptr; // One-shot timer waiting for the long-press threshold
    lv_obj_t* touch_hit = nullptr; // Body recording and paging hot zone
    lv_point_t touch_start{}; // Start point of this press
    lv_point_t touch_last{}; // Most recent press coordinate
    lv_obj_t* root = nullptr; // Page root object
    lv_obj_t* status_clock = nullptr; // Clock label of the shared status bar
    lv_obj_t* status_notification = nullptr; // Notification label of the shared status bar
    lv_obj_t* wave = nullptr; // Listening waveform container
    lv_obj_t* wave_bars[kWaveBars]{}; // Short-line widgets of the listening animation
    lv_timer_t* wave_timer = nullptr; // Listening animation timer
    lv_coord_t wave_max_height = 0; // Usable waveform height, pixels
    uint8_t wave_frame = 0; // Current waveform animation frame
    bool wave_visible = false; // Whether the waveform is shown
    lv_obj_t* content = nullptr; // Conversation content container
    WorkBuddyChat chat; // Bounded messages, bubbles and pagination
    uint32_t next_turn_id = 0; // Voice turn sequence number of this page
    bool final_transcript_painted = false; // Whether the current turn's final text has been positioned
    lv_obj_t* title = nullptr; // Centered size-30 bold title
    lv_obj_t* connection_label = nullptr; // Connection status in the smallest existing Chinese size, 25 regular
    lv_obj_t* menu_button = nullptr; // Vertical three-dot menu right of the title
    lv_obj_t* menu_overlay = nullptr; // Transparent menu mask that closes on tap
    lv_obj_t* binding_dialog = nullptr; // Rebind confirmation layer that keeps underlying content
    lv_obj_t* local_messages_button = nullptr; // Sync messages menu item
    lv_obj_t* action_label = nullptr; // Current text of the assistant messages button
    lv_obj_t* refresh_button = nullptr; // QR code refresh button
    lv_obj_t* refresh_label = nullptr; // Refresh status text
    lv_obj_t* qr_frame = nullptr; // QR code frame with shared style
    lv_obj_t* switch_account_button = nullptr; // Rebind menu item
    bool reauthorization_required = false; // Current credentials or permissions require rebinding
    lv_obj_t* qr_panel = nullptr; // Scan page and refresh action container
    lv_obj_t* qr = nullptr; // QR code content widget
    lv_obj_t* qr_hint = nullptr; // Action or error hint below the QR code
    std::string painted_url; // Already encoded authorization URL
    std::shared_ptr<Authorization> authorization; // Authorization context of the current page
    int64_t authorization_retry_at_us = 0; // Retry time when local task resources are insufficient; advanced only by the page tick
    uint32_t painted_auth_revision = 0; // Rendered authorization snapshot version
    lv_timer_t* timer = nullptr; // Page state polling timer
    // Soft keep-network while on the page; the system may still enter standby on inactivity, avoiding Wi-Fi reconnect for every question.
    std::optional<PowerNeedHold> network_hold; // The page holds a foreground keep-network reference in place, returned on standby or page exit
    std::shared_ptr<Turn> turn; // Current voice or assistant message request
    std::weak_ptr<Turn> painted_turn; // Request the current display content corresponds to
    Phase painted_phase = Phase::Idle; // Currently displayed processing stage
    uint32_t painted_result_revision = 0; // Result version already displayed
    bool closed = false; // Whether page exit cleanup has completed
};

Page* s_current_page = nullptr; // Only the LVGL thread accesses the current page
bool s_standby = false; // Standby overlay pauses interaction and drawing

/**
 * @brief Determine listening from real samples and press state, so the animation is not shown when microphone preparation fails.
 * @param page Current LVGL page.
 * @return Whether foreground audio capture is still ongoing.
 */
bool IsListening(const Page* page) {
    const auto& turn = page->turn;
    return !page->closed && s_active_input_generation.load() == page->input_generation && turn &&
           turn->phase.load() == Phase::Recording && turn->samples.load() > 0 && turn->held.load() &&
           !turn->finish_requested.load() && !turn->gate.IsCancelled() &&
           (TouchUiFingerIsDown() || BootKey_IsHeld());
}

/**
 * @brief Draw the same symmetric wave as Baiwen AI, only changing the heights of 27 short lines.
 * @param page Page with the waveform widgets created.
 * @return None; does not modify body text or force a full-page refresh.
 */
void PaintListeningWave(Page* page) {
    for (int i = 0; i < kWaveBars; ++i) {
        const int phase = (page->wave_frame + std::abs(i - kWaveBars / 2)) % kWaveFrames;
        // Always use the LVGL coordinate type; on Xtensa lv_coord_t may be long and cannot be mixed with int literals in template deduction.
        const lv_coord_t height = std::max<lv_coord_t>(2, kWaveCurve[phase] * page->wave_max_height / 44);
        lv_obj_set_height(page->wave_bars[i], height);
    }
}

/** @brief Sync animation visibility and manage the timer; @param page Current page; @param show Whether to show; @return None. */
void SetListeningWave(Page* page, bool show);

/**
 * @brief Advance the wave only while actually capturing; release the animation timer promptly after release or end of capture.
 * @param timer Page-exclusive LVGL animation timer.
 * @return None; all widget operations run in the LVGL task.
 */
void OnListeningWave(lv_timer_t* timer) {
    auto* page = static_cast<Page*>(lv_timer_get_user_data(timer));
    if (!IsListening(page)) {
        SetListeningWave(page, false);
        return;
    }
    page->wave_frame = static_cast<uint8_t>((page->wave_frame + 1) % kWaveFrames);
    PaintListeningWave(page);
}

/**
 * @brief Toggle the listening animation and status bar text; return the center area after the animation ends.
 * @param page Current page; widgets not yet deleted.
 * @param show Whether to show the listening waveform.
 * @return None; the timer is destroyed when hidden; an old page after exit must not clear the new page's visibility flag.
 */
void SetListeningWave(Page* page, bool show) {
    if (show == page->wave_visible) return;
    page->wave_visible = show;
    if (show) {
        s_wave_generation.store(page->input_generation);
        lv_obj_add_flag(page->status_clock, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(page->status_notification, LV_OBJ_FLAG_HIDDEN);
        page->wave_frame = 0;
        PaintListeningWave(page);
        lv_obj_remove_flag(page->wave, LV_OBJ_FLAG_HIDDEN);
        lv_obj_move_foreground(page->wave);
        page->wave_timer = lv_timer_create(OnListeningWave, kWaveFrameMs, page);
        if (!page->wave_timer) ESP_LOGW(kTag, "Listening wave timer unavailable");
    } else {
        if (page->wave_timer) {
            lv_timer_delete(page->wave_timer);
            page->wave_timer = nullptr;
        }
        lv_obj_add_flag(page->wave, LV_OBJ_FLAG_HIDDEN);
        uint32_t generation = page->input_generation;
        s_wave_generation.compare_exchange_strong(generation, 0);
        // If a new system notification arrives during the animation, keep it at the end and wait for the original notification timer to restore the clock.
        if (lv_obj_has_flag(page->status_notification, LV_OBJ_FLAG_HIDDEN)) {
            lv_obj_remove_flag(page->status_clock, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

/**
 * @brief Build the listening waveform at the center of the status bar; widgets do not intercept full-screen long-press and release events.
 * @param page Newly created page.
 * @param bar Status bar owned by the page, providing the center text and height.
 * @return None; initially hidden, the animation starts only after the first Opus packet arrives.
 */
void CreateListeningWave(Page* page, const EpdStatusBar& bar) {
    page->status_clock = bar.status_label;
    page->status_notification = bar.notification_label;
    page->wave_max_height = std::max<lv_coord_t>(12, bar.height / 2);
    page->wave = lv_obj_create(page->root);
    lv_obj_remove_style_all(page->wave);
    lv_obj_set_size(page->wave, kWaveBars * 4 - 2, page->wave_max_height);
    lv_obj_align(page->wave, LV_ALIGN_TOP_MID, 0, (bar.height - page->wave_max_height) / 2);
    lv_obj_set_flex_flow(page->wave, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(page->wave, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(page->wave, 2, 0);
    lv_obj_remove_flag(page->wave, static_cast<lv_obj_flag_t>(LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE));
    for (int i = 0; i < kWaveBars; ++i) {
        auto* line = lv_obj_create(page->wave);
        page->wave_bars[i] = line;
        lv_obj_remove_style_all(line);
        lv_obj_set_size(line, 2, 2);
        lv_obj_set_style_bg_color(line, lv_color_black(), 0);
        lv_obj_set_style_bg_opa(line, LV_OPA_COVER, 0);
        lv_obj_set_style_radius(line, 1, 0);
        lv_obj_remove_flag(line, static_cast<lv_obj_flag_t>(LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE));
    }
    lv_obj_add_flag(page->wave, LV_OBJ_FLAG_HIDDEN);
}

/**
 * @brief Update the label only when the text changes, avoiding useless e-ink dirty areas from state polling.
 * @param label Created label.
 * @param value New text; must not be a null pointer.
 * @return None.
 */
void SetLabelIfChanged(lv_obj_t* label, const char* value) {
    if (label && std::strcmp(lv_label_get_text(label), value) != 0) lv_label_set_text(label, value);
}

/** @brief Show a centered authorization or connection hint without modifying the saved conversation. */
void ShowIntro(Page* page, std::string text) {
    page->chat.ShowIntro(text);
}

/** @brief Handle paging only when the conversation is visible and no menu or confirm dialog is open. */
bool TurnTextPage(Page* page, int delta) {
    if (lv_obj_has_flag(page->content, LV_OBJ_FLAG_HIDDEN) ||
        !lv_obj_has_flag(page->menu_overlay, LV_OBJ_FLAG_HIDDEN) ||
        !lv_obj_has_flag(page->binding_dialog, LV_OBJ_FLAG_HIDDEN)) return false;
    return page->chat.TurnPage(delta);
}

/**
 * @brief Check whether the current page has recording preparation, capture or a network request, to prevent concurrent submission.
 * @param page Current page; may be null.
 * @return true if an unfinished conversation exists.
 */
bool IsBusy(const Page* page) {
    if (!page || !page->turn) return false;
    const Phase phase = page->turn->phase.load();
    return page->turn->stream_running.load() || phase == Phase::Preparing || phase == Phase::Recording ||
           phase == Phase::Recognizing || phase == Phase::Sending || phase == Phase::Waiting;
}

/**
 * @brief Stop the previous round's background reading before a new question or manual history view, without cancelling tasks the computer has accepted.
 * @param page Current LVGL page.
 * @return None; actual socket closing is left to the cleanup task, not blocking the UI.
 */
void CancelPreviousWatch(Page* page) {
    if (!page || !page->turn || !page->turn->watch_running.load()) return;
    auto previous = page->turn;
    previous->gate.RequestCancel();
    Application::GetInstance().Schedule([previous]() { previous->gate.AbortBoundHttp(); }, Application::TaskDomain::Cleanup);
}

/**
 * @brief Update the assistant messages, rebind and QR refresh entries separately.
 * @param page Current valid page.
 * @return None.
 */
void UpdateInputActions(Page* page) {
    if (!page || !page->authorization) return;
    const auto auth = page->authorization->phase.load();
    const bool authorized = auth == AuthPhase::Authorized;
    const bool busy = IsBusy(page);
    const bool authorizing = auth == AuthPhase::Checking || auth == AuthPhase::Authorizing;
    const bool refreshing = page->authorization->refresh_requested.load();
    const bool running = page->authorization->running.load();
    const auto set_disabled = [](lv_obj_t* button, bool disabled) {
        if (disabled) lv_obj_add_state(button, LV_STATE_DISABLED);
        else lv_obj_remove_state(button, LV_STATE_DISABLED);
    };
    SetLabelIfChanged(page->action_label, Lang::Strings::WB_SYNC_MESSAGES);
    set_disabled(page->local_messages_button, !authorized || busy || running || page->reauthorization_required);
    set_disabled(page->switch_account_button, busy || running);
    set_disabled(page->menu_button, busy || authorizing);
    SetLabelIfChanged(page->refresh_label, refreshing ? Lang::Strings::WB_REFRESHING : Lang::Strings::CLOUD_REFRESH);
    if (Board::GetInstance().IsNetworkReady()) lv_obj_remove_flag(page->refresh_button, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(page->refresh_button, LV_OBJ_FLAG_HIDDEN);
    set_disabled(page->refresh_button, authorizing || refreshing);
}

/**
 * @brief Publish only changed authorization text, avoiding continuous e-ink refresh from repeated polling.
 * @param authorization Authorization context owned by the background task.
 * @param phase New authorization phase.
 * @param message Page hint.
 * @param url Login URL for scanning only, without the device token.
 */
void SetAuthorizationView(const std::shared_ptr<Authorization>& authorization, AuthPhase phase,
                          const std::string& message, const std::string& url = {}) {
    std::lock_guard<std::mutex> lock(authorization->view_mutex);
    if (authorization->gate.IsCancelled()) return;
    if (phase == AuthPhase::Checking) authorization->connection.store(ConnectionState::Querying);
    else if (phase == AuthPhase::Error) authorization->connection.store(ConnectionState::Failed);
    else if (phase != AuthPhase::Authorized) authorization->connection.store(ConnectionState::Unknown);
    if (authorization->phase.load() == phase && authorization->message == message &&
        authorization->verification_url == url) return;
    authorization->message = message;
    authorization->verification_url = url;
    authorization->phase.store(phase);
    ++authorization->revision;
}

/**
 * @brief Check for refresh requests during a cancellable short wait, without blocking LVGL or the Application main task.
 * @param authorization Current authorization task.
 * @param milliseconds Maximum wait time.
 * @return true if not cancelled and no refresh was requested.
 */
bool WaitAuthorization(const std::shared_ptr<Authorization>& authorization, int milliseconds) {
    for (int elapsed = 0; elapsed < milliseconds; elapsed += 200) {
        if (authorization->gate.IsCancelled() || authorization->refresh_requested.load()) return false;
        vTaskDelay(pdMS_TO_TICKS(200));
    }
    return !authorization->gate.IsCancelled();
}

/**
 * @brief After an error or timeout, wait for the user to refresh manually, avoiding repeatedly creating unused QR codes.
 * @param authorization Current authorization task.
 * @return true when the user refreshes, false when leaving the page.
 */
bool WaitAuthorizationRefresh(const std::shared_ptr<Authorization>& authorization) {
    while (!authorization->gate.IsCancelled()) {
        if (authorization->refresh_requested.exchange(false)) return true;
        vTaskDelay(pdMS_TO_TICKS(200));
    }
    return false;
}

/**
 * @brief After saving authorization, actually query the computer status; any failure only shows the reason and does not auto-start another scan round.
 * @param authorization Authorization task holding no LVGL pointers.
 * @return None; saved device authorization is kept; manual retry of reading messages is still allowed when the computer is offline.
 */
void VerifyLocalAssistant(const std::shared_ptr<Authorization>& authorization) {
    SetAuthorizationView(authorization, AuthPhase::Checking, Lang::Strings::WB_AUTH_SAVED_CHECKING);
    auto status = workbuddy::GetLocalStatus(authorization->gate);
    if (authorization->gate.IsCancelled()) return;
    authorization->connection.store(ConnectionResult(status));
    authorization->reauthorization_required.store(status.code == 401 || status.code == 403);
    std::string message;
    if (status.ok) {
        message = status.online ? Lang::Strings::WB_CONNECTED :
                Lang::Strings::WB_BOUND_OFFLINE;
    } else {
        message = Lang::Strings::WB_BOUND_CONNECT_FAILED + status.error;
        if (status.code == 401 || status.code == 403) message += Lang::Strings::WB_RELINK_HINT;
        else message += Lang::Strings::WB_SYNC_RETRY_HINT;
    }
    SetAuthorizationView(authorization, AuthPhase::Authorized, message);
}

/**
 * @brief Run authorization checks and QR polling, resume pending sessions and serialize all network requests.
 * @param authorization Background authorization context; contains no page objects.
 */
void RunAuthorization(const std::shared_ptr<Authorization>& authorization) {
    bool create_new = authorization->refresh_requested.exchange(false);
    while (!authorization->gate.IsCancelled()) {
        auto awake = std::make_unique<PowerNeedHold>(PowerNeed::ForegroundNetwork);
        SetAuthorizationView(authorization, AuthPhase::Checking,
                             create_new ? Lang::Strings::WB_QR_GENERATING : Lang::Strings::WB_AUTH_CHECKING);
        // Resume the pending session first: old credentials remain valid during reauthorization, and querying them first would mask the new credentials about to rotate in.
        auto session = create_new ? workbuddy::AuthorizationSession{} : workbuddy::LoadPendingSession();
        if (session.ok) authorization->switch_account.store(session.account_switch_allowed);
        if (!create_new && !session.ok) {
            auto status = workbuddy::GetAuthorization(authorization->gate);
            if (authorization->gate.IsCancelled()) return;
            if (!status.ok) {
                SetAuthorizationView(authorization, AuthPhase::Error, status.error);
                awake.reset();
                if (!WaitAuthorizationRefresh(authorization)) return;
                // A network error in the authorization status query does not mean credentials are invalid; on retry still check the saved authorization first.
                create_new = false;
                continue;
            }
            if (status.authorized) {
                VerifyLocalAssistant(authorization);
                return;
            }
        }
        if (!session.ok) session = workbuddy::CreateAuthorizationSession(authorization->gate,
                                                                        authorization->switch_account.load());
        if (authorization->gate.IsCancelled()) return;
        if (!session.ok) {
            SetAuthorizationView(authorization, AuthPhase::Error, session.error);
            awake.reset();
            if (!WaitAuthorizationRefresh(authorization)) return;
            create_new = true;
            continue;
        }
        authorization->expires_in.store(session.expires_in);
        const char* scan_hint = session.account_switch_allowed ? Lang::Strings::WB_SCAN_FRIEND : Lang::Strings::WB_SCAN_AUTHORIZE;
        SetAuthorizationView(authorization, AuthPhase::Waiting, scan_hint, session.verification_url);
        const int64_t deadline = esp_timer_get_time() + static_cast<int64_t>(session.expires_in) * 1000000;
        int failures = 0;
        while (!authorization->gate.IsCancelled()) {
            if (authorization->refresh_requested.exchange(false)) break;
            auto status = workbuddy::PollAuthorizationSession(session, authorization->gate);
            if (authorization->gate.IsCancelled()) return;
            if (authorization->refresh_requested.load()) continue;
            if (status.ok && status.authorized) {
                authorization->binding_changed.store(true);
                VerifyLocalAssistant(authorization);
                return;
            }
            const bool terminal = status.ok && (status.status == "expired" || status.status == "failed");
            if (terminal || esp_timer_get_time() >= deadline) {
                // Only fall back to the old authorization once Java has confirmed the session ended; a local timeout does not mean the Tencent callback will not still arrive.
                if (terminal) {
                    auto previous = workbuddy::GetAuthorization(authorization->gate);
                    if (authorization->gate.IsCancelled()) return;
                    if (authorization->refresh_requested.load()) continue;
                    if (previous.ok && previous.authorized) {
                        VerifyLocalAssistant(authorization);
                        return;
                    }
                }
                SetAuthorizationView(authorization, AuthPhase::Expired,
                                     status.status == "failed" ? Lang::Strings::WB_AUTH_INCOMPLETE : Lang::Strings::WB_QR_EXPIRED);
                awake.reset();
                if (!WaitAuthorizationRefresh(authorization)) return;
                break;
            }
            if (!status.ok) {
                ++failures;
                if (failures >= 3) {
                    SetAuthorizationView(authorization, AuthPhase::Error, status.error);
                    awake.reset();
                    if (!WaitAuthorizationRefresh(authorization)) return;
                    break;
                }
                SetAuthorizationView(authorization, AuthPhase::Waiting,
                                     Lang::Strings::WB_AUTH_RECONNECTING, session.verification_url);
            } else {
                failures = 0;
                const bool authorizing = status.status == "authorizing";
                SetAuthorizationView(authorization, authorizing ? AuthPhase::Authorizing : AuthPhase::Waiting,
                                     authorizing ? Lang::Strings::WB_AUTHORIZE_PHONE : scan_hint,
                                     session.verification_url);
            }
            WaitAuthorization(authorization, session.poll_interval * 1000);
        }
        create_new = true;
    }
}

/**
 * @brief Authorization task entry; destroy the shared reference before deleting the FreeRTOS task to avoid leaking the context.
 * @param argument Authorization context reference stored on the heap.
 */
void AuthorizationTask(void* argument) {
    {
        std::unique_ptr<std::shared_ptr<Authorization>> holder(static_cast<std::shared_ptr<Authorization>*>(argument));
        auto authorization = *holder;
        RunAuthorization(authorization);
        authorization->running.store(false);
        // After authorization, read the real connection state at low frequency; cancellation still reuses the same latch and task limit.
        while (!authorization->gate.IsCancelled() && authorization->phase.load() == AuthPhase::Authorized) {
            if (!WaitAuthorization(authorization, 30000)) break;
            PowerNeedHold awake(PowerNeed::ForegroundNetwork);
            authorization->connection.store(ConnectionState::Querying);
            auto status = workbuddy::GetLocalStatus(authorization->gate);
            if (authorization->gate.IsCancelled()) break;
            authorization->connection.store(ConnectionResult(status));
            authorization->reauthorization_required.store(status.code == 401 || status.code == 403);
        }
    }
    s_authorization_workers.fetch_sub(1);
    vTaskDeleteWithCaps(nullptr);
}

/** @brief Try to create the authorization task; if resources are not yet released, retry later on the existing page tick */
void TryStartAuthorization(Page* page) {
    auto authorization = page->authorization;
    page->authorization_retry_at_us = 0;
    if (s_authorization_workers.fetch_add(1) >= 2) {
        s_authorization_workers.fetch_sub(1);
        authorization->running.store(false);
        page->authorization_retry_at_us = esp_timer_get_time() + 1000000;
        SetAuthorizationView(authorization, AuthPhase::Checking, Lang::Strings::WB_WAIT_CLOSE);
        return;
    }
    auto* argument = new (std::nothrow) std::shared_ptr<Authorization>(authorization);
    authorization->running.store(true);
    if (!argument || xTaskCreateWithCaps(AuthorizationTask, "workbuddy_auth", 12 * 1024, argument, 4, nullptr,
                                         MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) != pdPASS) {
        delete argument;
        s_authorization_workers.fetch_sub(1);
        authorization->running.store(false);
        page->authorization_retry_at_us = esp_timer_get_time() + 2000000;
        SetAuthorizationView(authorization, AuthPhase::Error, Lang::Strings::WB_WAIT_MEMORY);
    }
}

/**
 * @brief Start or refresh the authorization task; rebind refresh keeps the mode, and the official credentials and old account messages are kept until success.
 * @param page Current valid page.
 * @param create_new Whether to skip the old session and reauthorize by scanning.
 * @param switch_account Whether the user explicitly requested changing the bound account; defaults to normal authorization.
 * @return None; if authorization polling already exists, only set the refresh flag, do not open concurrent authorization connections.
 */
void StartAuthorization(Page* page, bool create_new, bool switch_account = false) {
    if (!page || page->closed || s_standby) return;
    if (page->authorization && page->authorization->running.load()) {
        if (switch_account) page->authorization->switch_account.store(true);
        page->authorization->refresh_requested.store(true);
        return;
    }
    // Keep the rebind intent when retrying after task creation failure, to avoid falling back to a normal QR code that only allows renewing the original account.
    if (page->authorization) {
        auto previous = page->authorization;
        previous->gate.RequestCancel();
        Application::GetInstance().Schedule([previous]() { previous->gate.AbortBoundHttp(); }, Application::TaskDomain::Cleanup);
    }
    const bool switching = switch_account || (create_new && page->authorization &&
            page->authorization->phase.load() != AuthPhase::Authorized && page->authorization->switch_account.load());
    // Reauthorization only happens before recording or after the previous request ended; clear the old error so it does not jump back to the QR code after authorization.
    CancelPreviousWatch(page);
    page->turn.reset();
    page->reauthorization_required = false;
    auto authorization = std::make_shared<Authorization>();
    authorization->switch_account.store(switching);
    authorization->refresh_requested.store(create_new);
    authorization->running.store(true);
    page->authorization = authorization;
    page->painted_auth_revision = 0;
    page->painted_phase = Phase::Idle;
    page->painted_result_revision = 0;
    page->painted_turn.reset();
    page->painted_url.clear();
    lv_obj_add_flag(page->menu_overlay, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(page->binding_dialog, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(page->qr_panel, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(page->content, LV_OBJ_FLAG_HIDDEN);
    ShowIntro(page, switching ? Lang::Strings::WB_RELINK_PREPARING : Lang::Strings::WB_LINK_CHECKING);
    TryStartAuthorization(page);
}

/**
 * @brief Publish the result text safely, then notify the LVGL timer via atomic state.
 * @param turn Target conversation.
 * @param message User-readable error, without authorization credentials.
 */
void Fail(const std::shared_ptr<Turn>& turn, const char* message) {
    std::lock_guard<std::mutex> lock(turn->result_mutex);
    turn->result.error = message;
    turn->result_revision.fetch_add(1);
    turn->phase.store(Phase::Error);
}

/**
 * @brief Publish a bounded result and increment the version, so new text in the same phase also triggers an e-ink update.
 * @param turn Current conversation shared state.
 * @param result Result moved to the UI, avoiding copying long replies.
 * @param phase New display phase.
 * @return None; does not call LVGL.
 */
void PublishTurnResult(const std::shared_ptr<Turn>& turn, workbuddy::TurnResult result, Phase phase) {
    if (turn->gate.IsCancelled()) return;
    std::lock_guard<std::mutex> lock(turn->result_mutex);
    turn->result = std::move(result);
    turn->result_revision.fetch_add(1);
    turn->phase.store(phase);
}

/**
 * @brief Wait in short intervals for the next read-only query, exiting quickly on page exit or stop.
 * @param turn Background state without page widgets.
 * @param milliseconds Wait time for this round.
 * @return true if the request can continue.
 */
bool WaitLocalReply(const std::shared_ptr<Turn>& turn, int milliseconds) {
    for (int elapsed = 0; elapsed < milliseconds; elapsed += 200) {
        if (turn->gate.IsCancelled()) return false;
        vTaskDelay(pdMS_TO_TICKS(200));
    }
    return !turn->gate.IsCancelled();
}

/**
 * @brief Read new messages after this command within a three-minute budget; update only changed text and never resend the POST.
 * @param turn Current conversation; the background task holds no page or LVGL pointers.
 * @param accepted Result accepted and confirmed by Java, containing this message_id and the original question.
 * @return None; further questions are allowed after the first reply, a new question cancels the old read; a message does not mean the task is complete.
 */
void WatchLocalReplies(const std::shared_ptr<Turn>& turn, workbuddy::TurnResult accepted) {
    PowerNeedHold wait_hold(PowerNeed::ForegroundNetwork);
    const int64_t started = esp_timer_get_time();
    const int64_t deadline = started + kLocalReplyWaitUs;
    bool received = false;
    int failures = 0;
    while (!turn->gate.IsCancelled() && esp_timer_get_time() < deadline) {
        const int64_t elapsed = esp_timer_get_time() - started;
        const int interval = failures ? failures * 3000 : (elapsed < 30000000 ? 2000 : (elapsed < 90000000 ? 5000 : 10000));
        const int wait_ms = static_cast<int>(std::min<int64_t>(interval, (deadline - esp_timer_get_time()) / 1000));
        if (wait_ms <= 0 || !WaitLocalReply(turn, wait_ms)) break;
        const int64_t remaining_ms = (deadline - esp_timer_get_time()) / 1000;
        if (remaining_ms < 1000) break;
        auto reply = workbuddy::GetLocalReply(accepted.message_id, turn->gate,
                static_cast<int>(std::min<int64_t>(remaining_ms, 35000)));
        if (turn->gate.IsCancelled()) break;
        if (!reply.ok) {
            ++failures;
            const bool transient = reply.error_code <= 0 || reply.error_code == 429 || reply.error_code >= 500;
            if (transient && failures < 3) continue;
            reply.transcript = accepted.transcript;
            reply.error = Lang::Strings::WB_REPLY_INTERRUPTED + reply.error +
                    Lang::Strings::WB_TASK_CONTINUES_HINT;
            if (received) {
                // Move the displayed text; on error keep the last reply read, without copying another long text.
                std::lock_guard<std::mutex> lock(turn->result_mutex);
                reply.error = std::move(turn->result.reply) + "\n\n" + reply.error;
            }
            PublishTurnResult(turn, std::move(reply), Phase::Error);
            return;
        }
        failures = 0;
        if (reply.status == "waiting") continue;
        reply.transcript = accepted.transcript;
        bool changed = false;
        {
            std::lock_guard<std::mutex> lock(turn->result_mutex);
            // Keep reading with the fixed acceptance ID to avoid guessing message order; do not refresh the e-ink when content is unchanged.
            changed = !received || turn->result.reply != reply.reply;
        }
        if (changed) PublishTurnResult(turn, std::move(reply), Phase::Done);
        received = true;
    }
    if (turn->gate.IsCancelled()) return;
    if (!received) {
        accepted.reply =
                Lang::Strings::WB_REPLY_TIMEOUT;
        PublishTurnResult(turn, std::move(accepted), Phase::Done);
    }
}

/** @brief Start audio capture in the audio task; @param turn Session that received the live connection ready; @return None. */
void StartCapture(const std::shared_ptr<Turn>& turn);
/**
 * @brief Log both heaps at task allocation and teardown boundaries, distinguishing internal RAM fragmentation, PSRAM shortage and old requests not exited.
 * @param stage Memory log stage, carrying no user text or credentials.
 * @param task_name Request task name.
 * @param stack_bytes Stack bytes needed for creation; zero for non-creation stages.
 * @return None; the largest contiguous block decides whether a whole task stack can be allocated, so total free memory alone is not enough.
 */
void LogRequestMemory(const char* stage, const char* task_name, uint32_t stack_bytes = 0) {
    ESP_LOGW(kTag, "Request memory: stage=%s task=%s stack_bytes=%u stack_heap=PSRAM workers=%u "
             "internal_free=%u internal_largest=%u internal_min=%u psram_free=%u psram_largest=%u",
             stage, task_name, static_cast<unsigned>(stack_bytes), s_request_workers.load(),
             static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)),
             static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)),
             static_cast<unsigned>(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)),
             static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)),
             static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)));
}

/** @brief Wait in the background for cancellable audio initialization, then establish the live recognition connection. */
workbuddy::TurnResult RecognizeTurn(const std::shared_ptr<Turn>& turn) {
    workbuddy::TurnResult result;
    if (turn->gate.IsCancelled() || !turn->held.load()) {
        result.error = Lang::Strings::WB_RECORDING_CANCELLED;
        return result;
    }
    PowerNeedHold preparing_audio(PowerNeed::LocalMic);
    if (!MetalioAudio_WaitModeReady(kMetalioAudioInitWaitMs, [turn]() {
            return !turn->gate.IsCancelled() && turn->held.load();
        })) {
        result.error = turn->gate.IsCancelled() || !turn->held.load() ? Lang::Strings::WB_RECORDING_CANCELLED :
                (MetalioAudio_GetState() == MetalioAudioState::Failed ?
                 Lang::Strings::AUDIO_MODULE_INIT_FAILED : Lang::Strings::AUDIO_MODULE_NOT_READY);
    } else if (turn->gate.IsCancelled() || !turn->held.load()) {
        result.error = Lang::Strings::WB_RECORDING_CANCELLED;
    } else result = turn->stream->Recognize(turn->gate,
            [turn]() {
                if (!Application::GetInstance().Schedule([turn]() { StartCapture(turn); }, Application::TaskDomain::Audio)) {
                    Fail(turn, Lang::Strings::WB_RECORDING_TASK_BUSY);
                    turn->stream->Cancel();
                }
            },
            [turn](const std::string& text, bool final) {
                std::lock_guard<std::mutex> lock(turn->result_mutex);
                if (turn->gate.IsCancelled() || turn->phase.load() == Phase::Error) return;
                turn->result.transcript = text;
                turn->result_revision.fetch_add(1);
                if (final) {
                    turn->transcript_final.store(true);
                    turn->phase.store(Phase::Sending);
                }
            });
    return result;
}

/**
 * @brief Forward recording in real time and publish recognized text first, then submit the final text only once; manual message reading uses the original entry.
 * @param arg Heap-held shared_ptr for the current recording or message read request.
 * @return None; destroys the shared reference on completion and reclaims the PSRAM task stack via the paired WithCaps.
 */
void RequestTask(void* arg) {
    {
        PowerNeedHold request(PowerNeed::ForegroundNetwork);
        std::unique_ptr<std::shared_ptr<Turn>> holder(static_cast<std::shared_ptr<Turn>*>(arg));
        auto turn = *holder;
        workbuddy::TurnResult result;
        if (turn->is_local_refresh) {
            result = workbuddy::GetLocalMessages(turn->gate);
        } else {
            result = RecognizeTurn(turn);
            turn->stream_running.store(false);
            turn->held.store(false);
            while (!Application::GetInstance().Schedule([turn]() {
                // Stop audio capture before releasing the queue; the network task has already exited the recognition loop.
                turn->audio.Stop();
                turn->stream->ReleaseAudioBuffer();
            }, Application::TaskDomain::Audio)) {
                // The network worker task keeps the context; do not hand back the last audio occupancy before the teardown message is queued.
                vTaskDelay(pdMS_TO_TICKS(100));
            }
            if (!turn->gate.IsCancelled() && turn->phase.load() != Phase::Error) {
                if (result.ok) {
                    const std::string transcript = result.transcript;
                    // Final text is published to the UI, the computer request can wait independently; never automatically resend the command on failure.
                    result = workbuddy::PostText(transcript, turn->gate);
                    result.transcript = transcript;
                    if (!result.ok && (result.error_code <= 0 || result.error_code >= 500)) {
                        result.error += Lang::Strings::WB_SEND_UNCONFIRMED_HINT;
                    }
                } else {
                    std::lock_guard<std::mutex> lock(turn->result_mutex);
                    result.transcript = turn->result.transcript;
                    result.error += Lang::Strings::WB_RECOGNITION_INCOMPLETE_HINT;
                }
            } else {
                // Capture failure or short-recording errors take precedence over the subsequent network cancel error; keep the text the user has already seen.
                std::lock_guard<std::mutex> lock(turn->result_mutex);
                result = turn->result;
            }
        }
        if (!turn->gate.IsCancelled()) {
            if (!turn->is_local_refresh && result.ok && result.execution_mode == "local" &&
                result.status == "accepted" && !result.message_id.empty()) {
                turn->local_accepted.store(true);
                turn->watch_running.store(true);
                PublishTurnResult(turn, result, Phase::Waiting);
                WatchLocalReplies(turn, std::move(result));
                turn->watch_running.store(false);
                turn->result_revision.fetch_add(1);
            } else {
                const bool ok = result.ok;
                PublishTurnResult(turn, std::move(result), ok ? Phase::Done : Phase::Error);
            }
        }
    }
    // FreeRTOS task deletion does not unwind the stack; smart pointers are out of scope, so WithCaps can free the stack and TCB.
    s_request_workers.fetch_sub(1);
    vTaskDeleteWithCaps(nullptr);
}

/**
 * @brief Explicitly allocate a PSRAM stack for the network request and limit the number of old tasks not yet exited; on failure return the argument and count.
 * @param turn Current conversation; only hands the shared reference to the task, does not access page widgets.
 * @param name FreeRTOS task name.
 * @param stack_bytes Stack size in bytes; do not hide internal RAM shortage by shrinking the stack.
 * @return Empty string means started successfully; otherwise a specific error ready to display.
 */
const char* StartRequestTask(const std::shared_ptr<Turn>& turn, const char* name, uint32_t stack_bytes) {
    if (s_request_workers.fetch_add(1) >= 2) {
        s_request_workers.fetch_sub(1);
        LogRequestMemory("previous_workers_closing", name, stack_bytes);
        return Lang::Strings::WB_PREVIOUS_CLOSING;
    }
    auto* argument = new (std::nothrow) std::shared_ptr<Turn>(turn);
    if (!argument) {
        s_request_workers.fetch_sub(1);
        LogRequestMemory("argument_allocation_failed", name, stack_bytes);
        return Lang::Strings::WB_CONTEXT_MEMORY;
    }
    // TCB is still placed in internal RAM by IDF; only the large stack uses PSRAM. NVS is dispatched by the client to the Application internal stack.
    if (xTaskCreateWithCaps(RequestTask, name, stack_bytes, argument, 4, nullptr,
                            MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) != pdPASS) {
        delete argument;
        s_request_workers.fetch_sub(1);
        LogRequestMemory("task_allocation_failed", name, stack_bytes);
        return Lang::Strings::WB_TASK_MEMORY;
    }
    return "";
}

/**
 * @brief Serially end capture, drain the live audio queue and confirm final recognition; no second network task is created.
 * @param turn Conversation to end.
 * @return None; finish may only be published after the capture callback exits, to avoid truncating the last frame.
 */
void Finish(const std::shared_ptr<Turn>& turn) {
    if (turn->finish_scheduled.exchange(true)) return;
    if (!Application::GetInstance().Schedule([turn]() {
        turn->audio.Stop();
        if (turn->gate.IsCancelled() || turn->phase.load() == Phase::Error) {
            if (turn->stream) turn->stream->Cancel();
            return;
        }
        if (turn->samples.load() < kMinSamples) {
            Fail(turn, Lang::Strings::WB_HOLD_TO_SPEAK_HINT);
            if (turn->stream) turn->stream->Cancel();
            return;
        }
        turn->phase.store(Phase::Recognizing);
        if (turn->stream) turn->stream->FinishInput();
    }, Application::TaskDomain::Audio)) {
        turn->finish_scheduled.store(false);
        Fail(turn, Lang::Strings::WB_RECORDING_FINISH_BUSY);
        if (turn->stream) turn->stream->Cancel();
    }
}

/**
 * @brief Once the live service is ready, start the preprocessed audio capture shared with Baiwen AI, writing only to the bounded queue.
 * @param turn Recording context; only the audio worker task may call this.
 * @return None; a late ready must not reopen a recording already released or cancelled.
 */
void StartCapture(const std::shared_ptr<Turn>& turn) {
    if (turn->gate.IsCancelled() || turn->finish_scheduled.load() || turn->phase.load() != Phase::Preparing ||
        !turn->held.load() || (!TouchUiFingerIsDown() && !BootKey_IsHeld())) {
        turn->held.store(false);
        turn->stream->Cancel();
        return;
    }
    // Hold only a weak reference to avoid the cycle "conversation holds audio callback, callback holds conversation".
    std::weak_ptr<Turn> weak = turn;
    turn->phase.store(Phase::Recording);
    std::string capture_error;
    const bool started = turn->audio.Start([weak](const uint8_t* packet, size_t size, size_t samples) {
        auto current = weak.lock();
        if (!current || current->gate.IsCancelled() || !current->stream_running.load() ||
            current->phase.load() != Phase::Recording) return false;
        // During release teardown, still accept tail frames already queued by the shared encoder task.
        if (!packet || size == 0) {
            Fail(current, Lang::Strings::WB_AUDIO_CAPTURE_FAILED);
            current->finish_requested.store(true);
            return false;
        }
        const char* input_error = nullptr;
        if (!current->stream->PushOpus(packet, size, samples, input_error)) {
            // Normal cancel, finish or network teardown keep the original result; only publish explicit capture write errors.
            if (!input_error || !current->stream_running.load() || current->gate.IsCancelled() ||
                current->phase.load() != Phase::Recording) return false;
            Fail(current, input_error);
            current->finish_requested.store(true);
            return false;
        }
        current->samples.store(std::min(kMinSamples, current->samples.load() + samples));
        return true;
    }, [turn]() {
        return !turn->gate.IsCancelled() && turn->held.load() &&
               !turn->finish_scheduled.load() && (TouchUiFingerIsDown() || BootKey_IsHeld());
    }, capture_error);
    if (!started) {
        turn->audio.Stop();
        Fail(turn, capture_error.c_str());
        turn->stream->Cancel();
        return;
    }
}

/**
 * @brief After a long press, first establish the live recognition channel and open the mic on ready, with a clear wait hint while connecting.
 * @param page Foreground page that is still valid.
 * @return None; presses are ignored when unauthorized or a request exists, old tasks are not resubmitted.
 */
void Begin(Page* page) {
    if (!page || page->closed || !page->authorization ||
        page->authorization->phase.load() != AuthPhase::Authorized || page->reauthorization_required ||
        IsBusy(page) ||
        !lv_obj_has_flag(page->menu_overlay, LV_OBJ_FLAG_HIDDEN) ||
        !lv_obj_has_flag(page->binding_dialog, LV_OBJ_FLAG_HIDDEN)) return;
    if (page->turn && page->turn->phase.load() == Phase::Error && !page->turn->is_local_refresh) Finish(page->turn);
    CancelPreviousWatch(page);
    auto turn = std::make_shared<Turn>();
    if (++page->next_turn_id == 0) ++page->next_turn_id;
    turn->ui_id = page->next_turn_id;
    page->final_transcript_painted = false;
    page->turn = turn;
    if (!Application::GetInstance().Schedule([turn]() {
        if (turn->gate.IsCancelled() || turn->finish_scheduled.load() || !turn->held.load() ||
            (!TouchUiFingerIsDown() && !BootKey_IsHeld())) {
            turn->held.store(false);
            return;
        }
        std::string error;
        turn->stream = workbuddy::VoiceStream::Create(error);
        if (!turn->stream) {
            LogRequestMemory("stream_initialization_failed", "workbuddy_voice", kVoiceStackBytes);
            Fail(turn, error.c_str());
            return;
        }
        turn->stream_running.store(true);
        const char* start_error = StartRequestTask(turn, "workbuddy_voice", kVoiceStackBytes);
        if (*start_error) {
            turn->stream_running.store(false);
            turn->held.store(false);
            turn->stream->ReleaseAudioBuffer();
            Fail(turn, start_error);
        }
    }, Application::TaskDomain::Audio)) {
        turn->held.store(false);
        Fail(turn, Lang::Strings::WB_RECORDING_TASK_BUSY);
    }
}

/**
 * @brief On click read the PC session history, not treating "assistant messages" as incremental polling after an old message ID.
 * @param event Click event of the current page's assistant messages button.
 * @return None; no new command is sent; the original assistant task continues on the computer after page exit or network loss.
 */
void OnLocalMessages(lv_event_t* event) {
    auto* page = static_cast<Page*>(lv_event_get_user_data(event));
    if (!page || page->closed || IsBusy(page) || !page->authorization ||
        page->authorization->phase.load() != AuthPhase::Authorized) return;
    if (page->turn && !page->turn->is_local_refresh && page->turn->phase.load() == Phase::Error) Finish(page->turn);
    CancelPreviousWatch(page);
    auto turn = std::make_shared<Turn>();
    turn->is_local_refresh = true;
    turn->held.store(false);
    turn->finish_scheduled.store(true);
    turn->phase.store(Phase::Sending);
    page->turn = turn;
    lv_obj_add_flag(page->menu_overlay, LV_OBJ_FLAG_HIDDEN);
    page->painted_phase = Phase::Idle;
    UpdateInputActions(page);
    const char* start_error = StartRequestTask(turn, "workbuddy_pc", kPcStackBytes);
    if (*start_error) Fail(turn, start_error);
}

/**
 * @brief End this turn only when both screen touch and BOOT are released, so the two recording inputs do not interrupt each other.
 * @param page Current page; may be null.
 * @return None; actual capture stop is posted to the audio task by the state timer.
 */
void Release(Page* page) {
    if (page && page->turn && !page->touch_ptt_held && !BootKey_IsHeld()) page->turn->held.store(false);
    if (page && !IsListening(page)) SetListeningWave(page, false);
}

/**
 * @brief Cancel a long-press timer not yet fired, so recording cannot start late after release or page exit.
 * @param page Current LVGL page.
 * @return None.
 */
void CancelTouchArm(Page* page) {
    if (page->touch_arm_timer) {
        lv_timer_delete(page->touch_arm_timer);
        page->touch_arm_timer = nullptr;
    }
}

/**
 * @brief Clear this screen-touch hold and tear down per multi-source rules; click suppression after a long press is kept by the caller.
 * @param page Current LVGL page.
 * @return None.
 */
void EndTouchPress(Page* page) {
    CancelTouchArm(page);
    page->touch_active = false;
    page->touch_ptt_held = false;
    Release(page);
}

/** @brief Full-screen short-tap paging and long-press recording entry; @param event Touch event. */
void OnContentTouch(lv_event_t* event);
/** @brief Refresh the QR code of the current scan flow */
void OnRefresh(lv_event_t* event);
/** @brief Open the rebind confirmation dialog; @param event Menu item click event. */
void OnSwitchAccount(lv_event_t* event);

/**
 * @brief Page exit only sets the cancel flag; HTTP close and audio stop are left to the respective worker tasks to avoid stalling LVGL.
 * @param page Page about to be unloaded.
 * @return None; the background holds only the shared request context and reclaims resources afterwards.
 */
void Cancel(Page* page) {
    if (page->closed) return;
    page->closed = true;
    uint32_t generation = page->input_generation;
    if (s_active_input_generation.compare_exchange_strong(generation, 0, std::memory_order_acq_rel)) VkPageRepeatStop();
    if (page->timer) { lv_timer_delete(page->timer); page->timer = nullptr; }
    EndTouchPress(page);
    SetListeningWave(page, false);
    // Detach child widget callbacks first, so lost press events after the parent screen is deleted do not keep referencing the freed Page.
    if (page->touch_hit) {
        lv_obj_remove_event_cb_with_user_data(page->touch_hit, OnContentTouch, page);
        HapticDetachClick(page->touch_hit);
    }
    if (page->local_messages_button) lv_obj_remove_event_cb_with_user_data(page->local_messages_button, OnLocalMessages, page);
    if (page->refresh_button) lv_obj_remove_event_cb_with_user_data(page->refresh_button, OnRefresh, page);
    if (page->switch_account_button) lv_obj_remove_event_cb_with_user_data(page->switch_account_button, OnSwitchAccount, page);
    if (page->authorization) {
        auto authorization = page->authorization;
        authorization->gate.RequestCancel();
        Application::GetInstance().Schedule([authorization]() { authorization->gate.AbortBoundHttp(); }, Application::TaskDomain::Cleanup);
    }
    page->network_hold.reset();
    if (!page->turn) return;
    auto turn = page->turn;
    turn->held.store(false);
    turn->gate.RequestCancel();
    Application::GetInstance().Schedule([turn]() {
        if (!turn->is_local_refresh) turn->audio.Stop();
        turn->gate.AbortBoundHttp();
    }, Application::TaskDomain::Audio);
}

/** @brief Refresh the current scan session without switching the binding intent or deleting official credentials */
void OnRefresh(lv_event_t* event) {
    auto* page = static_cast<Page*>(lv_event_get_user_data(event));
    if (!page || page->closed || !page->authorization) return;
    const auto phase = page->authorization->phase.load();
    if (phase == AuthPhase::Authorized || phase == AuthPhase::Checking || phase == AuthPhase::Authorizing) return;
    StartAuthorization(page, true, page->authorization->switch_account.load());
    UpdateInputActions(page);
}

/**
 * @brief User explicitly requests a rebind QR code; stop old reply reading and clean up recording teardown, without deleting the assistant task.
 * @param event Click event of the top rebind button.
 * @return None; late clicks are ignored while busy; device credentials are replaced only after the new account authorizes successfully.
 */
void OnConfirmSwitch(lv_event_t* event) {
    auto* page = static_cast<Page*>(lv_event_get_user_data(event));
    if (!page || page->closed || !page->authorization || IsBusy(page) ||
        page->authorization->running.load()) return;
    lv_obj_add_flag(page->binding_dialog, LV_OBJ_FLAG_HIDDEN);
    page->touch_suppress_click = true;
    EndTouchPress(page);
    if (page->turn) {
        auto previous = page->turn;
        previous->held.store(false);
        previous->gate.RequestCancel();
        // Capture teardown in the Error phase may not have run yet; switching accounts must also release the original microphone hold first.
        Application::GetInstance().Schedule([previous]() {
            if (!previous->is_local_refresh) previous->audio.Stop();
            previous->gate.AbortBoundHttp();
        }, Application::TaskDomain::Audio);
    }
    StartAuthorization(page, true, true);
    UpdateInputActions(page);
}

void OnCloseOverlay(lv_event_t* event) {
    auto* page = static_cast<Page*>(lv_event_get_user_data(event));
    if (!page || page->closed) return;
    lv_obj_add_flag(page->menu_overlay, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(page->binding_dialog, LV_OBJ_FLAG_HIDDEN);
}

void OnToggleMenu(lv_event_t* event) {
    auto* page = static_cast<Page*>(lv_event_get_user_data(event));
    if (!page || page->closed || IsBusy(page)) return;
    EndTouchPress(page);
    if (lv_obj_has_flag(page->menu_overlay, LV_OBJ_FLAG_HIDDEN)) {
        lv_obj_remove_flag(page->menu_overlay, LV_OBJ_FLAG_HIDDEN);
        lv_obj_move_foreground(page->menu_overlay);
    } else lv_obj_add_flag(page->menu_overlay, LV_OBJ_FLAG_HIDDEN);
}

void OnSwitchAccount(lv_event_t* event) {
    auto* page = static_cast<Page*>(lv_event_get_user_data(event));
    if (!page || page->closed || IsBusy(page)) return;
    lv_obj_add_flag(page->menu_overlay, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(page->binding_dialog, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(page->binding_dialog);
}

/** @brief On BOOT press, wait for the long-press threshold first; a short press does not start the microphone; @return Key consumed. */
bool OnBootDown() { return true; }
/** @brief After BOOT is held 500 ms, post the recording intent, sharing long-press semantics with screen touch; @return Key consumed. */
bool OnBootLong() { QueueInput(InputCommand::BootLong); return true; }
/** @brief BOOT release only posts the end intent, without reading the conversation pointer across threads; @return Key consumed. */
bool OnBootUp() { QueueInput(InputCommand::BootUp); return true; }
/** @brief Consume BOOT single and double clicks to avoid triggering other apps; @return true. */
bool OnBootConsumed() { return true; }

/**
 * @brief The input task only posts paging or return intents, avoiding modifying the widget tree concurrently with LVGL drawing.
 * @param key Unified virtual key name.
 * @return Whether the current page handles this key.
 */
bool OnKey(const char* key) {
    if (!key) return false;
    if (std::strcmp(key, "vk_home") == 0) {
        QueueInput(InputCommand::Home);
        return true;
    }
    if (std::strcmp(key, "vk_prev") == 0) {
        QueueInput(InputCommand::Back);
        return true;
    }
    if (std::strcmp(key, "vk_next") == 0) {
        QueueInput(InputCommand::Next);
        return true;
    }
    return false;
}

/** @brief Continuous paging only posts the step; widget access and boundary checks still run on the LVGL thread. */
bool QueuePageRepeat(int page_delta) {
    if (s_active_input_generation.load(std::memory_order_acquire) == 0) return false;
    QueueInput(InputCommand::Repeat, page_delta);
    return true;
}

/** @brief Reuse the common long-press continuous paging tick, switching ten pages per second in the given direction. */
bool OnKeyLongPress(const char* key) {
    if (key && std::strcmp(key, "vk_home") == 0) return OnKey(key);
    return VkPageRepeatTryStart(key, QueuePageRepeat);
}

/** @brief Stop continuous paging after the cover key is released. */
bool OnKeyPressUp(const char* key) {
    return VkPageRepeatOnPressUp(key);
}

/**
 * @brief Like Baiwen AI, start recording when the long-press threshold is reached; it will not start late if already released or sending.
 * @param timer One-shot LVGL timer held by the page, deleted automatically by LVGL after firing.
 * @return None; clear the handle first to avoid double-freeing the timer on release and page exit.
 */
void ArmTouchRecording(lv_timer_t* timer) {
    auto* page = static_cast<Page*>(lv_timer_get_user_data(timer));
    page->touch_arm_timer = nullptr;
    if (page->closed || !page->touch_active || page->touch_suppress_click) return;
    if (!TouchUiFingerIsDown()) {
        page->touch_suppress_click = true;
        EndTouchPress(page);
        return;
    }
    // A long press consumes this click; even if the authorization state just changed, it must not page on release.
    page->touch_suppress_click = true;
    page->touch_ptt_held = true;
    Begin(page);
}

/**
 * @brief Full-screen short tap pages by zone, long press records; noticeable movement cancels the pending long press, and the click after a long press does not page.
 * @param event Press, move, release, press-lost or click event of the full-screen transparent touch layer.
 * @return None; left third goes to the previous page, right third to the next page, short taps in the middle do not page.
 */
void OnContentTouch(lv_event_t* event) {
    auto* page = static_cast<Page*>(lv_event_get_user_data(event));
    if (!page || page->closed || lv_event_get_target(event) != page->touch_hit) return;
    const auto code = lv_event_get_code(event);
    if (code == LV_EVENT_CLICKED) {
        if (!page->touch_suppress_click) {
            if (page->touch_start.x < LV_HOR_RES / 3) QueueInput(InputCommand::Previous);
            else if (page->touch_start.x > LV_HOR_RES * 2 / 3) QueueInput(InputCommand::Next);
        }
        return;
    }
    if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
        if (!page->touch_active || code == LV_EVENT_PRESS_LOST ||
            esp_timer_get_time() - page->touch_pressed_us >= static_cast<int64_t>(kBootLongPressMs) * 1000)
            page->touch_suppress_click = true;
        EndTouchPress(page);
        return;
    }
    auto* input = lv_event_get_indev(event);
    if (!input || lv_indev_get_type(input) != LV_INDEV_TYPE_POINTER) return;
    lv_indev_get_point(input, &page->touch_last);
    if (code == LV_EVENT_PRESSED) {
        CancelTouchArm(page);
        page->touch_start = page->touch_last;
        page->touch_active = true;
        page->touch_suppress_click = false;
        page->touch_pressed_us = esp_timer_get_time();
        const Phase phase = page->turn ? page->turn->phase.load() : Phase::Idle;
        const bool can_record = page->authorization &&
                page->authorization->phase.load() == AuthPhase::Authorized && !page->reauthorization_required &&
                lv_obj_has_flag(page->menu_overlay, LV_OBJ_FLAG_HIDDEN) &&
                lv_obj_has_flag(page->binding_dialog, LV_OBJ_FLAG_HIDDEN) &&
                phase != Phase::Recognizing && phase != Phase::Sending && phase != Phase::Waiting;
        if (can_record) {
            page->touch_arm_timer = lv_timer_create(ArmTouchRecording, kBootLongPressMs, page);
            if (page->touch_arm_timer) lv_timer_set_repeat_count(page->touch_arm_timer, 1);
            else page->touch_suppress_click = true;
        }
    } else if (code == LV_EVENT_PRESSING && page->touch_active && !page->touch_ptt_held) {
        const int dx = page->touch_last.x - page->touch_start.x;
        const int dy = page->touch_last.y - page->touch_start.y;
        if (std::abs(dx) > kTouchSlop || std::abs(dy) > kTouchSlop) {
            CancelTouchArm(page);
            page->touch_suppress_click = true;
        }
    }
}

/**
 * @brief Hardware key input is consumed only by the LVGL timer, merging paging and filtering late long presses already released.
 * @param page Current valid page; input with an old page ID is discarded.
 * @return true when a return action was handled; the caller should end this UI update.
 */
bool ProcessInput(Page* page) {
    InputMessage message{};
    const auto return_to_apps = [page]() {
        const auto go = [](void*) { ScreenGoHome(); };
        if (!ScreenLvAsyncUrgent(go) && !ScreenLvAsync(go)) return false;
        Cancel(page);
        return true;
    };
    if (s_input_overflow_generation.exchange(0, std::memory_order_acq_rel) == page->input_generation) {
        // A fixed limit ensures this consumption is not held up by continuous input; on overflow, prefer ending a recording that may still be capturing.
        for (UBaseType_t count = 0; count < kInputQueueLength; ++count) {
            if (xQueueReceive(s_input_queue, &message, 0) != pdPASS) break;
        }
        page->touch_suppress_click = true;
        EndTouchPress(page);
        if (page->turn) page->turn->held.store(false);
        VkPageRepeatStop();
        ESP_LOGW(kTag, "input queue full; pending keys discarded and recording released");
        return false;
    }
    int scroll_steps = 0;
    bool repeat_step = false;
    for (UBaseType_t count = 0; count < kInputQueueLength; ++count) {
        if (xQueueReceive(s_input_queue, &message, 0) != pdPASS) break;
        if (message.generation != page->input_generation) continue;
        switch (message.command) {
            case InputCommand::Home:
                if (return_to_apps()) return true;
                break;
            case InputCommand::Back:
                if (scroll_steps != 0) {
                    TurnTextPage(page, scroll_steps);
                    scroll_steps = 0;
                }
                if (!lv_obj_has_flag(page->menu_overlay, LV_OBJ_FLAG_HIDDEN) ||
                    !lv_obj_has_flag(page->binding_dialog, LV_OBJ_FLAG_HIDDEN)) {
                    lv_obj_add_flag(page->menu_overlay, LV_OBJ_FLAG_HIDDEN);
                    lv_obj_add_flag(page->binding_dialog, LV_OBJ_FLAG_HIDDEN);
                } else if (!TurnTextPage(page, -1) && return_to_apps()) {
                    return true;
                }
                break;
            case InputCommand::Previous: --scroll_steps; break;
            case InputCommand::Next: ++scroll_steps; break;
            case InputCommand::BootLong:
                if (BootKey_IsHeld()) Begin(page);
                break;
            case InputCommand::BootUp: Release(page); break;
            case InputCommand::Repeat:
                if (VkPageRepeatIsActive()) {
                    scroll_steps += message.page_delta;
                    repeat_step = true;
                }
                break;
        }
    }
    if (scroll_steps != 0 && !TurnTextPage(page, scroll_steps) && repeat_step) VkPageRepeatStop();
    return false;
}

/**
 * @brief Render the authorization phase on the LVGL thread; the QR code encodes only the login URL.
 * @param page Current valid page.
 * @return true when authorized, allowing voice content to continue rendering.
 */
bool PaintAuthorization(Page* page) {
    auto authorization = page->authorization;
    if (!authorization) return false;
    AuthPhase phase;
    std::string message;
    std::string url;
    {
        std::lock_guard<std::mutex> lock(authorization->view_mutex);
        phase = authorization->phase.load();
        if (page->painted_auth_revision == authorization->revision) return phase == AuthPhase::Authorized;
        page->painted_auth_revision = authorization->revision;
        message = authorization->message;
        url = authorization->verification_url;
    }
    const bool qr_visible = phase == AuthPhase::Waiting || phase == AuthPhase::Authorizing ||
                            phase == AuthPhase::Expired || phase == AuthPhase::Error;
    if (qr_visible) {
        lv_obj_add_flag(page->content, LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(page->qr_panel, LV_OBJ_FLAG_HIDDEN);
        const int seconds = authorization->expires_in.load();
        const std::string validity = seconds % 60 == 0 ? std::to_string(seconds / 60) + Lang::Strings::WB_MINUTE_SUFFIX :
                std::to_string(seconds) + Lang::Strings::WB_SECOND_SUFFIX;
        const std::string hint = phase == AuthPhase::Expired || phase == AuthPhase::Error ? message :
                (phase == AuthPhase::Authorizing ? Lang::Strings::WB_CONFIRM_PHONE : Lang::Strings::WB_QR_VALIDITY_PREFIX + validity);
        SetLabelIfChanged(page->qr_hint, hint.c_str());
        if (url.empty()) lv_obj_add_flag(page->qr_frame, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_remove_flag(page->qr_frame, LV_OBJ_FLAG_HIDDEN);
        if (page->painted_url != url && !url.empty()) {
            if (lv_qrcode_update(page->qr, url.data(), url.size()) != LV_RESULT_OK) {
                lv_obj_add_flag(page->qr_frame, LV_OBJ_FLAG_HIDDEN);
                SetLabelIfChanged(page->qr_hint, Lang::Strings::WB_QR_FAILED);
                message = Lang::Strings::WB_QR_DISPLAY_FAILED;
            } else page->painted_url = url;
        }
    } else {
        lv_obj_add_flag(page->qr_panel, LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(page->content, LV_OBJ_FLAG_HIDDEN);
        if (phase == AuthPhase::Authorized) {
            page->reauthorization_required = authorization->reauthorization_required.load();
            if (authorization->binding_changed.exchange(false)) page->chat.Clear();
            ShowIntro(page, "");
            if (page->reauthorization_required) ScreenShowToast(message.c_str());
        } else {
            ShowIntro(page, authorization->switch_account.load() ?
                    Lang::Strings::WB_RELINK_WAIT : Lang::Strings::WB_LINK_CHECKING);
        }
    }
    UpdateInputActions(page);
    return phase == AuthPhase::Authorized;
}

/**
 * @brief Check thread state at low frequency; refresh body text only on change; the listening waveform is handled by a separate small-area timer.
 * @param timer LVGL timer owned by the page.
 * @return None; syncs recording visibility and merges body updates.
 */
void OnTick(lv_timer_t* timer) {
    auto* page = static_cast<Page*>(lv_timer_get_user_data(timer));
    if (page->closed || s_standby) return;
    // When drawing delays the LVGL release event, fall back to the touch driver's actual state so recording does not last an extra round.
    if (page->touch_active && !TouchUiFingerIsDown()) {
        // Short taps still go to CLICKED for paging; the click must be suppressed once listening is armed or the long-press threshold is reached.
        if (page->touch_ptt_held || esp_timer_get_time() - page->touch_pressed_us >=
                static_cast<int64_t>(kBootLongPressMs) * 1000) {
            page->touch_suppress_click = true;
            EndTouchPress(page);
        }
    }
    if (ProcessInput(page)) return;
    if (page->authorization_retry_at_us != 0 && esp_timer_get_time() >= page->authorization_retry_at_us) {
        TryStartAuthorization(page);
    }
    SetListeningWave(page, IsListening(page));
    const bool authorized = PaintAuthorization(page);
    if (!page->authorization) return;
    SetLabelIfChanged(page->connection_label, ConnectionText(page->authorization->connection.load()));
    if (authorized) page->reauthorization_required = page->authorization->reauthorization_required.load();
    UpdateInputActions(page);
    if (!authorized) return;
    if (!page->turn) return;
    auto turn = page->turn;
    const Phase phase = turn->phase.load();
    if (((phase == Phase::Preparing || phase == Phase::Recording) && !turn->held.load()) ||
        turn->finish_requested.load()) Finish(turn);
    const uint32_t revision = turn->result_revision.load();
    const bool same_turn = page->painted_turn.lock() == turn;
    if (same_turn && phase == page->painted_phase && revision == page->painted_result_revision) return;
    const bool partial_update = same_turn && phase == page->painted_phase &&
            (phase == Phase::Recording || phase == Phase::Recognizing);
    if (partial_update && esp_timer_get_time() - page->last_result_paint_us < kMinTranscriptPaintUs) return;
    const bool ongoing_reply = same_turn && phase == Phase::Done && page->painted_phase == Phase::Done &&
                               turn->local_accepted.load();
    if (ongoing_reply && esp_timer_get_time() - page->last_result_paint_us < kMinResultPaintUs) return;
    workbuddy::TurnResult result;
    {
        std::unique_lock<std::mutex> lock(turn->result_mutex, std::try_to_lock);
        if (!lock.owns_lock()) return;
        if (turn->is_local_refresh && phase == Phase::Done) result = std::move(turn->result);
        else result = turn->result;
    }
    const Phase previous_phase = page->painted_phase;
    page->painted_turn = turn;
    page->painted_phase = phase;
    page->painted_result_revision = revision;
    if (result.authorization_required || result.permission_required) {
        page->authorization->reauthorization_required.store(true);
        page->authorization->connection.store(ConnectionState::Failed);
    }
    page->reauthorization_required = page->authorization->reauthorization_required.load();
    UpdateInputActions(page);
    const bool final_transcript = turn->transcript_final.load();
    if (!turn->is_local_refresh && !result.transcript.empty()) {
        const bool follow = !final_transcript || !page->final_transcript_painted;
        page->chat.SetMessage(turn->ui_id, true, result.transcript, follow);
        if (final_transcript) page->final_transcript_painted = true;
    }
    if (phase == Phase::Preparing && !same_turn) ScreenShowToast(Lang::Strings::ASSISTANT_CONNECTING_HOLD);
    if (phase == Phase::Recognizing && (!same_turn || phase != previous_phase)) ScreenShowToast(Lang::Strings::WB_RECOGNIZING);
    if (phase == Phase::Sending && (!same_turn || phase != previous_phase))
        ScreenShowToast(turn->is_local_refresh ? Lang::Strings::WB_SYNCING : Lang::Strings::WB_SENDING);
    std::string reply;
    if (phase == Phase::Waiting) reply = Lang::Strings::WB_PROCESSING;
    else if (phase == Phase::Done && !turn->is_local_refresh) reply = result.reply;
    else if (phase == Phase::Error) reply = result.error;
    if (!reply.empty()) page->chat.SetMessage(turn->ui_id, false, reply, turn->is_local_refresh);
    if (phase == Phase::Done && turn->is_local_refresh && (!same_turn || previous_phase != Phase::Done)) {
        if (result.messages.empty()) ScreenShowToast(Lang::Strings::WB_NO_MESSAGES);
        else ScreenShowToast(page->chat.ReplaceMessages(result.messages) ? Lang::Strings::WB_SYNCED : Lang::Strings::WB_LAYOUT_FAILED);
    }
    page->last_result_paint_us = esp_timer_get_time();
}

/** @brief Uniformly clean up page, timer and async task references; @param event Page unload or delete event. */
void OnLifecycle(lv_event_t* event) {
    auto* page = static_cast<Page*>(lv_event_get_user_data(event));
    Cancel(page);
    if (s_current_page == page) s_current_page = nullptr;
    if (lv_event_get_code(event) == LV_EVENT_DELETE) delete page;
}

/**
 * @brief Create a multi-line text label using the unified Chinese font.
 * @param parent Parent widget.
 * @param text Initial text.
 * @param width Label width.
 * @return Label object.
 */
lv_obj_t* Label(lv_obj_t* parent, const char* text, int width) {
    auto* label = lv_label_create(parent);
    lv_obj_set_style_text_font(label, fontpack_lv_font_ui(), 0);
    lv_obj_set_width(label, width);
    lv_label_set_long_mode(label, LV_LABEL_LONG_WRAP);
    lv_label_set_text(label, text);
    return label;
}
/**
 * @brief Give top function buttons a uniform black-and-white style, disable theme animation and keep text readable when pressed.
 * @param button Button to style.
 * @param dark Whether to use white-on-black as the primary action.
 * @return None.
 */
void StyleActionButton(lv_obj_t* button, bool dark) {
    lv_obj_set_style_bg_color(button, dark ? lv_color_black() : lv_color_white(), 0);
    lv_obj_set_style_bg_opa(button, LV_OPA_COVER, 0);
    lv_obj_set_style_text_color(button, dark ? lv_color_white() : lv_color_black(), 0);
    lv_obj_set_style_border_color(button, lv_color_black(), 0);
    lv_obj_set_style_border_width(button, 2, 0);
    lv_obj_set_style_radius(button, UiSx(8), 0);
    lv_obj_set_style_text_font(button, fontpack_lv_font_ui(), 0);
    lv_obj_set_style_shadow_width(button, 0, 0);
    lv_obj_set_style_pad_all(button, 4, 0);
    lv_obj_set_style_bg_color(button, dark ? lv_color_white() : lv_color_black(), LV_STATE_PRESSED);
    lv_obj_set_style_text_color(button, dark ? lv_color_black() : lv_color_white(), LV_STATE_PRESSED);
    lv_obj_set_style_bg_color(button, lv_color_white(), LV_STATE_DISABLED);
    lv_obj_set_style_text_color(button, lv_color_black(), LV_STATE_DISABLED);
    lv_obj_set_style_anim_duration(button, 0, 0);
    lv_obj_set_style_transition(button, &kNoTransition, 0);
}

/** @brief Create the transparent menu layer and confirmation layer; only the dialogs draw a background, the underlying conversation stays in place. */
void CreateMenus(Page* page, lv_coord_t bar_height) {
    auto create_overlay = [page]() {
        auto* overlay = lv_obj_create(page->root);
        lv_obj_remove_style_all(overlay);
        lv_obj_set_size(overlay, LV_HOR_RES, LV_VER_RES);
        lv_obj_set_style_bg_color(overlay, lv_color_black(), 0);
        lv_obj_set_style_bg_opa(overlay, LV_OPA_TRANSP, 0);
        lv_obj_remove_flag(overlay, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_flag(overlay, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(overlay, OnCloseOverlay, LV_EVENT_CLICKED, page);
        lv_obj_add_flag(overlay, LV_OBJ_FLAG_HIDDEN);
        return overlay;
    };
    page->menu_overlay = create_overlay();
    auto* list = lv_obj_create(page->menu_overlay);
    lv_point_t sync_size, relink_size;
    lv_text_get_size(&sync_size, Lang::Strings::WB_SYNC_MESSAGES, fontpack_lv_font_ui(), 0, 0,
                     LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    lv_text_get_size(&relink_size, Lang::Strings::WB_RELINK, fontpack_lv_font_ui(), 0, 0,
                     LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    const int menu_width = std::min<int>(LV_HOR_RES - UiSx(32),
        std::max<int>(UiSx(140), std::max(sync_size.x, relink_size.x) + UiSx(56)));
    lv_obj_set_size(list, menu_width, LV_SIZE_CONTENT);
    lv_obj_align(list, LV_ALIGN_TOP_RIGHT, -UiSx(16), bar_height + UiSy(54));
    lv_obj_set_style_bg_color(list, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(list, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(list, 1, 0);
    lv_obj_set_style_border_color(list, lv_color_black(), 0);
    lv_obj_set_style_radius(list, UiSx(7), 0);
    lv_obj_set_style_pad_all(list, UiSx(5), 0);
    lv_obj_set_style_pad_row(list, 0, 0);
    lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
    lv_obj_remove_flag(list, LV_OBJ_FLAG_SCROLLABLE);
    auto action = [list](const char* text, const char* symbol) {
        auto* button = lv_button_create(list);
        StyleActionButton(button, false);
        lv_obj_set_size(button, LV_PCT(100), UiSy(49));
        lv_obj_set_style_border_width(button, 0, 0);
        lv_obj_set_flex_flow(button, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(button, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_column(button, UiSx(9), 0);
        auto* icon = Label(button, symbol, 30);
        lv_obj_set_style_text_font(icon, &font_awesome_30_1, 0);
        lv_obj_remove_flag(icon, LV_OBJ_FLAG_CLICKABLE);
        auto* label = Label(button, text, LV_SIZE_CONTENT);
        lv_obj_set_width(label, 0);
        lv_obj_set_flex_grow(label, 1);
        lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_LEFT, 0);
        lv_obj_remove_flag(label, LV_OBJ_FLAG_CLICKABLE);
        return button;
    };
    page->local_messages_button = action(Lang::Strings::WB_SYNC_MESSAGES, FONT_AWESOME_ARROWS_ROTATE);
    page->action_label = lv_obj_get_child(page->local_messages_button, 1);
    lv_obj_add_event_cb(page->local_messages_button, OnLocalMessages, LV_EVENT_CLICKED, page);
    auto* separator = lv_obj_create(list);
    lv_obj_remove_style_all(separator);
    lv_obj_set_size(separator, LV_PCT(100), 1);
    lv_obj_set_style_bg_color(separator, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(separator, LV_OPA_COVER, 0);
    lv_obj_remove_flag(separator, static_cast<lv_obj_flag_t>(LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE));
    page->switch_account_button = action(Lang::Strings::WB_RELINK, FONT_AWESOME_LINK);
    lv_obj_add_event_cb(page->switch_account_button, OnSwitchAccount, LV_EVENT_CLICKED, page);

    page->binding_dialog = create_overlay();
    auto* dialog = lv_obj_create(page->binding_dialog);
    lv_obj_set_size(dialog, UiSx(420), LV_SIZE_CONTENT);
    lv_obj_set_style_bg_color(dialog, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(dialog, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(dialog, lv_color_black(), 0);
    lv_obj_set_style_border_width(dialog, 1, 0);
    lv_obj_set_style_radius(dialog, UiSx(9), 0);
    lv_obj_set_style_pad_all(dialog, UiSx(20), 0);
    lv_obj_set_style_pad_row(dialog, UiSy(20), 0);
    lv_obj_set_flex_flow(dialog, LV_FLEX_FLOW_COLUMN);
    lv_obj_remove_flag(dialog, LV_OBJ_FLAG_SCROLLABLE);
    auto* heading = Label(dialog, Lang::Strings::WB_RELINK_TITLE, UiSx(376));
    lv_obj_set_style_text_align(heading, LV_TEXT_ALIGN_CENTER, 0);
    Label(dialog, Lang::Strings::WB_RELINK_WARNING, UiSx(376));
    auto* row = lv_obj_create(dialog);
    lv_obj_remove_style_all(row);
    lv_obj_set_size(row, UiSx(376), UiSy(48));
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(row, UiSx(12), 0);
    lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);
    for (int i = 0; i < 2; ++i) {
        auto* button = lv_button_create(row);
        StyleActionButton(button, i == 1);
        lv_obj_set_size(button, UiSx(182), UiSy(48));
        auto* label = Label(button, i == 0 ? Lang::Strings::WB_RELINK_CANCEL : Lang::Strings::WB_RELINK_CONTINUE, UiSx(168));
        lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_center(label);
        lv_obj_add_event_cb(button, i == 0 ? OnCloseOverlay : OnConfirmSwitch, LV_EVENT_CLICKED, page);
    }
    lv_obj_center(dialog);
}

/**
 * @brief Create the transparent body touch layer; the title status does not respond to paging or recording, menus stay clickable.
 * @param page Page with the body and top function buttons created.
 * @return None; the hot zone itself has no visible border, button or press animation.
 */
void CreateTouchLayer(Page* page) {
    page->touch_hit = lv_obj_create(page->root);
    lv_obj_remove_style_all(page->touch_hit);
    lv_obj_set_style_bg_opa(page->touch_hit, LV_OPA_TRANSP, 0);
    lv_obj_set_pos(page->touch_hit, 0, lv_obj_get_y(page->content));
    lv_obj_set_size(page->touch_hit, LV_HOR_RES, lv_obj_get_height(page->content));
    lv_obj_add_flag(page->touch_hit, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(page->touch_hit, static_cast<lv_obj_flag_t>(LV_OBJ_FLAG_SCROLLABLE |
            LV_OBJ_FLAG_SCROLL_MOMENTUM | LV_OBJ_FLAG_SCROLL_ELASTIC | LV_OBJ_FLAG_GESTURE_BUBBLE));
    HapticAttachClick(page->touch_hit);
    lv_obj_add_event_cb(page->touch_hit, OnContentTouch, LV_EVENT_PRESSED, page);
    lv_obj_add_event_cb(page->touch_hit, OnContentTouch, LV_EVENT_PRESSING, page);
    lv_obj_add_event_cb(page->touch_hit, OnContentTouch, LV_EVENT_RELEASED, page);
    lv_obj_add_event_cb(page->touch_hit, OnContentTouch, LV_EVENT_PRESS_LOST, page);
    lv_obj_add_event_cb(page->touch_hit, OnContentTouch, LV_EVENT_CLICKED, page);
    lv_obj_move_foreground(page->menu_button);
    lv_obj_move_foreground(page->qr_panel);
}

}  // namespace

/**
 * @brief Create the black-and-white full-page conversation UI, supporting short-tap paging, 500 ms long-press recording and hardware keys.
 * @return Independent LVGL screen scaled to the 470 drawable area.
 */
lv_obj_t* WorkBuddyScreen::Create() {
    auto* page = new Page();
    s_current_page = page;
    s_standby = false;
    if (!s_input_queue) {
        s_input_queue = xQueueCreateStatic(kInputQueueLength, sizeof(InputMessage),
                                          s_input_queue_storage, &s_input_queue_control);
    }
    xQueueReset(s_input_queue);
    if (++s_next_input_generation == 0) ++s_next_input_generation;
    page->input_generation = s_next_input_generation;
    ScreenSetIsHome(false);
    page->root = lv_obj_create(nullptr);
    lv_obj_set_style_bg_color(page->root, lv_color_white(), 0);
    lv_obj_set_style_text_color(page->root, lv_color_black(), 0);
    lv_obj_set_style_text_font(page->root, fontpack_lv_font_ui(), 0);
    lv_obj_remove_flag(page->root, LV_OBJ_FLAG_SCROLLABLE);
    auto bar = ScreenCreateStatusBar(page->root);
    CreateListeningWave(page, bar);
    lv_obj_set_style_pad_all(page->root, 0, 0);
    auto* title_group = lv_obj_create(page->root);
    lv_obj_remove_style_all(title_group);
    lv_obj_set_size(title_group, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(title_group, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(title_group, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(title_group, 8, 0);
    lv_obj_align(title_group, LV_ALIGN_TOP_MID, 0, bar.height + UiSy(18));
    lv_obj_remove_flag(title_group, static_cast<lv_obj_flag_t>(LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE));
    page->title = Label(title_group, "WorkBuddy", LV_SIZE_CONTENT);
    const auto* title_font = fontpack_lv_font_get(30, 4);
    lv_obj_set_style_text_font(page->title, title_font ? title_font : fontpack_lv_font_ui(), 0);
    lv_obj_remove_flag(page->title, LV_OBJ_FLAG_CLICKABLE);
    page->connection_label = Label(title_group, ConnectionText(ConnectionState::Unknown), LV_SIZE_CONTENT);
    const auto* status_font = fontpack_lv_font_get(25, 2);
    lv_obj_set_style_text_font(page->connection_label, status_font ? status_font : fontpack_lv_font_ui(), 0);
    lv_obj_remove_flag(page->connection_label, LV_OBJ_FLAG_CLICKABLE);
    page->menu_button = lv_button_create(page->root);
    StyleActionButton(page->menu_button, false);
    lv_obj_set_style_border_width(page->menu_button, 0, 0);
    lv_obj_set_style_bg_color(page->menu_button, lv_color_white(), LV_STATE_PRESSED);
    lv_obj_set_pos(page->menu_button, LV_HOR_RES - UiSx(44), bar.height + UiSy(15));
    lv_obj_set_size(page->menu_button, UiSx(28), UiSy(34));
    for (int i = 0; i < 3; ++i) {
        auto* dot = lv_obj_create(page->menu_button);
        lv_obj_remove_style_all(dot);
        lv_obj_set_size(dot, 4, 4);
        lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_color(dot, lv_color_black(), 0);
        lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
        lv_obj_align(dot, LV_ALIGN_CENTER, 0, (i - 1) * 9);
        lv_obj_remove_flag(dot, static_cast<lv_obj_flag_t>(LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE));
    }
    lv_obj_add_event_cb(page->menu_button, OnToggleMenu, LV_EVENT_CLICKED, page);
    page->content = lv_obj_create(page->root);
    lv_obj_set_pos(page->content, UiSx(0), bar.height + UiSy(64));
    lv_obj_set_size(page->content, LV_HOR_RES, LV_VER_RES - bar.height - UiSy(64));
    lv_obj_set_style_bg_color(page->content, lv_color_white(), 0);
    lv_obj_set_style_radius(page->content, 0, 0);
    lv_obj_set_style_border_width(page->content, 0, 0);
    lv_obj_set_style_pad_all(page->content, kContentPad, 0);
    lv_obj_set_scrollbar_mode(page->content, LV_SCROLLBAR_MODE_OFF);
    lv_obj_remove_flag(page->content, static_cast<lv_obj_flag_t>(LV_OBJ_FLAG_SCROLLABLE |
            LV_OBJ_FLAG_SCROLL_MOMENTUM | LV_OBJ_FLAG_SCROLL_ELASTIC));
    lv_obj_remove_flag(page->content, LV_OBJ_FLAG_CLICKABLE);
    page->chat.Create(page->content);
    ShowIntro(page, Lang::Strings::WB_LINK_CHECKING);
    page->qr_panel = lv_obj_create(page->root);
    lv_obj_set_pos(page->qr_panel, UiSx(16), bar.height + UiSy(64));
    lv_obj_set_size(page->qr_panel, LV_HOR_RES - UiSx(32), LV_VER_RES - bar.height - UiSy(128));
    lv_obj_set_style_bg_color(page->qr_panel, lv_color_white(), 0);
    lv_obj_set_style_border_width(page->qr_panel, 0, 0);
    lv_obj_set_style_pad_all(page->qr_panel, 0, 0);
    lv_obj_remove_flag(page->qr_panel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_flex_flow(page->qr_panel, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(page->qr_panel, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(page->qr_panel, UiSy(16), 0);
    page->qr_frame = UiCreateQrFrame(page->qr_panel, UiSx(240));
    page->qr = lv_qrcode_create(page->qr_frame);
    lv_qrcode_set_size(page->qr, UiSx(240));
    lv_qrcode_set_dark_color(page->qr, lv_color_black());
    lv_qrcode_set_light_color(page->qr, lv_color_white());
    lv_qrcode_set_quiet_zone(page->qr, true);
    page->qr_hint = Label(page->qr_panel, Lang::Strings::WB_SCAN_LINK, LV_HOR_RES - UiSx(48));
    lv_obj_set_style_text_align(page->qr_hint, LV_TEXT_ALIGN_CENTER, 0);
    page->refresh_button = lv_button_create(page->qr_panel);
    StyleActionButton(page->refresh_button, false);
    lv_obj_set_size(page->refresh_button, UiSx(112), UiSy(48));
    page->refresh_label = Label(page->refresh_button, Lang::Strings::CLOUD_REFRESH, UiSx(96));
    lv_obj_set_style_text_align(page->refresh_label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_center(page->refresh_label);
    lv_obj_add_event_cb(page->refresh_button, OnRefresh, LV_EVENT_CLICKED, page);
    lv_obj_add_flag(page->qr_panel, LV_OBJ_FLAG_HIDDEN);
    CreateMenus(page, bar.height);
    CreateTouchLayer(page);
    lv_obj_add_event_cb(page->root, OnLifecycle, LV_EVENT_SCREEN_UNLOADED, page);
    lv_obj_add_event_cb(page->root, OnLifecycle, LV_EVENT_DELETE, page);
    page->timer = lv_timer_create(OnTick, 150, page);
    page->network_hold.emplace(PowerNeed::ForegroundNetwork);
    StartAuthorization(page, false);
    VkKeyScreenDesc keys;
    keys.factory = WorkBuddyScreen::Create;
    keys.on_key = OnKey;
    keys.on_key_long_press = OnKeyLongPress;
    keys.on_key_press_up = OnKeyPressUp;
    keys.on_boot_press_down = OnBootDown;
    keys.on_boot_press_up = OnBootUp;
    keys.on_boot_click = OnBootConsumed;
    keys.on_boot_long_press = OnBootLong;
    keys.on_boot_double_click = OnBootConsumed;
    VkKey_AttachScreen(page->root, "WorkBuddyScreen", keys);
    // Accept input only after widgets and the fixed queue are ready; after page exit the same ID becomes invalid immediately.
    s_active_input_generation.store(page->input_generation, std::memory_order_release);
    return page->root;
}

/**
 * @brief Lets the display driver determine whether the status bar center is occupied by the WorkBuddy listening animation.
 * @return Whether a visible waveform exists; atomic read without accessing LVGL objects, callable across tasks.
 */
bool WorkBuddyScreen::IsPttWaveVisible() {
    return s_wave_generation.load() != 0;
}

void WorkBuddyScreen::SetStandby(bool standby) {
    auto* page = s_current_page;
    if (!page || page->closed || s_standby == standby) return;
    s_standby = standby;
    if (standby) {
        VkPageRepeatStop();
        page->authorization_retry_at_us = 0;
        s_active_input_generation.store(0, std::memory_order_release);
        if (page->turn) {
            auto turn = page->turn;
            turn->gate.RequestCancel();
            turn->held.store(false);
            Application::GetInstance().Schedule([turn]() {
                if (!turn->is_local_refresh) turn->audio.Stop();
                turn->gate.AbortBoundHttp();
            }, Application::TaskDomain::Audio);
        }
        EndTouchPress(page);
        SetListeningWave(page, false);
        if (page->turn && IsBusy(page)) {
            if (!page->turn->is_local_refresh) {
                page->chat.SetMessage(page->turn->ui_id, false,
                        Lang::Strings::WB_STOPPED_HINT, false);
            }
            page->turn.reset();
            page->painted_turn.reset();
            page->painted_phase = Phase::Idle;
            page->painted_result_revision = 0;
            ShowIntro(page, "");
            ScreenShowToast(Lang::Strings::WB_STOPPED);
        }
        if (page->authorization) {
            auto authorization = page->authorization;
            authorization->gate.RequestCancel();
            Application::GetInstance().Schedule([authorization]() { authorization->gate.AbortBoundHttp(); }, Application::TaskDomain::Cleanup);
            page->authorization.reset();
        }
        page->network_hold.reset();
    } else {
        page->network_hold.emplace(PowerNeed::ForegroundNetwork);
        xQueueReset(s_input_queue);
        s_active_input_generation.store(page->input_generation, std::memory_order_release);
        if (!page->authorization) StartAuthorization(page, false);
    }
}
