#pragma once
#include <lvgl.h>

/** @brief Create a QR code container with a unified black frame, rounded corners and padding; side is the QR content side length */
lv_obj_t* UiCreateQrFrame(lv_obj_t* parent, lv_coord_t side);
