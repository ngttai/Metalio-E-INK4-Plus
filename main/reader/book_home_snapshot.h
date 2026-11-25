#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace reader {
namespace book_home_snapshot {

/** Recent-reading MRU limit (home page shows the first 2; NVS keeps 4 for rotation) */
constexpr size_t kRecentMax = 4;
/** Number of "recent reading" slots on the home page */
constexpr size_t kRecentDisplayMax = 2;

/**
 * Reading home snapshot (orthogonal to the library list cache):
 * - Recent reading: NVS MRU (paths relative to books/), rotated only when progress is actually written; not shown if empty
 * - Aggregate stats: keep the existing summary, incrementally updated after a book's progress is saved; the home page never walks all .pos files
 *
 * Flash/NVS taboo: never call nvs_* directly on LVGL paths (stack often in PSRAM).
 * HydrateFromNvs() must first run on a DRAM-stack task; UI only touches memory; persisting goes through an async DRAM task.
 */

struct WeekStats {
    bool valid = false; // local date trusted and NVS hydrated
    uint32_t dates[7] = {}; // Monday through Sunday
    uint32_t seconds[7] = {};
    uint64_t total_seconds = 0;
    uint32_t undated_seconds = 0; // retained until a trusted calendar date becomes available
};

/** Add only the newly folded seconds; shares the existing NVS worker. */
void AddDailyReadingSeconds(uint32_t date, uint32_t seconds);
/** Memory-only current calendar week; no UI-side NVS access. */
WeekStats LoadWeekStats();

struct AggregateStats {
    bool valid = false;
    uint32_t total_seconds = 0;
    int finished_count = 0;
};

/**
 * Load from NVS into memory (idempotent).
 * May only be called from internal-RAM-stack tasks (main_task / book_prog_sync etc.), never from LVGL.
 */
void HydrateFromNvs();

/** Call after a successful SaveProgress: moves the book to the MRU head; skipped if already first. Persisted asynchronously. */
void NoteOpenedBook(const char* book_abs_path);

/** Call after deleting a book: removes the path from the MRU. Persisted asynchronously. */
void RemoveBook(const char* book_abs_path);

/**
 * On book deletion, subtract the book's contribution from aggregate stats (must be obtained via Peek before unlinking .pos).
 * No-op if there is no valid snapshot or seconds/finished is 0. Persisted asynchronously.
 */
void SubtractAggregateContribution(uint32_t reading_seconds, bool finished);

/**
 * Read the absolute paths of recent reading (memory only; empty if not hydrated).
 * Does not access SD; file existence is checked in the background on open.
 */
size_t LoadRecentAbsPaths(std::vector<std::string>& out);

/** @brief Read only the in-memory recent-reading path without checking disk; returns an empty string if no memory record */
std::string LoadLatestAbsPath();

/** Memory only; valid=false if not hydrated. */
AggregateStats LoadAggregateStats();

/** @brief Incrementally update existing stats after a book's progress is saved, without walking the library */
void UpdateAggregateProgress(uint32_t old_seconds, bool old_finished, uint32_t seconds, bool finished);

}  // namespace book_home_snapshot
}  // namespace reader
