#pragma once

#include "lvgl.h"

// WiFi connection page: scan nearby networks, save connected networks and handle reconnect/cleanup.
class NetworkScreen {
public:
    /** @brief Create WiFi connection page */
    static lv_obj_t* Create();
    /**
     * @brief Build WIFI list and password input inside the transfer page content area
     * @note Standby suppression, keep-network and activation polling pause are managed by the outer transfer page
     */
    static void BuildTransfer(lv_obj_t* parent);
    /** @brief Close the embedded WIFI panel and release scan, connection and file services */
    static void CloseTransfer();
    /** @brief Virtual key handling; returns true if consumed */
    static bool OnVkKey(const char* key_name);
};
