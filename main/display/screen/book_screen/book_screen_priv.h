#pragma once

#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include <lvgl.h>

#include "book_screen/reader/book_reader_prefs.h"
#include "book_screen/cover/book_cover_geometry.h"
#include "reader/book_library.h"
#include "reader/book_session.h"
#include "reader/reader_types.h"
#include "screen_common.h"
#include "sd_paths.h"
#include "ui_scale.h"

constexpr const char* TAG = "BookScreen";
constexpr const char* kScreenLibrary = "book";         // Reading home page
constexpr const char* kScreenBookshelf = "book_shelf"; // My bookshelf grid
constexpr const char* kScreenDetail = "book_detail";
constexpr const char* kScreenRead = "book_read";
// Lightweight epdfont: resident index + per-page bitmap prewarm (replaces full lv_binfont)
// Naming: misans_{px}_{bpp}.ef, default 25px / 2bpp; actual path is decided by NVS prefs
constexpr const char* kBookFontPath = SD_PATH_BOOK_FONT;
constexpr const char* kBookFontPathAlt = SD_PATH_BOOK_FONT_ALT;
// Source values aligned with 397 book_screen; scaled proportionally to 470 via UiSx/UiSy
constexpr lv_coord_t kListPad = UiSx(16);   // Home/bookshelf outer margin
constexpr lv_coord_t kFooterH = UiSy(36);   // Base slot height for the bookshelf page bar and reading info bar
constexpr lv_coord_t kCoverSpineInset = UiSx(6);  // Spine vertical line inset relative to the left border
constexpr lv_coord_t kRowBorderW = UiSx(2);
constexpr lv_coord_t kRowRadius = UiSx(8);
constexpr lv_coord_t kReadPadTop = kListPad;  // Same as left/right margins
constexpr int kReadFontPageSize = 9; // Reading fonts keep a 3x3 grid
constexpr int kFontListPageSize = 6;         // Fixed rows per page in the settings card font list
constexpr uint32_t kLayoutDebounceMs = 300;   // Lay out only after finger lift and a pause (the timer still waits for the finger)
constexpr uint32_t kLayoutHintTickMs = 2000;  // Staged layout result publishing and hint expiry check
constexpr int64_t kLayoutHintDoneUs = 1500 * 1000;  // Display duration of "Done"

struct ReadFontEntry {
    std::string file;
    int size_px = 0;
};
constexpr lv_coord_t kDetailCoverMaxW = UiSx(152);
constexpr lv_coord_t kDetailCoverMaxH = UiSy(214);

struct BookUiState {
    struct Shelf {
        std::vector<reader::BookInfo> books;
        int selected = -1;
        int list_page = 0;
        int loaded_page = -1; // Page index the current page data belongs to
        std::atomic<bool> screen_change_pending{false}; // Perform the page-turn refresh once the target directory page is ready
        bool directory_loading_shown = false; // Draw the hint only once per wait
        int64_t directory_requested_us = 0; // Delay start for the page-turn loading hint
        bool directory_loading = false; // Current directory page is being read
        bool directory_failed = false; // Reading the current directory page failed
        int list_page_size = 9; // Bookshelf defaults to 3x3; list mode computes by row height
        lv_coord_t shelf_cover_h = 0; // Bookshelf cover height (computed from the usable height of three rows)
        lv_coord_t shelf_content_h = 0; // Usable height below the title row
        int shelf_view = kBookReaderShelfViewCover;
        std::string shelf_dir; // Current directory in list mode (absolute path)
        std::vector<reader::BookDirEntry> shelf_entries;
        lv_obj_t* shelf_title_lbl = nullptr;
        lv_obj_t* shelf_view_cover_btn = nullptr;
        lv_obj_t* shelf_view_list_btn = nullptr;

        enum class NavRoot : uint8_t { kHome = 0, kShelf };
        NavRoot back_root = NavRoot::kHome;

        lv_obj_t* list_scr = nullptr;
        lv_obj_t* list_body = nullptr;
        lv_obj_t* list_footer = nullptr; // Page number; bottom right in multi-select
        lv_obj_t* multi_bar = nullptr;   // Cancel / Select all / Remove
        bool shelf_multi = false;
        bool delete_stopping = false; // UI has requested to stop the current batch
        std::vector<reader::BookDirEntry> shelf_selected; // Store only selected items, kept across pages by path
        int64_t shelf_suppress_click_until_us = 0;
        int shelf_suppress_click_idx = -1;

