#pragma once

#include "network_screen_priv.h"

/** @brief Post the connection-failed dialog */
void Network_PostShowFailure(const std::string& title, const std::string& detail);
/** @brief WiFi scan task entry */
void Network_ScanTask(void* arg);
/** @brief WiFi system event handler */
void Network_WifiEvtHandler(void* arg, esp_event_base_t base, int32_t id, void* data);
/**
 * @brief Block AppIdle (no keep-net disconnect); the standby timer still runs (Evaluate checks standby before SoftKeepNet)
 */
void Network_AcquireUiKeepNet();
/** @brief WiFi connect task entry */
void Network_ConnectTask(void* arg);
/** @brief Auto-scan once after entering the page */
void Network_ScheduleScan();
/** @brief Post the connection-success page */
void Network_PostOpenSuccess(const std::string& ssid);
/** @brief Initialize WiFi STA for the network page */
bool Network_WifiInitForScreen();
/** @brief Release the UI keep-net guard */
void Network_ReleaseUiKeepNet();
/** @brief Asynchronously open the connection-success page */
void Network_AsyncOpenSuccess(void* p);
/** @brief Schedule connecting to the given SSID */
void Network_ScheduleConnect(const std::string& ssid, const std::string& password);
/** @brief Tear down WiFi scan/connect resources when leaving the network page */
void Network_WifiTeardownForScreen();
/** @brief Abort background scan or connect, wait for the task to finish, and release page network resources */
void Network_StopForScreen();
/** @brief Asynchronously show the connection failure */
void Network_AsyncShowFailure(void* p);
