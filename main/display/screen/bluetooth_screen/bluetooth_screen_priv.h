#pragma once

#include "bluetooth_screen.h"

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

#include <lvgl.h>

constexpr const char* TAG = "BtScreen";
constexpr int kAddrHexLen = 12; // Address hex length

enum class BtMode : uint8_t {
    kNone = 0, // Not selected
    kMode1, // Mode 1
    kMode2, // Mode 2
    kMode3, // Mode 3
    kMode5 = 5, // Bluetooth keyboard and voice
};

constexpr BtMode kBluetoothModes[] = {BtMode::kMode1, BtMode::kMode2, BtMode::kMode3, BtMode::kMode5}; // UI mode order
constexpr int kBluetoothModeCount = sizeof(kBluetoothModes) / sizeof(kBluetoothModes[0]); // Number of modes

enum class ConnState : uint8_t {
    kIdle, // Idle
    kScanning, // Scanning
    kConnecting, // Connecting
    kConnected, // Connected
};

struct BtDevice {
    char address[kAddrHexLen + 1]; // Device address
    char name[64]; // Device name
};

struct BluetoothUiState {
    lv_obj_t* root = nullptr; // Root container
    lv_obj_t* status_label = nullptr; // Status text
    lv_obj_t* name_label = nullptr; // Classic Bluetooth name
    lv_obj_t* current_mode_label = nullptr; // Current mode description
    lv_obj_t* version_label = nullptr; // Bluetooth firmware version
    lv_obj_t* version_hint_label = nullptr; // Firmware refresh hint.
    lv_obj_t* check_version_btn = nullptr; // Firmware version refresh row
    lv_obj_t* mode_btns[kBluetoothModeCount] = {}; // Mode buttons
    lv_obj_t* mode_description_label = nullptr; // Description of the currently selected mode
    lv_obj_t* mode2_entry = nullptr; // Bluetooth device management entry.
    lv_obj_t* mode2_panel = nullptr; // Mode 2 panel
    lv_obj_t* hid_panel = nullptr; // Mode 5 HID test entry
    lv_obj_t* scan_btn = nullptr; // Scan button
    lv_obj_t* device_list = nullptr; // Device list
    lv_obj_t* music_btn = nullptr; // Music mode button
    lv_obj_t* call_btn = nullptr; // Call mode button
};

extern std::atomic<bool> Bluetooth_mode_cmd_busy; // Mode command busy
/** @brief Get the Bluetooth page UI state */
BluetoothUiState& Bluetooth_State();
extern std::atomic<BtMode> Bluetooth_active_mode; // Current mode
extern std::atomic<ConnState> Bluetooth_conn_state; // Connection state
extern std::mutex Bluetooth_rx_mutex; // Protects the receive buffer and scan results, not UART transmit or hardware operations
extern std::string Bluetooth_rx_buffer; // UART receive buffer
extern std::vector<BtDevice> Bluetooth_devices; // Discovered devices
extern std::atomic<bool> Bluetooth_screen_active; // Page active state shared by the UI and UART tasks

struct AsyncStatusMsg {
    char text[128]; // Status text
};

struct AsyncAddDeviceMsg {
    char address[kAddrHexLen + 1]; // Device address
    char name[64]; // Device name
};

struct ModeCmdArgs {
    BtMode mode; // Target mode
};

/** @brief Update the status label text */
void Bluetooth_update_status_label(const char* text);
/** @brief Post status bar text */
void Bluetooth_post_status(const char* text);
/** @brief Post the Bluetooth version number to the UI thread */
void Bluetooth_post_version(const char* version);
/** @brief Post the module name to the UI thread */
void Bluetooth_post_name(const char* name);
/** @brief Refresh the mode button selected state */
void Bluetooth_refresh_mode_buttons();
/** @brief Show the mode 2 device management entry; when hidden, close the management page */
void Bluetooth_show_mode2_panel(bool show);
/** @brief Append a device to the list */
void Bluetooth_add_device_to_list(const char* address, const char* name);
/** @brief Post clearing the device list */
void Bluetooth_post_clear_list();
/** @brief Send the mode switch command */
void Bluetooth_send_mode_command(BtMode mode);
/** @brief Restore panel visibility according to the current mode */
void Bluetooth_restore_mode_ui();
/** @brief Reset the Bluetooth page UI state */
void Bluetooth_reset_ui_state();
/** @brief Create an action button */
lv_obj_t* Bluetooth_make_action_button(lv_obj_t* parent, const char* label, lv_event_cb_t cb);
/** @brief Create a mode switch button */
lv_obj_t* Bluetooth_make_mode_button(lv_obj_t* parent, const char* label, int idx);
