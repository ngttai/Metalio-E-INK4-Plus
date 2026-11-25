#pragma once

#include "lvgl.h"

/** @brief Build Settings -> Bluetooth tab content */
void SettingsBluetoothTab_Build(lv_obj_t* page);
/** @brief Reset the Bluetooth tab UI state */
void SettingsBluetoothTab_Reset();
/** @brief Bluetooth tab activated (start polling/refresh) */
void SettingsBluetoothTab_OnActivated();
/** @brief Bluetooth tab deactivated (stop polling) */
void SettingsBluetoothTab_OnDeactivated();
