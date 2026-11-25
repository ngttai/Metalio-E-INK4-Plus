#pragma once

namespace reader {
enum class BookReadError {
    kNone, // No error
    kFileIo, // Source file read failed
    kInvalidData, // File corrupt or invalid content format
    kUnsupported, // Unsupported format or safety limit
    kNoMemory, // Memory allocation failed
    kCacheIo, // SD work cache creation or read/write failed
    kCancelled, // User exited or layout was invalidated
};

} // namespace reader
