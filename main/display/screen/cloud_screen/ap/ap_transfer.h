#pragma once

/** Transfer network and file page address, for transfer page display and QR code generation */
struct ApTransferInfo {
    char ssid[33]; // Hotspot name or connected WIFI name
    char url[48];  // Browser file page
    bool ok;       // Transfer network and web service are ready
    const char* fail; // Failure reason; empty on success
};

/**
 * @brief Start an open (passwordless) hotspot and serve a whole-card file page
 * @note Supports choosing a directory or auto-categorized upload; ApTransferStop restores STA when leaving the transfer page
 */
bool ApTransferStart(ApTransferInfo* info);
/** @brief Start file service on an already-connected STA; radio is managed by the caller */
bool WifiTransferStart(ApTransferInfo* info);
/**
 * @brief Stop the file service and release hotspot resources held by this module
 * @param resume_sta true restores the STA from before entry; pass false when switching to USB drive, keeping the radio off
 */
void ApTransferStop(bool resume_sta = true);
/** @brief Non-blocking request to stop receiving and writing; when standby is true also block hotspot start; actual teardown is done by Stop in background */
void ApTransferRequestStop(bool standby = false);
/** @brief Allow opening the hotspot again after leaving standby */
void ApTransferAllowStart();

/** @brief Upload storage hit an I/O fault and teardown has finished; reboot prompt needed */
bool ApTransferNeedsStorageRestart();
