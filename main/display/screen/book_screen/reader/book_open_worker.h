#pragma once

#include <lvgl.h>

#include "book_screen/settings/book_tap_zones.h"

/** @brief Show the loading page first, then parse in background; avoids a long unresponsive delay after tapping "Start reading" */
void ShowOpenProgress(int percent);
/** @brief Start the open-book worker */
void StartOpenWorker(int book_index);
/** @brief Enter the body asynchronously (LVGL task entry) */
void StartReadAsync(void* user_data);
/** @brief Execute a touch zone action */
void DispatchTapZoneAction(BookTapZoneAction action);
/** @brief After Tick takes the lock and before timer_handler, drain lock-free posted OpenDone */
void BookDrainPendingOpenDone();
