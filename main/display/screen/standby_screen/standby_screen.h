#pragma once

#include "lvgl.h"

// Standby overlay: stacked over the current page without destroying the underlying page.
class StandbyScreen {
public:
    /** @brief Create the standby page root object (for the navigation factory) */
    static lv_obj_t* Create();

    /** @brief Overlay a full-screen standby page on the current active screen; must be called on the LVGL thread */
    static void Show();

    /** @brief Close the standby overlay and restore the page shown before entering */
    static void Dismiss();

    /** @brief Whether the overlay is shown */
    static bool IsActive();

    /** @brief Overlay closed but the wakeup target frame has not finished its physical refresh */
    static bool IsResuming();

    /** @brief Check the wakeup target frame on the UI tick; resume foreground work once displayed, without blocking the UI */
    static void PollResume();

    /** @brief Get the total standby UI time since boot, including the current standby and the wakeup target frame refresh; call only on the UI thread */
    static uint64_t TotalDurationMs();
    // Requests survive a blocking panel refresh; LP restores hardware before FinishWake.
    static void RequestWake(bool assistant = false);
    static bool HasWakeRequest();
    static void FinishWake(); // LVGL context, after SD/hardware restore

    /** @brief Whether standby content is ready (classic page: at least one flush done; wallpaper: decode ready) */
    static bool IsPaintReady();

    /** @brief Called when the last LVGL flush chunk completes (for the epdiy flush_cb) */
    static void NotifyFlushCompleted();

    /** @brief Push the white frozen frame once the standby UI is ready; returns true on success */
    static bool EnterEpdSleep();

    /** @brief Restore EPD flush before exiting standby; no-op if not frozen */
    static void ExitEpdSleep();

    /** @brief BOOT short press: ignored during standby, does not exit the overlay */
    static bool HandleBootClick();

    /** @brief BOOT long press: after the full duration remove the overlay and open Baiwen */
    static bool HandleBootLongPress();

    /** @brief Ensure today's weather cache exists; fill asynchronously if missing */
    static void EnsureWeatherCached();
};
