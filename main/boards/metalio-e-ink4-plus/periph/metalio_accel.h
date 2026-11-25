/**
 * @brief S31 accelerometer SC7A20H (I2C1; INT1 shares GPIO2 with TCA)
 */
#pragma once

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Probe and initialize SC7A20H (0x19 first, then 0x18)
 * @note Running: INT1 open-drain active low + AOI1; before sleep ReleaseIntLine switches to push-pull high to release the wired-AND line
 */
void MetalioAccel_Init(void);

/**
 * @brief Release the shared INT1 before sleep (probes and disables even if not Init)
 * @note The task is suspended with sleep, not deleted
 */
void MetalioAccel_ReleaseIntLine(void);

/** @brief Whether the accelerometer is ready */
bool MetalioAccel_Ok(void);

/** @brief Start/stop reading posture sampling, reusing the accelerometer task; clears the cache when stopped */
void MetalioAccel_SetReadingTracking(bool enabled);

/**
 * @brief Get the latest reading gravity sample
 * @param x X-axis acceleration output, in mg
 * @param y Y-axis acceleration output, in mg
 * @param z Optional Z-axis acceleration output, in mg
 * @return true if sampling is enabled and the sample is not stale; otherwise the output must not be used for posture detection
 */
bool MetalioAccel_GetReadingGravity(int* x, int* y, int* z = nullptr);

/** @brief Start/stop the ELF app sampling subscription, independent of the reading subscription */
void MetalioAccel_SetAppTracking(bool enabled);

/** @brief Get a non-stale 3-axis acceleration sample for apps, in mg */
bool MetalioAccel_GetAppGravity(int* x, int* y, int* z);

#ifdef __cplusplus
}
#endif
