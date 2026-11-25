#include "assets/lang_screen.h"
#include "assets/lang_config.h"
// assistant_ptt.cc — split from assistant_screen.cc
#include "assistant_screen_priv.h"

#include "assistant_ptt.h"
#include "application.h"
#include "epd_refresh.h"
#include "boot_key_handler.h"
#include "haptic_feedback.h"
#include "lv_adapter_display.h"
#include "screen_common.h"

#include <cstring>

#include <esp_log.h>

// Any PTT source still held (BOOT pressed OR touch armed). Readable across threads.
bool Assistant_IsAnyPttHeld() {
    return BootKey_IsHeld() || Assistant_State().ptt.touch_ptt_held.load(std::memory_order_acquire);
}

// PTT status bar waveform: still held and already in Listening (after network/channel ready); not shown during Connecting.
bool Assistant_IsPttWaveWanted() {
    if (Application::GetInstance().GetDeviceState() != kDeviceStateListening) {
        return false;
    }
    if (Assistant_State().ptt.touch_ptt_held.load(std::memory_order_acquire)) {
        return true;
    }
    return BootKey_IsHeld() && BootKey_DidLongPress();
}

// Right after one PTT source releases: keep listening if another source still holds, otherwise StopListening.
void Assistant_StopListeningIfNoPttHeld(const char* why) {
    Assistant_RequestSyncPttOverlay();
    if (Assistant_IsAnyPttHeld()) {
        ESP_LOGD(TAG, "%s: other PTT still held, keep listening", why);
        return;
    }
    ESP_LOGD(TAG, "%s -> StopListening", why);
    Application::GetInstance().StopListening();
}

void Assistant_CancelTouchPttArmTimer() {
    if (Assistant_State().ptt.touch_ptt_arm_timer == nullptr) {
        return;
    }
    lv_timer_delete(Assistant_State().ptt.touch_ptt_arm_timer);
    Assistant_State().ptt.touch_ptt_arm_timer = nullptr;
}

void Assistant_ResetTouchPttState() {
    Assistant_CancelTouchPttArmTimer();
    Assistant_State().ptt.ptt_connecting_hint_shown = false;
    Assistant_State().ptt.touch_ptt_finger_down = false;
    Assistant_State().ptt.touch_ptt_held.store(false, std::memory_order_release);
    if (Assistant_State().ptt.touch_ptt_label) {
        lv_label_set_text(Assistant_State().ptt.touch_ptt_label, Lang::Strings::SETTINGS_TEST_AUDIO_HOLD);
    }
}

void ArmTouchPttFromTimer(lv_timer_t* /*t*/) {
    // one-shot: detach the handle first to avoid a second delete in Release/Unload
    Assistant_State().ptt.touch_ptt_arm_timer = nullptr;
    if (!Assistant_State().active.load(std::memory_order_acquire) || !Assistant_State().ptt.touch_ptt_finger_down) {
        return;
    }
    // When a redraw blocks LVGL the timer may fire late: discard if the release already went into touch_feed
    if (!TouchUiFingerIsDown()) {
        ESP_LOGD(TAG, "touch PTT arm ignored: finger already up");
        Assistant_State().ptt.touch_ptt_finger_down = false;
        return;
    }
    if (!Assistant_AllowListening()) return;
    if (Assistant_State().ptt.touch_ptt_held.exchange(true, std::memory_order_acq_rel)) {
        return;  // Already armed (a repeated timer should not happen)
    }
    // Press already gave an early vibration via HapticAttachClick; arming does not vibrate again (same as the reader long-press overlay)
    ESP_LOGD(TAG, "touch long-press (%ums) -> StartListening (same as BOOT PTT)",
             static_cast<unsigned>(kTouchPttLongPressMs));
    Assistant_RequestSyncPttOverlay();
    Application::GetInstance().StartListening();
}

