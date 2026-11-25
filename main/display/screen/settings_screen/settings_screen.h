#pragma once

#include "lvgl.h"

// Settings main shell: Network / Theme / Language / Vibration / Frontlight / Conversation / Bluetooth / Test / About
class SettingsScreen {
public:
    /** @brief Create the settings main page (Network tab by default) */
    static lv_obj_t* Create();
    /** @brief Create the Settings -> Network subpage entry */
    static lv_obj_t* CreateNetwork();
    /** @brief Create the Settings -> Pager subpage entry */
    static lv_obj_t* CreatePager();
    /** @brief Create the Settings -> Bluetooth subpage entry */
    static lv_obj_t* CreateBluetooth();
    /** @brief Create the Settings -> Test subpage entry */
    static lv_obj_t* CreateTest();
    /** @brief Rebuild settings page text and layout after switching language */
    static void ReloadAfterLanguageChange();
};

/** @brief Pause live refresh of the settings page (frontlight etc.) when entering standby */
void SettingsScreen_OnEnterStandby();
/** @brief Resume live refresh of the settings page (frontlight etc.) after exiting standby */
void SettingsScreen_OnResumeFromStandby();

