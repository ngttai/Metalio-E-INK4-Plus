#pragma once

#include "home_screen_priv.h"

/** @brief Fill slash-layout app page */
void Home_FillSlashAppsPage();
/** @brief Create a single app cell in slash layout */
void Home_CreateSlashAppCell(lv_obj_t* row, const AppEntry& entry, int row_i, int col, lv_coord_t row_h,
                             lv_coord_t cell_w);
/** @brief Custom draw for slash cell */
void Home_OnSlashCellDraw(lv_event_t* e);
