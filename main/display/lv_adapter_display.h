#pragma once

#include "lv_adapter_epdiy.h"
#include <lvgl.h>

inline constexpr lv_obj_flag_t kTouchUiPagedVerticalDrag = LV_OBJ_FLAG_USER_2; // Page gesture exclusively uses USER_2; USER_1 is already taken by the vibration binding

/** @brief Whether a finger is still pressed on screen (cover keys excluded; matches 397) */
bool TouchUiFingerIsDown();

/**
 * @brief Whether there are undelivered down/up edges (including press->release replay of short taps during refresh)
 */
bool TouchUiHasPendingEdges();

/** @brief Compatible with the 397 header name */
using LVAdapterDisplay = LvAdapterEpdiy;
