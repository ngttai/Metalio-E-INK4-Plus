#pragma once

#include <cstdint>

#include <lvgl.h>

#include "reader/reader.h"
#include "ui_scale.h"

// Source values aligned with 397 book_screen; scaled proportionally to 470 via UiSx/UiSy
constexpr lv_coord_t kDetailCtaBottom = UiSy(24); // Continue reading distance from screen bottom (+8)
constexpr lv_coord_t kDetailProgCardH = UiSy(88); // Progress card fixed height (title and percentage on the same row)
constexpr lv_coord_t kDetailTitleLines = 1; // Single-line title ellipsis; other widgets move up one row as a whole
constexpr lv_coord_t kDetailSectionGap = UiSy(8); // Tighten detail vertical spacing
constexpr lv_coord_t kDetailCtaBarH = UiSy(16);   // Progress bar height inside the continue reading button
constexpr lv_coord_t kDetailCtaBarInset = 3;      // Thin gap between white background and black fill (2px blurs easily on e-ink)
constexpr uint32_t kDetailCoverWorkerStack = 16 * 1024;

/** @brief Create the book detail page */
lv_obj_t* CreateDetailScreen(int book_index);
/** @brief Restore the detail screen */
lv_obj_t* ResumeDetailScreen();
/** @brief Open detail asynchronously */
void OpenDetailAsync(void* user_data);
/** @brief Return to detail asynchronously */
void BackToDetailAsync(void* user_data);
/** @brief Clear the detail cover widget pointer */
void ClearDetailCoverUiPtrs();
/** @brief Without sidecar, read the in-file cover in background; with sidecar, CreateDetailScreen already shows it synchronously. */
void StartDetailCoverWorker(int book_index);
/** @brief Detail vk_home / vk_prev -> shelf or reader home. */
void CancelDetailCoverLoad();
/** @brief Detail cover placeholder */
void FillDetailCoverPlaceholder(lv_obj_t* host, reader::BookFormat format);
/** @brief Apply the cover bitmap to the detail slot */
void ApplyDetailCoverImage();
/** @brief Refresh detail title/author labels */
void UpdateDetailMetaLabels(const reader::BookInfo& shown);
/** @brief Detail "Start reading" */
void OnDetailStartClicked(lv_event_t* e);
