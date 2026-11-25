#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "reader_types.h"
#include "jpeg/progressive_jpeg.h"

namespace reader {

/**
 * @brief Decode an image to L8; keeps original size when max_w and max_h are both 0; supports cancel callback
 * @param error Optional error code output, kNone on success
 */
bool DecodeImageToL8(const uint8_t* data, size_t len, int max_w, int max_h, RasterImage& out,
                     ImageDecodeCancelled cancelled = nullptr, void* context = nullptr,
                     ImageDecodeError* error = nullptr);

/**
 * @brief Decode from a file to L8; keeps original size when max_w and max_h are both 0; supports cancel callback
 * @param error Optional error code output, kNone on success
 */
bool DecodeImageFileToL8(const char* path, int max_w, int max_h, RasterImage& out,
                     ImageDecodeCancelled cancelled = nullptr, void* context = nullptr,
                     ImageDecodeError* error = nullptr);

/** @brief Scale down an image proportionally, keeping the file's alpha; never upscales small images, does not remove white background. */
bool DecodeImageFileOverlay(const char* path, int max_w, int max_h, RasterImage& out,
                           std::vector<uint8_t>& alpha, ImageDecodeCancelled cancelled = nullptr,
                           void* context = nullptr, ImageDecodeError* error = nullptr);

/** @brief Peek the width/height of an old A2I1 buffer; returns false on failure */
bool PeekA2i1Size(const uint8_t* data, size_t len, int* w, int* h);

/** @brief Scale an existing L8 down to fit the max box (no upscaling); src/out may be the same object */
bool ScaleRasterToFit(const RasterImage& src, int max_w, int max_h, RasterImage& out);

// A2I1 file/buffer validation (consistent with the tools/a2i1, a2ui layout).
bool ValidateA2i1Bytes(const uint8_t* data, size_t len);

// Atomic file write: path.tmp -> fflush -> unlink(path) -> rename; on write failure clear .tmp;
// on rename failure keep .tmp (do not delete), so the caller can fall back to reading it.
bool WriteFileAtomic(const char* path, const uint8_t* data, size_t len);

// Gray content envelope, compatible with the existing A2UI A2L8 payload.
bool ValidateA2l8Bytes(const uint8_t* data, size_t len);
bool EncodeL8ToA2l8(const RasterImage& image, std::vector<uint8_t>& out);
bool PeekRasterSize(const uint8_t* data, size_t len, int* width, int* height);
bool PeekRasterFileSize(const char* path, int* width, int* height);
}  // namespace reader
