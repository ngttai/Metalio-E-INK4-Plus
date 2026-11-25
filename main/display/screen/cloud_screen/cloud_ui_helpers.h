#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include <lvgl.h>

#include "cloud_screen/push/push_resources_library.h"
#include "reader/http_download_file.h"

/** @brief Cloud page title font */
const lv_font_t* Cloud_UiFont();
/** @brief Cloud page list item font */
const lv_font_t* Cloud_ItemFont();
/** @brief Cloud page content width */
lv_coord_t Cloud_ContentWidth();
/** @brief Disable scrolling */
void Cloud_DisableScroll(lv_obj_t* obj);
/** @brief Measure text width */
lv_coord_t Cloud_MeasureTextWidth(const lv_font_t* font, const char* text);
/** @brief Single-line ellipsis for book/file name, so WRAP doesn't push out the bottom buttons */
std::string EllipsizeText(const std::string& text, const lv_font_t* font, lv_coord_t max_w);
/** @brief Fill up to two lines character by character by pixels (last line may be ellipsized). Works around LVGL LONG_WRAP "not splitting English words not at line start", which leaves the first line blank. */
std::string Cloud_LayoutTitleTwoLines(const char* text, const lv_font_t* font, lv_coord_t max_w);
/** @brief Cloud page centered hint */
void Cloud_ShowMessage(lv_obj_t* parent, const char* msg);
/** @brief Cancel the status hint clear timer */
void CancelStatusClearTimer();
/** @brief Apply status hint to UI */
void ApplyStatusTipUi();
/** @brief Set status hint text */
void SetStatusTip(const char* text, bool auto_clear);
/** @brief Rebuild list from all inbox items */
void RebuildFiltered();
/** @brief Refresh section title */
void RefreshSectionTitle();
/** @brief Refresh type filter inside APP push frame */
void RefreshFilterUi();
/** @brief Tab button style */
void StyleTabBtn(lv_obj_t* btn, lv_obj_t* lbl, bool on);
/** @brief Refresh Tab selected state */
void RefreshTabUi();
/** @brief Sync multi-select set capacity */
void SyncSelectedSize();
/** @brief Selected count */
int SelectedCount();
/** @brief Whether item is selected */
bool ItemSelected(int idx);
/** @brief Toggle item selection */
void ToggleItemSelected(int idx);
/** @brief Refresh bottom bar mode */
void RefreshFooterMode();
/** @brief Exit multi-select (extended parameters) */
void ExitMultiModeEx(bool rebuild, bool clear_status);
/** @brief Exit multi-select */
void ExitMultiMode(bool rebuild);
/** @brief Enter multi-select */
void EnterMultiModeSelect(int idx);
/** @brief Fill preview metadata */
void FillPreviewMeta(const reader::CloudPushResource* item);
/** @brief Whether cloud page UI is still alive */
bool ScreenAlive();
/** @brief Whether the current operation generation is still valid */
bool OpStillValid(uint32_t op_gen);
/** @brief Whether sync is busy */
bool SyncBusy();
/** @brief Download cover in chunks to a shared temp file */
std::shared_ptr<reader::HttpTempFile> Cloud_DownloadCover(const char* url, reader::HttpCacheApp app = reader::HttpCacheApp::Transfer);
/** @brief Total list page count */
int PageCount();
/** @brief Clamp page number */
void ClampPage();
/** @brief Set footer text */
void SetPageFooterText(const char* text);
