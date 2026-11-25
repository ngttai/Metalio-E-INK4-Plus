#pragma once
#include <cstdint>
#include <lvgl.h>

/** @brief Create a fixed square SD wallpaper preview area, with image and hint both centered */
lv_obj_t* SettingsTestAgingSd_Build(lv_obj_t* parent, lv_coord_t side);
/** @brief Re-read the first wallpaper in the directory; call this round's completion hook after the result is reclaimed */
void SettingsTestAgingSd_ReadCycle(void (*done)(uint32_t), uint32_t session);
/** @brief Stop accepting new reads and cancel in-flight tasks; returns true once the SD handle is released */
bool SettingsTestAgingSd_StopReading();
/** @brief Invalidate in-flight reads and release preview resources; must be called on the UI thread */
void SettingsTestAgingSd_Reset();
