#pragma once

#include <lvgl.h>

/** @brief Number of selected wallpapers */
int WpSelectedCount();
/** @brief Whether a wallpaper item is selected */
bool WpItemSelected(int idx);
/** @brief Toggle wallpaper item selection */
void ToggleWpItemSelected(int idx);
/** @brief Refresh wallpaper bottom bar mode */
void RefreshWpFooterMode();
/** @brief Exit wallpaper multi-select */
void ExitWpMultiMode(bool rebuild);
/** @brief Enter wallpaper multi-select */
void EnterWpMultiModeSelect(int idx);
/** @brief Refresh visible checkmarks */
void PatchWpVisibleCheckMarks();
/** @brief Request checkmark refresh */
void RequestWpCheckMarksPaint();
/** @brief Wallpaper multi-select cancel */
void OnWpMultiCancel(lv_event_t* e);
/** @brief Wallpaper multi-select select all */
void OnWpMultiSelectAll(lv_event_t* e);
/** @brief Wallpaper multi-select delete */
void OnWpMultiRemove(lv_event_t* e);
/** @brief Wallpaper row long press */
void Wallpaper_OnRowLongPressed(lv_event_t* e);
/** @brief Wallpaper row click */
void Wallpaper_OnRowClicked(lv_event_t* e);
/** @brief Build bottom bar */
void BuildFooter(lv_obj_t* scr);
