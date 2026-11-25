#pragma once

#include <atomic>

#include "reader_types.h"
#include "jpeg/progressive_jpeg.h"
#include "zip_reader.h"

namespace reader {

/**
 * @brief Stream-decode a baseline JPEG from a borrowed file without caching the full compressed input; supports cancel
 */
bool DecodeJpegFileToL8(FILE* input, int max_w, int max_h, RasterImage& out,
                       ImageDecodeCancelled cancelled, void* context, ImageDecodeError* error);

/**
 * @brief Stream-decode an image from a ZIP entry to L8 (JPEG/PNG; PSRAM workspace)
 * @param abort Abort as soon as possible when non-null and true (page turn invalidated)
 * @note  Not loaded whole into memory; output scaled to max_w x max_h. Logs include decode=stream.
 */
bool DecodeZipEntryImageToL8(ZipReader& zip, const char* entry_name, int max_w, int max_h,
                             RasterImage& out, const std::atomic<bool>* abort = nullptr);

/**
 * @brief Downscale an in-memory PNG to L8 row by row
 * @param error Optional error code output, kNone on success
 * @note Supports non-interlaced 8/16-bit grayscale and truecolor, and 8-bit indexed color; row buffers allocated by actual width.
 *       Keeps original size when max_w and max_h are both 0; otherwise the L8 output limit is 1 MiB.
 */
bool DecodePngMemoryToL8(const uint8_t* data, size_t len, int max_w, int max_h, RasterImage& out,
                         ImageDecodeCancelled cancelled = nullptr, void* context = nullptr,
                         ImageDecodeError* error = nullptr);

/**
 * @brief Stream-decode PNG from a file without caching the full compressed file; supports caller cancel
 * @param error Optional error code output, kNone on success
 * @note When alpha is non-null, outputs the image's own alpha; otherwise composited onto white. alpha output is empty when there is no transparency info.
 */
bool DecodePngFileToL8(const char* path, int max_w, int max_h, RasterImage& out,
                       ImageDecodeCancelled cancelled = nullptr, void* context = nullptr,
                       std::vector<uint8_t>* alpha = nullptr, ImageDecodeError* error = nullptr);

}  // namespace reader
