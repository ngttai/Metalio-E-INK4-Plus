#include "screen_frontlight.h"
#include "book_screen/book_geom.h"
#include "book_screen/reader/book_auto_turn.h"
#include "book_screen/book_nav.h"
#include "book_screen/settings/book_settings_sheet.h"
#include "book_screen/book_screen_priv.h"
#include "book_screen/book_font_runtime.h"
#include "book_screen/reader/book_reader_prefs.h"
#include "book_screen/settings/book_tap_zones.h"
#include "book_screen/book_text_util.h"
#include "book_screen/reader/book_reader_body.h"
#include "book_screen/reader/book_layout_debounce.h"
#include "book_screen/reader/book_reader_overlay.h"

#include <lvgl.h>
#include <algorithm>
#include <cstdint>
#include <esp_log.h>

#include "lv_adapter_display.h"
#include "display_orient.h"
#include "epd_refresh.h"
#include "reader/reader.h"

void ApplyReaderOrient(int orient) {
    if (!DisplayUiSetOrient(orient)) {
        return;
    }
    ApplyReaderChromeSize();
    ShowReaderPageLoading();
    RebuildSettingsSheet();
    ReaderAutoTurnManualInput();
    ApplyReaderLayoutLive(false);
    EpdCancelPageTurn();
    if (auto* disp = LVAdapterDisplay::Instance()) {
        disp->RequestFullOnNextCommit();
    }
}

lv_coord_t ReaderFooterHeight() {
    return static_cast<lv_coord_t>(Book_ItemFont()->line_height + 2 * UiSy(2));
}

namespace {
bool SyncReaderSurface() {
    const int width = LV_HOR_RES, height = LV_VER_RES;
    DisplayUiSetFullScreen(BookReaderPrefsBackground() == 3 && !ReaderPageImagesHint());
    if (width == LV_HOR_RES && height == LV_VER_RES) return false;
    if (auto* display = LVAdapterDisplay::Instance()) display->RequestFullOnNextCommit();
    return true;
}

lv_coord_t ReaderLayoutWidth() {
    return DisplayUiIsLandscape() ? DisplayUiContentH() : DisplayUiContentW();
}

lv_coord_t ReaderLayoutHeight() {
    return DisplayUiIsLandscape() ? DisplayUiContentW() : DisplayUiContentH();
}

lv_coord_t ResizeReaderContainers(bool show_footer) {
    auto& reader = Book_State().reader;
    const lv_coord_t footer_h = show_footer ? ReaderFooterHeight() : 0;
    // Full-screen background covers the outer ring separately; body and bottom bar keep the normal UI viewport and the corresponding panel position.
    const bool full = BookReaderPrefsBackground() == 3 && !ReaderPageImagesHint();
    const int left = full ? (DisplayUiIsLandscape() ? DISPLAY_CONTENT_TOP_INSET : DISPLAY_CONTENT_LEFT_INSET) + DisplayUiOffsetX() : 0;
    const int top = full ? (DisplayUiIsLandscape() ? DISPLAY_CONTENT_LEFT_INSET : DISPLAY_CONTENT_TOP_INSET) + DisplayUiOffsetY() : 0;
    const lv_coord_t body_h = top + ReaderLayoutHeight() - footer_h;
    if (reader.content && lv_obj_is_valid(reader.content)) {
        lv_obj_set_size(reader.content, LV_HOR_RES, body_h);
        lv_obj_align(reader.content, LV_ALIGN_TOP_LEFT, 0, 0);
        lv_obj_remove_flag(reader.content, LV_OBJ_FLAG_OVERFLOW_VISIBLE);
    }
    if (reader.footer_host && lv_obj_is_valid(reader.footer_host)) {
        lv_obj_set_size(reader.footer_host, ReaderLayoutWidth(), footer_h);
        lv_obj_align(reader.footer_host, LV_ALIGN_TOP_LEFT, left, body_h);
        lv_obj_set_flag(reader.footer_host, LV_OBJ_FLAG_HIDDEN, !show_footer);
    }
    if (reader.page_label && lv_obj_is_valid(reader.page_label)) {
        lv_obj_set_width(reader.page_label, ReaderLayoutWidth() - UiSx(16));
        lv_obj_set_flag(reader.page_label, LV_OBJ_FLAG_HIDDEN, !show_footer);
        lv_obj_center(reader.page_label);
    }
    return body_h;
}
}

bool IsReadOverlayChrome(BookUiState::ReadChrome c) {
    using C = BookUiState::ReadChrome;
    return c == C::kToc || c == C::kSettings;
}

void SyncReaderAaForImmersion(bool text_visible) {
    BookReaderPrefsSyncGlyphAa(text_visible && !ReaderPageImagesHint() ? 1 : 0);
}

