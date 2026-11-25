#include "book_screen/book_vk.h"
#include "book_screen/reader/book_auto_turn.h"
#include "book_screen/reader/book_reader_orient.h"
#include "book_screen/reader/book_toc_footer.h"
#include "book_screen/book_screen_priv.h"
#include "book_screen/shelf/book_bookshelf.h"
#include "book_screen/shelf/book_detail.h"
#include "book_screen/settings/book_font_multi.h"
#include "book_screen/settings/book_settings_sheet.h"
#include "book_screen/book_font_runtime.h"
#include "book_screen/book_geom.h"
#include "book_screen/shelf/book_home.h"
#include "book_screen/reader/book_open_worker.h"
#include "book_screen/shelf/book_shelf_ops.h"
#include "book_screen/settings/book_tap_ui.h"
#include "book_screen/book_text_util.h"
#include "book_screen/book_nav.h"
#include "book_screen/reader/book_reader_overlay.h"
#include "book_screen/reader/book_reader_prefs.h"
#include "book_screen/reader/book_layout_worker.h"
#include "book_screen/reader/book_layout_debounce.h"
#include "book_screen/reader/book_page_image.h"
#include "standby_screen/standby_screen.h"
#include "sd_access.h"
#include "display/font/ttf_convert.h"
#include "book_screen/settings/book_ttf_panel.h"
#include "book_screen/settings/book_ttf_actions.h"
#include <optional>

#include <lvgl.h>
#include <algorithm>
#include <cstring>
#include <esp_log.h>

#include "assistant_screen/assistant_screen.h"
#include "book_screen/book_screen.h"
#include "display_orient.h"
#include "lv_adapter_display.h"
#include "vk_key_handler.h"
#include "vk_page_repeat.h"

void RequestOpenAssistantFromBook() {
    const char* screen = VkKey_ActiveScreen();
    if (screen != nullptr && std::strcmp(screen, kScreenRead) == 0) {
        ESP_LOGI(TAG, "AI long (%s) -> release session, assistant", screen);
        RequestOpenAssistantFromReader();
        return;
    }
    CancelDetailCoverLoad();
    CancelListCoverFill();
    ESP_LOGI(TAG, "AI long (%s) -> assistant", screen != nullptr ? screen : "?");
    AssistantScreen::RequestOpen();
}

bool BookScreen::IsReadScreenActive() {
    return std::strcmp(VkKey_ActiveScreen(), kScreenRead) == 0;
}

bool BookScreen::IsReadingActive() {
    // Only immersive body reading turns pages; TOC/settings overlays still use volume. Laying out still counts as reading, so volume keys show the page-turn hint.
    if (!IsReadScreenActive()) {
        return false;
    }
    auto& st = Book_State();
    return !IsReadOverlayChrome(st.reader.read_chrome);
}

bool BookPageRepeatStep(int page_delta) {
    const char* screen = VkKey_ActiveScreen();
    auto& st = Book_State();
    if (page_delta == 0) {
        return false;
    }

    if (std::strcmp(screen, kScreenBookshelf) == 0) {
        const int last = std::max(0, Book_ListPageCount() - 1);
        int next = st.shelf.list_page + page_delta;
        if (next < 0) {
            next = 0;
        } else if (next > last) {
            next = last;
        }
        if (next == st.shelf.list_page) {
            return false;
        }
        st.shelf.list_page = next;
        RequestRenderBookshelfPage(true);
        return page_delta < 0 ? st.shelf.list_page > 0 : st.shelf.list_page < last;
    }

    if (std::strcmp(screen, kScreenLibrary) == 0) {
        return false;
    }

    if (std::strcmp(screen, kScreenRead) != 0 || st.reader.opening.load() || !st.reader.session ||
        !st.reader.session->IsOpen()) {
        return false;
    }

    if (st.reader.read_chrome == BookUiState::ReadChrome::kToc) {
        const int pages =
            std::max(1, (st.reader.session->TocCount() + st.reader.toc_page_size - 1) /
                            std::max(1, st.reader.toc_page_size));
        int next = st.reader.toc_list_page + page_delta;
        const int last = std::max(0, pages - 1);
        if (next < 0) {
            next = 0;
        } else if (next > last) {
            next = last;
        }
        if (next == st.reader.toc_list_page) {
            return false;
        }
        st.reader.toc_list_page = next;
        RequestRenderTocList();
        return page_delta < 0 ? st.reader.toc_list_page > 0 : st.reader.toc_list_page < last;
    }
    if (st.reader.read_chrome == BookUiState::ReadChrome::kSettings) {
        // Floating settings card: long-press repeat does not turn pages
        return false;
    }

    // Body: +/-10 accumulates a backlog; Apply jumps to the target page (or boundary) in one go
    if (!QueueReaderPageTurn(page_delta)) {
        return false;
    }
    return page_delta < 0 ? st.reader.session->HasPrevPage() : st.reader.session->HasNextPage();
}

