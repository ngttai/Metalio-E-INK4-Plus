#pragma once

#include "lvgl.h"

/** @brief Build the USB drive section of the transfer page (enable button, capacity and status hint) */
void SettingsStorageTab_Build(lv_obj_t* page);
/** @brief Reset the storage page and close the virtual USB drive UI notification */
void SettingsStorageTab_Reset();
