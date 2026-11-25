#pragma once

#include <lvgl.h>

/** @brief Clear preview image */
void ClearPreviewImage();
/** @brief Schedule preview loading */
void ScheduleLoadPreview(int index);
/** @brief Open wallpaper preview */
void OpenPreview(int index);
/** @brief Close wallpaper preview */
void ClosePreview();
/** @brief Build preview page body */
void BuildPreviewBody(lv_obj_t* scr, lv_coord_t status_h);
