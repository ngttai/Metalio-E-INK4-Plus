#pragma once

#include <lvgl.h>

struct HomeIconCompressed {
    lv_image_dsc_t image; // Compressed pixel descriptor in Flash, must be the first member
    const uint32_t* tile_offsets; // Start/end offsets of zlib data per 16 rows for A8/ARGB8888, whole image for AL88
    lv_color_format_t color_format; // Decompressed ARGB8888, A8 or AL88 format
};

/** @brief Prefer the lossless icon in Flash; keep the resource path when not included */
const void* HomeIconSource(const char* path);
/** @brief Ensure the embedded lossless image decoder is registered */
bool HomeIconDecoderReady();

/** @brief Fully decode a black alpha icon to A8 and bind it; uses the widget user_data, cache freed on delete */
bool HomeIconSetFullSource(lv_obj_t* image, const char* path);
