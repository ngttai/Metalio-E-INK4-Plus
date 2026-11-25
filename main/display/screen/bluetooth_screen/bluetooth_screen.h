#pragma once

#include "lvgl.h"

// External Bluetooth audio module control page, talks to the BT chip via SimpleUart.
class BluetoothScreen {
public:
    /** @brief Build the Bluetooth page widgets into parent */
    static void BuildInto(lv_obj_t* parent);
    /** @brief Reset the Bluetooth page UI state */
    static void ResetUi();
    /** @brief Start polling or refresh when the tab/page is activated */
    static void OnActivated();
    /** @brief Stop polling when the tab/page is deactivated */
    static void OnDeactivated();
    /** @brief Close the name dialog, keyboard or device management page level by level; returns true if handled */
    static bool DismissOverlay();
    /** @brief Apply mode 1 by default at boot, for when the UART is initialized but the UI has not started. */
    static void ApplyDefaultMode();
};
