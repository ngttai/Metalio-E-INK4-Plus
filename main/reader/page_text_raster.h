#pragma once

#include "reader_types.h"

#include <lvgl.h>

namespace reader {

/**
 * @brief Compute the reader grid or dot background pixels for a full page
 * @note Grids and full gray dots divide the page evenly with at most 1 px rounding error; the grid bottom line is inset by 1 px.
 */
uint8_t ReadingBackgroundPixel(int mode, int x, int y, int width, int height);

/**
 * @brief Draw a paginated body page into an L8 bitmap (white 0xFF / black 0x00)
 * @note Drawn line by line (PageItem is already wrapped); images leave blank slots filled by the existing image loading flow.
 * @param page_h Full reader viewport height; output is cropped to actual usage internally while keeping the full-viewport line layout
 * @param image_tops Returns image top coordinates in in-page image order; may be null
 * @param underline_mode Same values as kBookReaderUnderline* (0/1/2); this header does not depend on the book UI
 */
bool RasterPageTextToL8(const Page& page, const lv_font_t* font, int spacing_percent,
                        lv_coord_t para_gap, int page_w, int page_h, int underline_mode,
                        RasterImage& out, bool antialias = false, std::vector<int>* image_tops = nullptr, const TextStyle& style = {});

/**
 * @brief Draw vertical body text into an L8 bitmap, arranging columns by text direction
 * @param right_to_left When true, columns run right to left; the underline is always on the right side of a column
 */
bool RasterPageVerticalTextToL8(const Page& page, const lv_font_t* font, int spacing_percent,
                                lv_coord_t para_gap, int page_w, int page_h, int rule_mode,
                                RasterImage& out, bool antialias = false, bool right_to_left = false, const TextStyle& style = {});

/**
 * @brief Compute used height from the full viewport's shared line cells and image placeholders, for cropping short-page output
 * @return Used height; 0 if the page does not fit the current layout or has no content
 */
int EstimatePageTextHeight(const Page& page, const lv_font_t* font, int spacing_percent,
                           lv_coord_t para_gap, int max_h, int line_gap = -1);

/** @brief Whether the page contains only text (can use the page raster) */
bool PageIsTextOnly(const Page& page);

}  // namespace reader
