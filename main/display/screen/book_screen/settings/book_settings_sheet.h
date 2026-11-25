#pragma once

#include <lvgl.h>

struct BookUiState;

/** @brief Hint text setting saved in comic mode; returns whether immediate apply should be skipped */
bool DeferComicTextSetting();

/** @brief Rebuild the layout settings card widget tree */
void RebuildSettingsSheet();
/** @brief Resize the reading card per current content and screen orientation. */
void ResizeReadingBottomSheet();
/** @brief Switch reading card tab and close the current subpanel. */
void SelectReadingSheetTab(int tab);
/** @brief Cancel bookmark multi-select; returns whether a cancel was handled. */
bool CancelBookmarkMultiSelection();
/** @brief Clear bookmark multi-select state. */
void ResetBookmarkSelection();
/** @brief Whether the bookmark hint popup is open. */
bool BookmarkMessageVisible();
/** @brief Close the bookmark hint and mask; returns whether the popup was closed; must be called on the UI task. */
bool CloseBookmarkMessage();
/** @brief Refresh in place when settings card widgets are cached; no longer defer a full card clean on press (+/- and paging do not tear down the tree) */
void ClearSettingsSheetWidgetRefs();
/** @brief Refresh settings card content */
void RefreshSettingsSheet();
/** @brief Keep the card visible after layout; skip extra refresh if widgets are already ready from coalesce/Rebuild */
void EnsureSettingsSheetAfterLayout();
/** @brief Whether the settings card key widgets are built */
bool SettingsSheetWidgetsReady();
/** @brief Fill the settings card font section */
void SettingsSheetPopulateFont(BookUiState& st, lv_obj_t* parent);
/** @brief Fill the settings card options section */
void SettingsSheetPopulateOptions(BookUiState& st, lv_obj_t* parent);
/** @brief Create a settings card icon button */
lv_obj_t* MakeSheetIconBtn(lv_obj_t* parent, const char* txt, lv_event_cb_t cb, bool enabled);
/** @brief Create a settings card text link */
lv_obj_t* MakeSheetTextLink(lv_obj_t* parent, const char* text, lv_event_cb_t cb);
/** @brief Settings card button enable */
void SetSheetBtnEnabled(lv_obj_t* btn, bool enabled);
/** @brief Update the settings card binding hint */
void UpdateSheetBoundTip(lv_obj_t* tip, bool can_dec, bool can_inc);

/** @brief Settings card font previous page */
void OnSheetFontPagePrev(lv_event_t* e);
/** @brief Settings card font next page */
void OnSheetFontPageNext(lv_event_t* e);
/** @brief Decrease margin level */
void OnSheetMarginDec(lv_event_t* e);
/** @brief Increase margin level */
void OnSheetMarginInc(lv_event_t* e);
/** @brief Decrease line spacing level */
void OnSheetGapDec(lv_event_t* e);
/** @brief Increase line spacing level */
void OnSheetGapInc(lv_event_t* e);
/** @brief Toggle bottom bar info bit */
void OnSheetFooterBitToggle(lv_event_t* e);
/** @brief Toggle underline mode */
void OnSheetUnderlineMode(lv_event_t* e);
/** @brief Toggle frontlight color temperature */
void OnSheetFlCct(lv_event_t* e);
/** @brief Frontlight brightness - */
void OnSheetFlBrightDec(lv_event_t* e);
/** @brief Frontlight brightness + */
void OnSheetFlBrightInc(lv_event_t* e);
/** @brief Toggle body orientation */
void OnSheetOrientMode(lv_event_t* e);
/** @brief Settings card "TOC" */
void OnSheetTocClicked(lv_event_t* e);

/** @brief Unified reading card frame: 2px top and sides, no bottom edge; navigation divider drawn only once. */
void ApplyReadingPanelRules(lv_obj_t* panel, int bottom_gap = 0);
/** @brief Height used by the four bottom navigation items; the touch zone overlay must leave this area free. */
int ReadingSheetNavReserve();

/** @brief Update the reading card in place; returns false when a structural change requires a rebuild. */
bool RefreshReadingSheetInPlace();
/** @brief Commit pending value adjustments and clear reading card widget references. */
void ResetReadingSheetLiveRefs();

/** @brief Get the unified reading card title bar height. */
int ReadingSheetHeaderHeight();
/** @brief Create the restore-defaults button shared by font, reading settings and touch zones. */
lv_obj_t* CreateReadingResetButton(lv_obj_t* header, lv_event_cb_t event);

/** @brief Build the shared reading card title and back button, unifying position and arrow size. */
void BuildReadingSheetHeader(lv_obj_t* header, const char* title, lv_event_cb_t back_event, bool back_arrow);
