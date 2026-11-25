#pragma once

#include <cstddef>
#include <cstdint>

namespace Smart1EButtons {
constexpr uint8_t kClickReportId = 1; // Each single-byte notify is one short press
constexpr uint8_t kStandbyKey = 3; // Fixed standby key, not part of page-turn learning
constexpr uint8_t kInvalid = 0xff; // Unmapped report

/** @brief Check for a Smart 1-E key input report */
inline bool IsButtonReport(uint8_t id, uint8_t type) {
    return id == kClickReportId && type == 1;
}

/** @brief Decode Smart 1-E direction and standby commands, return a normalized key number */
inline uint8_t Decode(const uint8_t* data, size_t size) {
    if (!data || size != 1) return kInvalid;
    switch (data[0]) {
        case 1: return 1;
        case 2: return 2;
        case 6: return kStandbyKey;
        default: return kInvalid;
    }
}
} // namespace Smart1EButtons
