/**
 * @brief S31 power peripherals: BQ27220 fuel gauge + CX25601N charge management/undervoltage protection
 */
#pragma once
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialize the fuel gauge and charger IC after EPD board I2C1 is ready
 * @note Skipped if the chips are not populated, does not block startup
 */
void MetalioPower_Init(void);

/** @brief Get the charge current level in mA; default 1000 */
int MetalioPower_GetChargeCurrentMa(void);
/** @brief Set and save a 500, 1000 or 1500mA charge level; returns false on failure */
bool MetalioPower_SetChargeCurrentMa(int ma);

#ifdef __cplusplus
}
#endif
