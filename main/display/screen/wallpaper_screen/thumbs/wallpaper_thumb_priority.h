#pragma once

#include <cstddef>
#include <cstdint>

/**
 * @brief Probe image headers in the background with bounded cost to estimate relative thumbnail decode cost
 * @note The weight is only used for initial ordering and does not indicate expected wait time; on probe failure or cancel, fall back conservatively by extension and file length. It does not replace real decode validation.
 */
uint64_t Wallpaper_EstimateThumbCost(const char* path, size_t bytes,
                                     bool (*cancelled)(void*), void* user);