static bool CancelBookBatchForKey(const char* key) {
    if (std::strcmp(key, "vk_prev") != 0 && std::strcmp(key, "vk_home") != 0) {
        return false;
    }
    const char* screen = VkKey_ActiveScreen();
    const auto& st = Book_State();
    if (std::strcmp(screen, kScreenBookshelf) == 0 && (st.shelf.shelf_multi || ShelfDeleteBusy())) {
        BookLvAsync([](void*) { OnShelfMultiCancel(nullptr); });
        return true;
    }
    if (std::strcmp(screen, kScreenRead) == 0 && st.reader.read_chrome == BookUiState::ReadChrome::kSettings) {
        if (st.ttf.ttf_multi) {
            BookLvAsync([](void*) {
                Book_State().ttf.ttf_selected.clear();
                Book_State().ttf.ttf_multi = false;
                RebuildSettingsSheet();
            });
            return true;
        }
        if (st.settings.font_multi) {
            BookLvAsync([](void*) { ExitFontMultiMode(true); });
            return true;
        }
        if (st.settings.bookmark_multi) {
            BookLvAsync([](void*) {
                ResetBookmarkSelection();
                RequestSettingsSheetPaint();
            });
            return true;
        }
    }
    return false;
}

bool BookScreen::OnBootClick() {
    // Body reading screen only: BOOT short press toggles the floating layout card (show/hide); other pages do not consume it.
    if (std::strcmp(VkKey_ActiveScreen(), kScreenRead) != 0) {
        return false;
    }
    BookLvAsync(ToggleReadSettingsSheetAsync);
    return true;
}

bool BookScreen::OnBootLongPress() {
    RequestOpenAssistantFromBook();
    return true;
}

bool BookScreen::OnVkKeyLongPress(const char* key_name) {
    if (key_name == nullptr) {
        return false;
    }
    if (CancelBookBatchForKey(key_name)) return true;
    // Same as 397: exit reading and restore portrait first, then return to the system home.
    if (std::strcmp(key_name, "vk_home") == 0) {
        if (!ScreenLvAsyncUrgent(GoHomeFromBookAsync)) {
            RequestBackHome();
        }
        return true;
    }
    if (BookmarkMessageVisible()) return true;
    return VkPageRepeatTryStart(key_name, BookPageRepeatStep);
}

bool BookScreen::OnVkKeyPressUp(const char* key_name) {
    if (!VkPageRepeatOnPressUp(key_name)) {
        return false;
    }
    return true;
}

