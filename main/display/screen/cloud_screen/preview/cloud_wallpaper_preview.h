#pragma once

#include <lvgl.h>

/** @brief Download button style */
void StyleDownloadBtn(bool enabled);
/** @brief Clear wallpaper preview image */
void ClearWallpaperPreviewImage();
/** @brief Enter wallpaper preview mode */
void ShowWallpaperPreviewMode(bool preview);
/** @brief Close wallpaper preview */
void CloseWallpaperPreview();
/** @brief Schedule loading wallpaper preview image */
void ScheduleLoadWallpaperPreview(int index);
/** @brief Open wallpaper preview */
void OpenWallpaperPreview(int index);
/** @brief Start wallpaper download */
void StartWallpaperDownload(int index);
/** @brief Wallpaper download button click */
void OnWallpaperDownloadClicked(lv_event_t* e);
