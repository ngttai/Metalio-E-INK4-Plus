#pragma once

#include <lvgl.h>

constexpr int kApQrSide = 240; // QR code side length (including quiet zone)

/** @brief Draw text as a QR code; canvas must already be set to an I1 buffer */
void ApQrPaint(lv_obj_t* canvas, const char* text);

/** @brief Create transfer QR code canvas with uniform border, rounded corners and margin */
lv_obj_t* ApQrCreate(lv_obj_t* parent);
