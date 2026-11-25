#pragma once

#include "lvgl.h"

// Transfer page: App inbox, hotspot file page, emulated USB drive.
class CloudScreen {
public:
    /** @brief Create cloud transfer page */
    static lv_obj_t* Create();
    /** @brief Stop current transfer and hide progress UI; callable from multiple threads */
    static void StopTransfer();
    /** @brief Turn off the AP hotspot before power key enters standby; transfer page remains */
    static void ParkApForStandby();
    /** @brief After leaving standby, reopen the hotspot if still on the AP transfer page */
    static void ReloadApAfterStandby();
};
