#pragma once

#include <lvgl.h>

#include "reader_types.h"

/** @brief Reset preview rotation/mirror state */
void ResetOrientState();
/** @brief Whether the adjustment has unsaved changes */
bool AdjustDirty();
/** @brief If opposite edges both have obvious white margins (padding baked in by the old 90 deg rotation), crop to the ink bounding box so it fills again after re-rotation */
/** @brief Crop to the ink bounding box if opposite edges both have obvious white margins */
void TrimBakedLetterbox(reader::RasterImage& img);
/** @brief Transform the wallpaper raster by rotation/mirror */
void ApplyWallpaperOrient(const reader::RasterImage& src, uint8_t rot_cw, bool mirror_h,
                          reader::RasterImage& out);
/** @brief Bind the raster to the preview Image */
void BindPreviewRasterToImg();
/** @brief Refresh the preview with the current transform */
void RefreshPreviewFromBase();
/** @brief Refresh adjust-mode button states */
void UpdateAdjustUi();
/** @brief Exit adjust mode */
void ExitAdjustMode(bool restore_preview);
/** @brief Enter adjust mode */
void EnterAdjustMode();
/** @brief "Adjust" clicked */
void OnAdjustClicked(lv_event_t* e);
/** @brief Cancel adjustment */
void OnAdjustCancelClicked(lv_event_t* e);
/** @brief Rotate counterclockwise */
void OnRotateLeftClicked(lv_event_t* e);
/** @brief Rotate clockwise */
void OnRotateRightClicked(lv_event_t* e);
/** @brief Mirror horizontally */
void OnMirrorHClicked(lv_event_t* e);
/** @brief Save as */
void OnSaveAsClicked(lv_event_t* e);
/** @brief Overwrite original image */
void OnOverwriteClicked(lv_event_t* e);
/** @brief Cancel save dialog */
void OnSaveCancelClicked(lv_event_t* e);
/** @brief Show overwrite confirmation dialog */
void ShowOverwriteDialog();
/** @brief Save (overwrite or save-as entry) */
void OnSaveClicked(lv_event_t* e);
/** @brief Schedule baking the transform back into the file */
void ScheduleSaveTransform(bool save_as);
