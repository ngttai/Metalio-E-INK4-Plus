#pragma once

#include <cstdint>
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "ebook_document.h"
#include "book_disk_cache.h"
#include "book_toc.h"
#include "epub_document.h"
#include "lvgl.h"
#include "reader_types.h"
#include "book_bookmarks.h"
#include "txt_chapter.h"

namespace reader {

// Unified reading session: TXT / EPUB / EBOOK, pagination, page turning, cover and illustration decoding.
//
// TXT large-file strategy (true streaming):
// - On open, show the current page first; the existing layout task builds the SD line index and page index in a single pass
// - Never keep the full text (GB18030 or UTF-8) in RAM
// - CurrentPageData() does per-line seek+read+transcode, materializing only the current page
// - Paragraphs split by \\n: paragraph start indented by a two-character-width pad; blank source lines only split paragraphs, no placeholder lines rendered
// - Flush-left chapter TOC (Chapter N / Episode N / short numeric chapter names) is scanned in the same pass as pagination and written to .idx
// - Param change: instant preview of the current page + full index rebuild in background; preview state allows streaming adjacent-page turns (short history back)
// - Index can be cached on SD: `<book name>.txt.idx` in the same directory as the txt (library at /sdcard/metalio/e-ink/books)
// - Reading state: .pos saved under settings/books keyed by the book's relative path (POS3 with optional TXT byte anchor), resumed on next open
//   Reads POS1/POS2 for compatibility; always writes POS3
//
// EBOOK: per-chapter fseek + chunked zlib; in-chapter text and images paginated as ContentBlock (same path as EPUB).
// Paragraph indent: strip leading whitespace from the source; renderer applies a two-character-width pad_left (same strategy as TXT).
// On open, lightly filter empty chapters using index flags/uncompressed_total, instead of fully decompressing to scan chapters.
// Huge chapters: parsed by physical block/HTML stream, paginated body text goes to SD; memory keeps only a fixed window and the current page.
// Whole-book page count: open reads only .cpg; on miss estimate first, background counts pages per chapter and writes the cache; also recomputed in background after param changes.
// Background page counting and chapter reads are serialized; UI navigation cancels the scan first, then an independent cursor prepares the page asynchronously.
//
// Reading duration (per book):
// - Lifetime total reading_seconds_: not cleared across days; memory reset only at Close/Open boundaries, restored from .pos after Open
// - Daily daily_seconds_: lazily cleared on local calendar day (YYYYMMDD) rollover; with an invalid clock (unsynced) the day is not accumulated and the on-disk day stamp is not wrongly cleared
// - StartReadingClock only after the UI decides "readable body is ready"; StopReadingClock / Close persists before exit
// - On entering standby the UI stops the clock, and Starts again on exit (so light-sleep wall time is not counted as reading time)
// - Accumulated with esp_timer wall clock (not +1 per second); SaveProgress folds before writing, supporting periodic checkpoints
// - Day rollover is checked on Open / fold / Save / Peek daily paths; does not depend on a boot-time library scan
class BookSession {
public:
    BookSession() = default;
    ~BookSession();

    BookSession(const BookSession&) = delete;
    BookSession& operator=(const BookSession&) = delete;

    /**
     * @brief Set the pagination advance font and the draw font used for safe letter-spacing checks
     * @param glyph_font Full glyph font; if null the pagination font is used; the caller guarantees the font stays valid for the session
     */
    void SetFont(const lv_font_t* font, const lv_font_t* glyph_font = nullptr) {
        font_ = font;
        glyph_font_ = glyph_font ? glyph_font : font;
    }
    void SetVerticalWriting(bool vertical) {
        vertical_writing_ = vertical && !page_images_mode_;
        SetViewport(physical_w_, physical_h_);
    }
    bool VerticalWriting() const { return vertical_writing_; }
    void SetViewport(lv_coord_t width, lv_coord_t height) {
        if (physical_w_ != width || physical_h_ != height) ClearPageImageCache();
        physical_w_ = width;
        physical_h_ = height;
        // Each vertical column is paginated as a line in a transposed viewport.
        viewport_w_ = vertical_writing_ ? height : width;
        viewport_h_ = vertical_writing_ ? width : height;
    }
    lv_coord_t ViewportWidth() const { return physical_w_; }
    lv_coord_t ViewportHeight() const { return physical_h_; }
    /** @brief Set the relative line-box density percentage and extra paragraph spacing; affects the pagination fingerprint. */
    void SetLineSpacing(int spacing_percent, lv_coord_t para_gap) {
        line_spacing_percent_ = page_images_mode_ ? 0 : std::clamp(spacing_percent, 0, 100);
        para_gap_ = page_images_mode_ ? 0 : std::max<lv_coord_t>(0, para_gap);
    }
    /** @brief Set continuous layout parameters shared by pagination and drawing. */
    void SetTextStyle(const TextStyle& style) { text_style_ = style; }
    /** @brief Get a snapshot of the current session's layout and drawing parameters. */
    const TextStyle& Style() const { return text_style_; }
    int LineSpacingPercent() const { return line_spacing_percent_; }
    lv_coord_t ParaGap() const { return para_gap_; }

