#pragma once

#include "lvgl.h"
#include <vector>

namespace reader { struct RasterImage; }

// Standby wallpaper: decode the image pointed to by NVS "standby", and draw it at Park using the power-off image's drawable-area frame buffer.
// Called only by the StandbyScreen entry when the cache shows an available standby wallpaper.

/** @brief Make root transparent and keep the underlying page during loading; creates no image widget and does not read NVS. */
void StandbyWallpaper_Build(lv_obj_t* root);

/**
 * @brief Resolve the standby wallpaper path and decode in the background; Poll receives the pixels for Park to draw.
 * Must be called after Build; after Dismiss/Teardown results are discarded by epoch.
 */
void StandbyWallpaper_StartLoad();

/** @brief Receive the background result while the display task holds the UI lock, and restart a still-valid standby load request. */
void StandbyWallpaper_Poll();

/** @brief Decode finished (success or failure); query before Park, do not wait a fixed settle time. */
bool StandbyWallpaper_IsContentReady();

/** @brief The standby wallpaper is still decoding and has taken at least 1 second; query only on the LVGL task. */
bool StandbyWallpaper_IsLoadingSlow();

/** @brief Read by the LVGL task at Park; pixels are owned by this module until Teardown. */
const reader::RasterImage* StandbyWallpaper_DecodedImage();

/** @brief Whether the current standby wallpaper uses the pre-standby UI as its background. */
bool StandbyWallpaper_IsOverlay();
/** @brief Get the alpha of the standby overlay image itself; empty when there is no alpha. */
const std::vector<uint8_t>& StandbyWallpaper_DecodedAlpha();
/** @brief Release decoded pixels once the target frame is prepared; does not change the load-complete state. */
void StandbyWallpaper_ReleasePixels();

/** @brief Drop the image reference and release pixels; may be called repeatedly. */
void StandbyWallpaper_Teardown();

/** @brief Discard decoded pixels; the next StartLoad must re-read the file (call after the wallpaper is overwritten). */
void StandbyWallpaper_InvalidateDecoded();
