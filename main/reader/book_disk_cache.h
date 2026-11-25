#pragma once

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <limits>
#include <string>
#include <utility>

#include <esp_heap_caps.h>
#include "reader_types.h"

namespace reader {

/** @brief SD index window, supporting temporary work files and read-only sections of permanent indexes. */
template <typename T> class BookDiskArray {
public:
    BookDiskArray() = default;
    ~BookDiskArray() { Reset(); }
    BookDiskArray(const BookDiskArray&) = delete;
    BookDiskArray& operator=(const BookDiskArray&) = delete;

    /** @brief Extend the logical record range; allocates only one PSRAM window. */
    bool Reserve(const std::string& path, size_t count) {
        if (read_only_) return false;
        if (path.empty()) { good_ = false; error_ = BookReadError::kCacheIo; return false; }
        if (count > (static_cast<size_t>(std::numeric_limits<long>::max()) - kBytes) / sizeof(T)) { error_ = BookReadError::kUnsupported; good_ = false; return false; }
        if (path_.empty()) {
            path_ = path;
            fp_ = std::fopen(path_.c_str(), "w+b");
            cache_ = static_cast<T*>(heap_caps_malloc(kBytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
            if (!fp_ || !cache_) { const auto error = !fp_ ? BookReadError::kCacheIo : BookReadError::kNoMemory; Reset(); error_ = error; good_ = false; return false; }
        }
        count_ = std::max(count_, count);
        return good_;
    }
    /** @brief Access an existing index section via a read-only window, without copying or deleting the source file. */
    bool OpenReadOnly(const std::string& path, size_t offset, size_t count) {
        Reset();
        const size_t limit = static_cast<size_t>(std::numeric_limits<long>::max());
        if (offset > limit || count > (limit - offset) / sizeof(T)) {
            good_ = false; error_ = BookReadError::kUnsupported; return false;
        }
        path_ = path; read_only_ = true; offset_ = offset; count_ = written_ = count;
        fp_ = std::fopen(path_.c_str(), "rb");
        if (!fp_ || std::fseek(fp_, 0, SEEK_END) != 0 || std::ftell(fp_) < static_cast<long>(offset + count * sizeof(T))) {
            Reset(); good_ = false; error_ = BookReadError::kCacheIo; return false;
        }
        cache_ = static_cast<T*>(heap_caps_malloc(kBytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
        if (!cache_) { Reset(); good_ = false; error_ = BookReadError::kNoMemory; return false; }
        return true;
    }
    /** @brief Check whether a work index has been created. */
    bool IsOpen() const { return !path_.empty(); }
    /** @brief Create an independent read-only window over the actual record count; the source index must be fully written. */
    bool CloneReadOnly(BookDiskArray& out, size_t count) const {
        if (count > count_) {
            out.Reset(); out.good_ = false; out.error_ = BookReadError::kCacheIo;
            return false;
        }
        return out.OpenReadOnly(path_, offset_, count);
    }
    /** @brief Check whether the work cache is still usable. */
    bool Good() const { return good_; }
    /** @brief Get the memory allocation or SD cache error. */
    BookReadError Error() const { return error_ != BookReadError::kNone ? error_ : good_ ? BookReadError::kNone : BookReadError::kCacheIo; }
    const T& operator[](size_t index) const { Load(index); return cache_ ? cache_[index % kItems] : empty_; }
    T& operator[](size_t index) { Load(index); if (!read_only_) dirty_ = true; return cache_ ? cache_[index % kItems] : empty_; }
    /** @brief Flush the dirty window to SD. */
    bool Flush() const {
        if (!dirty_) return good_;
        if (!EnsureFile() || std::fseek(fp_, static_cast<long>(base_ * sizeof(T)), SEEK_SET) != 0 ||
            std::fwrite(cache_, sizeof(T), kItems, fp_) != kItems || std::fflush(fp_) != 0) {
            good_ = false;
            return false;
        }
        written_ = std::max(written_, base_ + kItems);
        dirty_ = false;
        return good_;
    }
    /** @brief Close handles before card unmount; reopen on demand on later access. */
    bool Detach() const {
        const bool ok = Flush();
        if (fp_) { if (std::fclose(fp_) != 0) good_ = false; fp_ = nullptr; }
        return ok && good_;
    }
    /** @brief Close the index and release the window; only deletes session work files. */
    void Reset() {
        if (fp_) std::fclose(fp_);
        fp_ = nullptr;
        if (!read_only_ && !path_.empty()) std::remove(path_.c_str());
        path_.clear();
        heap_caps_free(cache_); cache_ = nullptr;
        count_ = written_ = 0; base_ = SIZE_MAX; dirty_ = false; good_ = true; error_ = BookReadError::kNone;
        offset_ = 0; read_only_ = false;
    }
    /** @brief Swap index ownership. */
    void Swap(BookDiskArray& other) {
        using std::swap;
        swap(fp_, other.fp_); swap(path_, other.path_); swap(cache_, other.cache_);
        swap(count_, other.count_); swap(written_, other.written_); swap(base_, other.base_);
        swap(dirty_, other.dirty_); swap(good_, other.good_); swap(error_, other.error_);
        swap(offset_, other.offset_); swap(read_only_, other.read_only_);
    }
private:
    static constexpr size_t kBytes = 4096;
    static constexpr size_t kItems = kBytes / sizeof(T);
    static_assert(kItems > 0, "index record exceeds cache window");
    bool EnsureFile() const {
        if (!fp_ && !path_.empty()) fp_ = std::fopen(path_.c_str(), read_only_ ? "rb" : "r+b");
        return fp_ != nullptr;
    }
    void Load(size_t index) const {
        if (!good_ || index >= count_ || !cache_) { good_ = false; return; }
        const size_t base = index / kItems * kItems;
        if (base == base_) return;
        if (!Flush() || !EnsureFile()) { good_ = false; return; }
        std::fill_n(cache_, kItems, T{});
        const size_t items = read_only_ ? std::min(kItems, count_ - base) : kItems;
        if (base < written_ && (std::fseek(fp_, static_cast<long>(offset_ + base * sizeof(T)), SEEK_SET) != 0 ||
            std::fread(cache_, sizeof(T), items, fp_) != items)) good_ = false;
        base_ = base;
    }
    mutable FILE* fp_ = nullptr; // Work index handle, closed before card unmount
    std::string path_; // Work file or existing permanent index path
    mutable T* cache_ = nullptr; // PSRAM fixed window
    size_t count_ = 0; // Number of records allowed to access
    mutable size_t written_ = 0; // Range of records flushed to disk
    mutable size_t base_ = SIZE_MAX; // First record of the current window
    mutable bool dirty_ = false; // Whether the window needs flushing to disk
    mutable bool good_ = true; // Cache I/O status
    BookReadError error_ = BookReadError::kNone; // Cache allocation or file error
    size_t offset_ = 0; // File offset of the existing index section
    bool read_only_ = false; // Permanent index is not written back and not deleted with the session
    mutable T empty_{}; // Safe placeholder for failed access
};

/** @brief Chapter pagination work cache; body text is written to SD, at most two pages materialized in memory. */
class BookPageStore {
public:
    BookPageStore() = default;
    ~BookPageStore() { clear(); }
    BookPageStore(const BookPageStore&) = delete;
    BookPageStore& operator=(const BookPageStore&) = delete;
    BookPageStore(BookPageStore&& other) noexcept { swap(other); }
    BookPageStore& operator=(BookPageStore&& other) noexcept { clear(); swap(other); return *this; }
    /** @brief Create the pagination cache; page-count-only mode does not write to SD. */
    bool Open(const std::string& book_path, bool count_only = false);
    /** @brief Write one page to SD; the page body can be freed afterwards. */
    bool Push(Page&& page);
    /** @brief Sync body text and the offset index to finish the pagination cache. */
    bool Finish();
    /** @brief Create an independent read-only handle and window without taking deletion rights over the source work file. */
    bool CloneReadOnly(BookPageStore& out) const;
    /** @brief Publish a read cache of the same pagination file without changing file ownership or doing I/O. */
    bool TakeReadCache(BookPageStore& other);
    /** @brief Check whether the work cache is still usable. */
    bool Good() const { return good_ && offsets_.Good(); }
    /** @brief Get the memory allocation or SD cache error. */
    BookReadError Error() const { return error_ != BookReadError::kNone ? error_ : !offsets_.Good() ? offsets_.Error() : good_ ? BookReadError::kNone : BookReadError::kCacheIo; }
    size_t size() const { return count_; }
    bool empty() const { return count_ == 0; }
    const Page& operator[](size_t index) const;
    /** @brief Delete session work files and release the page cache. */
    void clear();
    /** @brief Swap session pagination cache ownership. */
    void swap(BookPageStore& other) noexcept;
    /** @brief Close handles before card unmount; reopen on demand on later access. */
    bool Detach() const;
private:
    bool EnsureFile() const;
    mutable FILE* fp_ = nullptr; // Pagination data file
    std::string path_; // Session-private file path
    BookDiskArray<uint32_t> offsets_; // Page record offsets, accessed via fixed window
    size_t count_ = 0; // Page count of the current chapter
    bool count_only_ = false; // Background page-count-only mode does not write body text
    bool read_only_ = false; // Borrowed work file, not deleted when the cursor is destroyed
    mutable bool good_ = true; // Pagination cache I/O status
    mutable BookReadError error_ = BookReadError::kNone; // Page materialization failure reason
    mutable Page cache_[2]; // Current page and adjacent page, so bookmark scanning does not invalidate the current pointer
    mutable size_t cached_[2] = {SIZE_MAX, SIZE_MAX}; // Page numbers for the two slots
};

} // namespace reader
