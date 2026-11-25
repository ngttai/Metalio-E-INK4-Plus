#pragma once

#include <lvgl.h>

#include "reader/reader_types.h"

/** @brief Enqueue visible item attributes and optional cover request; when slot is empty, only read attributes, prepared in background then committed to UI */
void EnqueueListCoverFill(const reader::BookInfo& info, int max_w, int max_h, lv_obj_t* host,
                          reader::RasterImage* slot);
/** @brief Process the current page with a single worker, keeping the latest pending page and waiting for UI to reclaim each image */
void ScheduleListCoverFill();
