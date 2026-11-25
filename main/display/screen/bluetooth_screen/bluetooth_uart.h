#pragma once

#include "bluetooth_screen_priv.h"

/** @brief Parse a scanned device line (address + name) */
bool Bluetooth_parse_bt_device_line(const std::string& line, char* address, size_t addr_sz, char* name,
                                    size_t name_sz);
/** @brief Send the mode switch AT/command */
void Bluetooth_send_mode_command(BtMode mode);
/** @brief Send a mode command blocking, used for restore after reset; caller holds the command busy flag */
void Bluetooth_apply_mode_commands(BtMode mode);
/** @brief Update the amplifier requirement of the mode; mode 3 is held across pages */
void Bluetooth_set_mode_audio_power(BtMode mode);
/** @brief Leaving the page releases only non-mode-3 audio requirements */
void Bluetooth_release_page_audio_power();
/** @brief Query the Bluetooth firmware version; returns true if the command was sent */
bool Bluetooth_query_version();
/** @brief Send a preset HID command; returns true if the UART send succeeded */
bool Bluetooth_send_hid_shortcut(const char* shortcut);
/** @brief Query the classic Bluetooth name */
bool Bluetooth_query_name();
/** @brief Validate name length and control characters */
bool Bluetooth_is_valid_name(const char* name);
/** @brief Change the classic Bluetooth name and restore the current mode; accepts names of 1-63 bytes */
bool Bluetooth_rename(const char* name);
/** @brief UART receive callback */
void Bluetooth_on_uart_data(const std::vector<uint8_t>& data);
/** @brief Reset the Bluetooth page UI state */
void Bluetooth_reset_ui_state();
/** @brief Create an action button */
lv_obj_t* Bluetooth_make_action_button(lv_obj_t* parent, const char* label, lv_event_cb_t cb);
/** @brief Whether it is a hexadecimal character */
bool Bluetooth_is_hex_char(char c);
/** @brief Music mode switch background task */
void Bluetooth_music_mode_task(void* param);
/** @brief Handle one line of UART response */
void Bluetooth_handle_response_line(const std::string& raw_line);
/** @brief Restore panel visibility according to the current mode */
void Bluetooth_restore_mode_ui();
/** @brief Call mode switch background task */
void Bluetooth_call_mode_task(void* param);
/** @brief Create a mode switch button */
lv_obj_t* Bluetooth_make_mode_button(lv_obj_t* parent, const char* label, int idx);
/** @brief Trim leading and trailing whitespace */
void Bluetooth_trim_line(std::string& line);
/** @brief Generic mode command background task */
void Bluetooth_mode_cmd_task(void* param);
