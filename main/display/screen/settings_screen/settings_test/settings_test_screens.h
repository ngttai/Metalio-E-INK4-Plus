#pragma once

#include "lvgl.h"

class SettingsTestAutoScreen {
public:
    static lv_obj_t* Create();
};

class SettingsTestAgingScreen {
public:
    /** @brief Read the resume state on the internal-RAM-stack startup task; returns whether aging must be resumed */
    static bool LoadBootState();
    /** @brief Create the aging page after reboot and restore the navigation hierarchy back to test settings */
    static lv_obj_t* CreateBootResume();
    static bool IsActive();
    static lv_obj_t* Create();
};
