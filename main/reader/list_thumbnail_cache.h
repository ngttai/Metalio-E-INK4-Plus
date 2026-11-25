#pragma once
#include "reader_types.h"

namespace reader {
/** @brief Check the memory headroom for prefetching adjacent-page thumbnails */
bool CanPrefetchListThumbnail(size_t pixels);
/** @brief Copy a thumbnail matching size and file version from the bounded cache; a miss does not read the SD card */
bool GetListThumbnail(const char* path, int width, int height, size_t bytes, int64_t mtime, RasterImage& out);
/** @brief Query whether this file version is confirmed to have no cover; transient read failures are not treated as no cover */
bool ListThumbnailUnavailable(const char* path, size_t bytes, int64_t mtime);
/** @brief Cache a thumbnail; an empty image means confirmed no cover; evict or skip when memory is low */
void CacheListThumbnail(const char* path, int width, int height, size_t bytes, int64_t mtime, const RasterImage& image);
/** @brief Release the thumbnail prefetch cache on leaving the page, standby or file change */
void ClearListThumbnailCache();
} // namespace reader
