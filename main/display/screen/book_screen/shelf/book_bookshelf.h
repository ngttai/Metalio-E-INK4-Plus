#pragma once

#include <cstdint>
#include <string>

#include <lvgl.h>

#include "reader/reader.h"
#include "ui_scale.h"

// Source values aligned with 397 book_screen; scaled proportionally to 470 via UiSx/UiSy
constexpr lv_coord_t kShelfMultiBtnH = UiSy(36);     // Bottom bar multi-select row (same slot as page number, does not squeeze books)
constexpr lv_coord_t kShelfUnderlineH = 2;
constexpr lv_coord_t kShelfUnderlinePadHor = UiSx(5);
constexpr lv_coord_t kShelfMultiDotSize = UiSx(6);
constexpr lv_coord_t kShelfCheckSize = UiSx(24);     // Cover corner checkmark
constexpr lv_coord_t kShelfCoverCheckSize = UiSx(40); // Circle straddling the cover's top-right edge
constexpr int64_t kShelfSuppressRowClickUs = 400000; // Only blocks the spurious CLICKED on releasing a long-pressed row
constexpr uint64_t kShelfCheckPaintDebounceUs = 280000;
constexpr lv_coord_t kShelfTitleGap = UiSy(6);
constexpr int kShelfCols = 3;
constexpr int kShelfRows = 3;             // Fixed 3x3 per page
constexpr lv_coord_t kShelfColGap = UiSx(12);
constexpr lv_coord_t kShelfRowGap = UiSy(16);    // Spacing between the two rows
constexpr lv_coord_t kShelfHeaderH = UiSy(40);   // "My bookshelf" + cover/list toggle
constexpr lv_coord_t kShelfHeaderGap = UiSy(8);  // Spacing between title row and content area
constexpr lv_coord_t kShelfListRowH = UiSy(52);  // List row height (including bottom divider)
constexpr lv_coord_t kShelfListIconW = UiSx(22);
constexpr lv_coord_t kShelfListColGap = UiSx(10);
constexpr lv_coord_t kShelfListTailGap = UiSx(8); // Spacing between file name and right-side size/>
constexpr lv_coord_t kShelfViewToggleH = UiSy(34); // Toggle frame height (originally 30, enlarged only)
constexpr lv_coord_t kShelfViewBtnW = UiSx(80);    // Per-side button width, fits Chinese and English text
constexpr lv_coord_t kShelfViewBtnH = UiSy(32);    // Per-side button height (originally 28)

/** @brief Create the bookshelf grid page */
lv_obj_t* CreateBookshelfScreen();
/** @brief Render the current bookshelf page */
void RenderBookshelfPage();
/** @brief Return the bookshelf cover column width, shared by display and prefetch */
lv_coord_t ShelfBookWidth();
/** @brief Open the bookshelf asynchronously */
void OpenBookshelfAsync(void* user_data);

// List/delete/multi-select: see book_shelf_ops.h
