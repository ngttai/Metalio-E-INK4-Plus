#pragma once

#include "epd_board.h"

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <stdbool.h>
#include <esp_err.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Metalio E-Ink4-Plus board definition (parallel ED047TC2) */
extern const EpdBoardDefinition epd_board_metalio_eink4_plus;

/**
 * @brief Whether the most recent TPS65185 poweron succeeded
 */
bool epd_board_metalio_eink4_plus_tps_ok(void);

/**
 * @brief Whether the TCA9555 has been probed and configured successfully
 */
bool epd_board_metalio_eink4_plus_ioexp_ok(void);

/**
 * @brief Pulse FT6336U RST (TCA P12): low for ≥5ms, then high and wait 300ms
 */
void epd_board_metalio_eink4_plus_tp_reset(void);

/**
 * @brief Lease the shared reset pin and confirm power and reset are released, without rewriting expander outputs
 * @note On success, release must be called from the same task; touch reset is blocked meanwhile.
 */
esp_err_t epd_board_metalio_eink4_plus_camera_acquire(uint32_t timeout_ms);
/** @brief Release the shared reset pin lease held by the current task. */
void epd_board_metalio_eink4_plus_camera_release(void);

/**
 * @brief Vibration motor output (TCA P0.3), active high; latched on the same port as the TPS control pins
 * @param on true on, false off
 */
void epd_board_metalio_eink4_plus_motor_set(bool on);

/**
 * @brief Power amplifier enable (TCA P0.4=PA_EN), active high; latched on the same port as the TPS control pins
 * @param on true on, false off
 * @return ESP_OK on success; the corresponding error if enabled during reset or on write failure
 */
esp_err_t epd_board_metalio_eink4_plus_pa_set(bool on);
/** @brief Discharge the motor after pulling the P14 shared power low, then restore power; caller must block standby. */
esp_err_t epd_board_metalio_eink4_plus_bt_power_reset(void);

/**
 * @brief Analog switch (ESP GPIO36=ANA_SW); low while virtual USB drive is active, high after it is closed
 * @param high true sets high, false sets low
 */
void epd_board_metalio_eink4_plus_ana_sw_set(bool high);

/**
 * @brief Turn off P5 camera/panel power on sleep, keep P14 shared power
 * @return ESP_OK on success; on failure some rails may already be off and the caller must restore them
 */
esp_err_t epd_board_metalio_eink4_plus_sleep_cut_rails(void);

/**
 * @brief Restore P5 before leaving standby or drawing the shutdown screen, keep P14 state
 * @return ESP_OK on success, the corresponding error on failure
 */
esp_err_t epd_board_metalio_eink4_plus_sleep_restore_rails(void);

/**
 * @brief Read the input level of a TCA expander pin (0..15; port=io>>3, bit=io&7)
 * @param io Expander pin number (e.g. EPD_IO_VOL_UP)
 * @return true for high level; keeps the last successful value (default high) if TCA is not ready or the read fails
 */
bool epd_board_metalio_eink4_plus_ioexp_get_level(int io);

/**
 * @brief Read a whole TCA input port (returns false on failure, *out unchanged)
 */
bool epd_board_metalio_eink4_plus_ioexp_read_port(int port, uint8_t* out);

/**
 * @brief Wait for TCA INT (GPIO2 falling edge); reading the input port clears the interrupt
 * @param timeout_ms Timeout in ms, 0 means do not wait
 * @return true if the interrupt arrived
 */
bool epd_board_metalio_eink4_plus_ioexp_irq_wait(uint32_t timeout_ms);

/**
 * @brief Subscribe to GPIO2 falling edge (shared with TCA/SC7A20H INT); ISR calls TaskNotifyGive
 * @param task Task receiving the notification; pass NULL to unsubscribe
 */
void epd_board_metalio_eink4_plus_gpio2_irq_subscribe(TaskHandle_t task);

/**
 * @brief Put TPS65185 into SLEEP per datasheet: PWRUP/VCOM↓ → WAKEUP↓ → wait ≥100ms
 * @note Call before deep sleep; after SLEEP, I2C is unavailable and registers are reset
 * @return ESP_OK on success; on failure, do not proceed with further sleep steps
 */
esp_err_t epd_board_metalio_eink4_plus_tps_enter_sleep(void);

/**
 * @brief Before sleep: release the LCD peripheral and drive all panel parallel bus pins low
 * @note D0..D7/XCL/XLE/XOE/XSTL/SPV/CKV/MODE/BORDER
 */
void epd_board_metalio_eink4_plus_bus_hold_low(void);

/**
 * @brief At startup, clear leftover handshake DMA and GPIO interrupt state once and release panel bus hold
 */
void epd_board_metalio_eink4_plus_boot_release_holds(void);

/**
 * @brief Before sleep: gpio_hold_en keeps bus pins low (deep/light sleep)
 */
void epd_board_metalio_eink4_plus_bus_latch_for_sleep(void);

/**
 * @brief After light sleep wake: release hold and re-run epd_lcd_init
 */
void epd_board_metalio_eink4_plus_bus_restore(void);

/**
 * @brief Before sleep: set all of Port0/Port1 to output; TPS control pins low; volume/power pins driven idle high; P17 later switched to input for wakeup
 * @return ESP_OK on success, the corresponding error on failure; on failure, restore first and do not continue configuring wakeup
 */
esp_err_t epd_board_metalio_eink4_plus_ioexp_mask_for_sleep(void);

/**
 * @brief Configure the power key input, clear the direction-change interrupt and confirm the power key is released
 * @return true if configuration and sampling succeeded and the power key is released
 */
bool epd_board_metalio_eink4_plus_ioexp_enable_power_wake_pin(void);

/**
 * @brief After light sleep wake: restore default Port0/Port1 input/output (volume keys, etc.)
 * @return ESP_OK if configuration and port read succeed, the corresponding error on failure
 */
esp_err_t epd_board_metalio_eink4_plus_ioexp_restore_keys(void);

/**
 * @brief Send a shutdown pulse to the power on/off chip: IO_P13 high/low for PWR_PULSE_INTERVAL_MS each, PWR_PULSE_COUNT times
 */
void epd_board_metalio_eink4_plus_pwr_key_pulse_train(void);

#ifdef __cplusplus
}
#endif
