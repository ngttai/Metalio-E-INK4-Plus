#pragma once

#include "assistant_screen_priv.h"

/** @brief Trim old content from the head of the flow when total pages exceed the limit */
bool Assistant_TrimFlowToMaxPages();
/** @brief Append a flow fragment and jump to the new page if needed */
void Assistant_AppendFlowAndShow(FlowList&& chunk, bool jump_to_new);
/** @brief Replay history from local session storage into the flow */
void Assistant_ReplayHistoryFromStore();
/** @brief Clear the current session flow/pages and related UI */
void Assistant_ClearSession();
/** @brief Streaming fragment: queue or show immediately */
void Assistant_QueueOrShowChunk(FlowList&& chunk, bool jump_to_new);
bool Assistant_ReplaceYunxinSpeech(FlowList&& chunk);
