#pragma once

#include <lvgl.h>
#include "reader/book_session.h"
struct ReaderPageResult;

/** @brief Read touch point coordinates from an LVGL event */
bool ReadEventPoint(lv_event_t* e, lv_point_t* out);
/** @brief Cover keys and long press submit page turn deltas; a background task prepares the target page */
bool QueueReaderPageTurn(int dir);
/** @brief Request returning to the reader app home page */
void RequestBackHome();
/** @brief Finish the deferred cleanup after leaving the body */
void FinishDeferredCleanup();
/** @brief Commit final progress and hand session destruction to the reclaim task; keep the session for retry when the queue is full. */
bool RetireReaderSession();
/** @brief Reserve an SD transaction and destroy the session in the background; takes ownership of the pointer on success. */
bool ScheduleReaderSessionCleanup(reader::BookSession* session);
/** @brief Whether open/layout/body/illustration workers are busy */
bool ReaderWorkersBusy();
/** @brief Log once when a reading-related worker is busy, to check on the serial console "tapped Continue Reading but no StartOpenWorker" */
void WarnReaderWorkersBusy(const char* where);
/** @brief Same source as entering Baiwen: open_token invalidates worker callbacks; deferred_cleanup while opening, avoiding UAF/leaks */
void ReleaseReaderSessionForLeave();
/** @brief Clean up the currently active reader screen before navigation actually runs; must be called on the LVGL task. */
void ReleaseReaderForSystemHome();
/** @brief Return to the existing body screen from TOC/settings etc. */
lv_obj_t* ResumeReaderScreen();
/** @brief Request opening Baiwen from the body */
void RequestOpenAssistantFromReader();
/** @brief Open the wallpaper app and restore the current book's reading settings after it exits. */
void OpenReadingWallpaper();
/** @brief Same path as vk_home: do not tear down the session synchronously in the CLICKED stack */
bool BookLvAsync(void (*cb)(void*), void* user_data = nullptr);
/** @brief Register library-related async refresh entries */
void EnsureBookPaintFns();
/** @brief Call after page numbers are synchronously updated: sequence numbers are merged, backlogged callbacks skip already drawn sequences. */
void RequestRenderBookshelfPage(bool screen_change = false);
/** @brief Screen updates go through ScreenPaintCoalesce: if pending, wait for it to finish; rapid taps jump to the final page before drawing */
void RequestRenderReaderPage();
/** @brief Request redrawing the TOC list */
void RequestRenderTocList();
/** @brief Same path as ▲▼/±: coalesce screen updates, do not refresh another frame synchronously */
void RequestSettingsSheetPaint();
/** @brief TOC page does not attach body touch (no exit/no page turn); chapter rows have their own click */
void DetachReadBodyInput(lv_obj_t* obj);
/** @brief Attach body touch (3x3 grid) */
void AttachReadBodyInput(lv_obj_t* obj);
/** @brief Return to the system home asynchronously */
void GoHomeFromBookAsync(void* user_data);
/** @brief Open Baiwen asynchronously (LVGL task) */
void OpenAssistantFromReaderAsync(void* user_data);
/** @brief Clear the detail cover widget pointer */
void ClearDetailCoverUiPtrs();
/** @brief Detail vk_home / vk_prev -> shelf or reader home. */
void CancelDetailCoverLoad();
/** @brief Invalidate list/TOC cover completion; must be called before clearing slots/leaving the page. */
void CancelListCoverFill();
/** @brief Invalidate background decoding of body illustrations; call before the page-turn clean. */
void CancelPageImageLoad();

/** @brief Submit navigation on the UI; relative page turns accumulate, absolute jumps keep the latest target. */
bool RequestReaderNavigation(reader::BookSession::NavigationKind kind, int value = 0);
/** @brief Poll page results on the UI and schedule foreground navigation and background scans. */
void PollReaderPageWork();
/** @brief Whether there is a pending or in-preparation body request. */
bool ReaderPageWorkPending();
/** @brief Take the published body result, consumed by the body drawing function. */
std::unique_ptr<ReaderPageResult> TakeReaderPageResult();
/** @brief On leaving or parameter change, invalidate results and clear backlogged input. */
void CancelReaderPageWork();
/** @brief Invalidate body neighbor page prefetch; prevents using stale preview results after the pagination index is replaced. */
void InvalidateReaderPagePrefetch();
