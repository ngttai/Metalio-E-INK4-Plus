#pragma once

#include <lvgl.h>

/** @brief Schedule user-triggered cloud sync */
void ScheduleUserCloudSync();
/** @brief Cloud page Tab click */
void OnTabClicked(lv_event_t* e);
/** @brief Create Tab button */
lv_obj_t* MakeTabBtn(lv_obj_t* parent, const char* text, int tab);
/** @brief Sync button click */
void OnSyncClicked(lv_event_t* e);
/** @brief Build cloud page main chrome */
void BuildCloudMainChrome(lv_obj_t* scr, lv_coord_t status_height);
/** @brief Switch transfer mode and start/stop hotspot or USB drive page */
void EnterCloudMode(int mode);
/** @brief Leave transfer page: invalidate old results, non-blocking request to close transfer in background and restore STA */
void CloudRadioAbandon();
/** @brief Power key enters standby: stop hotspot, page stays */
void ParkApForStandby();
/** @brief Exit standby: AP page reopens the hotspot */
void ReloadApAfterStandby();
/** @brief Build wallpaper preview chrome */
void BuildWallpaperPreviewChrome(lv_obj_t* scr, lv_coord_t status_height);
