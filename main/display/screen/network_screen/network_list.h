#pragma once

#include "network_screen_priv.h"

/** @brief Set saved item as default network */
void Network_OnSavedSetDefault(lv_event_t* e);
/** @brief Post "Refresh" button enable state to the UI task */
void Network_PostScanBtnEnabled(bool enabled);
/** @brief Rebuild current page of nearby WiFi list */
void Network_RebuildNearbyPage();
/** @brief Set status bar text (must be in LVGL task) */
void Network_SetStatus(const char* text);
/** @brief Asynchronously set status bar text (lv_async payload) */
void Network_AsyncSetStatus(void* p);
/** @brief Rebuild current page of saved list */
void Network_RebuildSavedPage();
/** @brief Switch Nearby / Saved Tab */
void Network_SwitchTab(Tab tab);
/** @brief Asynchronously rebuild list (lv_async payload) */
void Network_AsyncRebuildList(void* p);
/** @brief Nearby list item delete */
void Network_OnNearbyItemDelete(lv_event_t* e);
/** @brief Saved item remove */
void Network_OnSavedRemove(lv_event_t* e);
/** @brief Asynchronously refresh scan button style */
void Network_AsyncStyleScan(void* p);
/** @brief Total saved list page count */
int Network_SavedPageCount();
/** @brief Switch to Nearby Tab */
void Network_OnNearbyTab(lv_event_t* e);
/** @brief Total nearby list page count */
int Network_NearbyPageCount();
/** @brief Rebuild list page for the current Tab */
void Network_RebuildListPage();
/** @brief Switch to Saved Tab */
void Network_OnSavedTab(lv_event_t* e);
/** @brief Saved row delete button */
void Network_OnSavedBtnDelete(lv_event_t* e);
/** @brief Post status text to the UI task */
void Network_PostStatus(const char* text);
/** @brief Nearby list item click (connect or show password prompt) */
void Network_OnNearbyItemClicked(lv_event_t* e);
/** @brief Clear saved networks */
void Network_OnClearSaved(lv_event_t* e);
/** @brief Post list rebuild to the UI task */
void Network_PostRebuildList();
/** @brief Click Refresh: start scan */
void Network_OnScanClicked(lv_event_t* e);
