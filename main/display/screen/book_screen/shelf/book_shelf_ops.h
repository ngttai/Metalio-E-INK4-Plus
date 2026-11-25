#pragma once

#include <cstdint>
#include <string>

#include <lvgl.h>

#include "reader/reader.h"

// Bookshelf list / delete / multi-select (implemented in book_shelf_*.cc)

/** @brief Whether the current shelf directory is the library root */
bool ShelfDirIsRoot();
/** @brief Get parent directory path */
std::string ShelfParentDir(const std::string& dir);
/** @brief Find library index by path; returns -1 if not found */
int FindBookIndexByPath(const std::string& path);
/** @brief Refresh cover/list view toggle button state */
void RefreshShelfViewToggleUi();
/** @brief Refresh shelf title (current directory name) */
void UpdateShelfTitleLabel();
/** @brief Reload current directory entries */
void ReloadShelfDirListing();
/** @brief Ensure the current directory page is requested; returns false if not ready */
bool EnsureShelfDirectoryPage();
/** @brief Return known page count of the current directory */
int ShelfDirectoryPages();
/** @brief Release directory paging task and handle */
void CancelShelfDirectory();
/** @brief Scan disk + refresh list; must run in LVGL/async task, never synchronously from touch_feed */
void ShelfReloadAndRenderAsync(void* user_data);
/** @brief Apply list page size according to view mode */
void ApplyShelfListPageSize();
/** @brief Folder row click enters subdirectory */
void OnShelfFolderClicked(lv_event_t* e);
/** @brief List entry long press (enter multi-select) */
void OnShelfListEntryLongPressed(lv_event_t* e);
/** @brief List book click opens details */
void OnShelfListBookClicked(lv_event_t* e);
/** @brief Switch to cover view */
void OnShelfViewCoverClicked(lv_event_t* e);
/** @brief Switch to list view */
void OnShelfViewListClicked(lv_event_t* e);
/** @brief Render current page of shelf list view */
void RenderBookshelfListPage();

/** @brief Delete currently selected books and folders in background without blocking UI */
void StartShelfDelete();
/** @brief Request deletion to stop after the current book's cleanup finishes */
void CancelShelfDelete();
/** @brief Query whether the shelf delete task is still unfinished */
bool ShelfDeleteBusy();

/** @brief Request shelf checkmark refresh */
void RequestShelfCheckMarksPaint();
/** @brief Shelf selected count */
int ShelfSelectedCount();
/** @brief Whether shelf item is selected */
bool ShelfItemSelected(int idx);
/** @brief Toggle shelf item selection */
void ToggleShelfItemSelected(int idx);
/** @brief Refresh shelf bottom bar (multi-select/normal) */
void RefreshShelfFooterMode();
/** @brief Exit shelf multi-select */
void ExitShelfMultiMode(bool rebuild);
/** @brief Enter shelf multi-select */
void EnterShelfMultiModeSelect(int idx);
/** @brief Refresh single row checkmark */
void PatchShelfRowCheckMark(int index);
/** @brief Refresh checkmarks of visible rows */
void PatchShelfVisibleCheckMarks();
/** @brief Shelf multi-select cancel */
void OnShelfMultiCancel(lv_event_t* e);
/** @brief Shelf multi-select select all */
void OnShelfMultiSelectAll(lv_event_t* e);
/** @brief Shelf multi-select delete */
void OnShelfMultiRemove(lv_event_t* e);
/** @brief Shelf row long press */
void OnBookRowLongPressed(lv_event_t* e);
/** @brief Shelf row click */
void OnBookRowClicked(lv_event_t* e);

/** @brief Apply file attributes and progress read in background for the current page to their widgets */
void ApplyShelfEntryMetadata(const reader::BookInfo& info, lv_obj_t* host, bool progress_ready);
