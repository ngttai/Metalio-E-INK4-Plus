#pragma once

#include "task_screen.h"
#include "ui_scale.h"

#include <lvgl.h>

constexpr const char* TAG = "TaskScreen";
constexpr const char* kScreenId = "task";

// Source values match 397 task_screen; scaled proportionally to 470 via UiSx/UiSy
constexpr lv_coord_t kPad = UiSx(12);
constexpr lv_coord_t kBorderW = UiSx(2);
constexpr lv_coord_t kRowPad = UiSx(10); // row pad_all, consistent with RebuildListPage
constexpr lv_coord_t kRowGap = UiSy(8);
constexpr lv_coord_t kRowLineGap = UiSy(6);
constexpr lv_coord_t kFooterH = UiSy(36); // Page-number row height outside the frame
constexpr lv_coord_t kActionH = UiSy(48);
constexpr lv_coord_t kTabH = UiSy(48);
constexpr lv_coord_t kTabW = UiSx(280); // Top segmented bar width (centered)
constexpr lv_coord_t kTabBorderW = UiSx(3); // Outer black border (slightly wider than the list stroke)
constexpr lv_coord_t kTabInset = UiSx(3); // Inset so the arcs on both sides of the selected capsule are visible
constexpr lv_coord_t kHeaderH = UiSy(36); // "Scheduled todos" title row height
constexpr lv_coord_t kHeaderIcon = UiSx(32); // Star circle diameter
constexpr lv_coord_t kHeaderGap = UiSx(8); // Spacing between star and title
constexpr lv_coord_t kSyncBtnH = UiSy(44);
constexpr lv_coord_t kSyncDividerW = 2; // Divider at the top of the bottom bar
constexpr lv_coord_t kSyncUnderlineH = 2; // Underline for "Refresh"/multi-select actions
constexpr lv_coord_t kSyncUnderlinePadHor = UiSx(5); // Underline extends beyond both ends; 10px longer than the text width in total
constexpr lv_coord_t kMultiDotSize = UiSx(6); // Separator dot diameter (about 2x a middle dot)
constexpr lv_coord_t kListFrameBorderW = UiSx(2);
constexpr lv_coord_t kListFrameRadius = UiSx(10);
constexpr lv_coord_t kListFramePad = UiSx(10);
constexpr lv_coord_t kActionRowH = kSyncBtnH; // In-frame sync/batch row height (same as transfer kFooterBlockH)
constexpr lv_coord_t kFooterOutsideH = kFooterH; // Only the page number outside the frame; spacing to the frame via body pad_row
constexpr lv_coord_t kCheckSize = UiSx(28); // Row-end checkbox for multi-select
constexpr lv_coord_t kCheckGap = UiSx(10);
constexpr lv_coord_t kStatusGap = UiSx(12); // Spacing between title and hint
constexpr lv_coord_t kRowRadius = UiSx(8);
constexpr lv_coord_t kCheckRadius = UiSx(4);
constexpr lv_coord_t kDialogPad = UiSx(16);
constexpr lv_coord_t kDialogRowGap = UiSy(12);
constexpr lv_coord_t kDialogMsgInset = UiSx(40);
constexpr lv_coord_t kSyncUnderlinePadBottom = UiSy(2);
constexpr lv_coord_t kMultiBarGap = UiSx(10);
constexpr lv_coord_t kMultiActionPadHor = UiSx(4);
constexpr lv_coord_t kListPerPageOffset = UiSy(28);
