#pragma once

#include <cstdint>
#include <string>

#include <lvgl.h>

#include "ui_scale.h"

/** @brief Usable width of the content area */
lv_coord_t Book_ContentWidth();
/** @brief Measure text pixel width with the given font */
lv_coord_t Book_MeasureTextWidth(const lv_font_t* font, const char* text);
/** @brief Single-line truncation: append "..." when too long, budgeted by pixel width. */
std::string TruncateTextToWidth(const std::string& text, const lv_font_t* font, lv_coord_t max_w);
/** @brief Single-line file name ellipsis: keep the suffix (.ext or trailing / for folders), truncate only the stem. */
std::string TruncateFilenameKeepExt(const std::string& name, const lv_font_t* font, lv_coord_t max_w);
/** @brief Disable scrollbar and scrolling */
void Book_DisableScroll(lv_obj_t* obj);
constexpr lv_coord_t kColRuleW = UiSx(3);      // Thick vertical center divider for landscape split columns
constexpr lv_coord_t kColRuleInset = UiSy(18); // Leave gaps at top and bottom so the two columns are not fully separated
/** @brief Landscape split center divider: thick vertical line with gaps at top and bottom so the two columns are not fully separated */
lv_obj_t* Book_AddColRule(lv_obj_t* row);
/** @brief Shrink the center divider to the column heights (call after both columns are built) */
void Book_FinishColRule(lv_obj_t* row, lv_obj_t* host);
/** @brief Center a hint text on parent */
void Book_ShowMessage(lv_obj_t* parent, const char* msg, const lv_font_t* font = nullptr);
/** @brief Total page count of the bookshelf list */
int Book_ListPageCount();
/** @brief Clamp the current bookshelf page index */
void Book_ClampListPage();

/**
 * @brief Progress for display (progress_x10); 0 when cache is invalid, does not touch SD
 */
int Book_CachedProgressX10OrZero(const char* book_abs_path);
/**
 * @brief Cover progress box, black text on white; text matches the list (e.g. 12.3% / 100%)
 */
lv_obj_t* Book_CreateProgressPctBadge(lv_obj_t* parent, int pct_x10);

/** @brief Single-line centered file name ellipsis, keeping head and tail, shown at the widget's actual width. */
void Book_SetFilenameMiddle(lv_obj_t* label, const char* filename);
