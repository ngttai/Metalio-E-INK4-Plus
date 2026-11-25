#pragma once

#include <lvgl.h>

/** @brief Start the full-text/chapter reflow worker */
void StartLayoutWorker();
/** @brief Receive final layout and page-count state on the UI task, independent of callback queue capacity. */
void PollReaderLayoutWork();
/** @brief Start the in-chapter page-turn worker */
void StartChapterPageWorker();
/** @brief Reopen the body session after a prefs change */
void ReopenReaderAfterPrefsChange();
/** @brief Cancel a pending prefs reopen when leaving reading */
void CancelReaderPrefsReopen();
/** @brief TOC row click */
void OnTocRowClicked(lv_event_t* e);
/** @brief Body content area click (3x3 grid) */
void OnReadContentClicked(lv_event_t* e);
