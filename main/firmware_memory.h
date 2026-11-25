#pragma once

#include <esp_heap_caps.h>
#include <esp_log.h>

inline constexpr uint32_t kFirmwareInternalFloorBytes = 50 * 1024; // Internal RAM safety margin

/**
 * @brief Record current, historical minimum and largest contiguous free internal RAM and DMA memory
 * @note Historical low-water marks are kept to identify transient usage during boot, audio and network phases.
 */
inline void FirmwareMemoryCheckpoint(const char* phase) {
    constexpr uint32_t internal = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
    constexpr uint32_t dma = MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA | MALLOC_CAP_8BIT;
    const auto free = heap_caps_get_free_size(internal);
    const auto minimum = heap_caps_get_minimum_free_size(internal);
    ESP_LOGI("MemBudget", "%s internal8 free=%u min=%u largest=%u floor=%u %s",
             phase, unsigned(free), unsigned(minimum),
             unsigned(heap_caps_get_largest_free_block(internal)), unsigned(kFirmwareInternalFloorBytes),
             minimum >= kFirmwareInternalFloorBytes ? "within-floor" : "BELOW-FLOOR");
    ESP_LOGI("MemBudget", "%s internal-DMA free=%u min=%u largest=%u", phase,
             unsigned(heap_caps_get_free_size(dma)),
             unsigned(heap_caps_get_minimum_free_size(dma)),
             unsigned(heap_caps_get_largest_free_block(dma)));
}
