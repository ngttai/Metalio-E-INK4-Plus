#pragma once

#include "lvgl.h"

/** @brief Build Settings -> Log page (switch + upload entry) */
void SettingsLogTab_Build(lv_obj_t* page);
/** @brief Reset the Log page; if uploading, abort and tear down the full-screen progress */
void SettingsLogTab_Reset();
