#include "firmware_memory.h"

namespace {
void* AllocateWorkspace(size_t size, size_t alignment) {
    constexpr size_t kAllocationSlack = 64; // Reserve for alignment and heap management overhead
    constexpr uint32_t internal = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
    const size_t free = heap_caps_get_free_size(internal);
    if (size <= free && free - size >= kFirmwareInternalFloorBytes + kAllocationSlack) {
        void* pointer = heap_caps_aligned_calloc(alignment, 1, size, internal);
        if (pointer) return pointer;
    }
    return heap_caps_aligned_calloc(alignment, 1, size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
}
} // namespace

/** @brief Allocate the JPEG internal work area, avoiding lowering the internal RAM safety margin */
extern "C" void* __wrap_jpeg_calloc_inner(size_t size) {
    return AllocateWorkspace(size, 16);
}

/** @brief Align the JPEG work area as the library requires; use PSRAM when internal RAM margin is insufficient */
extern "C" void* __wrap_jpeg_calloc_align_inner(size_t size, int alignment) {
    return AllocateWorkspace(size, static_cast<size_t>(alignment));
}
