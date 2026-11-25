#pragma once

/**
 * @file a2ui_img_cache.h
 * @brief Session image cache for A2I1/A2L8 on the SD card
 *
 * Only handles the directory, startup cleanup and keyed read/write; display and HTTP download are handled by a2ui_image.cc.
 * Directory is defined by SD_PATH_A2UI_CACHE; cache is disabled without an SD card and cleared at boot when a card is present.
 * Cache key is the FNV-1a of the resolved image URL, matching the address used for download.
 * When capacity or file count limits are reached, the cache is cleared before writing; failures do not block startup or UI.
 * Access is protected by a mutex, typically called from the image download task.
 */

#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"
#include "sd_paths.h"

#ifdef __cplusplus
extern "C" {
#endif

#define A2UI_IMG_CACHE_BASE_PATH SD_PATH_A2UI_CACHE // Image session cache directory

/**
 * @brief Initialize the cache directory and clear session files from the previous boot
 * @return ESP_ERR_NOT_FOUND without an SD card; repeated calls do not re-initialize
 */
esp_err_t a2ui_img_cache_init(void);

/** @brief Query whether the image cache is available */
bool a2ui_img_cache_is_ready(void);

/**
 * @brief Read the cache by image URL, preferring SPIRAM for the output buffer allocation
 * @note On success the caller frees the output buffer with heap_caps_free or free
 * @return ESP_ERR_NOT_FOUND on cache miss
 */
esp_err_t a2ui_img_cache_load(const char *url, uint8_t **out_buf, size_t *out_len);

/**
 * @brief Save verified A2I1/A2L8 image data
 * @note When the cache budget is exceeded the cache is cleared first; write failures do not affect the UI
 */
esp_err_t a2ui_img_cache_store(const char *url, const uint8_t *data, size_t len);

/** @brief Remove the cache for the given image, so it can be re-downloaded when cache parsing fails */
void a2ui_img_cache_invalidate(const char *url);

#ifdef __cplusplus
}
#endif
