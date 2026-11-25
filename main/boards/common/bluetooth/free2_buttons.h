#pragma once

#include <cstddef>
#include <cstdint>

namespace Free2Buttons {
constexpr uint8_t kInputReport = 1; // Input report type of HID Report Reference
constexpr uint8_t kClickReportId = 1; // Single-byte direction command, each notify is one short press
constexpr uint8_t kInvalid = 0xff; // Unsupported report

/** @brief Check for a verified Free 2 key input report, compatible with different devices' report IDs */
inline bool IsButtonReport(uint8_t id, uint8_t type) {
    return type == kInputReport && (id == kClickReportId || id == 3 || id == 4);
}

/** @brief Decode a direction command or 3-byte state; 0 is release, 1/2 are keys, other reports return kInvalid */
inline uint8_t Decode(uint8_t report_id, const uint8_t* data, size_t size) {
    if (!data) return kInvalid;
    if (report_id == kClickReportId)
        return size == 1 && (data[0] == 1 || data[0] == 2) ? data[0] : kInvalid;
    if (!IsButtonReport(report_id, kInputReport) || size != 3 || data[1] || data[2] || data[0] > 2) return kInvalid;
    return data[0];
}

} // namespace Free2Buttons
