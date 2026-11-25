#include "screen_frontlight.h"
#include "screen_common.h"
#include "screen_common_nav.h"
#include "screen_common_priv.h"

#include "lv_adapter_epdiy.h"
#include "epd_refresh.h"
#include "vk_key_handler.h"

#include <esp_log.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <lvgl.h>

namespace {
struct UiMessage {
    void (*callback)(void*); // Executed only by the UI thread
    void* context; // After a successful receive, the callback frees it
    int64_t queued_us; // Used to locate the queued and executed phases
};

struct UiMailboxes {
    static constexpr size_t kNormalDepth = 80; // Ordinary result and progress messages
    static constexpr size_t kUrgentDepth = 16; // Priority messages such as navigation and standby
    StaticQueue_t normal_storage{}, urgent_storage{}; // Static queue control block
    uint8_t normal_buffer[kNormalDepth * sizeof(UiMessage)]{}; // Bounded normal message buffer
    uint8_t urgent_buffer[kUrgentDepth * sizeof(UiMessage)]{}; // Separate priority buffer
    QueueHandle_t normal = xQueueCreateStatic(kNormalDepth, sizeof(UiMessage), normal_buffer, &normal_storage);
    QueueHandle_t urgent = xQueueCreateStatic(kUrgentDepth, sizeof(UiMessage), urgent_buffer, &urgent_storage);
};

UiMailboxes& Mailboxes() {
    static UiMailboxes mailboxes;
    return mailboxes;
}
}

/** S31 uses LvAdapterEpdiy, not esp_lv_adapter */
static bool ScreenAdapterReady() {
    auto* d = LvAdapterEpdiy::Instance();
    return d != nullptr && d->IsReady();
}

void ScreenSetIsHome(bool is_home) {
    ScreenCommon_on_home = is_home;
}

bool ScreenIsHome() {
    return ScreenCommon_on_home;
}

void ScreenLoadReplace(lv_obj_t* new_scr) {
    ScreenFrontlightHide();
    lv_obj_t* old_scr = lv_screen_active();
    EpdCancelPageTurn();
    EpdRequestScreenChange();
    lv_screen_load(new_scr);
    if (old_scr != nullptr && old_scr != new_scr) {
        lv_obj_delete_async(old_scr);
    }
    // Clear press/gesture left over from the previous page so the first tap on the new page is not swallowed as an old drag
    for (lv_indev_t* indev = lv_indev_get_next(nullptr); indev != nullptr;
         indev = lv_indev_get_next(indev)) {
        if (lv_indev_get_type(indev) == LV_INDEV_TYPE_POINTER) {
            lv_indev_reset(indev, nullptr);
        }
    }
}

void ScreenRequestHome() {
    EpdCancelPageTurn();
    // Navigation enters the UI queue with priority so ordinary results and redraw messages do not delay home actions.
    if (!ScreenLvAsyncUrgent(ScreenCommon_GoHomeAsync)) {
        ScreenLvAsync(ScreenCommon_GoHomeAsync);
    }
}

void ScreenRequestBack() {
    ScreenRequestHome();
}

bool ScreenLvAsync(void (*cb)(void*), void* user_data) {
    if (cb == nullptr) {
        return false;
    }
    if (!ScreenAdapterReady()) {
        ESP_LOGW(TAG, "ScreenLvAsync: adapter not ready");
        return false;
    }
    const UiMessage message{cb, user_data, esp_timer_get_time()};
    return xQueueSend(Mailboxes().normal, &message, 0) == pdTRUE;
}

bool ScreenLvAsyncUrgent(void (*cb)(void*), void* user_data) {
    if (cb == nullptr) {
        return false;
    }
    if (!ScreenAdapterReady()) {
        ESP_LOGW(TAG, "ScreenLvAsyncUrgent: adapter not ready");
        return false;
    }
    const UiMessage message{cb, user_data, esp_timer_get_time()};
    return xQueueSend(Mailboxes().urgent, &message, 0) == pdTRUE;
}

void ScreenLvAsyncDrain() {
    auto& queues = Mailboxes();
    const int64_t begin = esp_timer_get_time();
    UiMessage message{};
    for (unsigned count = 0; count < 8; ++count) {
        if (xQueueReceive(queues.urgent, &message, 0) != pdTRUE &&
            xQueueReceive(queues.normal, &message, 0) != pdTRUE) break;
        const int64_t started = esp_timer_get_time();
        message.callback(message.context);
        const int64_t finished = esp_timer_get_time();
        if (finished - started > 20000 || started - message.queued_us > 200000) {
            static int64_t last_log = 0;
            static unsigned suppressed = 0;
            if (last_log == 0 || finished - last_log >= 5000000) {
                ESP_LOGW(TAG, "UI callback=%p wait=%lldms run=%lldms suppressed=%u",
                    reinterpret_cast<void*>(message.callback),
                    static_cast<long long>((started - message.queued_us) / 1000),
                    static_cast<long long>((finished - started) / 1000), suppressed);
                last_log = finished; suppressed = 0;
            } else ++suppressed;
        }
        // A single callback may draw a whole page; after this round, hand back input sampling and refresh.
        if (esp_timer_get_time() - begin >= 5000) break;
    }
}

void ScreenPaintCoalesceEnqueue(ScreenPaintCoalesce* c);
void ScreenPaintCoalesceArmDefer(ScreenPaintCoalesce* c, uint64_t delay_us);
bool ScreenPaintCoalesceEnsureTimer(ScreenPaintCoalesce* c);

