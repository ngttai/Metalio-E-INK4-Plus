#pragma once

#include <cstddef>
#include <cstdint>

namespace reader {

using ImageHeaderRead = size_t (*)(void* context, uint8_t* bytes, size_t size);

/** @brief Stream-read the dimensions of PNG, JPEG or device image wrappers without decoding pixels */
bool ReadImageDimensions(ImageHeaderRead read, void* context, int* width, int* height);

/** @brief Scale down proportionally within width/height limits, never upscale small images; returns false for invalid size */
bool FitImageSize(int width, int height, int max_width, int max_height,
                  int* fitted_width, int* fitted_height);

} // namespace reader