        // Home recent reads / bookshelf grid: sidecar cover pixels (widgets only reference dsc)
        std::vector<std::unique_ptr<reader::RasterImage>> recent_covers;
        std::vector<std::unique_ptr<reader::RasterImage>> shelf_covers;
        // List/directory: without sidecar, extract embedded covers serially in background; token invalidates late callbacks after page turn/leave
        std::atomic<uint32_t> list_cover_token{0};
        struct ListCoverPending {
            reader::BookInfo info;
            int max_w = 0;
            int max_h = 0;
            lv_obj_t* host = nullptr;
            reader::RasterImage* slot = nullptr;  // recent/shelf/detail_cover, non-owning
        };
        std::vector<ListCoverPending> list_cover_pending;
    } shelf;

    struct Detail {
        lv_obj_t* detail_scr = nullptr;
        reader::RasterImage detail_cover;
        // Without sidecar, fill in the in-file cover in background; token invalidates late callbacks after leaving/switching book
        std::atomic<uint32_t> detail_cover_token{0};
        lv_obj_t* detail_cover_host = nullptr;
        lv_coord_t detail_cover_fw = kDetailCoverMaxW; // Detail cover frame width
        lv_coord_t detail_cover_fh = kDetailCoverMaxH; // Detail cover frame height
        lv_obj_t* detail_title_lbl = nullptr;
        lv_obj_t* detail_meta_lbl = nullptr;
        reader::BookFormat detail_format = reader::BookFormat::kTxt;
    } detail;

    struct Reader {
        std::unique_ptr<reader::BookSession> session;
        lv_obj_t* read_scr = nullptr;
        lv_obj_t* content = nullptr;
        lv_obj_t* text_raster_image = nullptr; // Cleared by the image's DELETE event.
        lv_obj_t* background_layer = nullptr;
        std::shared_ptr<reader::RasterImage> background_image; // Read-only background shared by UI and background page preparation
        lv_obj_t* footer_host = nullptr; // White bottom bar slot; page_label is placed inside it
        lv_obj_t* page_label = nullptr;
        lv_obj_t* title_label = nullptr;
        lv_obj_t* open_bar = nullptr;
        lv_obj_t* open_pct_lbl = nullptr;

        // Reading overlay state machine (none opens a separate screen):
        // kSettings -> floating settings card at the top (over the body text); kToc -> full-page TOC
        enum class ReadChrome : uint8_t {
            kReading = 0,
            kToc,
            kSettings,
        };
        ReadChrome read_chrome = ReadChrome::kReading;
        bool settings_resume_after_open = false;  // Return to the settings card when a full book reopen fails and falls back
        int toc_list_page = 0;
        int toc_page_size = 8;
        lv_obj_t* status_label = nullptr;
        lv_obj_t* status_bar = nullptr;
        lv_obj_t* status_overlay = nullptr;
        lv_coord_t status_h = 0;
        lv_coord_t viewport_w = 0;
        lv_coord_t viewport_h = 0;

        // Async open: worker parses, returns to LVGL via ScreenLvAsync (worker must not call bare lv_async_call)
        std::atomic<bool> opening{false};
        int background_mode = 0; // Published full-page background mode; size is held by the background bitmap
        std::atomic<uint32_t> open_token{0};
        bool prefs_reopen_pending = false; // LVGL: wait for all session/font users before reopen
        lv_timer_t* prefs_reopen_timer = nullptr;
        bool deferred_cleanup = false;  // Leaving while opening: close session/font after it finishes
        reader::BookFormat opening_format = reader::BookFormat::kTxt;

