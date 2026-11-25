#include "assets/lang_config.h"
#include "assets/lang_reader.h"
#include <new>
#include "sd_access.h"
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include "application.h"
#include "book_screen/book_nav.h"
#include "book_screen/reader/book_page_work.h"
#include "book_screen/reader/book_auto_turn.h"
#include "book_screen/reader/book_reader_orient.h"
#include "book_screen/reader/book_reader_prefs.h"
#include "epd_refresh.h"
#include "book_screen/book_screen_priv.h"
#include "book_screen/shelf/book_bookshelf.h"
#include "book_screen/shelf/book_detail.h"
#include "book_screen/book_font_runtime.h"
#include "book_screen/book_geom.h"
#include "book_screen/book_text_util.h"
#include "book_screen/reader/book_layout_debounce.h"
#include "book_screen/reader/book_layout_worker.h"
#include "book_screen/reader/book_open_worker.h"
#include "book_screen/settings/book_tap_ui.h"
#include "book_screen/reader/book_toc_footer.h"
#include "book_screen/settings/book_ttf_panel.h"
#include "book_screen/book_vk.h"
#include "book_screen/reader/book_reader_body.h"
#include "book_screen/reader/book_reader_overlay.h"
#include "book_screen/settings/book_settings_sheet.h"
#include "book_screen/settings/book_font_multi.h"
#include "wallpaper_screen/wallpaper_screen.h"

#include <lvgl.h>
#include <atomic>
#include <array>
#include <cstdint>
#include <esp_heap_caps.h>
#include <esp_log.h>
#include <esp_timer.h>

#include "assistant_screen/assistant_screen.h"
#include "book_screen/book_screen.h"
#include "display_orient.h"
#include "haptic_feedback.h"
#include "lv_adapter_display.h"
#include "screen_common.h"
#include "vk_key_handler.h"

