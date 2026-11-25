#pragma once

#include "lvgl.h"

// Reader app: home (continue reading / time / finished / my shelf / two recently read) -> shelf grid -> detail -> body.
// Covers: synchronously read .a2l8/legacy .a2i1; without a sidecar show a placeholder, extract the embedded cover in the background, write back .a2l8 and refresh the slot (list is serial to avoid stutter).
// The body "Opening" step handles BookSession::Open; on success writes back title/author and may add the EPUB/.ebook sidecar.
// Body: no top bar by default; tapping the 3x3 grid "Menu" zone brings up the floating layout card at the bottom (covers the body without pushing content);
// Card: font list tap to select / long press multi-select for batch removal (in multi-select an action row appears under the title, ▲▼ still turn pages), margin/line spacing ±, bottom bar info multi-select (chapter name/time/progress/battery), underline off/solid/dashed, bottom bar "TOC" "Touch zones"; tap blank body area or vk to close;
// Single tap on the body menu zone: show the top status bar and front light panel; in both landscape and portrait also show the bottom reading time, progress and four actions; tap the body again to close.
// In landscape, tapping any bottom item auto-closes the front light; in portrait, TOC/bookmarks, orientation switch, TTF import and touch zone config also auto-close it.
// TOC: card "TOC" opens a full page (cover + title moved down 12px from top, max three lines with ellipsis, + author moved up 12px from bottom, single line with ellipsis, unknown shows "Unknown", + chapter list, TXT with page numbers);
// Layout change: first recompute the current page for instant preview (card stays open); TXT then rebuilds the page table in the background aligned to the anchor; chapter-based books re-lay out the current chapter synchronously.
// After the body opens successfully, reading seconds accumulate (wall clock); on exit and about every 45s checkpoint, write .pos in settings/books (POS3: lifetime + today);
// Stop the clock on entering standby; on leaving standby resume if still in the body.
// Book push sync is in the "Transfer" app; this app only reads the local library.
// Navigation convention: reader home is the app root; short press vk_home: body -> detail -> (shelf or home) -> system home;
// Long press vk_home: handed to the default policy for one-key return to the system home (does not enter Baiwen); vk_prev goes back one level within the subsystem;
// Home falls through to the system home; long press prev/next on the shelf turns grid pages;
// TOC/body long press prev/next: +/-10 pages every 1s from press; in the body volume+ = previous page, volume- = next page (including long-press continuous turning).
// Font / line spacing / margins / bottom bar fields / underline preferences are written to NVS by the body floating layout card; settings card vk_prev cancels batch first during font multi-select.
class BookScreen {
public:
    /** @brief Create the reader app root page */
    static lv_obj_t* Create();

    /** @brief Resume the most recent book directly; return to the reader home when there is no valid record */
    static lv_obj_t* CreateLatest();

    /** @brief Read and consume the shutdown resume record on the startup thread with an internal RAM stack */
    static bool LoadBootResume();
    /** @brief After SD is ready, restore the reading page from before shutdown; return to home when there is no valid book */
    static lv_obj_t* CreateBootResume();
    /** @brief Pause reading and save the shutdown state while holding the UI lock; returns true when done */
    static bool PreparePowerOff();

    /** @brief In immersive body reading (excluding TOC/settings overlays); volume keys turn pages */
    static bool IsReadingActive();

    /** @brief On the body screen (including TOC/settings overlays); used for reader gray AA refresh */
    static bool IsReadScreenActive();

    /** @brief Virtual key override: registered to VkKey_AttachScreen.on_key; returns true if consumed */
    static bool OnVkKey(const char* key_name);

    /** @brief BOOT short press: toggles the floating layout card in the body; not consumed on other pages */
    static bool OnBootClick();
    /**
     * @brief BOOT long press: enter Baiwen (body saves to disk and releases the session first); cover vk_home long press does not enter Baiwen
     * @note Cover prev/next long press: library/TOC/body +/-10 pages every 1s from press, stops on release
     */
    static bool OnBootLongPress();
    /** @brief Virtual key long press; returns true if consumed */
    static bool OnVkKeyLongPress(const char* key_name);
    /** @brief Virtual key release; returns true if consumed */
    static bool OnVkKeyPressUp(const char* key_name);

    /** @brief Enter standby: stop the clock and cancel background work, then close resources asynchronously when done. */
    static void OnEnterStandby();
    /** @brief After wake, wait for old tasks to exit, then restore resources, timing and unfinished layout. */
    static void OnResumeFromStandby();
    /** @brief UI Tick non-blocking check of standby finalization; after tasks end, close resources or resume layout. */
    static void PollStandbyWork();
};