    // Open progress 0-100; may be called back on a non-LVGL thread, the caller posts to the UI itself.
    using OpenProgressFn = void (*)(int percent, void* user);
    void SetOpenProgress(OpenProgressFn fn, void* user) {
        progress_fn_ = fn;
        progress_user_ = user;
    }

    bool Open(const BookInfo& info);
    #ifndef EBOOK_EMULATOR
    /** @brief Delete the book and associated data and update reading stats; refuses deletion while opening or reading. */
    static bool DeleteFile(const char* book);
    #endif
    void Close();
    /** @brief Stop the clock and commit the final progress snapshot, so deferred destruction does not overwrite a new session's progress. */
    bool PrepareClose();
    bool IsOpen() const { return open_; }
    /** @brief Specific reason for the most recent open or body load failure. */
    BookReadError Error() const { return error_; }

    const BookInfo& Info() const { return info_; }
    const std::string& Title() const { return display_title_; }
    const std::string& Author() const { return display_author_; }

    bool EnsureCover(int max_w, int max_h);
    const RasterImage& Cover() const { return cover_; }

    int PageCount() const;
    int CurrentPage() const;
    /** Whole-book page count (TXT=PageCount; chapter books=sum of chapter page counts, estimated when not ready) */
    int BookPageCount() const;
    /** Whole-book current page, 0-based (TXT=CurrentPage; chapter books=sum of previous chapter pages + page in chapter) */
    int BookCurrentPage() const;
    /** @brief Jump to the given page in the chapter; the caller saves progress after successful navigation. */
    bool GoToPage(int page);
    /** @brief Jump to a whole-book position by per-mille; the caller saves progress after successful navigation. */
    bool GoToReadingProgress(int progress_x10);
    /** @brief Turn forward, loading the next chapter if needed; does not save progress automatically. */
    bool NextPage();
    /** @brief Turn backward, loading the previous chapter if needed; does not save progress automatically. */
    bool PrevPage();
    enum class NavigationKind {
        kRefresh, // Re-materialize and draw the current position
        kDelta, // Relative page delta
        kToc, // TOC entry index
        kProgress, // Whole-book progress, per-mille
        kBookmark, // Bookmark ID
        kChapterDelta, // Relative TOC entry delta
    };
    /** @brief Create an independent navigation cursor on the UI without disk reads; the source session and fonts must be kept until the cursor is destroyed. */
    std::unique_ptr<BookSession> CreateNavigationCursor(NavigationKind kind, int& value) const;
    /** @brief On the worker task, load cursor indexes, navigate and materialize the target page without modifying the source session. */
    bool PrepareNavigation(NavigationKind kind, int value, const std::atomic<bool>* cancelled = nullptr);
    /**
     * @brief On the UI, publish the cursor position and read cache; old resources go back to the cursor for background cleanup.
     * @return true if session and cache match and publishing succeeded.
     */
    bool CommitNavigation(BookSession& cursor);
    /** Whether it can still turn forward (including across chapters), without changing state */
    bool HasNextPage() const;
    /** Whether it can still turn backward (including across chapters), without changing state */
    bool HasPrevPage() const;

