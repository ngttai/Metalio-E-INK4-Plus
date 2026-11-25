#pragma once

#include <lvgl.h>

#include "book_screen/settings/book_tap_zones.h"

/** @brief Touch zone action text */
const char* TapZoneActionLabel(BookTapZoneAction action);
/** @brief Mutually exclusive with the touch zone overlay */
void TapZonesPanelClose();
/** @brief Rebuild touch zone panel content */
void TapZonesRebuildContent();
/** @brief Ensure the touch zone panel is created */
void TapZonesEnsurePanel();
/** @brief Settings card "Touch zones" */
void OnSheetTapZonesClicked(lv_event_t* e);
/** @brief Zone cell click */
void OnTapZoneCellClicked(lv_event_t* e);
/** @brief Select zone action */
void OnTapZoneActionPicked(lv_event_t* e);
/** @brief Reset zones to default */
void OnTapZoneReset(lv_event_t* e);
/** @brief Close the zone panel */
void OnTapZoneClose(lv_event_t* e);
/** @brief Back from zone action selection */
void OnTapZonePickBack(lv_event_t* e);
/** @brief Cover vk_prev: action selection page goes back to the 3x3 grid (must be on the LVGL task, do not clean synchronously in touch_feed). */
void AsyncTapZonePickBack(void* user_data);
/** @brief Cover vk_prev: close the touch zone overlay. */
void AsyncTapZonesPanelClose(void* user_data);