bool BookScreen::OnVkKey(const char* key_name) {
    if (key_name == nullptr) {
        return true;
    }
    const char* screen = VkKey_ActiveScreen();
    auto& st = Book_State();
    if (CancelBookBatchForKey(key_name)) return true;
    if (BookmarkMessageVisible()) {
        if (std::strcmp(key_name, "vk_prev") == 0 || std::strcmp(key_name, "vk_home") == 0)
            BookLvAsync([](void*) { CloseBookmarkMessage(); });
        return true;
    }

    if (std::strcmp(screen, kScreenRead) == 0) {
        if (std::strcmp(key_name, "vk_prev") == 0 || std::strcmp(key_name, "vk_next") == 0)
            ReaderAutoTurnManualInput();
        // Body vk_home short press: settings/TOC overlay -> close; long press goes through reading exit cleanup back to the system home
        if (std::strcmp(key_name, "vk_home") == 0) {
            if (st.reader.read_chrome != BookUiState::ReadChrome::kReading) {
                if (st.settings.reader_tab == 3 && st.settings.reader_settings_page != 0 &&
                    st.tap.tap_zone_ui == BookUiState::TapZoneUi::kClosed) {
                    BookLvAsync([](void*) { SelectReadingSheetTab(3); });
                } else BookLvAsync(AsyncHideReadChrome);
                return true;
            }
            BookLvAsync(BackToDetailAsync);
            return true;
        }
        if (st.reader.opening.load()) {
            return true;  // Parsing: page keys have no effect; HOME is already handled above
        }
        if (!st.reader.session || !st.reader.session->IsOpen()) {
            // Open failure page: previous page returns to detail
            if (std::strcmp(key_name, "vk_prev") == 0) {
                BookLvAsync(BackToDetailAsync);
            }
            return true;
        }
        if (st.reader.read_chrome == BookUiState::ReadChrome::kSettings) {
            // Floating settings: zone config -> font multi-select -> close; next is ignored
            // Zone panel uses lv_obj_clean/del: must use BookLvAsync, touch_feed must not modify the tree synchronously
            if (std::strcmp(key_name, "vk_prev") == 0) {
                if (st.ttf.ttf_mode != BookUiState::TtfMode::kNone) {
                    BookLvAsync([](void*) {
                        if (Book_State().ttf.ttf_mode == BookUiState::TtfMode::kList) SelectReadingSheetTab(1);
                        else ReturnToTtfList();
                    });
                } else if (st.tap.tap_zone_ui == BookUiState::TapZoneUi::kPick) {
                    BookLvAsync(AsyncTapZonePickBack);
                } else if (st.tap.tap_zone_ui != BookUiState::TapZoneUi::kClosed) {
                    BookLvAsync(AsyncTapZonesPanelClose);
                } else if (st.settings.reader_tab == 3 && st.settings.reader_settings_page != 0) {
                    BookLvAsync([](void*) { SelectReadingSheetTab(3); });
                } else {
                    BookLvAsync(AsyncHideReadChrome);
                }
            }
            return true;
        }
        // TOC list: vk turns list pages
        if (st.reader.read_chrome == BookUiState::ReadChrome::kToc) {
            const int pages =
                std::max(1, (st.reader.session->TocCount() + st.reader.toc_page_size - 1) /
                                std::max(1, st.reader.toc_page_size));
            if (std::strcmp(key_name, "vk_prev") == 0) {
                if (st.reader.toc_list_page > 0) {
                    --st.reader.toc_list_page;
                    RequestRenderTocList();
                } else {
                    BookLvAsync(AsyncHideReadChrome);
                }
                return true;
            }
            if (std::strcmp(key_name, "vk_next") == 0) {
                if (st.reader.toc_list_page + 1 < pages) {
                    ++st.reader.toc_list_page;
                    RequestRenderTocList();
                }
                return true;
            }
            return true;
        }
        if (std::strcmp(key_name, "vk_prev") == 0) {
            if (!QueueReaderPageTurn(-1)) {
                BookLvAsync(BackToDetailAsync);
            }
            return true;
        }
        if (std::strcmp(key_name, "vk_next") == 0) {
            QueueReaderPageTurn(1);
            return true;
        }
        return true;
    }

    if (std::strcmp(screen, kScreenDetail) == 0) {
        if (std::strcmp(key_name, "vk_home") == 0) {
            BookLvAsync(BackToLibraryAsync);
            return true;
        }
        if (std::strcmp(key_name, "vk_prev") == 0) {
            BookLvAsync(BackToLibraryAsync);
            return true;
        }
        if (std::strcmp(key_name, "vk_next") == 0) {
            if (st.reader.opening.load()) {
                ESP_LOGW(TAG, "detail vk_next start ignored: opening=1 open_token=%u sel=%d",
                         static_cast<unsigned>(st.reader.open_token.load()), st.shelf.selected);
            } else if (ReaderWorkersBusy()) {
                WarnReaderWorkersBusy("detail vk_next");
            } else {
                BookLvAsync(StartReadAsync,
                            reinterpret_cast<void*>(static_cast<intptr_t>(st.shelf.selected)));
            }
            return true;
        }
        return true;
    }

    if (std::strcmp(screen, kScreenLibrary) == 0) {
        if (std::strcmp(key_name, "vk_home") == 0) {
            RequestBackHome();
            return true;
        }
        if (std::strcmp(key_name, "vk_prev") == 0) {
            return false; // Reading home: pop back to the system home
        }
        if (std::strcmp(key_name, "vk_next") == 0) {
            BookLvAsync(OpenBookshelfAsync);
            return true;
        }
        return true;
    }

    if (std::strcmp(screen, kScreenBookshelf) == 0) {
        if (std::strcmp(key_name, "vk_home") == 0) {
            BookLvAsync(BackToReadingHomeAsync);
            return true;
        }
        if (std::strcmp(key_name, "vk_prev") == 0) {
            if (st.shelf.list_page > 0) {
                --st.shelf.list_page;
                RequestRenderBookshelfPage(true);
                return true;
            }
            // List mode: subdirectory goes back to parent first (disk scan must not be done synchronously in touch_feed)
            if (!ShelfDirIsRoot()) {
                st.shelf.shelf_dir = ShelfParentDir(st.shelf.shelf_dir);
                st.shelf.list_page = 0;
                BookLvAsync(ShelfReloadAndRenderAsync);
                return true;
            }
            BookLvAsync(BackToReadingHomeAsync);
            return true;
        }
        if (std::strcmp(key_name, "vk_next") == 0) {
            if (st.shelf.list_page + 1 < Book_ListPageCount()) {
                ++st.shelf.list_page;
                RequestRenderBookshelfPage(true);
            }
            return true;
        }
        return true;
    }
    return true;
}

