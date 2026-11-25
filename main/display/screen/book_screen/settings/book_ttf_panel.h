#pragma once

#include <lvgl.h>

/** @brief Whether it is a TTF/OTF file name */
bool IsTtfFileName(const char* name);
/** @brief Total page count of the TTF list */
int TtfPageCount();
/** @brief Scan TTF/OTF on SD */
void TtfScanFiles();
/** @brief Close and clean up the TTF panel */
void TtfPanelClose();
/** @brief Stop TTF polling and request cancel of in-flight conversion */
void StopTtfPollTimer();
/** @brief Ensure the TTF panel is created */
void TtfEnsurePanel();
/** @brief Rebuild TTF panel content */
void TtfRebuildContent();

/** @brief Show a font conversion success notice with a hint icon, closed after three seconds. */
void TtfShowSuccessNotice();
