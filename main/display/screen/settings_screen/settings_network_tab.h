#pragma once

#include "lvgl.h"

// Settings -> Network:
// - WiFi / 4G connection switch (reboots after switching)
// - Shown only when currently on WiFi: WiFi switch and enter provisioning mode
// - Shown only when currently on 4G: internal SIM / external SIM switch
void SettingsNetworkTab_Build(lv_obj_t* page);
void SettingsNetworkTab_Reset();

// Used by the settings shell logs
const char* SettingsNetworkTab_CurrentName();

// Only reads the current network mode, does not access NVS.
bool SettingsNetworkTab_IsWifi();
