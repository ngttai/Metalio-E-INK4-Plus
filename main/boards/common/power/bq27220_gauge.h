#ifndef BQ27220_GAUGE_H
#define BQ27220_GAUGE_H

#include "power_i2c.h"

#include <cstdint>
#include <atomic>
#include <mutex>

// BQ27220 fuel gauge: singleton wrapper, use directly via GetInstance() after board init.
// Begin() checks address ACK; returns false if the device is not attached. GetBatteryLevel() estimates from the voltage curve + one-way stepping.
class Bq27220Gauge {
public:
    static constexpr uint8_t kDefaultAddr = 0x55;

    static Bq27220Gauge& GetInstance() {
        static Bq27220Gauge instance;
        return instance;
    }

    /**
     * @brief Attach to an existing legacy I2C bus; returns true directly if called again when already ready
     * @note Returns false on probe NACK; GetBatteryLevel throttles self-healing retries
     */
    bool Begin(const power_i2c_t* bus, uint8_t addr = kDefaultAddr);

    /** @brief Whether probing succeeded */
    bool IsReady() const { return ready_; }

    /** @brief Read battery voltage, in mV */
    bool ReadVoltageMv(uint16_t& mv);
    /** @brief Read battery current, in mA, positive means charging */
    bool ReadCurrentMa(int16_t& current_ma);
    bool GetVoltageMv(uint16_t& mv) { return ReadVoltageMv(mv); }

    /**
     * @brief Battery level and charge/discharge state (aligned with Board::GetBatteryLevel)
     * @param level 0..100, 5% steps; 100% allowed only after >=4.30V for 30s continuously
     * @param charging current > +5mA and level < 100
     * @param discharging current < -5mA
     * @return false within 3s after boot or reset, or on read failure
     */
    bool GetBatteryLevel(int& level, bool& charging, bool& discharging);
    /** @brief Return the latest background sample result without waiting for I2C or the sample lock; returns false when not ready. */
    bool GetCachedBatteryLevel(int& level, bool& charging, bool& discharging) const;

    /** @brief Convert instantaneous level by charge/discharge state, without filtering, stepping or full confirmation */
    static float VoltageToPercent(uint16_t mv, bool charging);

    /** @brief Clear the displayed level, wait 3s, then resample, calibrate and resume stepping */
    void ResetFilter();

private:
    Bq27220Gauge() = default;
    Bq27220Gauge(const Bq27220Gauge&) = delete;
    Bq27220Gauge& operator=(const Bq27220Gauge&) = delete;

    bool ReadU16(uint8_t reg, uint16_t* out);
    float FilterPush(float sample);
    int ApplyMonoStep(int target_pct, bool charging);

    static constexpr int kFilterSize = 60;
    static constexpr int kSocStepPct = 5;
    static constexpr int64_t kStartupDelayUs = 3LL * 1000 * 1000;
    static constexpr int64_t kSamplePeriodUs = 1000LL * 1000;
    static constexpr int64_t kSocStepUs = 30LL * 1000 * 1000;
    static constexpr int64_t kFullHoldUs = 30LL * 1000 * 1000;
    static constexpr uint16_t kFullConfirmMv = 4300; // Displayed full; charge cutoff see CX25601N VREG
    static constexpr uint16_t kFullExitMv = 4280;

    power_i2c_t bus_{};
    bool        bus_valid_ = false;
    uint8_t     addr_ = kDefaultAddr;
    bool        ready_ = false;

    int consecutive_err_ = 0;
    int retry_counter_ = 0;

    float filter_buf_[kFilterSize] = {0};
    int   filter_idx_ = 0;
    int   filter_count_ = 0;
    float filter_sum_ = 0.0f;
    bool  filter_primed_ = false;

    int     displayed_soc_ = -1;
    std::atomic<uint32_t> battery_snapshot_{0}; // Atomic snapshot of valid bit, level and charge/discharge state
    std::mutex soc_mutex_; // Serializes display sampling and standby reset
    int64_t last_sample_us_ = 0;
    int64_t last_filter_us_ = 0;
    int64_t sample_ready_at_us_ = kStartupDelayUs;
    int64_t last_soc_step_us_ = 0;
    int64_t full_above_since_us_ = 0;
    bool full_confirmed_ = false; // Full-charge hysteresis state, revalidated with new voltage after wake
    int     last_charge_dir_ = 0;
};

#ifdef __cplusplus
extern "C" {
#endif

/** @brief For the CX25601N VREG task: battery voltage in mV */
signed int battery_get_bat_voltage(void);
/** @brief For the CX25601N VREG task: current in 0.1uA scale (1mA->10000) */
signed int battery_get_bat_current(void);

#ifdef __cplusplus
}
#endif

#endif // BQ27220_GAUGE_H
