#pragma once

/**
 * @file ui_scale.h
 * @brief Proportional scaling relative to the 397 logical portrait screen (480x800)
 *
 * The 470 drawable area is DISPLAY_CONTENT_* (panel inset already subtracted). For layout sizes use UiSx/UiSy
 * to convert from 397 source values; do not copy the same pixel values directly.
 */

#include "config.h"

#include <lvgl.h>

/** 397 logical portrait width and height (consistent with CST816S / LVGL) */
constexpr int kUiRefW = 480;
constexpr int kUiRefH = 800;

/** @brief Scale by width ratio (horizontal spacing, square icon side length, etc.) */
constexpr lv_coord_t UiSx(int n) {
    return static_cast<lv_coord_t>((n * DISPLAY_CONTENT_W + kUiRefW / 2) / kUiRefW);
}

/** @brief Scale by height ratio (vertical spacing, line height, bottom bar, etc.) */
constexpr lv_coord_t UiSy(int n) {
    return static_cast<lv_coord_t>((n * DISPLAY_CONTENT_H + kUiRefH / 2) / kUiRefH);
}