    const Page* CurrentPageData() const;
    const BookBookmarkStore& BookmarkStore() const { return bookmarks_; }
    bool CaptureBookmarkRange(BookSourcePosition& first,BookSourcePosition& end) const;
    uint32_t CurrentPageBookmarkId() const;
    bool AddCurrentPageBookmark(std::string& error);
    bool RemoveBookmarks(const std::vector<uint32_t>& ids,std::string& error) { return bookmarks_.Remove(ids,error); }
    bool GoToBookmark(uint32_t id);

    bool LoadPageImage(const std::string& href, int max_w, int max_h, RasterImage& out);

    /** @brief Match the page image cache by resource path and target box; on hit copy to out, no disk read */
    bool TryCopyCachedPageImage(const std::string& href, int max_w, int max_h, RasterImage& out) const;

    /** @brief Query the page image cache and update usage order without copying pixels; callable from the decode task */
    bool HasCachedPageImage(const std::string& href, int max_w, int max_h) const;
    /** @brief Return the one-sided prefetch count based on available PSRAM, max 10; reduced or stopped when memory is tight */
    int PageImagePrefetchRadius() const;
    /** @brief Release the page image cache, used as fallback when decode memory is insufficient and for resource cleanup */
    void ClearPageImageCache();
    /** @brief Write a raw page image into the cache, evicting old images per memory budget; callable from the decode task */
    void SetCachedPageImage(const std::string& href, int max_w, int max_h, RasterImage&& img);

    int ChapterIndex() const { return chapter_index_; }
    int ChapterCount() const { return chapter_count_; }

    // Unified TOC (TXT parsed TOC / EPUB, EBOOK chapter table). Count=0 when there is no TOC.
    int TocCount() const;
    const TocEntry* TocAt(int index) const;
    /** @brief Check whether the first TOC target lies after the first page of the book */
    bool TocStartsAfterFirstPage() const;
    /** @brief Get the TOC first-page entry title by book language; without a language declaration, infer from the TOC text */
    const char* TocHomeTitle() const;
    // TOC entry for the current reading position; -1 if none.
    int CurrentTocIndex() const;
    // Jump to the TOC entry's start page (TXT) or spine/ebook chapter.
    bool GoToToc(int index);
    // For the footer: current chapter name (may be truncated); empty string when there is no TOC.
    std::string CurrentTocTitle() const;
    // Whole-book reading progress x10 (0-1000, one decimal place).
    int ReadingProgressX10() const;

    // Single-image-page EPUB / .ebook whole-page picture books: fit to the reading area, text settings do not affect layout.
    bool IsPageImagesMode() const { return page_images_mode_; }

    // Peek .pos on SD; returns -1 if no valid progress (or old version without percentage field); otherwise 0-1000.
    static int PeekReadingProgressX10(const char* book_path);
    // Peek lifetime total reading seconds; returns 0 if no .pos / old POS1 without duration field.
    static uint32_t PeekReadingSeconds(const char* book_path);
    // Peek a book's daily reading seconds; non-POS3, invalid clock, or day stamp not today -> 0 (Peek does not modify disk).
    static uint32_t PeekReadingDailySeconds(const char* book_path);

    // Open .pos once to get progress/lifetime/daily (for batch paths such as boot reporting, avoiding three opens).
    struct ProgressPeek {
        int progress_x10 = -1;       // -1=no valid percentage
        uint32_t reading_seconds = 0;
        uint32_t daily_seconds = 0;  // Already filtered by "is today"
    };
    static ProgressPeek PeekProgress(const char* book_path);

    // In-memory lifetime total seconds (an active clock segment not yet folded needs Stop/Save first to be complete).
    uint32_t ReadingSeconds() const { return reading_seconds_; }
    // In-memory daily seconds (same as above; unfolded segments not counted; day rollover handled by EnsureDailyBucket).
    uint32_t ReadingDailySeconds() const { return daily_seconds_; }

    // Start/stop this segment's reading wall clock (idempotent). Stop folds into lifetime total and daily (when the clock is valid).
    void StartReadingClock();
    void StopReadingClock();
    /** @brief Whether this segment's reading wall clock is accumulating */
    bool IsReadingClockActive() const { return reading_clock_active_; }

    /**
     * @brief Commit a POS3 progress snapshot; pending writes for the same book are merged and persisted by the storage task.
     * @return true if the snapshot was accepted; the simulator returns the disk write result directly.
     */
    bool SaveProgress();

