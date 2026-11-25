#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include "../reader_types.h"

namespace reader {
using ImageDecodeCancelled = bool (*)(void*); // Returning true cancels the current decode

/** @brief Check whether the JPEG uses progressive SOF2 encoding */
bool IsProgressiveJpeg(const uint8_t* data, size_t len);

/** @brief Probe an opened file for progressive JPEG without caching the full input; the file position is not preserved afterwards */
bool IsProgressiveJpegFile(FILE* input, size_t len, ImageDecodeCancelled cancelled = nullptr,
                           void* context = nullptr);

/**
 * @brief Decode a progressive JPEG within the PSRAM budget and scale it to L8; temporary buffers are freed on cancel or failure
 * @param error Optional error code output, kNone on success
 */
bool DecodeProgressiveJpeg(const uint8_t* data, size_t len, int max_w, int max_h,
                           RasterImage& out, ImageDecodeCancelled cancelled, void* context,
                           ImageDecodeError* error = nullptr);

/**
 * @brief Decode a progressive JPEG from a borrowed file; large images use bounded strips and an SD coefficient backing file
 */
bool DecodeProgressiveJpegFile(FILE* input, size_t len, int max_w, int max_h,
                               RasterImage& out, ImageDecodeCancelled cancelled, void* context,
                               ImageDecodeError* error = nullptr);
}
