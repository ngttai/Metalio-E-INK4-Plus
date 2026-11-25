/**
 * @brief CX25601N charger IC (I2C) driver interface
 */
#pragma once

#include "power_i2c.h"

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

#define CX25601N_I2C_ADDR           0x6B // 7-bit I2C address

#define CX25601N_ICHG_MIN_MA        80   // Charge current min (mA)
#define CX25601N_ICHG_MAX_MA        3040 // Charge current max (mA)
#define CX25601N_ICHG_STEP_MA       80   // Charge current step (mA)

#define CX25601N_IINDPM_MIN_MA      100  // Input current limit min (mA)
#define CX25601N_IINDPM_MAX_MA      3000 // Input current limit max (mA)
#define CX25601N_IINDPM_STEP_MA     20   // Input current limit step (mA)

#define CX25601N_VREG_MIN_MV        3840 // Charge termination voltage min (mV)
#define CX25601N_VREG_MAX_MV        4800 // Charge termination voltage max (mV)
#define CX25601N_VREG_STEP_MV       10   // Charge termination voltage step (mV)

#define CX25601N_VOTG_MIN_MV        3840 // OTG output voltage min (mV)
#define CX25601N_VOTG_MAX_MV        5280 // OTG output voltage max (mV)
#define CX25601N_VOTG_STEP_MV       80   // OTG output voltage step (mV)

#define CX25601N_IOTG_MIN_MA        100  // OTG output current min (mA)
#define CX25601N_IOTG_MAX_MA        1200 // OTG output current max (mA)
#define CX25601N_IOTG_STEP_MA       20   // OTG output current step (mA)

#define CX25601N_OTG_DEFAULT_MV     5040 // OTG default about 5.04 V
#define CX25601N_OTG_DEFAULT_MA     1000 // OTG default about 1 A

#define CX25601N_CHG_STAT_NOT       0 // Not charging/terminated
#define CX25601N_CHG_STAT_CC        1 // Trickle/precharge/CC
#define CX25601N_CHG_STAT_CV        2 // Constant voltage, tapering current
#define CX25601N_CHG_STAT_TOPOFF    3 // Top-off

/**
 * @brief Initialize CX25601N (including VREG/EN_TERM/recharge kick and the undervoltage BATFET protection task)
 * @param bus Legacy I2C bus descriptor (same bus as the fuel gauge)
 */
esp_err_t cx25601n_init(const power_i2c_t* bus);

/**
 * @brief Whether initialized and usable
 */
bool cx25601n_is_ready(void);

/**
 * @brief Suspend the VREG monitor task before light sleep
 */
void cx25601n_vreg_suspend_for_sleep(void);

/**
 * @brief Resume the VREG monitor task after waking from light sleep
 */
void cx25601n_vreg_resume_after_sleep(void);

/**
 * @brief Enable/disable charging
 */
esp_err_t cx25601n_enable_charge(bool enable);

/**
 * @brief Read charge enable state
 */
esp_err_t cx25601n_is_charge_enabled(bool *enabled);

/**
 * @brief Enable/disable OTG Boost (about 5V/1A when on; disables charging before setting EN_OTG)
 */
esp_err_t cx25601n_enable_otg(bool enable);

/**
 * @brief Read OTG enable state
 */
esp_err_t cx25601n_is_otg_enabled(bool *enabled);

/**
 * @brief Set charge current (mA)
 */
esp_err_t cx25601n_set_ichg_ma(uint32_t ma);

/**
 * @brief Read charge current setting (mA)
 */
esp_err_t cx25601n_get_ichg_ma(uint32_t *ma);

/**
 * @brief Set input current limit (mA)
 */
esp_err_t cx25601n_set_iindpm_ma(uint32_t ma);

/**
 * @brief Read input current limit setting (mA)
 */
esp_err_t cx25601n_get_iindpm_ma(uint32_t *ma);

/**
 * @brief Set charge termination voltage (mV)
 */
esp_err_t cx25601n_set_vreg_mv(uint32_t mv);

/**
 * @brief Read charge termination voltage setting (mV)
 */
esp_err_t cx25601n_get_vreg_mv(uint32_t *mv);

/**
 * @brief Read charge status code (REG0x1E CHG_STAT)
 */
esp_err_t cx25601n_get_chrg_stat(uint8_t *stat);

/**
 * @brief Read VBUS status code
 */
esp_err_t cx25601n_get_vbus_stat(uint8_t *stat);

/**
 * @brief Read register
 */
esp_err_t cx25601n_read_reg(uint8_t reg, uint8_t *val);

/**
 * @brief Enter BATFET Shutdown (cut battery->SYS, undervoltage protection)
 */
esp_err_t cx25601n_enter_batfet_shutdown(void);

/**
 * @brief Convert charge status code to a readable string
 */
const char *cx25601n_chrg_stat_str(uint8_t stat);

/**
 * @brief Convert VBUS status code to a readable string
 */
const char *cx25601n_vbus_stat_str(uint8_t stat);

#ifdef __cplusplus
}
#endif