void BindSessionLayoutPrefs(reader::BookSession& session) {
    BookReaderPrefsEnsureLoaded();
    BookTapZonesEnsureLoaded();
    session.SetFont(BookLayoutFont(), BookFont());
    session.SetTextStyle(BookReaderPrefsTextStyle());
    session.SetVerticalWriting(BookReaderPrefsWritingMode() == kBookReaderWritingVertical &&
                               !ReaderPageImagesHint());
    session.SetLineSpacing(BookReaderPrefsLineSpacingPercent(),
                           static_cast<lv_coord_t>(BookReaderPrefsParaGap()));
}

lv_area_t ReadBackgroundArea() {
    const bool full = BookReaderPrefsBackground() == 3 && !ReaderPageImagesHint();
    const int width = full ? DISPLAY_WIDTH : DisplayUiContentW();
    const int height = full ? DISPLAY_HEIGHT : DisplayUiContentH();
    return DisplayUiIsLandscape() ? lv_area_t{0, 0, height - 1, width - 1} : lv_area_t{0, 0, width - 1, height - 1};
}

lv_area_t ReadContentArea() {
    BookReaderPrefsEnsureLoaded();
    const bool page_images = ReaderPageImagesHint();
    const bool vertical = !page_images && BookReaderPrefsWritingMode() == kBookReaderWritingVertical;
    const int extra_side = vertical ? kReaderVerticalSideInset : 0;
    const bool full = BookReaderPrefsBackground() == 3 && !page_images;
    const int left = (full ? (DisplayUiIsLandscape() ? DISPLAY_CONTENT_TOP_INSET : DISPLAY_CONTENT_LEFT_INSET) + DisplayUiOffsetX() : 0) + BookReaderPrefsMarginLeft() + (vertical &&
        BookReaderPrefsTextDirection() != kBookReaderTextRightToLeft ? extra_side : 0);
    const int top = (full ? (DisplayUiIsLandscape() ? DISPLAY_CONTENT_LEFT_INSET : DISPLAY_CONTENT_TOP_INSET) + DisplayUiOffsetY() : 0) + BookReaderPrefsMarginTop();
    const int width = std::max<int>(40, ReaderLayoutWidth() - BookReaderPrefsMarginLeft() -
        BookReaderPrefsMarginRight() - extra_side);
    const int height = std::max<int>(40, ReaderLayoutHeight() -
        (BookReaderPrefsHideProgress() ? 0 : ReaderFooterHeight()) - BookReaderPrefsMarginTop() - BookReaderPrefsMarginBottom());
    return {left, top, left + width - 1, top + height - 1};
}

// TOC/settings and other lists: always use library margins, so reader margin levels do not mess up menu row widths
void ApplyOverlayListContentPads(lv_coord_t top_pad) {
    auto& st = Book_State();
    if (st.reader.content == nullptr) {
        return;
    }
    lv_obj_set_style_pad_top(st.reader.content, top_pad, 0);
    lv_obj_set_style_pad_bottom(st.reader.content, 0, 0);
    lv_obj_set_style_pad_left(st.reader.content, kListPad, 0);
    lv_obj_set_style_pad_right(st.reader.content, kListPad, 0);
}

// Whether in full-page image mode (uses Peek when not Open, so the viewport can be set when building the screen)
bool ReaderPageImagesHint() {
    auto& st = Book_State();
    if (st.reader.session && st.reader.session->IsOpen()) {
        return st.reader.session->IsPageImagesMode();
    }
    if (st.shelf.selected < 0 || st.shelf.selected >= static_cast<int>(st.shelf.books.size())) {
        return false;
    }
    const reader::BookInfo& info = st.shelf.books[static_cast<size_t>(st.shelf.selected)];
    return info.format == reader::BookFormat::kEbook &&
           reader::EbookDocument::PeekPageImages(info.path.c_str());
}

// Refresh body size/margins/bottom bar by preferences (must be on the LVGL task); only kImmersive updates st.viewport_* (for SetViewport/reopen); overlays keep the last immersive values
void ApplyReaderPageGeometry(ReaderGeomMode mode) {
    auto& st = Book_State();
    if (st.reader.read_scr == nullptr || st.reader.content == nullptr || !lv_obj_is_valid(st.reader.content)) {
        return;
    }
    BookReaderPrefsEnsureLoaded();
    if (SyncReaderSurface()) ApplyReaderChromeSize();
    const bool show_footer =
        (mode == ReaderGeomMode::kOverlayList) || (BookReaderPrefsHideProgress() == 0);
    const lv_coord_t body_h = ResizeReaderContainers(show_footer);

    // Overlay list: only adjust body/bottom bar; pad is set by ApplyOverlayListContentPads, and viewport_* must not be changed
    if (mode == ReaderGeomMode::kOverlayList) {
        return;
    }

    const auto area = ReadContentArea();
    // Pagination, placeholders and decoding share the viewport minus page margins and the bottom bar.
    lv_obj_set_style_pad_top(st.reader.content, area.y1, 0);
    lv_obj_set_style_pad_bottom(st.reader.content, body_h - area.y2 - 1, 0);
    lv_obj_set_style_pad_left(st.reader.content, 0, 0);
    lv_obj_set_style_pad_right(st.reader.content, 0, 0);
    st.reader.viewport_w = lv_area_get_width(&area);
    st.reader.viewport_h = lv_area_get_height(&area);

}

