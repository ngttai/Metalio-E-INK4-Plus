#pragma once

#include <memory>
#include <vector>

#include <lvgl.h>

#include "reader/reader_types.h"

/** @brief Create a cover placeholder slot and mark a background load request */
lv_obj_t* CreateCoverSlot(lv_obj_t* parent, const reader::BookInfo& info, lv_coord_t w, lv_coord_t h,
                          reader::RasterImage* cover_out, bool* need_embed_fill, bool directory = false);
/** @brief Create a cover cell with a title */
lv_obj_t* CreateBookCoverCell(lv_obj_t* parent, const reader::BookInfo& info, int index,
                              lv_coord_t cell_w, lv_coord_t cover_h,
                              std::vector<std::unique_ptr<reader::RasterImage>>& cover_store,
                              bool long_press_delete, lv_coord_t title_gap, bool show_title, bool directory = false);