namespace {
using Kind = reader::BookSession::NavigationKind;
constexpr const char* kTag = "ReaderWork";
std::unique_ptr<ReaderPageResult> ready;
std::unique_ptr<reader::BookSession> retired;
bool pending = false;
Kind pending_kind = Kind::kRefresh;
int pending_value = 0;
int after_absolute_delta = 0;
uint32_t generation = 0;
int64_t requested_us = 0;
int64_t idle_after_us = 0;
bool page_work_busy = false; // Read and written only by the UI scheduling task
uint32_t page_work_generation = 0; // Generation when the in-flight page task was accepted
int pending_direction = 0; // Move direction kept after merged navigation until the body is actually published
std::array<std::unique_ptr<ReaderPageResult>, 2> prefetched; // Keep at most two pages besides the currently displayed one
std::unique_ptr<ReaderPageResult> cached_completion; // Cache hits reuse the normal navigation publish flow
unsigned prefetch_attempted = 0; // Forward distances already tried for the current page, avoiding repeated prefetch at the last page or on failure
bool prefetching = false, discard_prefetch = false; // Prefetch state of the single in-flight page task
int prefetch_value = 0; // Distance of the in-flight prefetch from the current page

bool SameReaderPosition(const reader::BookSession::LayoutAnchor& a,
                        const reader::BookSession::LayoutAnchor& b) {
    return a.valid && b.valid && a.txt == b.txt && (a.txt ? a.txt_byte_off == b.txt_byte_off :
        a.chapter == b.chapter && a.page == b.page);
}

size_t PrefetchBytes() {
    size_t bytes = 0;
    for (const auto& page : prefetched) if (page) bytes += page->raster.pixels.capacity();
    return bytes;
}

bool CanPrefetchReaderPage() {
    const auto& st = Book_State();
    const size_t frame = size_t(std::max<int>(0, st.reader.viewport_w)) * std::max<int>(0, st.reader.viewport_h);
    constexpr size_t reserve = 2 * 1024 * 1024; // Matches the reader page image budget, leaving headroom for decoding and other work
    const size_t free = heap_caps_get_free_size(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    const size_t available = free + PrefetchBytes();
    const size_t budget = available > reserve ? std::min({frame * 2, available / 2, available - reserve}) : 0;
    static int reported_limit = -1;
    const int limit = frame ? static_cast<int>(budget / frame) : 0;
    if (limit != reported_limit) {
        ESP_LOGI(kTag, "text prefetch pages=%d cached=%luKB psram_free=%luKB", limit,
            static_cast<unsigned long>(PrefetchBytes() / 1024), static_cast<unsigned long>(free / 1024));
        reported_limit = limit;
    }
    for (auto it = prefetched.rbegin(); it != prefetched.rend(); ++it)
        if (PrefetchBytes() > budget) it->reset();
    return frame && PrefetchBytes() + frame <= budget && free > reserve + frame;
}

int ReaderNavigationDirection(const reader::BookSession::LayoutAnchor& from,
                              const reader::BookSession::LayoutAnchor& to) {
    if (!from.valid || !to.valid) return 0;
    if (to.txt) return (to.txt_byte_off > from.txt_byte_off) - (to.txt_byte_off < from.txt_byte_off);
    if (to.chapter != from.chapter) return to.chapter > from.chapter ? 1 : -1;
    return (to.page > from.page) - (to.page < from.page);
}
}

bool RequestReaderNavigation(Kind kind, int value) {
    auto& st = Book_State();
    if (!st.reader.session || !st.reader.session->IsOpen() || st.reader.opening.load() ||
        st.reader.deferred_cleanup || st.reader.standby_paused) return false;
    if (BookFontReloadBusy()) return false;
    if (kind == Kind::kRefresh && (pending || ready ||
        (page_work_busy && !prefetching && page_work_generation == generation))) return true;
    if (kind != Kind::kRefresh && !pending && st.reader.session->HasCurrentPagePreview())
        ScreenShowToast(Lang::Strings::BOOK_LAYOUT_BUSY);
    const bool relative = kind == Kind::kDelta || kind == Kind::kChapterDelta;
    if (kind == Kind::kDelta && pending && pending_kind != kind) {
        after_absolute_delta = std::clamp(after_absolute_delta + std::clamp(value, -128, 128), -128, 128);
    } else if (relative && pending && pending_kind == kind) {
        pending_value = std::clamp(pending_value + std::clamp(value, -128, 128), -128, 128);
    } else {
        pending_kind = kind;
        pending_value = relative ? std::clamp(value, -128, 128) : value;
    }
    if (!relative && kind != Kind::kRefresh) { ++generation; after_absolute_delta = 0; }
    pending = true;
    requested_us = esp_timer_get_time();
    if (kind != Kind::kRefresh || idle_after_us == 0 || st.reader.layout_busy.load() || st.reader.chapter_pages_busy.load()) idle_after_us = requested_us + 1500000;
    if (st.reader.layout_busy.load()) st.reader.session->PauseTxtPaginate();
    if (st.reader.chapter_pages_busy.load() ||
        (page_work_busy && !relative && kind != Kind::kRefresh)) st.reader.session->AbortChapterPageTable();
    if (prefetching && (pending_kind != Kind::kDelta || pending_value != prefetch_value)) {
        discard_prefetch = true;
        CancelReaderPagePreparation();
    }
    CancelPageImageLoad();
    return true;
}

bool ReaderPageWorkPending() {
    return pending || page_work_busy;
}

void CancelReaderPageWork() {
    ++generation;
    pending = false;
    after_absolute_delta = 0;
    pending_direction = 0;
    ready.reset();
    if (cached_completion) page_work_busy = false;
    cached_completion.reset();
    CancelReaderPagePreparation();
    InvalidateReaderPagePrefetch();
    idle_after_us = 0;
    if (Book_State().reader.session) Book_State().reader.session->ResumeTxtPaginate();
}

void InvalidateReaderPagePrefetch() {
    for (auto& page : prefetched) page.reset();
    prefetch_attempted = 0;
    if (cached_completion) {
        auto page = std::move(cached_completion);
        page_work_busy = false;
        RequestReaderNavigation(page->kind, page->value);
    }
    if (prefetching) {
        discard_prefetch = true;
        CancelReaderPagePreparation();
    }
}

std::unique_ptr<ReaderPageResult> TakeReaderPageResult() { return std::move(ready); }


void PollReaderPageWork() {
    PollReaderLayoutWork();
    auto& st = Book_State();
    const bool apply_font = st.reader.content && st.reader.session && !st.reader.standby_paused &&
        !st.reader.deferred_cleanup && !st.reader.layout_again;
    const auto font_result = PollBookFontReload(apply_font);
    if (font_result == BookFontReloadResult::kApplied) ApplyReaderLayoutLive(false);
    else if (font_result == BookFontReloadResult::kFailed) ScreenShowToast(Lang::Strings::TTF_APPLY_FAILED);
    if (st.reader.session && !ReaderPageWorkPending() && !ready &&
        esp_timer_get_time() >= idle_after_us)
        st.reader.session->ResumeTxtPaginate();
    if (st.reader.session && st.reader.session->IsOpen() && !st.reader.opening.load() &&
        !st.reader.deferred_cleanup && !st.reader.standby_paused &&
        !st.reader.layout_again && !st.reader.prefs_reopen_pending) {
        static int64_t progress_after_us = 0;
        const auto now = esp_timer_get_time();
        if (now >= progress_after_us) {
            progress_after_us = now + 100000;
            if (st.reader.session->PollLayoutProgress()) {
                if (st.reader.read_chrome == BookUiState::ReadChrome::kToc) RequestRenderTocList();
                else if (st.reader.read_chrome == BookUiState::ReadChrome::kSettings &&
                    (st.settings.reader_tab == 0 || st.settings.reader_tab == 4)) RequestSettingsSheetPaint();
            }
        }
    }
    auto output = std::move(cached_completion);
    if (!output) output = TakeCompletedReaderPageWork();
    if (output && output->prefetch) {
        page_work_busy = prefetching = false;
        if (!pending && st.reader.session && st.reader.layout_busy.load())
            st.reader.session->ResumeTxtPaginate();
        if (discard_prefetch) prefetch_attempted &= ~(1u << (prefetch_value - 1));
        if (!discard_prefetch && output->token == generation && output->ok && !output->raster.empty() &&
            st.reader.session && !st.reader.deferred_cleanup && !st.reader.standby_paused) {
            const auto target = output->cursor->CaptureLayoutAnchor();
            bool duplicate = SameReaderPosition(target, st.reader.session->CaptureLayoutAnchor());
            for (const auto& page : prefetched)
                if (page && SameReaderPosition(target, page->cursor->CaptureLayoutAnchor())) duplicate = true;
            if (!duplicate && output->value >= 1 && output->value <= 2)
                prefetched[output->value - 1] = std::move(output);
        }
        output.reset();
    }
    if (output) {
        page_work_busy = false;
        ready = std::move(output);
        auto* result = ready.get();
        retired = std::move(result->cursor);
        const bool applicable = result->token == generation && !st.reader.deferred_cleanup &&
            !st.reader.standby_paused && st.reader.content && st.reader.session;
        const auto old_position = applicable ? st.reader.session->CaptureLayoutAnchor() :
            reader::BookSession::LayoutAnchor{};
        if (!applicable) {
            ready.reset();
        } else if (result->ok && st.reader.session->CommitNavigation(*retired)) {
            const auto position = st.reader.session->CaptureLayoutAnchor();
            const int moved = ReaderNavigationDirection(old_position, position);
            if (moved) {
                ReaderAutoTurnPageMoved();
                pending_direction = moved;
            }
            // A cross-chapter cursor may hold a separate pagination file; only same-chapter commits can continue the original prefetch chain.
            if (result->kind == Kind::kDelta && result->value == 1 && moved > 0 &&
                old_position.chapter == position.chapter) {
                prefetched[0] = std::move(prefetched[1]);
                if (prefetched[0]) prefetched[0]->value = 1;
                prefetch_attempted >>= 1;
            } else if (result->kind != Kind::kRefresh) InvalidateReaderPagePrefetch();
            st.reader.session->SaveProgress();
            if (st.reader.read_chrome == BookUiState::ReadChrome::kSettings) RequestSettingsSheetPaint();
            if (pending) ready.reset();
            else {
                result->direction = pending_direction;
                pending_direction = 0;
                RequestRenderReaderPage();
            }
        } else {
            if (st.reader.session->NeedsCurrentPagePreview()) st.reader.session->ClearLivePreview();
            if (retired->Error() != reader::BookReadError::kCancelled) {
                static int64_t last_log = 0;
                static unsigned suppressed = 0;
                const auto now = esp_timer_get_time();
                if (last_log == 0 || now - last_log >= 5000000) {
                    ESP_LOGW(kTag, "navigation failed kind=%d phase=%s error=%d chapter=%d page=%d suppressed=%u",
                        static_cast<int>(result->kind), result->ok ? "commit" : "prepare",
                        static_cast<int>(retired->Error()), retired->ChapterIndex(), retired->CurrentPage(), suppressed);
                    last_log = now; suppressed = 0;
                } else ++suppressed;
            }
            if (st.reader.page_label) lv_label_set_text(st.reader.page_label,
                result->kind == Kind::kBookmark ? Lang::Strings::BOOK_BOOKMARK_LOCATE_FAILED : Lang::Strings::BOOK_PAGE_LOAD_FAILED);
            ready.reset();
            if (!pending && pending_direction != 0) {
                // When the target after merged navigation fails, redraw the previously committed position, retrying only once.
                pending_direction = 0;
                RequestRenderReaderPage();
            }
        }
        const auto now = esp_timer_get_time();
        if (ready && now - ready->started_us > 500000) {
            static int64_t last_log = 0;
            static unsigned suppressed = 0;
            if (last_log == 0 || now - last_log >= 5000000) {
                ESP_LOGW(kTag, "page preparation kind=%d queue=%lldms navigation=%lldms raster=%lldms total=%lldms suppressed=%u",
                    static_cast<int>(ready->kind), static_cast<long long>(ready->queue_us / 1000),
                    static_cast<long long>(ready->navigation_us / 1000), static_cast<long long>(ready->raster_us / 1000),
                    static_cast<long long>((now - ready->started_us) / 1000), suppressed);
                last_log = now; suppressed = 0;
            } else ++suppressed;
        }
    }
    if (retired) {
        auto* cursor = retired.get();
        if (!ScheduleReaderSessionCleanup(cursor)) return;
        retired.release();
    }
    if (st.reader.deferred_cleanup && !ReaderWorkersBusy()) FinishDeferredCleanup();
    if (st.reader.layout_again && !ReaderWorkersBusy() && st.reader.content && !st.reader.standby_paused) {
        const bool reload = st.reader.layout_reload_font;
        st.reader.layout_again = st.reader.layout_reload_font = false;
        ApplyReaderLayoutLive(reload);
    }
    if (!ReaderPageWorkPending() && !ready && st.reader.content && st.reader.session &&
        st.reader.session->IsOpen() && !st.reader.standby_paused && !st.reader.deferred_cleanup &&
        !st.reader.layout_again && !st.reader.prefs_reopen_pending && !st.reader.layout_debounce_timer &&
        !st.reader.opening.load() && !st.reader.chapter_pages_busy.load() && !st.reader.page_image_busy.load() &&
        !page_work_busy && !BookFontReloadBusy() &&
        (!st.reader.layout_busy.load() || st.reader.session->Info().format == reader::BookFormat::kTxt) &&
        (!st.reader.session->LiveRelayoutPending() || st.reader.session->Info().format == reader::BookFormat::kTxt) &&
        !st.reader.session->IsPageImagesMode() && st.reader.session->HasNextPage() &&
        s_reader_paint.seq.load() == s_reader_paint.done.load() && CanPrefetchReaderPage()) {
        for (int distance = 1; distance <= 2; ++distance) {
            if (prefetched[distance - 1] || (prefetch_attempted & (1u << (distance - 1)))) continue;
            if (st.reader.layout_busy.load() && !st.reader.session->PauseTxtPaginate()) break;
            prefetch_attempted |= 1u << (distance - 1);
            auto page = std::unique_ptr<ReaderPageResult>(new(std::nothrow) ReaderPageResult);
            if (!page) break;
            int value = distance;
            page->cursor = st.reader.session->CreateNavigationCursor(Kind::kDelta, value);
            if (!page->cursor) break;
            page->kind = Kind::kDelta;
            page->value = distance;
            page->prefetch = true;
            page->token = generation;
            page->started_us = esp_timer_get_time();
            discard_prefetch = false;
            if (StartReaderPageWork(std::move(page))) {
                page_work_generation = generation;
                page_work_busy = prefetching = true;
                prefetch_value = distance;
            }
            break;
        }
    }
    if (!page_work_busy && !ready && st.reader.content && st.reader.session &&
        (!pending || st.reader.session->HasCurrentPagePreview()) &&
        st.reader.session->IsOpen() && !st.reader.standby_paused && !st.reader.prefs_reopen_pending && !ReaderWorkersBusy() &&
        s_reader_paint.seq.load() == s_reader_paint.done.load() &&
        (esp_timer_get_time() >= idle_after_us || st.reader.session->HasCurrentPagePreview())) {
        if (st.reader.session->LiveRelayoutPending()) {
            st.reader.layout_anchor = st.reader.session->CaptureLayoutAnchor();
            StartLayoutWorker();
        } else StartChapterPageWorker();
        idle_after_us = INT64_MAX;
    }
    if (!pending || !st.reader.session || !st.reader.content || st.reader.standby_paused || st.reader.deferred_cleanup) return;
    // Chapter preview has only the current page; keep the navigation request and locate after the new page table is published.
    if (st.reader.session->HasCurrentPagePreview()) return;
    if (st.reader.opening.load() || st.reader.chapter_pages_busy.load() ||
        st.reader.page_image_busy.load() || page_work_busy || BookFontReloadBusy() ||
        st.reader.layout_again || st.reader.prefs_reopen_pending) return;
    if (st.reader.layout_busy.load() && !st.reader.session->PauseTxtPaginate()) return;
    const int followup_delta = after_absolute_delta;
    after_absolute_delta = 0;
    std::unique_ptr<ReaderPageResult> result;
    if (pending_kind == Kind::kDelta && pending_value >= 1 && pending_value <= 2)
        result = std::move(prefetched[pending_value - 1]);
    const bool cached = result != nullptr;
    if (!cached) {
        prefetched[1].reset();
        prefetch_attempted &= ~2u;
        result.reset(new(std::nothrow) ReaderPageResult{});
    }
    if (!result) { ESP_LOGE(kTag, "page result allocation failed"); pending = false; return; }
    int value = pending_value;
    if (!cached) result->cursor = st.reader.session->CreateNavigationCursor(pending_kind, value);
    if (!result->cursor) { pending = false; ESP_LOGE(kTag, "navigation snapshot failed"); return; }
    result->kind = pending_kind; result->value = value;
    result->prefetch = false;
    result->token = generation; result->started_us = requested_us;
    page_work_busy = true;
    page_work_generation = generation;
    if (cached) {
        result->queue_us = esp_timer_get_time() - requested_us;
        result->navigation_us = result->raster_us = 0;
        cached_completion = std::move(result);
    }
    else if (!StartReaderPageWork(std::move(result))) {
        page_work_busy = false;
        pending = false;
        return;
    }
    pending = followup_delta != 0;
    pending_kind = Kind::kDelta;
    pending_value = followup_delta;
}

VkKeyScreenDesc BookAiLongPressDesc(ScreenFactory factory) {
    return VkKeyScreenDesc{factory, BookScreen::OnVkKey, BookScreen::OnBootClick,
                           BookScreen::OnBootLongPress, nullptr, nullptr,
                           BookScreen::OnVkKeyLongPress, BookScreen::OnVkKeyPressUp};
}

bool ReadEventPoint(lv_event_t* e, lv_point_t* out) {
    if (out == nullptr) {
        return false;
    }
    lv_indev_t* indev = e != nullptr ? lv_event_get_indev(e) : nullptr;
    if (indev == nullptr) {
        indev = lv_indev_active();
    }
    if (indev == nullptr || lv_indev_get_type(indev) != LV_INDEV_TYPE_POINTER) {
        return false;
    }
    lv_indev_get_point(indev, out);
    return true;
}

void DetachReadBodyInput(lv_obj_t* obj) {
    if (obj == nullptr) {
        return;
    }
    lv_obj_remove_event_cb(obj, OnReadContentClicked);
    // Full-page body hot zone: must be removed after entering TOC/settings, otherwise blank areas still vibrate early
    HapticDetachClick(obj);
}

void AttachReadBodyInput(lv_obj_t* obj) {
    if (obj == nullptr) {
        return;
    }
    DetachReadBodyInput(obj);
    lv_obj_add_flag(obj, LV_OBJ_FLAG_CLICKABLE);
    // In-page hot zone: touch_feed vibrates early on press; do not Pulse again in the business callback
    HapticAttachClick(obj);
    lv_obj_add_event_cb(obj, OnReadContentClicked, LV_EVENT_CLICKED, nullptr);
}

bool QueueReaderPageTurn(int dir) {
    if (dir != 0) ReaderAutoTurnManualInput();
    auto& st = Book_State();
    if (dir == 0 || !st.reader.session || !st.reader.session->IsOpen()) return false;
    if (!ReaderPageWorkPending() && (dir > 0 ? !st.reader.session->HasNextPage() : !st.reader.session->HasPrevPage())) return false;
    return RequestReaderNavigation(reader::BookSession::NavigationKind::kDelta, dir);
}

void GoHomeFromBookAsync(void* /*user_data*/) {
    // Do not Reset detail_cover here: the old detail screen may still reference dsc; clear it in the DELETE callback
    CancelDetailCoverLoad();
    ScreenRequestBack();
}

void RequestBackHome() {
    BookLvAsync(GoHomeFromBookAsync);
}

void FinishDeferredCleanup() {
    auto& st = Book_State();
    if (!st.reader.deferred_cleanup) {
        return;
    }
    // The worker may still hold session/font_ for width measurement: do not free the font until busy is cleared
    if (ReaderWorkersBusy()) return;
    if (!RetireReaderSession()) return;
    st.reader.deferred_cleanup = false;
    ReleaseBookFont();
}

bool ScheduleReaderSessionCleanup(reader::BookSession* session) {
    if (!session) return true;
    try {
        sd_access::Permit permit;
        auto access = std::make_shared<sd_access::DeferredTransaction>();
        if (!*access) return false;
        return Application::GetInstance().Schedule([session, access]() {
            for (;;) {
                sd_access::Transaction transaction(*access);
                if (transaction) { delete session; return; }
                vTaskDelay(1);
            }
        }, Application::TaskDomain::Cleanup);
    } catch (const std::bad_alloc&) { return false; }
}

bool RetireReaderSession() {
    auto& st = Book_State();
    EndReadingTimeTracking();
    if (!st.reader.session) return true;
    if (!st.reader.session->PrepareClose()) return false;
    auto* session = st.reader.session.get();
    if (!ScheduleReaderSessionCleanup(session)) return false;
    st.reader.session.release();
    return true;
}

bool ReaderWorkersBusy() {
    auto& st = Book_State();
    return st.reader.opening.load() || st.reader.layout_busy.load() || st.reader.chapter_pages_busy.load() ||
           st.reader.page_image_busy.load() || page_work_busy || BookFontReloadBusy();
}

// Log once when a reading-related worker is busy, to check on the serial console "tapped Continue Reading but no StartOpenWorker"
void WarnReaderWorkersBusy(const char* where) {
    auto& st = Book_State();
    if (!ReaderWorkersBusy()) {
        return;
    }
    ESP_LOGW(TAG,
             "%s ignored: open=%d layout=%d chapter_pages=%d page_img=%d page_work=%d deferred_cleanup=%d "
             "open_token=%u sel=%d",
             where, st.reader.opening.load() ? 1 : 0, st.reader.layout_busy.load() ? 1 : 0,
             st.reader.chapter_pages_busy.load() ? 1 : 0, st.reader.page_image_busy.load() ? 1 : 0,
             page_work_busy ? 1 : 0, st.reader.deferred_cleanup ? 1 : 0, static_cast<unsigned>(st.reader.open_token.load()),
             st.shelf.selected);
}

// Clean up the current body once navigation is confirmed; when navigation waits or is canceled, keep the active page's session and font library.
void ReleaseReaderForSystemHome() {
    auto* read_scr = Book_State().reader.read_scr;
    if (read_scr != nullptr && read_scr == lv_screen_active()) {
        ReleaseReaderSessionForLeave();
    }
}

void ReleaseReaderSessionForLeave() {
    CancelReaderPageWork();
    EndReadingTimeTracking();
    StopReaderAutoOrient();
    CancelReadFontScan();
    CloseBookmarkMessage();
    auto& st = Book_State();
    const bool refresh_reader_aa = st.reader.read_scr != nullptr && BookReaderPrefsAntialias();
    CancelReaderPrefsReopen();
    st.reader.open_token.fetch_add(1);
    st.reader.read_scr = nullptr;
    st.reader.background_image.reset();
    st.reader.content = nullptr;
    st.reader.footer_host = nullptr;
    st.reader.page_label = nullptr;
    st.reader.title_label = nullptr;
    st.reader.open_bar = nullptr;
    st.reader.open_pct_lbl = nullptr;
    st.reader.status_bar = nullptr;
    st.reader.status_overlay = nullptr;
    st.reader.status_label = nullptr;
    st.reader.status_h = 0;
    st.settings.settings_sheet = nullptr;
    ClearSettingsSheetWidgetRefs();
    StopTtfPollTimer();
    st.ttf.ttf_mode = BookUiState::TtfMode::kNone;
    st.ttf.ttf_pick.clear();
    st.ttf.ttf_page = 0;
    st.ttf.ttf_size_px = kTtfConvertSizeDefault;
    st.tap.tap_zone_ui = BookUiState::TapZoneUi::kClosed;
    st.tap.tap_zone_pick_cell = -1;
    st.reader.viewport_w = 0;
    st.reader.viewport_h = 0;
    st.settings.font_entries.clear();
    st.settings.font_list_page = 0;
    st.settings.font_multi = false;
    st.settings.font_selected.clear();
    st.settings.font_suppress_click_until_us = 0;
    st.settings.font_suppress_click_idx = -1;
    st.settings.font_suppress_next_click = false;
    st.reader.read_chrome = BookUiState::ReadChrome::kReading;
    st.reader.settings_resume_after_open = false;
    st.reader.toc_list_page = 0;
    st.reader.layout_token.fetch_add(1);
    st.reader.layout_again = false;
    st.reader.layout_reload_font = false;
    st.reader.layout_anchor = {};
    st.reader.chapter_pages_token.fetch_add(1);
    CancelPageImageLoad();
    if (st.reader.session) {
        st.reader.session->AbortChapterPageTable();
        st.reader.session->AbortTxtPaginate();
    }
    CancelLayoutDebounce();
    StopLayoutHintTimer();
    StopFooterClockTimer();
    st.reader.layout_hint_done_until_us = 0;
    ScreenPaintCoalesceReset(&s_reader_paint);
    ScreenPaintCoalesceReset(&s_toc_paint);
    ScreenPaintCoalesceReset(&s_settings_sheet_paint);
    st.reader.deferred_cleanup = true;
    FinishDeferredCleanup();
    SyncReaderAaForImmersion(false);
    DisplayUiSetFullScreen(false);
    if (DisplayUiSetOrient(kDisplayUiPortrait) || refresh_reader_aa) {
        if (auto* disp = LVAdapterDisplay::Instance()) {
            disp->RequestFullOnNextCommit();
        }
    }
}

lv_obj_t* ResumeReaderScreen() {
    auto& st = Book_State();
    // Parsing not finished / background page counting not finished: go back to the library to avoid fighting the worker for session/font
    if (ReaderWorkersBusy()) {
        WarnReaderWorkersBusy("ResumeReaderScreen");
        return BookScreen::Create();
    }
    if (st.reader.deferred_cleanup) {
        FinishDeferredCleanup();
    } else if (st.reader.session) {
        if (!RetireReaderSession()) return BookScreen::Create();
        ReleaseBookFont();
    }
    if (st.shelf.selected < 0 || st.shelf.selected >= static_cast<int>(st.shelf.books.size())) {
        return BookScreen::Create();
    }
    return CreateReaderScreen(st.shelf.books[static_cast<size_t>(st.shelf.selected)]);
}

lv_obj_t* ResumeDetailScreen() {
    auto& st = Book_State();
    if (st.shelf.selected < 0 || st.shelf.selected >= static_cast<int>(st.shelf.books.size())) {
        return BookScreen::Create();
    }
    return CreateReaderScreen(st.shelf.books[static_cast<size_t>(st.shelf.selected)]);
}

static lv_obj_t* ResumeReadingSettings() {
    auto& st = Book_State();
    if (!ReaderWorkersBusy()) FinishDeferredCleanup();
    if (ReaderWorkersBusy() || st.reader.deferred_cleanup) {
        // When quickly exiting wallpaper, wait for the old session's worker task to finish before restoring the body and settings.
        auto* screen = lv_obj_create(nullptr);
        Book_DisableScroll(screen);
        Book_ShowMessage(screen, Lang::Strings::BOOK_LOADING, Book_ListFont());
        auto* timer = lv_timer_create([](lv_timer_t* timer) {
            auto* origin = static_cast<lv_obj_t*>(lv_timer_get_user_data(timer));
            if (lv_screen_active() != origin || ReaderWorkersBusy() || !EpdTryBeginUiRender()) return;
            struct UiGuard { ~UiGuard() { EpdEndUiRender(); } } guard;
            FinishDeferredCleanup();
            if (Book_State().reader.deferred_cleanup) return;
            ScreenLoadReplace(ResumeReadingSettings());
        }, 50, screen);
        if (!timer) {
            lv_obj_delete(screen);
            return BookScreen::Create();
        }
        lv_obj_add_event_cb(screen, [](lv_event_t* e) {
            lv_timer_delete(static_cast<lv_timer_t*>(lv_event_get_user_data(e)));
        }, LV_EVENT_DELETE, timer);
        VkKey_AttachScreen(screen, kScreenRead, BookAiLongPressDesc(ResumeReadingSettings));
        return screen;
    }
    auto* screen = ResumeReaderScreen();
    if (screen == st.reader.read_scr) st.reader.settings_resume_after_open = true;
    return screen;
}

void OpenReadingWallpaper() {
    ScreenNavigateTo(WallpaperScreen::CreateForReading, ResumeReadingSettings);
}

void OpenAssistantFromReaderAsync(void* /*user_data*/) {
    if (AssistantScreen::IsActive()) {
        ESP_LOGI(TAG, "assistant from reader: already active");
        return;
    }
    HapticPulseIfEnabled();
    ESP_LOGI(TAG, "assistant from reader -> ScreenNavigateTo (resume via .pos)");
    ScreenNavigateTo(AssistantScreen::Create);
}

void RequestOpenAssistantFromReader() {
    if (!ScreenLvAsyncUrgent(OpenAssistantFromReaderAsync)) {
        ESP_LOGW(TAG, "assistant navigation queue full");
    }
}

// Callbacks all run via the UI mailbox; on post failure the context is still owned by the caller.
bool BookLvAsync(void (*cb)(void*), void* user_data) {
    const bool ok = ScreenLvAsync(cb, user_data);
    if (!ok) ESP_LOGW(TAG, "book UI queue rejected callback=%p", reinterpret_cast<void*>(cb));
    return ok;
}

void PaintBookshelfPage() {
    ESP_LOGD(TAG, "async RenderBookshelfPage page=%d begin", Book_State().shelf.list_page);
    RenderBookshelfPage();
    ESP_LOGD(TAG, "async RenderBookshelfPage done");
}

void PaintReaderPage() {
    RenderReaderPage();
}

void PaintTocList() {
    ESP_LOGD(TAG, "async RenderTocList page=%d begin", Book_State().reader.toc_list_page);
    RenderTocList();
    ESP_LOGD(TAG, "async RenderTocList done");
}

void EnsureBookPaintFns() {
    if (s_library_paint.paint == nullptr) {
        s_library_paint.paint = PaintBookshelfPage;
    }
    if (s_reader_paint.paint == nullptr) {
        s_reader_paint.paint = PaintReaderPage;
    }
    if (s_toc_paint.paint == nullptr) {
        s_toc_paint.paint = PaintTocList;
    }
    if (s_settings_sheet_paint.paint == nullptr) {
        s_settings_sheet_paint.paint = RefreshSettingsSheet;
    }
}

// Call after page numbers are synchronously updated: sequence numbers are merged, backlogged callbacks skip already drawn sequences.
void RequestRenderBookshelfPage(bool screen_change) {
    if (screen_change) Book_State().shelf.screen_change_pending.store(true);
    EnsureBookPaintFns();
    ScreenPaintCoalesceRequest(&s_library_paint);
}

void RequestRenderReaderPage() {
    EnsureBookPaintFns();
    ScreenPaintCoalesceRequest(&s_reader_paint);
}

void RequestRenderTocList() {
    EnsureBookPaintFns();
    ScreenPaintCoalesceRequest(&s_toc_paint);
}

// Settings card state updated: same as body page turns, only record the sequence while pressed, refresh the final state once after release
void RequestSettingsSheetPaint() {
    EnsureBookPaintFns();
    ScreenPaintCoalesceRequest(&s_settings_sheet_paint);
}

void AsyncHideReadChrome(void* /*user_data*/) {
    if (CloseBookmarkMessage()) return;
    if(CancelBookmarkMultiSelection())return;
    ESP_LOGI(TAG, "async HideReadChrome begin");
    HideReadChrome();
    ESP_LOGI(TAG, "async HideReadChrome done");
}

// BOOT short press: show/hide the floating layout card over the body (must be on the LVGL task; touch_feed must not modify the tree synchronously).
void ToggleReadSettingsSheetAsync(void* /*user_data*/) {
    if (CloseBookmarkMessage()) return;
    auto& st = Book_State();
    if (st.reader.read_scr == nullptr || st.reader.opening.load() || !st.reader.session || !st.reader.session->IsOpen()) {
        return;
    }
    if (st.reader.read_chrome == BookUiState::ReadChrome::kSettings) {
        if(CancelBookmarkMultiSelection())return;
        ESP_LOGI(TAG, "async ToggleReadSettingsSheet -> hide");
        HideReadChrome();
        return;
    }
    if (st.reader.read_chrome == BookUiState::ReadChrome::kReading) {
        ESP_LOGI(TAG, "async ToggleReadSettingsSheet -> show");
        ShowReadSettingsSheet();
        return;
    }
    // The kToc full-page TOC is not a floating card; BOOT short press does not toggle it
    ESP_LOGI(TAG, "async ToggleReadSettingsSheet -> no-op (toc)");
}

// Cover vk_prev: go back from the action page to the 3x3 grid (must be on the LVGL task; do not clean synchronously in touch_feed).
void AsyncTapZonePickBack(void* /*user_data*/) {
    auto& st = Book_State();
    if (st.tap.tap_zone_ui != BookUiState::TapZoneUi::kPick) {
        return;
    }
    st.tap.tap_zone_ui = BookUiState::TapZoneUi::kGrid;
    st.tap.tap_zone_pick_cell = -1;
    TapZonesRebuildContent();
}

// Cover vk_prev: close the touch zone overlay.
void AsyncTapZonesPanelClose(void* /*user_data*/) {
    TapZonesPanelClose();
    RequestSettingsSheetPaint();
}

void ClearDetailCoverUiPtrs() {
    auto& st = Book_State();
    st.detail.detail_cover_host = nullptr;
    st.detail.detail_title_lbl = nullptr;
    st.detail.detail_meta_lbl = nullptr;
}

// Invalidate in-progress in-file cover completion; must be called on the LVGL task.
void CancelDetailCoverLoad() {
    auto& st = Book_State();
    st.detail.detail_cover_token.fetch_add(1);
    ClearDetailCoverUiPtrs();
}

// Invalidate list/TOC cover completion; must be called before clearing slots/leaving the page.
void CancelListCoverFill() {
    auto& st = Book_State();
    st.shelf.list_cover_token.fetch_add(1);
    st.shelf.list_cover_pending.clear();
}

// Invalidate background decoding of body illustrations; call before the page-turn clean.
void CancelPageImageLoad() {
    auto& st = Book_State();
    st.reader.page_image_abort.store(true, std::memory_order_relaxed);
    st.reader.page_image_token.fetch_add(1);
    st.reader.page_image_pending.clear();
    st.reader.page_image_again = false;
}

