#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialize the vibration motor (requires TCA ready); default strength 1
 */
void MetalioVibe_Init(void);

/**
 * @brief Short buzz once (ignored in continuous mode or at strength 0)
 */
void MetalioVibe_Pulse(void);
/** Short buzz for the given milliseconds, non-positive values ignored; reuses the existing timer. */
void MetalioVibe_PulseFor(int duration_ms);

/**
 * @brief Continuous vibration on/off (burn-in, etc.)
 * @param on true stays on, false off
 */
void MetalioVibe_Set(bool on);

/**
 * @brief Set vibration strength 0-3; 0 no vibration, default 1
 */
void MetalioVibe_SetIntensity(uint8_t level);

/**
 * @brief Current strength level
 */
uint8_t MetalioVibe_GetIntensity(void);

#ifdef __cplusplus
}
#endif
