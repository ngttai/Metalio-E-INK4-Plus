#pragma once

#include <cstdint>
#include <vector>

#include <lvgl.h>

#include "reader/reader.h"
#include "ui_scale.h"

// Source values aligned with 397 book_screen; scaled proportionally to 470 via UiSx/UiSy
constexpr lv_coord_t kHomeShelfBtnH = UiSy(78);  // "My bookshelf" button
constexpr lv_coord_t kHomeShelfBtnRadius = UiSx(8); // Slightly rounded box, not a full pill
constexpr lv_coord_t kHomeCardRadius = UiSx(14);
constexpr lv_coord_t kHomeGap = UiSx(16);
constexpr lv_coord_t kHomeSectionGap = UiSy(12); // Continue reading <-> recent reads
constexpr lv_coord_t kHomeShelfTopGap = UiSy(28); // Cover <-> My bookshelf
constexpr lv_coord_t kHomeBottomPad = UiSy(8);   // Bookshelf raised further from the screen bottom
constexpr lv_coord_t kHomeStatsPad = UiSy(8);    // Stats area top/bottom padding
constexpr lv_coord_t kHomeStatsGap = UiSy(8);    // Stats row spacing
constexpr lv_coord_t kRecentCoverH = UiSy(290);  // Max recent cover height (moderate ratio, do not use up all remaining height)
constexpr lv_coord_t kRecentTitleGap = UiSy(8); // Spacing between recent cover and title
constexpr lv_coord_t kHomeChartBarW = UiSx(12); // Bar width of the reading data bar chart
constexpr lv_coord_t kContPad = UiSx(20);       // Continue reading black card padding
constexpr lv_coord_t kContBtnH = UiSy(52);      // Continue reading button height
constexpr lv_coord_t kHomeProgBarH = UiSy(16);  // Progress bar track height
constexpr lv_coord_t kHomeThumbW = UiSx(30);    // Bookmark placeholder width
constexpr lv_coord_t kHomeDashInnerGap = UiSy(16); // Vertical spacing inside the continue reading card

struct HomeStats {
    int continue_index = -1;     // Continue reading book index; -1 for none
    int continue_progress_x10 = -1;
    uint32_t total_seconds = 0;
    uint32_t continue_seconds = 0;
    int finished_count = 0;
    int recent_indices[2] = {-1, -1};
    bool has_recent = false;  // NVS MRU is non-empty and matches the current library
};

/** @brief Render the reading app home page */
void RenderReadingHome();
/**
 * @brief Aggregate home stats (continue reading/duration/finished/recent)
 * @note Duration and finished count aggregated from the per-book memory cache; recent/continue use book_home_snapshot MRU
 */
HomeStats CollectHomeStats(const std::vector<reader::BookInfo>& books);
/** @brief Short home duration text (e.g. 12m / 1h) */
void FormatHomeDurationShort(char* out, size_t out_sz, uint32_t seconds);
/** @brief Home continue reading card progress text; no decimal at 100% */
void FormatBookReadPctLabel(char* out, size_t out_sz, int pct_x10);
/** @brief "Continue reading" click */
void OnContinueReadingClicked(lv_event_t* e);
/** @brief "My bookshelf" click */
void OnOpenShelfClicked(lv_event_t* e);
/** @brief Return to the reading home asynchronously */
void BackToReadingHomeAsync(void* user_data);
/** @brief Return to the bookshelf/library asynchronously */
void BackToLibraryAsync(void* user_data);
