/*
 * Low-power hardware primitives (PA / WiFi / CPU / light sleep / hard power-off).
 * Hardware actions only; scenario composition is decided by PowerPolicy, which calls these. Metalio board implementation.
 */
#pragma once

#include <esp_err.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Initialize S31 light-sleep calibration dependencies; call once at startup, keeps watchdog protection. */
esp_err_t power_hw_sleep_init(void);
/** Log reset reason and retained sleep checkpoint before peripheral initialization. */
void power_hw_log_sleep_reset(void);
/** Replay the previous-boot diagnostic after USB enumeration; call from policy tick. */
void power_hw_report_sleep_reset(void);

/** Restore 4G on demand after leaving real standby; timer wakeup only restores power, does not start network search. */
void power_hw_cellular_resume(void);

/**
 * @brief Switch the PA (power amplifier) on/off
 * @param on true to enable, false to disable
 * @return ESP_OK on success
 */
esp_err_t power_hw_pa_set(bool on);
/** @brief Bluetooth shared-power reset: discharge through the motor while unpowered, then restore power; caller must stay awake. */
esp_err_t power_hw_bt_power_reset(void);

/**
 * @brief Network power policy flag; standby keeps P14 shared supply on.
 * @note Power-on policy may request async 4G recovery; false does not switch P14 directly (shared with Bluetooth/PA).
 */
esp_err_t power_hw_main_rail_set(bool on);

/**
 * @brief Whether MAIN_PWR is in the policy-recognized powered state
 */
bool power_hw_main_rail_is_on(void);

/**
 * @brief Standby light sleep: pause radio (keep netif)
 * @return ESP_OK on success
 */
esp_err_t power_hw_wifi_stop(void);

/**
 * @brief Exit standby: resume radio
 * @return ESP_OK on success
 */
esp_err_t power_hw_wifi_start(void);

/**
 * @brief Lock CPU frequency (MHz) and disable automatic light sleep
 * @param mhz Target frequency; buffered during the refresh full-speed guard, latest request applied on release
 * @return ESP_OK on success; ESP_ERR_NOT_SUPPORTED when CONFIG_PM_ENABLE is off
 */
esp_err_t power_hw_cpu_freq_set(int mhz);

/**
 * @brief Start the hard power-off task (PA off/hold rails -> power-off image -> Deep Sleep -> settle -> park panel pins -> PWR_KEY)
 * @note Idempotent; shared by POWER long press and policy timeout; internally holds MAIN_PWR and does not resend BT
 */
void power_hw_begin_power_off(void);

/**
 * @brief Block in light sleep once; wake only via P17->GPIO2 (EXT1), plus timer wakeup when max_sleep_us>0
 * @param max_sleep_us Max sleep time in microseconds; 0 means EXT1 wakeup only
 * @note Before sleep, mask extra TCA INT sources and release accelerometer INT; after wake latch_get is available; on success peripherals stay parked and must be restored before exit or power-off
 * @return ESP_OK or a wakeup-related error
 */
esp_err_t power_hw_light_sleep_once(uint64_t max_sleep_us);

/** @brief Unmount SD after access drains and latch its pins low; repeated calls are harmless. */
esp_err_t power_hw_sd_park(void);
/** @brief Restore SD and UART put to sleep; logging resumes after exiting standby. */
esp_err_t power_hw_sd_restore(void);

/** @brief After the standby screen completes, sleep the display and bus, turn off P5 and keep P14; retryable. */
esp_err_t power_hw_standby_rails_park(void);
/** @brief Restore peripheral power turned off for standby, notify drivers and restore the display bus; no-op if not parked. */
esp_err_t power_hw_standby_rails_restore(void);

/**
 * @brief Get the key latch captured at the moment of the last light-sleep return
 * @param boot_low If non-null, written false (parameter kept for 397 compatibility)
 * @param power_low If non-null, written whether P17 was low (pressed) at wakeup
 */
void power_hw_gpio_wake_latch_get(bool* boot_low, bool* power_low);

#ifdef __cplusplus
}

/** @brief Keep default full speed during scan and recovery; restore the latest policy frequency when leaving scope. */
class PowerHwCpuFreqHold {
public:
    PowerHwCpuFreqHold();
    ~PowerHwCpuFreqHold();
    PowerHwCpuFreqHold(const PowerHwCpuFreqHold&) = delete;
    PowerHwCpuFreqHold& operator=(const PowerHwCpuFreqHold&) = delete;
};
#endif
