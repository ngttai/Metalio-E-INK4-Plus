#pragma once

#include "vk_key_handler.h"

/** @brief Clear the back stack */
void ScreenCommon_ClearBackStack();
/** @brief Push a back factory */
void ScreenCommon_PushBackFactory(ScreenFactory factory);
/** @brief Pop a back factory (returns nullptr if empty) */
ScreenFactory ScreenCommon_PopBackFactory();
/** @brief Asynchronously go home (lv_async entry) */
void ScreenCommon_GoHomeAsync(void* user_data);
/** @brief Asynchronously go back to the previous screen (lv_async entry) */
void ScreenCommon_NavigateBackAsync(void* user_data);
/** @brief Cancel screen-building navigation not yet executed, keeping the current page. */
void ScreenCommon_CancelPendingNavigation();