    /** @brief Close book/font FILE* before unmounting SD for light sleep (keeps pagination and metadata) */
    void DetachSdHandles();
    /** @brief Re-fopen the book file handle after SD remount */
    bool ReattachSdHandles();

    /** Layout anchor: TXT uses source bytes; chapter books prefer content block and in-block offset. */
    struct LayoutAnchor {
        bool valid = false;
        bool txt = false;
        uint32_t txt_byte_off = 0;
        bool txt_at_para_start = true;  // Whether the anchor line is a paragraph start (determines first-line indent)
        int chapter = 0;
        int page = 0;
        int page_count = 1;
        uint32_t source_block = UINT32_MAX, source_offset = 0; // Stable source position of the chapter page start
        bool source_para_start = true; // Whether the page start needs paragraph indent
    };

    LayoutAnchor CaptureLayoutAnchor() const;
    /** @brief Whether TXT indexing or current chapter relayout still needs to finish in background */
    bool LiveRelayoutPending() const { return live_preview_active_ || chapter_relayout_pending_; }
    /** @brief Whether the current chapter is waiting to prepare its first readable page with new params. */
    bool NeedsCurrentPagePreview() const { return chapter_preview_pending_; }
    /** @brief The current chapter already has a new-param preview page; full pagination may continue in background. */
    bool HasCurrentPagePreview() const { return !txt_mode_ && live_preview_active_ && !chapter_preview_pending_; }
    void ClearLivePreview();
    /** @brief After a TXT param change, the existing layout task rebuilds the SD page table */
    bool NeedsTxtIndexRebuild() const { return txt_mode_ && !txt_empty_; }
    /** @brief After a chapter-book param change, relayout the current chapter first, then the existing page-count task updates the whole-book page count */
    bool NeedsChapterPageRebuild() const;
    /** @brief Abort whole-book page counting, keeping chapter results already completed under the same layout. */
    void AbortChapterPageTable();
    /** @brief Invalidate the whole-book page table and pending results when layout params change. */
    void InvalidateChapterPageTable();
    /** @brief Request the TXT scan to pause at a safe point; returns whether the pause was confirmed; for foreground preview navigation only. */
    bool PauseTxtPaginate();
    /** @brief Resume the same TXT scan, keeping file position, index and line-wrap state. */
    void ResumeTxtPaginate();
    /** @brief Cancel the TXT scan on param change or leaving the page, so the background task exits. */
    void AbortTxtPaginate();
    /** @brief Cancel and block background layout during standby; must wait for the old task to end before resuming. */
    void SetBackgroundPaused(bool paused);

    /**
     * @brief Record the current content position on the UI and hand it to the page task to prepare a new-param preview
     * @param anchor_inout May be null on input; on success writes the anchor for TXT background alignment
     * @return Keeps the current page first; later the existing layout task calls FinishLiveRelayout to finish the index or chapter relayout
     */
    bool BeginLiveRelayout(LayoutAnchor* anchor_inout);

    /**
     * @brief Rebuild the TXT index or current chapter in the existing layout task and align the anchor
     * @note Uses an independent FILE* meanwhile; may pause for foreground preview; the preview is cleared after the result is committed via the UI.
     */
    bool FinishLiveRelayout(const LayoutAnchor& anchor);
    /** @brief Publish completed layout results on the UI task, so the background never replaces the page being displayed. */
    void CommitLiveRelayout(const LayoutAnchor& anchor);
    /** @brief Take bounded batches of TOC and page-count results on the UI task, without waiting for whole-book layout to finish. */
    bool PollLayoutProgress();
    /** @brief Page count is still extrapolated from the scan prefix; should be marked as estimated when displayed. */
    bool PageCountsEstimated() const { return LiveRelayoutPending() || NeedsChapterPageRebuild(); }
    /**
     * @brief Fill in unknown chapter page counts on the worker task; after abort, completed chapters are kept for the next resume.
     * @note Does not change the current pages_/reading position; after the foreground requests abort, waits asynchronously for the task to end.
     */
    bool FinishChapterPageTable();
    /** On open: only try .cpg; on miss returns false (left to background FinishChapterPageTable) */
    bool WarmChapterPageTableFromCache();

private:
    bool CloseSdHandles();
    const BookSession* navigation_source_ = nullptr; // Source session of the background read-only cursor
    const std::atomic<bool>* navigation_cancelled_ = nullptr; // Cancel flag valid only during page preparation
    bool txt_preview_relayout_pending_ = false; // Post-param-change preview is computed by the foreground worker task
    bool navigation_replaced_pages_ = false; // Cursor has built the new chapter
    LayoutAnchor navigation_anchor_; // Source position anchor of the published page
    BookSourcePosition navigation_bookmark_; // Single bookmark position for the navigation request
    BookBookmarkStore bookmarks_;
    // Matches the permanent index's 6-byte line record, so it can be read directly via window.
    struct __attribute__((packed)) TxtLineRef {
        uint32_t off = 0;
        uint16_t len = 0;
    };