void ApplyReaderChromeSize() {
    auto& st = Book_State();
    SyncReaderSurface();
    if (st.reader.status_bar != nullptr && lv_obj_is_valid(st.reader.status_bar)) {
        lv_obj_set_width(st.reader.status_bar, LV_HOR_RES);
    }
    ResizeReaderContainers(st.reader.read_chrome == BookUiState::ReadChrome::kToc ||
                           BookReaderPrefsHideProgress() == 0);
    if (st.settings.settings_sheet == nullptr || !lv_obj_is_valid(st.settings.settings_sheet)) {
        return;
    }
    ResizeReadingBottomSheet();
}

void StopReadTimeCheckpointTimer() {
    auto& st = Book_State();
    if (st.reader.read_time_ckpt_timer == nullptr) {
        return;
    }
    lv_timer_del(st.reader.read_time_ckpt_timer);
    st.reader.read_time_ckpt_timer = nullptr;
}

void OnReadTimeCheckpoint(lv_timer_t* /*t*/) {
    auto& st = Book_State();
    // Opening / session closed: skip; do not delete the timer (AsyncOpenDone will rebuild it)
    if (st.reader.opening.load() || !st.reader.session || !st.reader.session->IsOpen()) {
        return;
    }
    const bool ok = st.reader.session->SaveProgress();
    if (st.reader.read_chrome == BookUiState::ReadChrome::kSettings && st.settings.reader_tab == 4 &&
        !ScreenFrontlightIsVisible() && !TouchUiFingerIsDown() && !TouchUiHasPendingEdges()) {
        RequestSettingsSheetPaint();
    }
    const uint32_t sec = st.reader.session->ReadingSeconds();
    const uint32_t daily = st.reader.session->ReadingDailySeconds();
    const uint32_t min = sec / 60u;
    const uint32_t rem = sec % 60u;
    ESP_LOGD(TAG, "read-time checkpoint (%us): %s total=%u sec (%u min %u sec) daily=%u sec title=%s",
             static_cast<unsigned>(kReadTimeCheckpointMs / 1000u), ok ? "queued" : "FAIL",
             static_cast<unsigned>(sec), static_cast<unsigned>(min), static_cast<unsigned>(rem),
             static_cast<unsigned>(daily), st.reader.session->Title().c_str());
}

void StartReadTimeCheckpointTimer() {
    auto& st = Book_State();
    StopReadTimeCheckpointTimer();
    st.reader.read_time_ckpt_timer =
        lv_timer_create(OnReadTimeCheckpoint, kReadTimeCheckpointMs, nullptr);
    if (st.reader.read_time_ckpt_timer == nullptr) {
        ESP_LOGW(TAG, "read time checkpoint timer create failed");
    }
}

// Start accumulating once the body is readable; must be called on the LVGL task
void BeginReadingTimeTracking() {
    auto& st = Book_State();
    if (!st.reader.session || !st.reader.session->IsOpen()) {
        return;
    }
    const uint32_t sec = st.reader.session->ReadingSeconds();
    const uint32_t daily = st.reader.session->ReadingDailySeconds();
    const uint32_t min = sec / 60u;
    const uint32_t rem = sec % 60u;
    ESP_LOGI(TAG, "read-time open: total=%u sec (%u min %u sec) daily=%u sec title=%s path=%s",
             static_cast<unsigned>(sec), static_cast<unsigned>(min), static_cast<unsigned>(rem),
             static_cast<unsigned>(daily), st.reader.session->Title().c_str(),
             st.reader.session->Info().path.c_str());
    st.reader.session->StartReadingClock();
    StartReadTimeCheckpointTimer();
}

// Stop checkpoints and the reading wall clock; the exit snapshot is committed by RetireReaderSession, standby by the pause entry.
void EndReadingTimeTracking() {
    StopReadTimeCheckpointTimer();
    auto& st = Book_State();
    st.reader.reading_paused_by_standby = false;
    if (!st.reader.opening.load() && st.reader.session && st.reader.session->IsOpen()) {
        st.reader.session->StopReadingClock();
    }
}

// Entering standby: stop accumulating; ResumeReadingTimeAfterStandby resumes after standby
void PauseReadingTimeForStandby() {
    StopReaderAutoTurn();
    auto& st = Book_State();
    if (!st.reader.session || !st.reader.session->IsReadingClockActive()) {
        return;
    }
    EndReadingTimeTracking();
    st.reader.session->SaveProgress();
    st.reader.reading_paused_by_standby = true;
    ESP_LOGI(TAG, "read-time paused for standby");
}

void ResumeReadingTimeAfterStandby() {
    auto& st = Book_State();
    if (!st.reader.reading_paused_by_standby) {
        return;
    }
    st.reader.reading_paused_by_standby = false;
    BeginReadingTimeTracking();
    ESP_LOGI(TAG, "read-time resumed after standby");
}

