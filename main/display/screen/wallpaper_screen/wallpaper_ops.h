#pragma once

#include <string>

#include <lvgl.h>

/** @brief Set as power-off wallpaper */
void OnEnableShutdownClicked(lv_event_t* e);
/** @brief Set as standby wallpaper */
void OnEnableStandbyClicked(lv_event_t* e);
/** @brief Set or unset the current image as reading background. */
void OnEnableReadingClicked(lv_event_t* e);
/** @brief Delete wallpaper file on SD */
bool DeleteWallpaperFileOnSd(const char* path, const char* name, std::string& err_out);
/** @brief Schedule wallpaper deletion */
void ScheduleDelete(int index);
/** @brief Delete button clicked */
void Wallpaper_OnDeleteClicked(lv_event_t* e);
