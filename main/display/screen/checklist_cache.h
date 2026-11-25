/*
 * Daily checklist memory cache: written after network fetch at boot / on entering Baiwen page;
 * TaskScreen / StandbyScreen only read and display, no further HTTP.
 * Entry buffers live in SPIRAM to avoid using internal DRAM.
 */
#pragma once

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define CHECKLIST_CACHE_TITLE_LEN 96   // Title buffer length
#define CHECKLIST_CACHE_STATUS_LEN 16  // Status string buffer length
#define CHECKLIST_CACHE_DATE_LEN 16    // planDate buffer length
#define CHECKLIST_CACHE_TIME_LEN 16    // planTime buffer length
#define CHECKLIST_CACHE_ID_LEN 48      // Entry id (used by complete/delete API)
#define CHECKLIST_CACHE_MAX_ITEMS 64   // Maximum cached entries

typedef struct {
    char id[CHECKLIST_CACHE_ID_LEN];           // Server-side entry id
    char title[CHECKLIST_CACHE_TITLE_LEN];     // Title
    char status[CHECKLIST_CACHE_STATUS_LEN];   // pending / done, etc.
    char plan_date[CHECKLIST_CACHE_DATE_LEN];  // Planned date
    char plan_time[CHECKLIST_CACHE_TIME_LEN];  // Planned time
} checklist_cache_item_t;

/**
 * @brief Clear and begin writing (entries stored in SPIRAM)
 */
void checklist_cache_begin(void);

/**
 * @brief Append one entry; ignored beyond MAX
 * @param id Entry id, may be nullptr (without id it cannot be completed/deleted)
 * @param title Title, may be nullptr
 * @param status Status string, may be nullptr
 * @param plan_date Planned date, may be nullptr
 * @param plan_time Planned time, may be nullptr
 * @return true if written
 */
bool checklist_cache_append(const char* id, const char* title, const char* status,
                            const char* plan_date, const char* plan_time);

/**
 * @brief Finish writing and mark ready (n=0 allowed)
 */
void checklist_cache_end(void);

/**
 * @brief Whether any write has happened (including a successful empty-list fetch)
 * @return true if ready
 */
bool checklist_cache_ready(void);

/**
 * @brief Copy all entries to out (for the checklist App)
 * @param out Output buffer
 * @param max_out Maximum entries
 * @return Number of entries actually copied
 */
size_t checklist_cache_copy_all(checklist_cache_item_t* out, size_t max_out);

/**
 * @brief Copy uncompleted entries to out (for the standby page)
 * @param out Output buffer
 * @param max_out Maximum entries
 * @return Number of entries actually copied
 */
size_t checklist_cache_copy_pending(checklist_cache_item_t* out, size_t max_out);

/**
 * @brief Under lock, count today's items plus all completed and uncompleted; returns false if no cache
 * @param date Today's date (YYYY-MM-DD); if empty or invalid, today's count is 0 without affecting the totals
 */
bool checklist_cache_counts(const char* date, size_t* today, size_t* done, size_t* pending);

#ifdef __cplusplus
}
#endif