void OnTouchPttPressed() {
    if (!Assistant_State().active.load(std::memory_order_acquire)) {
        return;
    }
    Assistant_State().ptt.touch_ptt_finger_down = true;
    Assistant_CancelTouchPttArmTimer();
    Assistant_State().ptt.touch_ptt_arm_timer =
        lv_timer_create(ArmTouchPttFromTimer, kTouchPttLongPressMs, nullptr);
    if (Assistant_State().ptt.touch_ptt_arm_timer == nullptr) {
        ESP_LOGW(TAG, "touch PTT: lv_timer_create failed");
        Assistant_State().ptt.touch_ptt_finger_down = false;
        return;
    }
    lv_timer_set_repeat_count(Assistant_State().ptt.touch_ptt_arm_timer, 1);
}

void OnTouchPttReleased(const char* why) {
    Assistant_State().ptt.touch_ptt_finger_down = false;
    Assistant_CancelTouchPttArmTimer();
    if (!Assistant_State().ptt.touch_ptt_held.exchange(false, std::memory_order_acq_rel)) {
        return;  // Released before the threshold; recording does not start.
    }
    Assistant_StopListeningIfNoPttHeld(why);
}

bool TouchEventPoint(lv_event_t* e, lv_point_t* out) {
    if (out == nullptr) {
        return false;
    }
    lv_indev_t* indev = e != nullptr ? lv_event_get_indev(e) : nullptr;
    if (indev == nullptr) {
        indev = lv_indev_active();
    }
    if (indev == nullptr || lv_indev_get_type(indev) != LV_INDEV_TYPE_POINTER) {
        return false;
    }
    lv_indev_get_point(indev, out);
    return true;
}

// dir: -1 previous page, +1 next page. Previous on the first page returns false; next on the last page is a no-op but still returns true.
bool Assistant_TurnPage(int dir) {
    {
        std::lock_guard<std::mutex> g(Assistant_State().stream.session_mu);
        if (!Assistant_State().layout.has_a2ui_content || Assistant_State().layout.pages.empty()) {
            return dir > 0;
        }
        if (dir < 0) {
            if (Assistant_State().layout.page_index <= 0) {
                return false;
            }
            --Assistant_State().layout.page_index;
            ESP_LOGD(TAG, "page turn -> %d/%d", Assistant_State().layout.page_index + 1, static_cast<int>(Assistant_State().layout.pages.size()));
        } else if (dir > 0) {
            if (Assistant_State().layout.page_index + 1 < static_cast<int>(Assistant_State().layout.pages.size())) {
                ++Assistant_State().layout.page_index;
                ESP_LOGD(TAG, "page turn -> %d/%d", Assistant_State().layout.page_index + 1, static_cast<int>(Assistant_State().layout.pages.size()));
            } else {
                return true;
            }
        } else {
            return false;
        }
    }
    Assistant_RequestRenderCurrentPage();
    return true;
}

void OnTouchPageClicked(lv_event_t* e) {
    if (!Assistant_State().layout.has_a2ui_content || Assistant_State().layout.pages.empty()) {
        return;
    }
    // Vibration already fired early on press; only post the page turn here (consistent with reader: AttachClick early vibration + CLICKED page change)
    // Left 1/3 previous page, right 2/3 next page; tapping the left area on the first page stays put and does not exit
    lv_point_t pt = {};
    const int dir = (TouchEventPoint(e, &pt) && pt.x < LV_HOR_RES / 3) ? -1 : 1;
    Assistant_TurnPage(dir);
}

void OnTouchPttEvent(lv_event_t* e) {
    if (lv_event_get_target(e) != Assistant_State().ptt.touch_ptt_hit) {
        return;
    }
    const lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_PRESSED) {
        OnTouchPttPressed();
        return;
    }
    if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
        OnTouchPttReleased(code == LV_EVENT_PRESS_LOST ? "touch press-lost"
                                                       : "touch press-up");
    }
}

