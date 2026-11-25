#pragma once

#include "assistant_screen_priv.h"

/** @brief Parse an A2UI message into a FlowItem list */
IngestResult Assistant_IngestA2uiMessage(cJSON* msg, FlowList& out);
/** @brief Persist one round of conversation JSON to session storage */
void Assistant_PersistTurnJson(cJSON* msg);
