#pragma once

#include <stdbool.h>
#include <esp_err.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialize BOOT GPIO and TCA volume/power key sampling
 * @note TCA keys idle pulled high, low when pressed; BOOT idle polarity is sampled at power-up
 */
void MetalioKeys_Init(void);

/**
 * @brief Before sleep: stop scanning first, then switch TCA ports to output to mask INT; key pins driven idle high, P17 later switched to input for wakeup
 * @return ESP_OK on success; on failure scanning stays stopped and the caller must restore and exit the sleep flow
 */
esp_err_t MetalioKeys_MaskForSleep(void);

/**
 * @brief After light sleep wake: restore IO port directions and key scan state
 * @return ESP_OK if configuration and sampling succeed; on failure scanning stays unavailable
 */
esp_err_t MetalioKeys_ResumeAfterSleep(void);

/**
 * @brief Whether key scanning is available (false while masked during sleep)
 */
bool MetalioKeys_IsReady(void);

/**
 * @brief Take one key edge (press or release)
 * @return true if there is an edge
 */
bool MetalioKeys_TakeEdge(void);

/**
 * @brief Whether the key is currently pressed
 * @param index 0=BOOT 1=Volume+ 2=Volume- 3=Power
 */
bool MetalioKeys_IsDown(int index);

/**
 * @brief Take the shutdown pulse request triggered by power long press (one-shot)
 * @return true if the IO_P13 pulse sequence must be executed
 */
bool MetalioKeys_TakeShutdownPulse(void);

/** @brief Power short press latched by the sampling task; kept while full refresh blocks, taken by a single consumer. */
bool MetalioKeys_TakePowerClick(void);
bool MetalioKeys_HasPowerClick(void);

#ifdef __cplusplus
}
#endif
