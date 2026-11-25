#pragma once

#include <cstdint>

#include <lvgl.h>

#include "ui_scale.h"

constexpr int64_t kFontSuppressRowClickUs = 1200000;  // Settings card refreshes rows more slowly, so the spurious click window on release is wider
// Source values aligned with 397 book_screen; scaled proportionally to 470 via UiSx/UiSy
constexpr lv_coord_t kTocCoverW = UiSx(194);  // TOC page cover (about original 216x0.9)
constexpr lv_coord_t kTocCoverH = UiSy(259);
constexpr lv_coord_t kTocHeadGap = UiSy(16);  // Spacing between cover and title
constexpr lv_coord_t kTocRowH = UiSy(44);     // TOC chapter row (bottom divider)
constexpr lv_coord_t kTocRowGap = UiSy(6);    // Font size list row spacing; TOC list uses a bottom line instead of this value
constexpr lv_coord_t kTocRowPad = UiSx(6);
constexpr lv_coord_t kTocHeadListGap = UiSy(12); // Spacing between book header and chapter list
constexpr lv_coord_t kTocBelowStatus = UiSy(12); // Gap between cover and top bar
constexpr lv_coord_t kTocLineThin = 2;     // Divider between chapters (>=2px reduces DU ghosting)
constexpr lv_coord_t kTocLineCur = UiSy(3);      // Top and bottom dividers of the current chapter
constexpr lv_coord_t kSheetSidePad = UiSx(12);      // Left/right margins of the floating settings card
constexpr lv_coord_t kSheetInnerPad = UiSx(12);
constexpr lv_coord_t kSheetGap = UiSy(10);
constexpr lv_coord_t kSheetIconBtn = UiSy(36);
constexpr lv_coord_t kSheetRadius = UiSx(16);
constexpr lv_coord_t kSheetBorderW = UiSx(2);       // Card border (thickened)
constexpr lv_coord_t kFontListRowH = UiSy(44);     // Same as TOC row height; total list height fixed
constexpr lv_coord_t kSettingsOptsRowH = UiSy(48); // Settings card option row height
constexpr lv_coord_t kSegPad = UiSx(2);
constexpr lv_coord_t kSegBtnH = UiSy(32);
constexpr lv_coord_t kSegBtnW = UiSx(68);
constexpr lv_coord_t kOriBtnW = UiSx(56);
constexpr lv_coord_t kUlBtnW = UiSx(68);
constexpr lv_coord_t kFontPageBtnW = UiSx(40);
constexpr lv_coord_t kFontPageBtnH = UiSy(32);
constexpr lv_coord_t kTapZoneRowH = UiSy(40);
constexpr int kTtfConvertSizeMin = 20;
constexpr int kTtfConvertSizeMax = 80;
constexpr int kTtfConvertSizeDefault = 40;

/** @brief Immersive reading: hide the top bar by default; body fills the status bar area */
void SetReadStatusVisible(bool visible);
/** @brief Status bar center (clock position): show if text present, hide on nullptr/empty */
void SetReadStatusCenterTitle(const char* title);
/** @brief Show/hide the layout settings card */
void SetReadSettingsSheetVisible(bool visible);
/** @brief While the settings card is open, tapping the body only closes it, without zone actions */
void HideReadChrome();
/** @brief Show the layout settings card */
void ShowReadSettingsSheet(bool default_duration = true);
/** @brief Open the TOC page */
void OpenReadToc();
/** @brief Directly open the bookmark / font / reading settings panel */
void OpenReadBookmarks();
void OpenReadFontSettings();
void OpenReadSettings();
/** @brief Asynchronously hide reading chrome such as top bar/settings */
void AsyncHideReadChrome(void* user_data);
/** @brief BOOT short press: show/hide the floating layout card over the body (must be on the LVGL task; touch_feed must not modify the tree synchronously). */
void ToggleReadSettingsSheetAsync(void* user_data);
