#pragma once

#include "assistant_screen_priv.h"

/** @brief Repaginate only the tail (streaming follow) */
int Assistant_RebuildPagesTail();
int Assistant_RebuildYunxinTextTail();
void Assistant_ResetYunxinPagination();
/** @brief Clamp the current page index to the valid range */
void Assistant_ClampPageIndex();
/** @brief Fully repaginate by content area geometry */
void Assistant_RebuildPages();
