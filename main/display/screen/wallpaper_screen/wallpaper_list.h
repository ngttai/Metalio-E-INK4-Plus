#pragma once

#include <lvgl.h>

/** @brief Do not read NVS in the LVGL task: use only the in-memory cache / SD fallback; NVS is hydrated in the background. */
void RefreshActiveName();
/** @brief Active wallpaper hydration complete callback */
void OnActiveHydrated(void* user);
/** @brief Collect the SD wallpaper file list */
void CollectWallpapers();
/** @brief Cancel directory paging and release the handle */
void CancelWallpaperDirectory();
/** @brief Check whether the current page is still loading */
bool WallpaperDirectoryLoading();
/** @brief Total pages of the wallpaper list */
int Wallpaper_ListPageCount();
/** @brief Clamp the wallpaper list page number */
void Wallpaper_ClampListPage();
/** @brief First tear down widgets referencing RasterImage; the thumbnail cache is reused in-process so the next app entry avoids a white screen */
void DetachRasterUsers();
/** @brief Grid cell: cover, enable-state badge and multi-select checkbox. */
lv_obj_t* CreateGridCell(lv_obj_t* parent, int index, lv_coord_t cell_w, lv_coord_t cover_h);
/** @brief Refresh one cell from cached thumbnails: fill in if present, show loading if not decoded, show failure text if decoding failed. */
void PaintCellThumb(int index);
/** @brief Rebuild list page (internal) */
void RebuildListPageInternal();
/** @brief Rebuild the current wallpaper list page */
void RebuildListPage();
/** @brief Request rebuilding the wallpaper list */
void RequestWallpaperListRebuild(bool screen_change = false);
/** @brief On the next frame push white first, then draw the current screen. Do not call for thumbnail backfill. */
void Wallpaper_RevealAfterWhite();
/** @brief Build list body */
void BuildListBody(lv_obj_t* scr, lv_coord_t status_h);
/** @brief Invalidate in-flight thumbnail decodes and drop queued ones not yet started. */
void CancelThumbFill();
/** @brief Decode missing thumbnails of the current page one by one in the background. */
void ScheduleThumbFill();
