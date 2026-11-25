#pragma once

#include "lvgl.h"

// Settings -> Test -> Battery test: live diagnostics of fuel gauge / charger chip.
class SettingsTestBatteryScreen {
public:
    /** @brief Create the battery test page */
    static lv_obj_t* Create();
};

/** @brief Enter standby: stop the battery polling timer */
void SettingsTestBatteryScreen_PauseForStandby();
/** @brief Exit standby: resume battery polling */
void SettingsTestBatteryScreen_ResumeFromStandby();
