#pragma once

#include "lvgl.h"

/** @brief WorkBuddy app: after QR authorization, long-press the screen or BOOT to record; short-tap left/right zones or hardware keys to page. */
class WorkBuddyScreen {
public:
    /**
     * @brief Create the full-page conversation UI, binding 500 ms long-press recording, zoned short-tap paging and hardware keys.
     * @return Newly created LVGL screen; lifetime managed by unified page navigation.
     */
    static lv_obj_t* Create();

    /**
     * @brief Read the listening waveform state so the display driver avoids the clock covering the recording hint.
     * @return true when the waveform is visible; callable across tasks.
     */
    static bool IsPttWaveVisible();

    /** @brief Stop recording and requests on standby, resume page interaction after wake; must be called on the LVGL thread */
    static void SetStandby(bool standby);
};
