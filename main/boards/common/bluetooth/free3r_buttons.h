#pragma once

#include <cstddef>
#include <cstdint>

namespace Free3RButtons {
constexpr uint8_t kStandbyKey = 3; // Fixed standby key, not part of page-turn key learning
constexpr uint8_t kInvalid = 0xff; // Unsupported or not yet mapped report

/** @brief Check for a captured Free3-R key input report */
inline bool IsButtonReport(uint8_t id, uint8_t type) {
    return id == 3 && type == 1;
}

/** @brief Decode Free3-R short press state; 1/2 are previous and next page, 3 is standby, 0 is release */
inline uint8_t Decode(const uint8_t* data, size_t size) {
    if (!data || size != 3 || data[1] || data[2]) return kInvalid;
    switch (data[0]) {
        case 0: return 0;
        case 2: return 1;
        case 1: return 2;
        case 8: return kStandbyKey;
        default: return kInvalid;
    }
}
} // namespace Free3RButtons
