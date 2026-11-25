#pragma once

#include <cstddef>

#include "reader_types.h"

namespace reader {

// Library sidecar cover: saved as .a2l8 under temp/books/cache, keyed by the book's relative path (compatible with old .a2i1).
// UI only reads the sidecar; if missing or too small, the background extracts the embedded cover and writes it back at the authoritative tier.

/** @brief Build the centralized cover cache path, compatible with A2L8 and A2I1; returns false on failure. */
bool BookCoverSidecarPath(const char* book_path, char* out, size_t out_sz);

/** @brief Check whether the cover cache size satisfies the display area. */
bool BookCoverSidecarAdequate(const char* book_path, int need_w, int need_h);

/** @brief Extract the cover from EPUB/.ebook and save it atomically; an existing A2I1 cache keeps its original encoding; returns false if no cover or on failure. */
bool SaveBookCoverSidecar(const char* book_path);

/** @brief Save a decoded L8 cover, overwriting an existing cache only if larger. */
bool SaveBookCoverSidecarFromL8(const char* book_path, const RasterImage& l8);

/** @brief Delete the cover cache; returns directly if the path is invalid or no file exists. */
void DeleteBookCoverSidecar(const char* book_path);

}  // namespace reader