namespace {
bool s_ttf_return_after_standby = false; // Import page returns to the TTF file list after standby
std::optional<sd_access::Transaction> s_reader_standby_hold; // Block SD unmount until resource cleanup completes
}

void BookScreen::OnEnterStandby() {
    StopReaderAutoOrient();
    s_ttf_return_after_standby |= Book_State().ttf.ttf_mode != BookUiState::TtfMode::kNone;
    TtfPanelClose();
    CancelReadFontScan();
    CloseBookmarkMessage();
    ResetBookmarkSelection();
    PauseReadingTimeForStandby();
    auto& st = Book_State();
    if (st.reader.standby_paused) return;
    CancelReaderPageWork();
    st.reader.standby_paused = true;
    s_reader_standby_hold.emplace();
    st.reader.layout_token.fetch_add(1);
    st.reader.chapter_pages_token.fetch_add(1);
    CancelPageImageLoad();
    // The open task owns the session exclusively; let it finish first to avoid concurrently modifying document state that is not yet built.
    if (st.reader.session && !st.reader.opening.load()) st.reader.session->SetBackgroundPaused(true);
    st.reader.layout_again = st.reader.layout_again || st.reader.layout_debounce_timer != nullptr || BookFontReloadBusy();
    st.reader.layout_reload_font = st.reader.layout_reload_font || st.reader.layout_debounce_reload_font || BookFontReloadBusy();
    CancelLayoutDebounce();
    StopLayoutHintTimer();
    ScreenPaintCoalesceReset(&s_reader_paint);
    ScreenPaintCoalesceReset(&s_toc_paint);
    ScreenPaintCoalesceReset(&s_settings_sheet_paint);
    PollStandbyWork();
}

void BookScreen::PollStandbyWork() {
    auto& st = Book_State();
    if (st.reader.powering_off || !st.reader.standby_paused || ReaderWorkersBusy() || ttf_convert::Busy()) return;
    if (st.reader.deferred_cleanup) FinishDeferredCleanup();
    if (StandbyScreen::IsActive()) {
        // The wallpaper loading hint still needs the underlying page drawn; its font resources may be closed only after content is ready.
        if (!StandbyScreen::IsPaintReady()) return;
        if (!st.reader.standby_detached) {
            if (st.reader.session) st.reader.session->DetachSdHandles();
            ReleaseBookFont(false);
            st.reader.standby_detached = true;
            s_reader_standby_hold.reset();
        }
        return;
    }
    if (st.reader.session && st.reader.session->IsOpen()) {
        EnsureBookFont();
        if (st.reader.standby_detached) st.reader.session->ReattachSdHandles();
        st.reader.session->SetFont(BookLayoutFont(), BookFont());
        st.reader.session->SetBackgroundPaused(false);
    }
    st.reader.standby_paused = st.reader.standby_detached = false;
    const bool return_to_ttf = s_ttf_return_after_standby;
    s_ttf_return_after_standby = false;
    if (st.reader.read_chrome == BookUiState::ReadChrome::kSettings && st.settings.reader_tab == 1)
        StartReadFontScan();
    s_reader_standby_hold.reset();
    if (st.reader.deferred_cleanup || !st.reader.session || !st.reader.session->IsOpen() ||
        !st.reader.read_scr || !lv_obj_is_valid(st.reader.read_scr)) return;
    ResumeReadingTimeAfterStandby();
    UpdateReadFooter();
    if (DisplayUiSetOrient(ReaderDisplayOrient())) {
        if (auto* disp = LVAdapterDisplay::Instance()) disp->RequestFullOnNextCommit();
    }
    ApplyReaderChromeSize();
    SyncReaderAutoOrient();
    RequestRenderReaderPage();
    if (return_to_ttf && st.reader.read_chrome == BookUiState::ReadChrome::kSettings) {
        ReturnToTtfList();
    }
    if (st.reader.read_chrome == BookUiState::ReadChrome::kSettings) RequestSettingsSheetPaint();
}

void BookScreen::OnResumeFromStandby() {
    PollStandbyWork();
}
