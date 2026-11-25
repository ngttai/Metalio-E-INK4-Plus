#pragma once

#include <atomic>
#include <cstdint>
#include <dirent.h>
#include <mutex>
#include <string>
#include <vector>

// Held statically by the page module; directory pages cached within a memory budget, counting does not open file contents.
class SdDirectoryPage {
public:
    using Filter = bool (*)(const char* path, bool directory);
    struct Entry {
        std::string path; // Absolute paths of entries on the current page
        bool directory = false; // Directories are identified by the filesystem type field
        bool prefetch = false; // Background adjacent-page prefetch, can prepare thumbnails on demand
        int prefetch_distance = 0; // Distance from the current page, used to limit far-page pixel prefetch
        size_t bytes = 0; // File sizes on the current page
        int64_t mtime = 0; // Modification times on the current page
        int metric = 0; // Display attributes such as font size on the current page
        std::string title; // Extra titles on the current page
    };
    struct Result {
        int page = 0; // Actual page number
        bool ok = false; // Directory read succeeded
        bool more = false; // More entries follow the current page
        std::vector<Entry> entries; // Entries on the current page
    };
    /** @brief Request the given directory page; when names_only is true only names and types are enumerated, and a later Poll starts a short task */
    void Request(std::vector<std::string> roots, Filter filter, int page, int size, bool refresh = false,
                 void (*enrich)(Entry&) = nullptr, bool names_only = false);
    /** @brief Advance the request and receive the current page result; called periodically by the UI thread */
    bool Poll(Result& result);
    /** @brief Cancel the request and release idle directory handles; in-flight tasks exit per entry */
    void Cancel();
    /** @brief Return the known page count; includes the discovered next page while counting is incomplete */
    int Pages() const;
    /** @brief Query whether the total count is complete */
    bool Counted() const {
        return total_.load() >= 0;
    }
    /** @brief Query whether the current work batch is cancelled, for prefetch decode checks */
    bool Cancelled() const;
    /** @brief Query whether the given page is cached; called only by the UI thread */
    bool Cached(int page);

private:
    struct CachedPage {
        Result result; // Holds no widgets or image pixels
        size_t bytes = 0; // Directory page memory estimate
        uint64_t used = 0; // Most recently used order
    };
    void Remember(const Result& result);
    bool Recall(int page, Result& result);
    static void Worker(void* arg);
    bool Next(Entry& entry, bool& error);
    void Close();
    void CloseCount();
    void Run(unsigned generation);
    std::mutex mutex_; // Guards UI requests, results and directory page cache
    std::atomic<unsigned> generation_{0}; // Invalidate the in-flight batch on page turn, refresh or cancel
    std::atomic<bool> busy_{false}; // Whether a directory worker task currently exists
    std::atomic<int> total_{-1}; // Total valid entry count; negative means counting is not finished
    std::atomic<int> known_pages_{1}; // Lower bound on confirmed pages before counting completes
    bool pending_ = false; // Latest request not yet handed to the worker task
    bool ready_ = false; // Current request result ready for the UI to collect
    std::vector<std::string> roots_; // Root directories visited in enumeration order
    Filter filter_ = nullptr; // Entry filter of the latest request
    void (*enrich_)(Entry&) = nullptr; // Optional display attribute reader, used only in non-name mode
    int page_ = 0; // Zero-based page number of the latest request
    std::atomic<int> size_{1}; // Max entries per page, at least one
    Result result_; // Current page result waiting for the UI to collect
    std::vector<CachedPage> cache_; // Memory-bounded directory page cache
    uint64_t cache_used_ = 0; // Cache access sequence, used to evict the least recently used page
    std::vector<std::string> cursor_roots_; // Root directory snapshot held by the work batch
    Filter cursor_filter_ = nullptr; // Filter matching the work cursor
    DIR* cursor_ = nullptr; // Accessed only by the worker task; closed under mutex_ on idle cancel
    size_t root_ = 0; // Index of the current enumeration root directory
    size_t position_ = 0; // Index of the next valid entry
    DIR* count_cursor_ = nullptr; // Keeps position when a page turn interrupts counting; closed on leaving the page
    size_t count_root_ = 0; // Root directory being counted
    int count_so_far_ = 0; // Number of valid entries counted so far
    bool names_only_ = false; // Name pages do not read stat or extra metadata
    bool reset_ = true; // Reset directory and counting cursors at the start of a work batch
    unsigned visited_ = 0; // Limit consecutive directory enumeration batches
    unsigned active_generation_ = 0; // Cancellation generation of the worker task
};

/** @brief Cancel all directory pagination and release handles before standby or media switch */
void SdCancelDirectoryPages();