        // TXT param change: preview current page then build index in background; page turns disabled while busy, repeated taps only set again
        std::atomic<bool> layout_busy{false};
        std::atomic<uint32_t> layout_token{0};
        bool layout_again = false;
        bool layout_reload_font = false;
        reader::BookSession::LayoutAnchor layout_anchor{};
        // +/- and font: card text is coalesced; body layout waits for lift + pause; whole-book page table built after the settings card closes
        lv_timer_t* layout_debounce_timer = nullptr;
        bool layout_debounce_reload_font = false;
        // Background rebuild of chapter whole-book page table: does not block page turns (separate from layout_busy)
        std::atomic<bool> chapter_pages_busy{false};
        std::atomic<uint32_t> chapter_pages_token{0};
        // Streaming decode of body illustrations: does not block page turns; token invalidates late callbacks after page turn/leave
        std::atomic<bool> page_image_busy{false};
        std::atomic<uint32_t> page_image_token{0};
        std::atomic<bool> page_image_abort{false};
        bool page_image_again = false;
        struct PageImagePending {
            std::string href;
            int max_w = 0;
            int max_h = 0;
            lv_obj_t* slot = nullptr; // Placeholder container; validity checked again in callback
        };
        std::vector<PageImagePending> page_image_pending;
        // Next to the total page count in the bottom bar: laying out / done
        lv_timer_t* layout_hint_timer = nullptr;
        int64_t layout_hint_done_until_us = 0;
        // Periodic refresh when the bottom bar shows time/battery (about 30s on e-ink)
        lv_timer_t* footer_clock_timer = nullptr;

        // Reading time checkpoint: started/stopped only by the LVGL task; periodically fold + write .pos
        lv_timer_t* read_time_ckpt_timer = nullptr;
        bool powering_off = false; // UI: after shutdown pause, standby polling must not resume reading
        bool standby_paused = false; // UI: after cancel, wait for the existing worker to finish and block new tasks
        bool standby_detached = false; // UI: font and SD handles are closed
        bool reading_paused_by_standby = false; // Stop the clock on entering standby; can resume on exiting standby
    } reader;

    struct Settings {
        reader::RasterImage reader_sheet_cover;
        int reader_settings_page = 0; // Current subpage of reading settings, 0 is the card entry
        int reader_tab = 4; // 0 toc, 1 font, 2 bookmark, 3 settings, 4 default duration
        int bookmark_group=0;
        bool bookmark_multi=false;
        std::vector<uint32_t> bookmark_selected;
        std::string bookmark_ui_path;
        bool reader_sheet_scrolling = false;
        bool reader_eye_mode = false;
        int reader_eye_previous_cct = 3; // FrontlightCct::kOff
        lv_obj_t* reader_sheet_body = nullptr;
        lv_obj_t* reader_sheet_scroll = nullptr;
        lv_coord_t reader_scroll[5] = {};
        lv_coord_t reader_scroll_last = 0;
        lv_obj_t* settings_sheet = nullptr;  // Floating settings card (over the body text)
        // Settings card widget cache: font paging / margin and line spacing +/- refresh in place, avoiding a full card clean
        struct SheetFontRow {
            lv_obj_t* row = nullptr;
            lv_obj_t* name = nullptr;
            lv_obj_t* px = nullptr;
            lv_obj_t* check = nullptr; // Multi-select checkbox
        };
        SheetFontRow sheet_font_rows[kFontListPageSize]{};
        lv_obj_t* sheet_font_title = nullptr; // "Font" / "N selected"
        lv_obj_t* sheet_font_page_prev = nullptr;
        lv_obj_t* sheet_font_page_next = nullptr;
        lv_obj_t* sheet_font_page_lab = nullptr;
        lv_obj_t* sheet_font_multi_bar = nullptr; // Action row inserted in multi-select: Cancel / Select all / Remove
        lv_obj_t* sheet_margin_value = nullptr;
        lv_obj_t* sheet_margin_dec = nullptr;
        lv_obj_t* sheet_margin_inc = nullptr;
        lv_obj_t* sheet_margin_bound = nullptr;
        lv_obj_t* sheet_gap_value = nullptr;
        lv_obj_t* sheet_gap_dec = nullptr;
        lv_obj_t* sheet_gap_inc = nullptr;
        lv_obj_t* sheet_gap_bound = nullptr;
        lv_obj_t* sheet_fl_bright_value = nullptr; // Frontlight brightness text
        std::vector<ReadFontEntry> font_entries;
        int64_t font_requested_us = 0; // Short cache handoff keeps the original grid
        bool font_loading_shown = false; // Avoid refreshing the loading hint repeatedly
        bool font_scan_loading = false; // Background font directory scan not yet published
        bool font_scan_failed = false; // Scan or task creation failed; container shows an error hint
        int font_list_page = 0;  // Settings card font list page number
        bool font_multi = false;
        std::vector<std::string> font_selected; // Selected font file names, kept across pages
        int64_t font_suppress_click_until_us = 0;
        int font_suppress_click_idx = -1;
        bool font_suppress_next_click = false; // After long press enters multi-select, swallow the spurious CLICKED on release
    } settings;

