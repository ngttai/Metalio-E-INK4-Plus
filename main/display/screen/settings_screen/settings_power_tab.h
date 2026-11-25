#pragma once

#include "lvgl.h"

/** @brief Build Settings -> Power page (idle downclock / keep network / light-sleep standby / auto power-off) */
void SettingsPowerTab_Build(lv_obj_t* page);
/** @brief Reset the Power page UI pointers */
void SettingsPowerTab_Reset();
