#pragma once

#include "lvgl.h"

// ---------------------------------------------------------------------------
// TaskScreen (e-ink - daily checklist)
//
// - Shows checklist_cache; entering the page reads only the cache, shows the empty state without cache (no active fetch on this page)
// - Cache: EnsureCacheSynced() at boot (lv_async list refresh if already on this page); RequestCacheRefresh() when entering Baiwen etc.
// - "Refresh" on the right of the page-number row: EnsureNetworkReady if offline; GET refreshes the cache (3s throttle); release the network and start the keep-net timer after the result is on screen
// - Tapping an item opens an action box: in progress shows "Complete todo" + "Delete todo"; completed shows only "Delete todo"
// - Long press an item to enter multi-select and select it; tap a row or box to toggle; in-frame "Cancel/Remove/Complete" batch (no Complete on the Completed tab)
// - Top tabs; list does not scroll, vk_prev/vk_next turn pages (long press for continuous paging); in multi-select vk_prev on the first page cancels multi-select; vk_home goes home
// - Action hints appear later on the title line (not covering the list or the page number), success/error hide after about 2s; empty-list errors show only one line
// - No back button; tap the dot-pattern mask outside the dialog to close
// - Bottom bar: the outer frame wraps the todo list + refresh/batch; page number outside the frame
// ---------------------------------------------------------------------------
class TaskScreen {
public:
    static lv_obj_t* Create();
    /**
     * @brief Whether currently on the daily checklist page
     */
    static bool IsActive();
    /**
     * @brief GET the checklist in the background and write checklist_cache (may be called outside the checklist page)
     * @note Must be triggered from a DRAM-stack context (e.g. Application::Schedule); do not Ensure the network directly on the LVGL/PSRAM stack
     */
    static void RequestCacheRefresh();
    /**
     * @brief Synchronously GET the checklist into the cache (call after boot network connection succeeds)
     */
    static void EnsureCacheSynced();
    /**
     * @brief Refresh this page's list from checklist_cache (no network)
     */
    static void ReloadFromCache();
    /**
     * @brief After standby wakeup: reload from the cache if still on the checklist page
     */
    static void OnResumeFromStandby();
};
