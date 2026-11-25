#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdlib>

namespace HbtrGestureButtons {
constexpr uint8_t kStandbyKey = 3; // Fixed standby key, not part of page-turn learning
constexpr uint8_t kInvalid = 0xff; // No complete key event

/** @brief Check for HBTR002-X and HBTR003-X standby and trajectory input reports */
inline bool IsButtonReport(uint8_t id, uint8_t type) {
    return type == 1 && (id == 1 || id == 2);
}

class Decoder {
public:
    /** @brief Clear unfinished trajectory on disconnect, device switch or input cancel */
    void Reset() { touching_ = standby_down_ = false; }

    /** @brief Convert a complete trajectory or standby press into a single event, other frames return kInvalid */
    uint8_t Decode(uint8_t id, const uint8_t* data, size_t size) {
        if (!data) return kInvalid;
        if (id == 1 && size == 2) {
            if (data[0] == 0 && data[1] == 0) standby_down_ = false;
            else if (data[0] == 0 && data[1] == 0x10 && !standby_down_) {
                standby_down_ = true;
                return kStandbyKey;
            }
            return kInvalid;
        }
        if (id != 2) return kInvalid;
        if (size != 4 || (data[0] != 0 && data[0] != 2 && data[0] != 7)) {
            touching_ = false;
            return kInvalid;
        }
        const int x = data[1] | ((data[2] & 0x0f) << 8);
        const int y = (data[2] >> 4) | (data[3] << 4);
        if (data[0] == 7) {
            if (!touching_) { start_x_ = x; start_y_ = y; }
            touching_ = true;
            return kInvalid;
        }
        if (!touching_) return kInvalid;
        touching_ = false;
        const int dx = x - start_x_;
        const int dy = y - start_y_;
        // Only a complete horizontal trajectory produces an event; minor jitter and vertical movement are ignored.
        if (std::abs(dx) < 100 || std::abs(dy) > std::abs(dx)) return kInvalid;
        return dx > 0 ? 1 : 2;
    }

private:
    bool touching_ = false; // Current trajectory still in contact phase
    bool standby_down_ = false; // Standby report pressed state
    int start_x_ = 0; // Trajectory start X coordinate
    int start_y_ = 0; // Trajectory start Y coordinate
};
} // namespace HbtrGestureButtons
