#pragma once

#include "assistant_screen_priv.h"

/** @brief Cover long press: continuous page turn by one step */
bool Assistant_PageRepeatStep(int page_delta);
/** @brief Request async redraw of the current page */
void Assistant_RequestRenderCurrentPage();
/** @brief Refresh the page number indicator */
void Assistant_UpdatePageIndicator();
/** @brief Render the current page to a2ui immediately */
void Assistant_RenderCurrentPage();
