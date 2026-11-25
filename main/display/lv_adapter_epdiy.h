/**
 * @brief EPDiy + LVGL9 real refresh: product home page / Baiwen hooks
 */
#pragma once

#include "display.h"

#include <chrono>
#include <atomic>
#include <esp_timer.h>

struct EpdStatusBar;

/**
 * @brief EPDiy + LVGL9: default I1, content rendered in L8 grayscale on demand; forwards Baiwen SetChatMessage / status bar
 */
class LvAdapterEpdiy : public Display {
public:
    /** @brief Current adapter singleton (Board Display is this class) */
    static LvAdapterEpdiy* Instance();

    /** @brief LVGL initialized and can refresh / lv_async */
    bool IsReady() const {
        return lvgl_ready_;
    }

    /** @brief Acquire the LVGL recursive lock (for non-DisplayLockGuard paths such as ScreenLvAsync) */
    bool LockUi(int timeout_ms) {
        return Lock(timeout_ms);
    }

    /** @brief Release the LVGL recursive lock */
    void UnlockUi() {
        Unlock();
    }

    /** @brief Initialize LVGL, mount resources/fonts and load the home page */
    bool Init();

    /** @brief Poll LVGL timers and the BOOT key */
    void Tick();

    /** @brief Mark system ready */
    void SetSystemReady();

    /** @brief Force a GC16 full refresh of the current frame */
    void FullRefresh();

    /** @brief Suppress periodic GC16 during streaming refresh (DU only) */
    void SetStreamPaintMode(bool on);

    /** @brief Status bar title prefix (e.g. Baiwen session name); empty clears it */
    void SetStatusTitlePrefix(const char* prefix);

    /**
     * @brief Get a resource pointer from the resources mmap
     * @return true if found
     */
    bool TryGetResource(const char* name, const uint8_t** mem, size_t* size) const;

    void SetStatus(const char* status) override;
    void ShowNotification(const char* notification, int duration_ms = 3000) override;

    /**
     * @brief Show the low-battery shutdown top hint, wait for physical refresh and keep it for three seconds; returns false on failure
     * @param low_voltage true shows the low-voltage hint, false shows the battery-depleted hint
     */
    bool ShowLowBatteryShutdownNotice(bool low_voltage);
    void SetChatMessage(const char* role, const char* content) override;
    void SetEmotion(const char* emotion) override;
    void UpdateStatusBar(bool update_all = false) override;

    /** @brief Bind the current page status bar widgets */
    void BindStatusBar(lv_obj_t* status_label, lv_obj_t* notification_label,
                       lv_obj_t* network_label, lv_obj_t* battery_label,
                       lv_obj_t* battery_pct_label, lv_obj_t* mute_label);
    /** @brief Get the currently bound status bar label, for restoring the binding when a temporary panel closes */
    EpdStatusBar GetBoundStatusBar() const;

    /**
     * @brief Compatible with the 397 BindStatusWidgets parameter order
     * @note network, mute, battery, status, notification, low_battery_popup[, battery_pct]
     */
    void BindStatusWidgets(lv_obj_t* network, lv_obj_t* mute, lv_obj_t* battery, lv_obj_t* status,
                           lv_obj_t* notification, lv_obj_t* /*low_battery_popup*/,
                           lv_obj_t* battery_pct = nullptr) {
        BindStatusBar(status, notification, network, battery, battery_pct, mute);
    }

    /** @brief Force GC16 on the next frame (flag only, no synchronous lv_refr_now, to avoid nested full refresh on the first reading frame saturating CPU) */
    void RequestFullOnNextCommit();

    /** @brief Force GC16 full refresh on the next frame (matches 397 RequestNextFullRefresh) */
    void RequestNextFullRefresh() {
        RequestFullOnNextCommit();
        FullRefresh();
    }

    /** @brief Enter standby: only accumulate FB without inking, then Park does a full-refresh clean and push-white to show the screen. */
    void BeginStandbyEnterPaint();

    /** @brief Save the overlay base image per config; call before the standby page changes orientation and content. */
    void PrepareWallpaperOverlay();

    /** @brief Standby freeze: freeze LVGL drawing and flush, full refresh to white then push-white to screen; returns true on success. */
    bool ParkEpdForStandby();

    /** @brief Exit standby: unfreeze; the next frame does a full refresh to white first, then push-white to restore the UI. */
    void WakeEpdFromStandby();

    /** @brief Restore the front light after the next frame is actually inked (used with standby exit) */
    void RequestRestoreFrontlightAfterCommit();

    /** @brief Pause touch_feed during standby (matches 397, avoids false touches from refresh) */
    void PauseStandbyBackgroundWork();

    /** @brief Resume touch_feed on standby exit */
    void ResumeStandbyBackgroundWork();

    /**
     * @brief Show the shutdown overlay or full-screen wallpaper, freeze submits after the physical refresh completes
     * @return true if the screen refresh succeeded; on failure the caller must not cut power
     * @note Can be called from non-LVGL tasks (holds internal lock)
     * @note On overlay failure keep the original UI; full-screen mode falls back through NVS, built-in image, default image, shutdown text in order
     */
    bool ShowPoweredOffScreen();

    /** @brief Deep Sleep before shutdown (S31: hard cut via PWR_KEY after drawing, no separate deep sleep yet) */
    void SleepEpdForPowerOff() {}

    /** @brief Kick the indev after touch reset (S31 has no esp_lv_adapter path) */
    void KickTouchInput() {}

    /** @brief Freeze or resume LVGL drawing and LVGL->EPD flush */
    void FreezeFlush(bool on);

protected:
    bool Lock(int timeout_ms = 0) override;
    void Unlock() override;

private:
    std::atomic<bool> system_ready_pending_{false}; // Board ready notification; Tick completes the startup wrap-up
    bool powering_off_ = false; // UI lock protection: stop accepting new input during shutdown save
    bool aging_resume_pending_ = false; // Prefer resuming an unfinished burn-in test
    bool boot_resume_pending_ = false; // Replace the boot placeholder screen once SD is ready

    /** @brief Write status text (with prefix) and cache it, for restoring after a notification ends */
    void ApplyStatusTextLocked(const char* status);
    /** @brief Fill from cache right after rebinding on page switch (battery%/icon/mute/clock), avoiding empty-then-refresh */
    void RestoreStatusWidgetsLocked();

    bool lvgl_ready_ = false;
    lv_obj_t* status_label_ = nullptr;
    lv_obj_t* notification_label_ = nullptr;
    lv_obj_t* network_label_ = nullptr;
    lv_obj_t* battery_label_ = nullptr;
    lv_obj_t* battery_pct_label_ = nullptr;
    lv_obj_t* mute_label_ = nullptr;
    char status_title_prefix_[32] = {};
    char status_body_cache_[64] = {};
    char battery_pct_cache_[8] = {}; // E.g. "100%"; persists across pages, same as 397
    int battery_level_cache_ = -1;
    const char* battery_icon_ = nullptr;
    const char* network_icon_ = nullptr;
    bool network_busy_status_ = false;
    char status_before_network_[64] = {};
    bool muted_ = false;
    esp_timer_handle_t notification_timer_ = nullptr;
    std::chrono::system_clock::time_point last_status_update_time_{};
};
