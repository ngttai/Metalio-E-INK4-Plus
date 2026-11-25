#pragma once

#include "assistant_screen_priv.h"

/** @brief Baiwen screen lifecycle events (load/unload) */
void Assistant_OnAssistantLifecycle(lv_event_t* e);
/** @brief Get the Baiwen screen shared UI state */
AssistantUiState& Assistant_State();
/** @brief BOOT double click: take a photo and insert it into the conversation */
bool Assistant_OnBootDoubleClick();
/** @brief Open the Baiwen page asynchronously */
void Assistant_OpenAssistantAsync(void* arg);
/** @brief Cover key long press: continuous page turn */
bool Assistant_OnVkKeyLongPress(const char* key);
/** @brief BOOT release: end PTT */
bool Assistant_OnBootPressUp();
/** @brief BOOT press: start PTT */
bool Assistant_OnBootPressDown();
/** @brief BOOT short press single-click hook */
bool Assistant_OnBootClick();
/** @brief Cover key release: stop continuous page turn */
bool Assistant_OnVkKeyPressUp(const char* key);
/** @brief BOOT long press hook */
bool Assistant_OnBootLongPress();
/** @brief Cover key short press page turn */
bool Assistant_OnVkKey(const char* key);
