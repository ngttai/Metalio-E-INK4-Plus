#pragma once

#include "reader/book_session.h"

struct ReaderPageResult {
    std::unique_ptr<reader::BookSession> cursor; // Independent navigation and page ownership
    std::shared_ptr<reader::RasterImage> background; // Generated when background geometry changes; shared by other pages
    reader::RasterImage raster; // Body pixels completed in background
    std::vector<int> image_tops; // Top coordinates in the same order as in-page illustrations
    lv_coord_t column_width = 0; // Actual body column width
    int ink_height = 0; // Body ink height
    int value = 0; // Request params
    int direction = 0; // Movement direction of the actual source position, published together with body pixels
    reader::BookSession::NavigationKind kind = reader::BookSession::NavigationKind::kRefresh; // Request type
    uint32_t token = 0; // Session generation
    int64_t navigation_us = 0, raster_us = 0, queue_us = 0; // Per-stage background timings
    int64_t started_us = 0; // Time the request was accepted
    bool ok = false; // Navigation and materialization result
    bool prefetch = false; // Prefetch only; does not publish position or save reading progress
};

/** @brief Submit one page preparation task; on success the worker module owns the result object. */
bool StartReaderPageWork(std::unique_ptr<ReaderPageResult> result);
/** @brief Take a completed page result on the UI without waiting for the worker task. */
std::unique_ptr<ReaderPageResult> TakeCompletedReaderPageWork();
/** @brief Request termination of the current page preparation at a safe point in navigation and glyph prewarm. */
void CancelReaderPagePreparation();
