#pragma once

#include <lvgl.h>

/** @brief Clamp TTF conversion size */
void ClampTtfSizePx();
/** @brief Refresh TTF confirm area text */
void RefreshTtfConfirmTexts();
/** @brief Start TTF -> epdfont conversion */
void TtfStartConvert();
/** @brief TTF conversion progress polling */
void TtfPollTimerCb(lv_timer_t* t);
/** @brief Import font click */
void OnFontImportClick(lv_event_t* e);
/** @brief TTF list row click */
void OnTtfRowClick(lv_event_t* e);
/** @brief Long press a source font to enter multi-select or toggle its selection. */
void OnTtfRowLongPressed(lv_event_t* e);
/** @brief Get the number of selected source fonts. */
int TtfSelectedCount();
/** @brief Exit source font multi-select. */
void OnTtfMultiCancel(lv_event_t* e);
/** @brief Select all or clear source font selection. */
void OnTtfMultiSelectAll(lv_event_t* e);
/** @brief Delete selected source fonts, replacing the font in use first. */
void OnTtfMultiRemove(lv_event_t* e);
/** @brief Decrease TTF size */
void OnTtfSizeDec(lv_event_t* e);
/** @brief Increase TTF size */
void OnTtfSizeInc(lv_event_t* e);
/** @brief TTF list previous page */
void OnTtfPagePrev(lv_event_t* e);
/** @brief TTF list next page */
void OnTtfPageNext(lv_event_t* e);
/** @brief Confirm and start conversion */
void OnTtfConfirmYes(lv_event_t* e);
/** @brief Directly load TTF/OTF at the chosen size and apply it to reading. */
void OnTtfApply(lv_event_t* e);
/** @brief Cancel conversion confirm */
void OnTtfConfirmNo(lv_event_t* e);
/** @brief Return to the previous font page and cancel in-flight conversion */
void OnTtfClose(lv_event_t* e);

/** @brief Cancel conversion and return to the TTF file list. */
void ReturnToTtfList();

/** @brief Check whether a source font on the current page is selected */
bool TtfItemSelected(int idx);
