#pragma once

enum class ScreenWifiSwitchState {
    kIdle, // No toggle task currently
    kSwitching, // Toggle task running
    kFailed, // Last toggle operation failed
};

/** @brief Query the Wi-Fi toggle task state shared by the settings page and quick panel */
ScreenWifiSwitchState ScreenWifiGetSwitchState();
/** @brief Asynchronously toggle and save the switch state in Wi-Fi mode; repeated taps are ignored until the task finishes */
void ScreenWifiToggle();
