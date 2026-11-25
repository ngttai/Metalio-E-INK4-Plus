#pragma once

#include <lvgl.h>

/** @brief Tick keeps running while redraw blocks: reset the long-press timer so the first check after resume is not LONG_PRESSED */
void ResetPointerLongPress();
/** @brief Sync the bottom bar clock timer */
void SyncFooterClockTimer();
/** @brief Stop the bottom bar clock timer */
void StopFooterClockTimer();
/** @brief Refresh the body bottom bar */
void UpdateReadFooter();
/** @brief Render the TOC list */
void RenderTocList();