void ScreenPaintCoalesceAsync(void* user_data) {
    auto* c = static_cast<ScreenPaintCoalesce*>(user_data);
    if (c == nullptr || c->paint == nullptr) {
        return;
    }
    c->queued.store(false, std::memory_order_release);
    const uint32_t want = c->seq.load(std::memory_order_acquire);
    if (want == c->done.load(std::memory_order_acquire)) {
        return;
    }
    // Rebuilds always wait for the physical update to finish; pending frames whose waveform has not started do not block merging into the latest target.
    if (!EpdTryBeginUiRender()) {
        ScreenPaintCoalesceArmDefer(c, 20000);
        return;
    }
    struct UiGuard {
        ~UiGuard() { EpdEndUiRender(); }
    } guard;
    // Draw only one frame at a time; if behind, requeue immediately (no more debounce) so LVGL/ink gets a chance to flush
    c->paint();
    c->done.store(want, std::memory_order_release);
    if (c->seq.load(std::memory_order_acquire) != c->done.load(std::memory_order_acquire)) {
        ScreenPaintCoalesceEnqueue(c);
    }
}

void ScreenPaintCoalesceEnqueue(ScreenPaintCoalesce* c) {
    if (c == nullptr || c->paint == nullptr) {
        return;
    }
    bool expected = false;
    if (!c->queued.compare_exchange_strong(expected, true, std::memory_order_acq_rel)) {
        return;
    }
    // Redraws go directly into the UI queue, independent of network and voice tasks.
    if (ScreenLvAsync(ScreenPaintCoalesceAsync, c)) return;
    c->queued.store(false, std::memory_order_release);
    // Do not block the touch or timer task; when the queue is full keep the sequence number and retry later.
    if (ScreenAdapterReady() && ScreenPaintCoalesceEnsureTimer(c)) {
        auto* timer = static_cast<esp_timer_handle_t>(c->defer_timer.load());
        esp_timer_stop(timer);
        if (esp_timer_start_once(timer, 20000) != ESP_OK) {
            ESP_LOGW(TAG, "paint coalesce retry start failed");
        }
    }
}

void ScreenPaintCoalesceDeferCb(void* arg) {
    ScreenPaintCoalesceEnqueue(static_cast<ScreenPaintCoalesce*>(arg));
}

bool ScreenPaintCoalesceEnsureTimer(ScreenPaintCoalesce* c) {
    if (c->defer_timer != nullptr) {
        return true;
    }
    esp_timer_handle_t t = nullptr;
    const esp_timer_create_args_t args = {
        .callback = &ScreenPaintCoalesceDeferCb,
        .arg = c,
        .dispatch_method = ESP_TIMER_TASK,
        .name = "paint_coal",
        .skip_unhandled_events = true,
    };
    if (esp_timer_create(&args, &t) != ESP_OK || t == nullptr) {
        ESP_LOGW(TAG, "paint coalesce timer create failed");
        return false;
    }
    void* expected = nullptr;
    if (!c->defer_timer.compare_exchange_strong(expected, t)) esp_timer_delete(t);
    return true;
}

void ScreenPaintCoalesceArmDefer(ScreenPaintCoalesce* c, uint64_t delay_us) {
    if (!ScreenPaintCoalesceEnsureTimer(c)) {
        ScreenPaintCoalesceEnqueue(c);
        return;
    }
    auto* t = static_cast<esp_timer_handle_t>(c->defer_timer.load());
    esp_timer_stop(t);
    if (esp_timer_start_once(t, delay_us) != ESP_OK) {
        ScreenPaintCoalesceEnqueue(c);
    }
}

void ScreenPaintCoalesceRequest(ScreenPaintCoalesce* c) {
    if (c == nullptr || c->paint == nullptr) {
        return;
    }
    c->seq.fetch_add(1, std::memory_order_acq_rel);

    // Rapid taps on screen: edge still queued / next tap already pressed -> only record the sequence number and let LVGL keep delivering CLICKED
    // (starting to draw after a fixed short window blocks indev, and rapid taps would again refresh once per page)
    if (TouchUiHasPendingEdges() || TouchUiFingerIsDown()) {
        ScreenPaintCoalesceArmDefer(c, kPaintCoalescePendingFallbackUs);
        return;
    }

    // Touch idle (including right after delivering the last tap): queue the final page draw immediately; rapid cover-key presses merge via seq
    if (c->defer_timer != nullptr) {
        esp_timer_stop(static_cast<esp_timer_handle_t>(c->defer_timer.load()));
    }
    ScreenPaintCoalesceEnqueue(c);
}

void ScreenPaintCoalesceRequestDebounced(ScreenPaintCoalesce* c, uint64_t delay_us) {
    if (c == nullptr || c->paint == nullptr) {
        return;
    }
    c->seq.fetch_add(1, std::memory_order_acq_rel);
    uint64_t wait = delay_us;
    if (wait == 0) {
        wait = kPaintCoalescePendingFallbackUs;
    }
    // While edges are not fully delivered, hold at least until the fallback window, to avoid drawing midway and blocking indev
    if ((TouchUiHasPendingEdges() || TouchUiFingerIsDown()) &&
        wait < kPaintCoalescePendingFallbackUs) {
        wait = kPaintCoalescePendingFallbackUs;
    }
    ScreenPaintCoalesceArmDefer(c, wait);
}

void ScreenPaintCoalesceReset(ScreenPaintCoalesce* c) {
    if (c == nullptr) {
        return;
    }
    if (c->defer_timer != nullptr) {
        esp_timer_stop(static_cast<esp_timer_handle_t>(c->defer_timer.load()));
    }
    c->queued.store(false, std::memory_order_release);
    const uint32_t seq = c->seq.load(std::memory_order_acquire);
    c->done.store(seq, std::memory_order_release);
}
