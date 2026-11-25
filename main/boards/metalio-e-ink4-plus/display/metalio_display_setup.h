#pragma once

#include "display.h"

/**
 * @brief Create the EPDiy LVGL display and draw the welcome page
 * @return Display* (LvAdapterEpdiy), owned by Board
 */
Display* MetalioDisplay_Create(void);

/**
 * @brief Mark the system as ready and refresh the top status bar (no-op without a Display)
 */
void MetalioDisplay_SetSystemReady(Display* display);