    // .pos parse snapshot (off-heap; shared by Peek/Open, avoiding three divergent fread paths)
    struct PosFileData {
        char magic[4] = {};
        uint32_t chapter = 0;
        uint32_t page = 0;
        uint32_t pct_x10 = 0;
        bool has_pct = false;
        uint32_t reading_seconds = 0;
        bool has_seconds = false;
        uint32_t day_id = 0;
        uint32_t daily_seconds = 0;
        bool has_daily = false;
        bool has_txt_anchor = false; // Whether a usable TXT source byte anchor exists
        uint32_t txt_anchor = 0; // TXT page-start source byte
        bool txt_para_start = true; // Whether the anchor is a paragraph start
    };
    enum class PosLoadStatus : int8_t { kMissing = 0, kInvalid = -1, kOk = 1 };

    bool OpenImpl(const BookInfo& info);
    bool OpenTxt(const char* path, size_t known_size = 0);
    bool OpenEpub(const char* path);
    bool OpenEbook(const char* path);
    bool PaginateChapter(int chapter, BookPageStore& built, uint32_t generation, const LayoutAnchor* preview = nullptr,
                         const std::atomic<bool>* cancelled = nullptr,
                         std::vector<BookSourcePosition>* epub_positions = nullptr) const;
    bool CountChapterPages(int chapter, int& out_pages, uint32_t generation) const;
    bool RebuildChapterPageTable();
    static std::string ChapterPageCachePath(const char* book_path);
    bool TryLoadChapterPageCache();
    bool SaveChapterPageCache(const std::vector<uint32_t>& counts) const;
    void NoteChapterPageCount(int chapter, int pages);
    bool LoadChapter(int chapter);
    bool GoToBookmarkPosition(const BookSourcePosition& position);
    bool StreamPaginateTxt(FILE* fp, size_t file_size);
    bool WaitTxtPaginate(uint32_t generation) const;
    void MaterializeTxtPage(int page) const;
    void ClearTxtIndex();
    bool GrowTxtLines(size_t need);
    bool GrowTxtPageStarts(size_t need);
    bool EnsureTxtFile() const;
    /** @brief Forbid fopen while SD is unmounted for light sleep, so handles are not accidentally reopened before unmount */
    mutable bool sd_handles_detached_ = false;
    static std::string TxtIndexPath(const char* txt_path);
    static std::string ProgressPath(const char* book_path);
    static PosLoadStatus LoadPosFile(const char* pos_path, PosFileData& out);
    static PosLoadStatus LoadPosFileOnce(const char* pos_path, PosFileData& out);
    // Local calendar day YYYYMMDD; returns 0 if the clock is untrusted.
    static uint32_t LocalCalendarDayId();
    // Today's seconds if day_id is today (clock valid and day stamp matches); otherwise 0.
    static uint32_t DailySecondsIfToday(const PosFileData& data);
    uint32_t FontFingerprint() const;
    bool TryLoadTxtIndex(const char* txt_path, size_t file_size);
    bool SaveTxtIndex(const char* txt_path, size_t file_size, const std::vector<TocEntry>& entries,
                      uint32_t generation) const;
    // Read .pos: POS1/2/3; seconds/daily filled according to version (default 0).
    bool ReadProgressPos(uint32_t& chapter, uint32_t& page, uint32_t* seconds_out = nullptr,
                         uint32_t* day_id_out = nullptr, uint32_t* daily_out = nullptr);
    void FoldReadingClock();
    void EnsureDailyBucket();
    void AddReadingSecondsSaturated(uint32_t delta_sec);
    void AddDailySecondsSaturated(uint32_t delta_sec);
    void ReportOpenProgress(int percent);
    void ClearToc();
    void FinalizeTocPages();
    int PageIndexForLine(uint32_t line) const;
    int PageIndexForTxtByteOff(uint32_t byte_off) const;
    bool TryPushTxtChapter(std::string title, uint32_t first_line);
    bool IsChapteredBook() const;
    bool FillTxtLivePreview(uint32_t byte_off, bool at_para_start);
    bool SeekTxtPreview(uint32_t byte_off);

