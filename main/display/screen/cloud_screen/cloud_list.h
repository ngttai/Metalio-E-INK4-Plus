#pragma once

#include <lvgl.h>

#include "cloud_screen/push/push_resources_library.h"

/** @brief Cloud list row long press */
void Cloud_OnRowLongPressed(lv_event_t* e);
/** @brief Cloud list row click */
void Cloud_OnRowClicked(lv_event_t* e);
/** @brief Cloud multi-select cancel */
void OnMultiCancel(lv_event_t* e);
/** @brief Cloud multi-select select all */
void OnMultiSelectAll(lv_event_t* e);
/** @brief Cloud multi-select save/download */
void OnMultiSave(lv_event_t* e);
/** @brief Cloud multi-select delete */
void OnMultiDelete(lv_event_t* e);
/** @brief Find list row widget by index */
lv_obj_t* FindListRow(int index);
/** @brief Find child widget in row by size */
lv_obj_t* FindRowChildBySize(lv_obj_t* row, lv_coord_t w, lv_coord_t h);
/** @brief Refresh single row checkmark */
void PatchRowCheckMark(int index);
/** @brief Refresh checkmarks of visible rows */
void PatchVisibleRowCheckMarks();
/** @brief Refresh single row thumbnail */
void PatchRowThumb(int index);
/** @brief Create resource list row */
lv_obj_t* CreateResourceRow(lv_obj_t* parent, const reader::CloudPushResource& item, int index);
/** @brief Render list page (internal) */
void RenderListPageInternal(bool schedule_thumbs);
/** @brief Render current page of cloud list */
void RenderListPage();
/** @brief Request cloud list redraw */
void RequestCloudRender();
/** @brief Request checkmark redraw */
void RequestCheckMarksPaint();
/** @brief Schedule cover thumbnail fill */
void ScheduleCoverThumbFill();