    struct Ttf {
        enum class TtfMode : uint8_t { kNone, kList, kConfirm, kProgress, kResult };
        TtfMode ttf_mode = TtfMode::kNone;
        lv_obj_t* ttf_page_label = nullptr; // Import directory page number
        bool ttf_loading = false; // Current import directory page is being read
        bool ttf_failed = false; // Reading the current import directory page failed
        std::vector<std::string> ttf_files;
        std::vector<std::string> ttf_selected; // Selected source font file names, kept across pages
        bool ttf_multi = false; // Source font multi-select mode is independent of the selected count
        int ttf_page = 0;
        std::string ttf_pick;      // Selected font file name (inside fonts_ttf)
        int ttf_size_px = 40;      // Confirm page stepper: 20-80, default 40; outputs only one size
        bool ttf_result_ok = false;
        lv_obj_t* sheet_font_import = nullptr; // "Import TTF" on the right of the font title row
        lv_obj_t* ttf_sheet = nullptr;
        struct TtfRow {
            lv_obj_t* row = nullptr;
            lv_obj_t* name = nullptr;
        };
        TtfRow ttf_rows[kFontListPageSize]{};
        lv_obj_t* ttf_bar = nullptr;
        lv_obj_t* ttf_pct_lbl = nullptr;
        lv_obj_t* ttf_msg_lbl = nullptr;
        lv_obj_t* ttf_size_value = nullptr;
        lv_obj_t* ttf_size_dec = nullptr;
        lv_obj_t* ttf_size_inc = nullptr;
        lv_timer_t* ttf_poll_timer = nullptr;
        int64_t ttf_progress_ui_us = 0; // Last update time of the conversion progress UI
    } ttf;

    struct Tap {
        enum class TapZoneUi : uint8_t { kClosed, kGrid, kPick };
        TapZoneUi tap_zone_ui = TapZoneUi::kClosed;
        int tap_zone_pick_cell = -1;
        lv_obj_t* tap_zone_sheet = nullptr;
    } tap;

    using NavRoot = Shelf::NavRoot;
    using ReadChrome = Reader::ReadChrome;
    using TtfMode = Ttf::TtfMode;
    using TapZoneUi = Tap::TapZoneUi;
    using ListCoverPending = Shelf::ListCoverPending;
    using SheetFontRow = Settings::SheetFontRow;
    using PageImagePending = Reader::PageImagePending;
    using TtfRow = Ttf::TtfRow;
};

enum class ReaderGeomMode : uint8_t { kImmersive = 0, kOverlayList };

extern ScreenPaintCoalesce s_reader_paint;
extern ScreenPaintCoalesce s_library_paint;
extern ScreenPaintCoalesce s_shelf_check_paint;
extern ScreenPaintCoalesce s_toc_paint;
extern ScreenPaintCoalesce s_settings_sheet_paint;

/** @brief Library UI singleton state */
BookUiState& Book_State();
/** @brief Whether this is an overlay chrome such as TOC/settings */
bool IsReadOverlayChrome(BookUiState::ReadChrome c);
/** @brief Refresh body geometry from prefs (must be on the LVGL task) */
lv_coord_t ReaderFooterHeight();
void ApplyReaderPageGeometry(ReaderGeomMode mode);
/** @brief Resize top bar/bottom bar/settings card after orientation change (landscape card scrollable) */
void ApplyReaderChromeSize();

/** @brief Usable side length inside the cover frame */
inline int CoverFrameInner(lv_coord_t outer) {
    const lv_coord_t inset = 2 * kCoverFrameBorder;
    return static_cast<int>(outer > inset ? outer - inset : 1);
}