    // When StreamPaginateTxt builds a new TOC it points to a temp vector, so ClearToc does not make chapter titles jump during layout
    std::vector<TocEntry>* toc_build_ = nullptr;
    std::atomic<bool> background_paused_{false}; // Keep blocking background layout during standby
    mutable std::mutex layout_progress_mu_; // Protects only small-batch handoff; never holds the lock while laying out or touching UI
    std::vector<TocEntry> pending_toc_; // At most 32 incremental entries; takes over the final TOC on completion
    bool pending_toc_complete_ = false; // Pending TOC is a full snapshot
    uint32_t pending_txt_bytes_ = 0, pending_txt_pages_ = 0; // Scan prefix
    uint32_t txt_indexed_bytes_ = 0, txt_indexed_pages_ = 0; // Scan prefix already published by the UI
    std::atomic<uint32_t> txt_preview_anchor_{0}; // UI current page source position, for the scan task to locate
    uint32_t pending_anchor_ = 0, pending_anchor_page_ = 0; // Current position located by the scan task
    uint32_t indexed_anchor_ = 0, indexed_anchor_page_ = 0; // Exact page position currently available to the UI
    std::vector<std::pair<int, uint32_t>> pending_chapter_counts_; // Small-batch chapter page-count results
    std::vector<uint32_t> completed_chapter_counts_; // Whole-book page-count result after scan completes

    mutable std::atomic<BookReadError> error_{BookReadError::kNone}; // Open and body load errors
    bool open_ = false;
    bool close_progress_queued_ = false; // UI has committed the exit snapshot; background destruction no longer saves
    OpenProgressFn progress_fn_ = nullptr;
    void* progress_user_ = nullptr;
    int last_progress_pct_ = -1;
    BookInfo info_{};
    std::string display_title_;
    std::string display_author_;
    const lv_font_t* font_ = nullptr;
    const lv_font_t* glyph_font_ = nullptr; // Full glyph bounds consistent with drawing; advance still uses the pagination font
    bool vertical_writing_ = false;
    lv_coord_t physical_w_ = 440;
    lv_coord_t physical_h_ = 700;
    lv_coord_t LayoutLineHeight() const;
    TextLineLayout LineLayout() const;
    lv_coord_t LayoutGlyphWidth(uint32_t cp) const;
    lv_coord_t LayoutIndentWidth() const;
    lv_coord_t viewport_w_ = 440;
    lv_coord_t viewport_h_ = 700;
    int line_spacing_percent_ = kReaderLineSpacingPercentDefault;
    lv_coord_t para_gap_ = kReaderParaGapDefault;
    TextStyle text_style_; // Layout snapshot copied by the navigation cursor

    std::unique_ptr<EpubDocument> epub_;
    std::unique_ptr<EbookDocument> ebook_;
    // .ebook visible chapter -> file chapter index (skipping empty chapters)
    std::vector<int> ebook_spine_;
    bool page_images_mode_ = false;

    // TXT: source file offset index + on-demand disk reads
    bool txt_mode_ = false;
    bool txt_as_gb18030_ = false;
    bool txt_empty_ = false;
    uint32_t txt_work_id_ = 0; // Session-private index file number; reclaiming an old session cannot delete the new index
    mutable FILE* txt_fp_ = nullptr;
    BookDiskArray<TxtLineRef> txt_lines_; // SD line index, only a fixed window is cached
    size_t txt_lines_len_ = 0;
    size_t txt_lines_cap_ = 0;
    BookDiskArray<uint32_t> txt_page_first_line_; // SD page index, only a fixed window is cached
    size_t txt_page_count_ = 0;
    size_t txt_page_starts_cap_ = 0;
    std::atomic<uint32_t> txt_paginate_gen_{0}; // Incremented by AbortTxtPaginate; polled by StreamPaginateTxt
    enum class TxtScanState : uint8_t {
        kRunning, // Scan may continue
        kPauseRequested, // Foreground requested a pause at a safe point
        kPaused, // Background has yielded, held until foreground finishes
    };
    mutable std::atomic<TxtScanState> txt_scan_state_{TxtScanState::kRunning}; // Pause acknowledge and resume use the same state, so a stale acknowledge is not reused
    mutable Page txt_view_page_;
    mutable int txt_view_index_ = -1;

