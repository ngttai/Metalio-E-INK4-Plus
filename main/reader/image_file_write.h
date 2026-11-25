#pragma once

#include "jpeg/progressive_jpeg.h"

namespace reader {
/**
 * @brief Commit the target only after the wallpaper is fully written; keep the original file on failure or cancel
 * @param overwrite When false, reject an existing target; an original that failed to restore is kept in the backup subdirectory of the temp directory
 */
bool WriteWallpaperFileAtomic(const char* destination, const uint8_t* data, size_t length,
                               bool overwrite, ImageDecodeCancelled cancelled, void* context,
                               ImageDecodeError* error);
/** @brief Delete the wallpaper, metadata and save backups and clear the enabled state; must be called on a non-LVGL internal-RAM-stack task. */
bool DeleteWallpaperFile(const char* path);
} // namespace reader
