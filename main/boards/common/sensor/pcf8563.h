#ifndef PCF8563_H
#define PCF8563_H

#include "power_i2c.h"

#include <cstddef>
#include <ctime>
#include <cstdint>

/**
 * @brief NXP PCF8563 / BM8563 RTC singleton, address 0x51
 * @note After board-level Begin(bus): ApplyRtcToSystem / SyncSystemToRtc do bidirectional system time sync
 */
class Pcf8563 {
public:
    static constexpr uint8_t kDefaultAddr = 0x51;

    static Pcf8563& GetInstance() {
        static Pcf8563 instance;
        return instance;
    }

    /**
     * @brief Attach to an existing legacy I2C bus; returns false if probe fails
     */
    bool Begin(const power_i2c_t* bus, uint8_t addr = kDefaultAddr);
    bool IsReady() const { return ready_; }

    /**
     * @brief Read calendar
     * @param valid If non-null: false means VL is set (time may be unreliable)
     */
    bool GetTime(struct tm& out, bool* valid = nullptr);
    bool SetTime(const struct tm& in);

    /** @brief Chip time -> settimeofday */
    bool ApplyRtcToSystem();
    /** @brief localtime(now) -> chip */
    bool SyncSystemToRtc();

    /**
     * @brief Clear AF/TF (alarm/timer interrupt flags) in Control_status_2
     * @note INT is open-drain active-low; inverted by a MOSFET on the board, so a GPIO4 rising edge indicates an event
     */
    bool ClearIrqFlags();

private:
    Pcf8563() = default;
    Pcf8563(const Pcf8563&) = delete;
    Pcf8563& operator=(const Pcf8563&) = delete;

    bool WriteRegs(uint8_t reg, const uint8_t* data, size_t len);
    bool ReadRegs(uint8_t reg, uint8_t* data, size_t len);

    static uint8_t DecToBcd(uint8_t v);
    static uint8_t BcdToDec(uint8_t v);

    power_i2c_t bus_{};
    bool        bus_valid_ = false;
    bool        ready_ = false;
    uint8_t     addr_ = kDefaultAddr;
};

#endif // PCF8563_H
