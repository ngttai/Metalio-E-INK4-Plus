#pragma once

#include "standby_classic_priv.h"

/** @brief Apply the weather snapshot to the classic standby UI */
void StandbyClassic_ApplyWeatherUi();
/** @brief Start the overlay runtime (date/weather refresh) */
void StandbyClassic_StartOverlayRuntime();
/** @brief Build the classic standby widget tree */
void StandbyClassic_BuildUi(lv_obj_t* root);
/** @brief Refresh the date display once */
void StandbyClassic_RefreshDateOnce();
