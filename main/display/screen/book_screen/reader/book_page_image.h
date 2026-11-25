#pragma once

#include <lvgl.h>

#include "reader/reader_types.h"

/**
 * @brief Attach the reading bitmap to the slot widget
 * @param center true for body illustrations; false for text rasters and reading background, keeping their grayscale policy
 */
void AttachPageImageToSlot(lv_obj_t* slot, reader::RasterImage* heap_img, bool center);
/** @brief Start the page illustration decode worker */
void StartPageImageWorker();
