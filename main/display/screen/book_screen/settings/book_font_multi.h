#pragma once

#include <cstddef>
#include <string>

#include <lvgl.h>

/** @brief Asynchronously refresh the font list: show a loading hint in the container first, then start the scan. */
void StartReadFontScan();
/** @brief Invalidate the font scan and clean up unpublished results; the background task finishes on its own. */
void CancelReadFontScan();
/** @brief Index of the currently selected font in the list */
int CurrentFontIndex();
/** @brief Total page count of the font list */
int FontListPageCount();
/** @brief Clamp the font list page number */
void ClampFontListPage();
/** @brief Format the font list name, stripping the font extension and keeping UTF-8 intact; display ellipsis is handled by the widget. */
void FormatFontListName(const std::string& file, char* out, size_t out_len);
/** @brief Exit font multi-select mode */
void ExitFontMultiMode(bool paint);
/** @brief Enter font multi-select */
void EnterFontMultiModeSelect(int idx);
/** @brief Refresh the font multi-select bottom bar */
void RefreshFontMultiFooter();
/** @brief Whether a font item is selected */
bool FontItemSelected(int idx);
/** @brief Number of selected fonts */
int FontSelectedCount();
/** @brief Toggle font item selection */
void ToggleFontItemSelected(int idx);
/** @brief Cancel font multi-select */
void OnFontMultiCancel(lv_event_t* e);
/** @brief Font multi-select select all/invert */
void OnFontMultiSelectAll(lv_event_t* e);
/** @brief Batch remove in font multi-select */
void OnFontMultiRemove(lv_event_t* e);
/** @brief Settings card font item long press */
void OnSheetFontLongPressed(lv_event_t* e);
/** @brief Settings card font tap select */
void OnSheetFontSelect(lv_event_t* e);
