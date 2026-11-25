#pragma once

#include <cstdint>
#include <vector>

struct PanelVcomState {
    int vcom_mv; // Negative millivolt value last confirmed by the Bluetooth chip, 0 means no valid record read yet
    uint32_t revision; // Version of the most recent operation result
    bool busy; // Read or write in progress
    bool ok; // Whether the most recent local Bluetooth chip operation succeeded
    char code[32]; // Stable result code containing no user data
};

/** @brief Start the USB factory test service and read the Bluetooth chip calibration record */
void PanelVcomInit();
/** @brief Receive Bluetooth chip UART data, called by the continuously running UART observer */
void PanelVcomOnUartData(const std::vector<uint8_t>& data);
/** @brief Get a calibration state snapshot for UI polling */
PanelVcomState PanelVcomGetState();

/** @brief Asynchronously query the Bluetooth chip calibration record; returns false when busy or not ready */
bool PanelVcomRequestRead();
