#pragma once

#include "lvgl.h"

/** @brief Build Settings -> Screen page refresh mode, black depth and frontlight options */
void SettingsFrontlightTab_Build(lv_obj_t* page);
/** @brief Reset the screen settings page UI pointers */
void SettingsFrontlightTab_Reset();
/** @brief Sync the screen refresh and frontlight config widgets */
void SettingsFrontlightTab_Refresh();