lv_obj_t* Assistant_CreateTouchPttHitLayer(lv_obj_t* scr) {
    // Separate recording hot zone in the bottom bar; does not intercept body text or image taps.
    lv_obj_t* hit = lv_obj_create(scr);
    lv_obj_remove_style_all(hit);
    lv_obj_set_size(hit, LV_HOR_RES, kFooterH);
    lv_obj_set_pos(hit, 0, 0);
    lv_obj_set_style_bg_opa(hit, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(hit, 0, 0);
    lv_obj_set_style_pad_all(hit, 0, 0);
    lv_obj_set_style_radius(hit, 0, 0);
    lv_obj_add_flag(hit, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(hit, LV_OBJ_FLAG_GESTURE_BUBBLE);
    Assistant_DisableScroll(hit);
    // Vibrate early on press; no repeated vibration when long press starts listening.
    HapticAttachClick(hit);
    lv_obj_add_event_cb(hit, OnTouchPttEvent, LV_EVENT_PRESSED, nullptr);
    lv_obj_add_event_cb(hit, OnTouchPttEvent, LV_EVENT_RELEASED, nullptr);
    lv_obj_add_event_cb(hit, OnTouchPttEvent, LV_EVENT_PRESS_LOST, nullptr);
    auto* label = lv_label_create(hit);
    lv_label_set_text(label, Lang::Strings::SETTINGS_TEST_AUDIO_HOLD);
    lv_obj_center(label);
    Assistant_State().ptt.touch_ptt_label = label;
    return hit;
}

lv_coord_t PttWaveBarHeight(uint8_t curve_v) {
    if (Assistant_State().ptt.ptt_wave_max_h <= 0) {
        return 2;
    }
    lv_coord_t h = static_cast<lv_coord_t>((static_cast<int>(curve_v) * Assistant_State().ptt.ptt_wave_max_h) / 44);
    if (h < 2) {
        h = 2;
    }
    if (h > Assistant_State().ptt.ptt_wave_max_h) {
        h = Assistant_State().ptt.ptt_wave_max_h;
    }
    return h;
}

lv_obj_t* CreatePttWaveBar(lv_obj_t* parent) {
    lv_obj_t* bar = lv_obj_create(parent);
    lv_obj_set_width(bar, kPttWaveBarW);
    lv_obj_set_height(bar, 2);
    lv_obj_set_style_bg_color(bar, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(bar, 1, 0);
    lv_obj_set_style_border_width(bar, 0, 0);
    lv_obj_set_style_pad_all(bar, 0, 0);
    lv_obj_clear_flag(bar, LV_OBJ_FLAG_CLICKABLE);
    Assistant_DisableScroll(bar);
    return bar;
}

lv_obj_t* Assistant_CreatePttWaveHost(lv_obj_t* parent, lv_coord_t bar_h) {
    lv_obj_t* host = lv_obj_create(parent);
    lv_obj_set_size(host, LV_SIZE_CONTENT, bar_h);
    lv_obj_set_style_bg_opa(host, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(host, 0, 0);
    lv_obj_set_style_pad_all(host, 0, 0);
    lv_obj_set_style_pad_column(host, kPttWaveBarGap, 0);
    lv_obj_set_style_radius(host, 0, 0);
    lv_obj_set_flex_flow(host, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(host, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_clear_flag(host, LV_OBJ_FLAG_CLICKABLE);
    Assistant_DisableScroll(host);
    for (int i = 0; i < kPttWaveBars; ++i) {
        Assistant_State().ptt.ptt_wave_bars[i] = CreatePttWaveBar(host);
    }
    return host;
}

void UpdatePttWaveBars() {
    constexpr int kCenter = kPttWaveBars / 2;
    for (int i = 0; i < kPttWaveBars; ++i) {
        if (Assistant_State().ptt.ptt_wave_bars[i] == nullptr || !lv_obj_is_valid(Assistant_State().ptt.ptt_wave_bars[i])) {
            continue;
        }
        const int dist = (i >= kCenter) ? (i - kCenter) : (kCenter - i);
        const int phase = (Assistant_State().ptt.ptt_wave_frame + dist) % kPttWaveFrames;
        lv_obj_set_height(Assistant_State().ptt.ptt_wave_bars[i], PttWaveBarHeight(kPttWaveCurve[phase]));
    }
}

void OnPttWaveTimer(lv_timer_t* /*t*/) {
    if (!Assistant_State().ptt.ptt_wave_visible) {
        return;
    }
    const auto refresh = EpdGetStats();
    if (refresh.busy || refresh.completed < refresh.submitted || refresh.test_active) {
        return;
    }
    Assistant_State().ptt.ptt_wave_frame = static_cast<uint8_t>((Assistant_State().ptt.ptt_wave_frame + 1) % kPttWaveFrames);
    UpdatePttWaveBars();
}

void Assistant_StopPttWaveAnim() {
    if (Assistant_State().ptt.ptt_wave_timer != nullptr) {
        lv_timer_delete(Assistant_State().ptt.ptt_wave_timer);
        Assistant_State().ptt.ptt_wave_timer = nullptr;
    }
    Assistant_State().ptt.ptt_wave_frame = 0;
}

void StartPttWaveAnim() {
    Assistant_StopPttWaveAnim();
    for (int i = 0; i < kPttWaveBars; ++i) {
        if (Assistant_State().ptt.ptt_wave_bars[i] == nullptr || !lv_obj_is_valid(Assistant_State().ptt.ptt_wave_bars[i])) {
            return;
        }
    }
    UpdatePttWaveBars();
    Assistant_State().ptt.ptt_wave_timer = lv_timer_create(OnPttWaveTimer, kPttWaveFrameMs, nullptr);
    if (Assistant_State().ptt.ptt_wave_timer == nullptr) {
        ESP_LOGW(TAG, "StartPttWaveAnim: lv_timer_create failed");
    }
}

void HideStatusCenterText() {
    if (Assistant_State().chrome.status_label != nullptr && lv_obj_is_valid(Assistant_State().chrome.status_label)) {
        lv_obj_add_flag(Assistant_State().chrome.status_label, LV_OBJ_FLAG_HIDDEN);
    }
    if (Assistant_State().chrome.notification_label != nullptr && lv_obj_is_valid(Assistant_State().chrome.notification_label)) {
        lv_obj_add_flag(Assistant_State().chrome.notification_label, LV_OBJ_FLAG_HIDDEN);
    }
}

void RestoreStatusCenterText() {
    if (Assistant_State().chrome.status_label != nullptr && lv_obj_is_valid(Assistant_State().chrome.status_label)) {
        lv_obj_remove_flag(Assistant_State().chrome.status_label, LV_OBJ_FLAG_HIDDEN);
    }
}

void Assistant_ApplyPttWave(bool show) {
    if (Assistant_State().ptt.ptt_wave == nullptr || !lv_obj_is_valid(Assistant_State().ptt.ptt_wave)) {
        return;
    }
    if (!AssistantScreen::IsActive()) {
        return;
    }
    if (show == Assistant_State().ptt.ptt_wave_visible) {
        return;
    }
    Assistant_State().ptt.ptt_wave_visible = show;
    if (show) {
        HideStatusCenterText();
        lv_obj_remove_flag(Assistant_State().ptt.ptt_wave, LV_OBJ_FLAG_HIDDEN);
        lv_obj_move_foreground(Assistant_State().ptt.ptt_wave);
        StartPttWaveAnim();
    } else {
        Assistant_StopPttWaveAnim();
        lv_obj_add_flag(Assistant_State().ptt.ptt_wave, LV_OBJ_FLAG_HIDDEN);
        RestoreStatusCenterText();
    }
}

void AsyncSyncPttOverlay(void* /*arg*/) {
    if (Assistant_State().ptt.touch_ptt_label) {
        lv_label_set_text(Assistant_State().ptt.touch_ptt_label,
            Assistant_IsPttWaveWanted() ? Lang::Strings::ASSISTANT_RELEASE_SEND : Lang::Strings::SETTINGS_TEST_AUDIO_HOLD);
    }
    const bool connecting = AssistantScreen::IsActive() && Assistant_IsAnyPttHeld() &&
        Application::GetInstance().GetDeviceState() == kDeviceStateConnecting;
    if (connecting && !Assistant_State().ptt.ptt_connecting_hint_shown) {
        ScreenShowToast(Lang::Strings::ASSISTANT_CONNECTING_HOLD);
    }
    Assistant_State().ptt.ptt_connecting_hint_shown = connecting;
    Assistant_ApplyPttWave(Assistant_IsPttWaveWanted());
}

void Assistant_RequestSyncPttOverlay() {
    // BOOT/touch callbacks are not on the LVGL task: go through ScreenLvAsync, do not block waiting for the lock on this thread
    ScreenLvAsync(AsyncSyncPttOverlay);
}
