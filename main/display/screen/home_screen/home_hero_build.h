#pragma once

#include "home_hero_priv.h"

/** @brief Slash Hero gap custom draw */
void HomeHero_OnSlashGapDraw(lv_event_t* e);
/** @brief Slash time label style */
void HomeHero_StyleSlashTimeLabel(lv_obj_t* lbl);
/** @brief Build classic Hero UI */
void HomeHero_BuildClassicUi(lv_obj_t* parent, lv_coord_t y_offset);
/** @brief Build slash Hero UI */
void HomeHero_BuildSlashUi(lv_obj_t* parent, lv_coord_t y_offset);
