#pragma once

#include <cstdint>

#include <lvgl.h>

#include "reader/reader.h"
#include "ui_scale.h"

// Source values aligned with 397 book_screen; scaled proportionally to 470 via UiSx/UiSy
constexpr lv_coord_t kOpenBarW = UiSx(320);
constexpr lv_coord_t kOpenBarH = UiSy(28);
constexpr uint32_t kOpenWorkerStack = 16 * 1024;
constexpr uint32_t kPageImageWorkerStack = 16 * 1024;
constexpr uint32_t kListCoverWorkerStack = 16 * 1024;
// Reading time periodically saved: 45s chosen from 30-60s, power loss loses at most about half a minute
constexpr uint32_t kReadTimeCheckpointMs = 45000;

/** @brief Create the body reading page */
lv_obj_t* CreateReaderScreen(const reader::BookInfo& info);
/** @brief Return to the existing body screen from TOC/settings etc. */
lv_obj_t* ResumeReaderScreen();
/** @brief Render the current body page */
void RenderReaderPage();
/** @brief Clear the old body and show a loading hint in the reading content area without covering the reading menu */
void ShowReaderPageLoading();
/** @brief Screen updates go through ScreenPaintCoalesce: if pending, wait for it to finish; rapid taps jump to the final page before drawing */
void RequestRenderReaderPage();
/** @brief Attach body touch (3x3 grid) */
void AttachReadBodyInput(lv_obj_t* obj);
/** @brief TOC page does not attach body touch (no exit/no page turn); chapter rows have their own click */
void DetachReadBodyInput(lv_obj_t* obj);
/** @brief Body content area click (3x3 grid) */
void OnReadContentClicked(lv_event_t* e);
/** @brief Same source as entering Baiwen: open_token invalidates worker callbacks; deferred_cleanup while opening, avoiding UAF/leaks */
void ReleaseReaderSessionForLeave();
/** @brief Finish the deferred cleanup after leaving the body */
void FinishDeferredCleanup();
/** @brief Whether the open/layout/illustration worker is busy */
bool ReaderWorkersBusy();
/** @brief Log once when a reading-related worker is busy, to check on the serial console "tapped Continue Reading but no StartOpenWorker" */
void WarnReaderWorkersBusy(const char* where);
