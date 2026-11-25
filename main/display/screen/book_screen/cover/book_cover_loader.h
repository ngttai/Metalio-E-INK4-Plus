#pragma once

#include "reader/reader.h"

// Unified cover strategy (fast display + correct slot size):
// - Sync: read the sidecar .a2l8/legacy .a2i1 preview (finalize if large enough; preview first even if small)
// - Async: sidecar too small for the current slot -> authoritative pass extracts the embedded cover to upgrade the sidecar, then scales to the slot

/** @brief Sidecar only and large enough; does not open the document */
bool BookCoverLoader_TryLoadBookDetailSidecar(const reader::BookInfo& info, int max_w, int max_h,
                                              reader::RasterImage& out);

/**
 * @brief If a sidecar exists, read and scale it into the slot (may not fill); used by detail to show an image first then upgrade in background
 */
bool BookCoverLoader_TryLoadBookSidecarPreview(const reader::BookInfo& info, int max_w, int max_h,
                                               reader::RasterImage& out);

/** @brief Sidecar first; on failure read the in-file cover and write back the sidecar (may open EPUB/EBOOK; must be called on a worker task) */
bool BookCoverLoader_LoadBookDetailCover(reader::BookInfo& info, int max_w, int max_h, reader::RasterImage& out);
