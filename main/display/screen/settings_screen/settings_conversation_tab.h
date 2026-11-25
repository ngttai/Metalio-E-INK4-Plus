#pragma once

#include "lvgl.h"

/** @brief Build Settings -> Conversation page (TTS switch) */
void SettingsConversationTab_Build(lv_obj_t* page);
/** @brief Reset the Conversation page UI (does not force-clear busy, to avoid reentry on tab leave) */
void SettingsConversationTab_Reset();
/** @brief Fetch the server TTS state when entering the Conversation tab */
void SettingsConversationTab_OnActivated();
