#pragma once

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Mount the SD card (SDMMC Slot0 4-bit); may be called repeatedly
 * @return true if mounted successfully
 */
bool MetalioSd_Init(void);

/**
 * @brief Whether SD is mounted (detected OK)
 */
bool MetalioSd_Ok(void);

/**
 * @brief Unmount SD and drive CLK/CMD/D0..D3 push-pull low
 */
bool MetalioSd_HoldPinsLow(void);

/**
 * @brief Latch SD pins low before sleep (HoldPinsLow must be called first)
 */
void MetalioSd_LatchForSleep(void);

/**
 * @brief Release SD pin hold (after light sleep wake before remount / at startup)
 */
void MetalioSd_ReleaseHold(void);

#ifdef __cplusplus
}
#endif
