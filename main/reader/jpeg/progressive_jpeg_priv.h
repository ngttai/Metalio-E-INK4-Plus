#pragma once

#include "progressive_jpeg.h"
#include "sd_access.h"

#include <cstdio>
#include <optional>

namespace reader::jpeg {
constexpr size_t kPsramReserve = 2 * 1024 * 1024; // PSRAM reserved for display and other features
constexpr size_t kDecodeBudget = 8 * 1024 * 1024; // Per-request limit for the decode workspace and result

struct DecodeContext {
    const uint8_t* data = nullptr; // Borrowed memory input, mutually exclusive with input
    FILE* input = nullptr; // Borrowed file input, not closed by the decoder
    size_t input_size = 0; // Input byte count, file offset range already checked
    int max_width = 0; // Maximum output width
    int max_height = 0; // Maximum output height
    ImageDecodeCancelled cancelled = nullptr; // Caller cancel condition
    void* user = nullptr; // Cancel condition context
    ImageDecodeError error = ImageDecodeError::kNone; // First error
    RasterImage* output = nullptr; // Borrowed final L8 container
    uint8_t* arena = nullptr; // Format workspace, forced into PSRAM
    size_t arena_size = 0; // Workspace capacity
    size_t used = 0; // Workspace bytes used
    uint8_t* work_cache = nullptr; // Scan snapshots and intermediate coefficient strips, forced into PSRAM
    size_t work_cache_size = 0; // Strip or paging cache capacity
    size_t output_bytes = 0; // Bytes reserved for the final L8
    FILE* work = nullptr; // Coefficient backing file created on demand
    uint32_t work_size = 0; // Initialized end of the workspace
    char work_path[128] = {}; // Work file owned exclusively by this request
    std::optional<sd_access::Transaction> transaction; // Overwrite-create, close and clean up
    uint32_t last_yield = 0; // Time of the next periodic CPU yield

    ~DecodeContext();
    bool Cancelled();
    void Fail(ImageDecodeError failure) { if (error == ImageDecodeError::kNone) error = failure; }
    uint32_t InputSize() const { return static_cast<uint32_t>(input_size); }
    bool Read(uint32_t offset, void* bytes, size_t size);
    void* Allocate(size_t size);
    void CacheWork(uint32_t bytes);
    bool Begin(uint16_t width, uint16_t height);
    bool Output(uint32_t offset, const void* bytes, size_t size);
    bool WorkRead(uint32_t offset, void* bytes, size_t size);
    bool WorkWrite(uint32_t offset, const void* bytes, size_t size);
};

/** @brief Get the size of the bounded progressive format workspace */
size_t ProgressiveWorkspaceSize();
/** @brief Complete progressive decoding using scan strips or coefficient paging */
bool DecodePagedProgressive(DecodeContext& context);
/** @brief Produce a bounded decode result in the existing L8 container; work resources are freed on failure */
bool DecodeProgressiveFallback(const uint8_t* data, FILE* input, size_t size, int max_w, int max_h,
                               RasterImage& out, ImageDecodeCancelled cancelled, void* user,
                               ImageDecodeError* error);
} // namespace reader::jpeg
