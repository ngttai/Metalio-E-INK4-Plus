#pragma once

/**
 * A2UI on-device LaTeX math subset: parse -> TeX box model -> LVGL absolute-position rendering.
 * Fonts: fontpack Latin Modern Math @ 18/28/36 bpp2 (offset from UI 25/30).
 */

#include "lvgl.h"

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Default body/script font sizes (must be packed into fontpack). */
#ifndef A2UI_MATH_SIZE_TEXT
#define A2UI_MATH_SIZE_TEXT 28
#endif
#ifndef A2UI_MATH_SIZE_SCRIPT
#define A2UI_MATH_SIZE_SCRIPT 18
#endif
#ifndef A2UI_MATH_SIZE_DISPLAY
#define A2UI_MATH_SIZE_DISPLAY 36
#endif
#ifndef A2UI_MATH_BPP
#define A2UI_MATH_BPP 2
#endif

/**
 * Create a formula widget under parent (one registered node; internal children do not use A2UI node table slots).
 * @param latex  LaTeX string, with or without $...$ / $$...$$
 * @param display_style  true = display style (larger operators/fractions)
 * @param max_width  available width; still drawn on one line when exceeded (e-ink does not wrap formulas)
 * @return root container, NULL on failure
 */
lv_obj_t *a2ui_math_create(lv_obj_t *parent, const char *latex, bool display_style,
                           int32_t max_width);

/**
 * Measure layout height only (including overhangs), for assistant pagination. Returns -1 on failure.
 */
int32_t a2ui_math_measure_height(const char *latex, bool display_style, int32_t max_width);

#ifdef __cplusplus
}
#endif
