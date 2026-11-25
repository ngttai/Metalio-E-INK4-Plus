#pragma once

#include "lvgl.h"

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Get the Flash main font, falling back to the SD extension font for missing glyphs.
 * fonts.fontpack must be flashed to the font_data partition first (including 25/30@2 etc.).
 * The SD file path is defined by SD_PATH_FONT_EXT; extension glyphs must match size and grayscale.
 * Returns nullptr when the Flash main font or the required spec is unavailable.
 */
const lv_font_t* fontpack_lv_font_get(uint16_t size, uint16_t bpp);

/**
 * @brief Get the SD extension font of the given spec, for reading font missing-glyph fallback
 * @note Does not require the Flash pack to contain the same spec; with no file or missing glyph the glyph callback returns unavailable.
 */
const lv_font_t* fontpack_lv_font_sd(uint16_t size, uint16_t bpp);

/**
 * Global UI default font: fontpack **30@2** (397 uses 25@2; library has no intermediate level, take the closest proportional one).
 * Can be called repeatedly; cached after first success. Returns nullptr on failure.
 */
const lv_font_t* fontpack_lv_font_ui(void);

/** If font was created by fontpack_lv_font_get, return its bpp; otherwise return 0. */
uint16_t fontpack_lv_font_bpp(const lv_font_t* font);

/** If not mmapped yet, try font_loader_init_flash; can be called repeatedly. */
bool fontpack_lv_ensure_ready(void);

#ifdef __cplusplus
}
#endif
