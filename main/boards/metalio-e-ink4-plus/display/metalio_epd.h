#pragma once

#include "epd_highlevel.h"

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialize the parallel e-paper (EPDiy + TPS/TCA), inverted-portrait orientation
 * @return true if TPS is ready
 */
bool MetalioEpd_Init(void);

/**
 * @brief highlevel state (framebuffer / update)
 */
EpdiyHighlevelState* MetalioEpd_Hl(void);

/**
 * @brief Whether TPS is ready
 */
bool MetalioEpd_Ready(void);

#ifdef __cplusplus
}
#endif
