#pragma once

#include <vector>

#include <lvgl.h>

#include "cloud_screen/push/push_resources_library.h"

/** @brief Close generic dialog */
void CloseDialog();
/** @brief Close action confirmation dialog */
void CloseActionDialog();
/** @brief Show action confirmation dialog */
void ShowActionDialog(int cloud_index);
/** @brief Show same-name file handling popup */
void ShowSaveConflictDialog(int cloud_index);
/** @brief Schedule deletion of selected cloud resources */
void ScheduleDeleteItems(std::vector<reader::CloudPushResource> items);
/** @brief Cloud page delete button */
void Cloud_OnDeleteClicked(lv_event_t* e);

/** @brief Show memory card fault and reboot button; repeated calls don't stack popups */
void ShowStorageErrorDialog();
