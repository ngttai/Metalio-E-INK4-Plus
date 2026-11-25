#pragma once

#include "home_screen_priv.h"

/** @brief Overlay one pixel on the thin font to make the app name slightly bolder. */
void Home_OnAppNameDraw(lv_event_t* e);

/** @brief Cover key short press turns app page */
bool Home_OnVkKey(const char* key);
/** @brief BOOT long press shortcut into Baiwen */
bool Home_OnBootLongPress();
/** @brief Cycle one app page in the given direction; returns false if there is only one page */
bool HomePageRepeatStep(int page_delta);
/** @brief Home page delete event: stop Hero */
void Home_OnHomeDeleted(lv_event_t* e);
/** @brief Cover key long press: continuous page turn */
bool Home_OnVkKeyLongPress(const char* key);
/** @brief Fill classic-layout app page */
void Home_FillAppsPage();
/** @brief Load card style from NVS into cache */
void Home_LoadCardStyleFromNvs();
/** @brief Cover key release stops continuous paging */
bool Home_OnVkKeyPressUp(const char* key);
/** @brief Normalize card style enum */
int Home_NormalizeCardStyle(int style);
/** @brief App cell click */
void Home_OnAppClicked(lv_event_t* e);
/** @brief Background task to persist card style */
void Home_PersistCardStyleTask(void* arg);
/** @brief Asynchronously launch app page */
void Home_LaunchAppAsync(void* user_data);
/** @brief Request filling the app page */
void Home_RequestFillAppsPage();
/** @brief Total app page count */
int Home_PageCount();
/** @brief Gray halftone texture image */
const lv_image_dsc_t* Home_GrayDitherImg();
/** @brief App name: Checklist */
const char* Home_AppNameTask();
/** @brief App name: Baiwen */
const char* Home_AppNameAssistant();
/** @brief App name: Library */
const char* Home_AppNameBook();
/** @brief App name: Wallpaper */
const char* Home_AppNameWallpaper();
/** @brief App name: Cloud */
const char* Home_AppNameCloud();
/** @brief App name: Settings */
const char* Home_AppNameSettings();
/** @brief Create classic-layout app cell */
lv_obj_t* Home_CreateAppCell(lv_obj_t* parent, const AppEntry& entry, int card_style);

/** @brief Update read-only page indicator dots */
void Home_UpdatePageIndicator();
