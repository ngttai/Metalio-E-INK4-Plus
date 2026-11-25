#pragma once

#include <cstdint>
#include <vector>
#include <lvgl.h>

namespace reader { struct RasterImage; }

/** @brief Save the original frame of the current UI; reuse an existing base image; must hold the UI lock. */
bool WallpaperFrame_Capture();
/** @brief Whether a clean base image is currently held. */
bool WallpaperFrame_HasBase();
/** @brief Get the full portrait wallpaper area size for background scaled decoding. */
lv_point_t WallpaperFrame_Size();
/** @brief Restore the clean base image; must hold the UI lock. */
bool WallpaperFrame_Restore();
/** @brief Overlay the image centered in portrait orientation; if alpha is null, overwrite directly; always composited from the clean base image. */
bool WallpaperFrame_Draw(const reader::RasterImage& image, const std::vector<uint8_t>& alpha);
/** @brief Release the base image after exiting standby. */
void WallpaperFrame_Clear();
