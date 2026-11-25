#pragma once

#include <cstddef>
#include <cstdint>

namespace reader {

// Authoritative cover bypass tier: covers recent reading / detail large slot / table of contents (display only downscales, never upscales).
constexpr int kCoverSidecarTargetW = 320;
constexpr int kCoverSidecarTargetH = 428; // About 3:4

/** @brief Whether the source image can cover the need box without upscaling (if s=min(need/src)<=1, downscale-only display works) */
inline bool RasterCoversNeed(int src_w, int src_h, int need_w, int need_h) {
    if (src_w <= 0 || src_h <= 0 || need_w <= 0 || need_h <= 0) {
        return false;
    }
    const float sx = static_cast<float>(need_w) / static_cast<float>(src_w);
    const float sy = static_cast<float>(need_h) / static_cast<float>(src_h);
    const float s = sx < sy ? sx : sy;
    return s <= 1.001f;
}

}  // namespace reader
