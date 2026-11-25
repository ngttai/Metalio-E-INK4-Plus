#pragma once

#include <lvgl.h>

/** @brief Build the pager page in system settings */
void SettingsPagerTab_Build(lv_obj_t* page);
/** @brief Release the pager page UI references, keeping the established BLE connection */
void SettingsPagerTab_Reset();
