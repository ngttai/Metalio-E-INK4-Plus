#pragma once

#include "screen_common_priv.h"

/** @brief Top bar network icon tap: when WiFi is not connected, open the scan page */
void ScreenCommon_OnStatusNetworkIconClicked(lv_event_t* e);
/** @brief Get the LVAdapterDisplay singleton */
LVAdapterDisplay* ScreenCommon_GetAdapterDisplay();
/** @brief Pop a back factory */
ScreenFactory ScreenCommon_PopBackFactory();
/** @brief Asynchronously go home */
void ScreenCommon_GoHomeAsync(void* user_data);
/** @brief Clear the back stack */
void ScreenCommon_ClearBackStack();
/** @brief Asynchronously go back to the previous screen */
void ScreenCommon_NavigateBackAsync(void* user_data);
/** @brief Push a back factory */
void ScreenCommon_PushBackFactory(ScreenFactory factory);