    // Param-change preview replaces the current page first; TXT can stream page turns, chapter books publish full pagination afterwards.
    bool live_preview_active_ = false;
    bool chapter_preview_pending_ = false; // Chapter first screen is prepared by the page task; the full chapter is rebuilt afterwards
    LayoutAnchor chapter_preview_anchor_{}; // Content anchor of the first screen at the new font size
    int pending_chapter_anchor_page_ = 0; // Page number containing the anchor in the background full chapter
    uint32_t live_preview_byte_off_ = 0;
    bool live_preview_at_para_start_ = true;
    uint32_t live_preview_next_off_ = 0; // Next-page byte anchor (where the full page stopped consuming)
    bool live_preview_next_at_para_start_ = true;
    bool live_preview_has_next_ = false;
    Page live_preview_page_;
    // ponytail: preview previous page relies on short history; can go back within the limit, beyond that stays at stack bottom
    static constexpr size_t kLivePreviewHistMax = 48;
    struct LivePreviewHistEnt {
        uint32_t byte_off = 0;
        bool at_para_start = true;
    };
    std::vector<LivePreviewHistEnt> live_preview_hist_;

    BookPageStore pending_pages_; // Published by the UI after background build completes
    BookPageStore pages_; // Paginated body text on SD; memory keeps the current and adjacent pages
    int page_index_ = 0;
    int chapter_index_ = 0;
    int chapter_count_ = 1;
    // Page count per chapter (same basis as PageCount); after ready, BookPageCount is the real whole-book page count
    std::vector<uint32_t> chapter_page_counts_;
    std::vector<uint32_t> chapter_scan_counts_; // Resumable progress owned exclusively by the page-count task, handed to UI on completion
    bool chapter_scan_reset_ = true; // Protected by layout_progress_mu_; the next scan clears old layout progress
    std::atomic<bool> chapter_pages_ready_{false};
    bool chapter_relayout_pending_ = false; // Current chapter waits for relayout by the existing layout task
    std::atomic<uint32_t> chapter_pages_gen_{0}; // Incremented on abort or relayout; background writeback rejects stale results
    // Background page counting and page-turn LoadChapter are serialized, avoiding ebook/epub file handle races
    mutable std::mutex chapter_io_mu_;

    // TXT parsed TOC; EPUB keeps the native TOC, with the first entry's target page used for the home entry check; EBOOK keeps chapter titles.
    std::vector<TocEntry> toc_;
    std::vector<BookSourcePosition> epub_toc_positions_; // Native TOC mapped to stable body blocks, published with the navigation cursor

    RasterImage cover_;
    bool cover_tried_ = false;

    struct CachedPageImage {
        std::string href; // In-book resource path
        int max_w = 0, max_h = 0; // Decode target box
        RasterImage image; // Keep the original L8; do not write the display-darkened result
    };
    size_t PageImageCacheBudgetLocked() const;
    mutable std::mutex page_image_cache_mu_; // Protects only the image cache; never holds the lock while reading disk or decoding
    mutable std::vector<CachedPageImage> cached_page_images_; // Ordered from least recently used to most recently used

    // Lifetime total reading seconds; memory reset only at Close/Open boundaries, restored from .pos after Open
    uint32_t reading_seconds_ = 0;
    // Per-book daily seconds + corresponding local day stamp (YYYYMMDD; 0=unknown/unsynced)
    uint32_t daily_seconds_ = 0;
    uint32_t reading_day_id_ = 0;
    bool reading_clock_active_ = false;
    int64_t reading_clock_since_us_ = 0;  // esp_timer_get_time(), valid only while active
};

}  // namespace reader
