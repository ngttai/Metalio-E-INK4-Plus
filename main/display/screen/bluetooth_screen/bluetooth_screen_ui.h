#pragma once

#include "bluetooth_screen_priv.h"

/** @brief LV async: mode 3 set done */
void Bluetooth_async_on_mode3_set(void* user_data);
/** @brief Post clearing the device list */
void Bluetooth_post_clear_list();
/** @brief Call mode clicked */
void Bluetooth_on_call_mode_clicked(lv_event_t* e);
/** @brief LV async: mode 1 set done */
void Bluetooth_async_on_mode1_set(void* user_data);
/** @brief Show the mode 2 device management entry; when hidden, close the management page */
void Bluetooth_show_mode2_panel(bool show);
/** @brief Refresh the mode button selected state */
void Bluetooth_refresh_mode_buttons();
/** @brief Post status bar text */
void Bluetooth_post_status(const char* text);
/** @brief Reset Bluetooth module clicked */
void Bluetooth_on_reset_bt_clicked(lv_event_t* e);
/** @brief Append a device to the list */
void Bluetooth_add_device_to_list(const char* address, const char* name);
/** @brief LV async: mode 2 set done */
void Bluetooth_async_on_mode2_set(void* user_data);
/** @brief Bluetooth reset background task */
void Bluetooth_bt_reset_task(void* param);
/** @brief Remove extra container styles */
void Bluetooth_strip_container(lv_obj_t* obj);
/** @brief Update the status label text */
void Bluetooth_update_status_label(const char* text);
/** @brief LV async: update the status label */
void Bluetooth_async_update_status(void* user_data);
/** @brief Scan clicked */
void Bluetooth_on_scan_clicked(lv_event_t* e);
/** @brief Get the Bluetooth page UI state */
BluetoothUiState& Bluetooth_State();
/** @brief Music mode clicked */
void Bluetooth_on_music_mode_clicked(lv_event_t* e);
/** @brief LV async: clear the list */
void Bluetooth_async_clear_list(void* user_data);
/** @brief Mode button clicked */
void Bluetooth_on_mode_btn_clicked(lv_event_t* e);
/** @brief Clear the device list UI */
void Bluetooth_clear_device_list_ui();
/** @brief LV async: append a device item */
void Bluetooth_async_add_device_item(void* user_data);
