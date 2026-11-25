#pragma once

#include "lvgl.h"

// Clock and weather Hero in the top half of the home page, independent of the standby Overlay.

/** @brief Mount classic Hero on parent; can be called repeatedly, internally tears down then rebuilds. */
lv_obj_t* HomeHero_Mount(lv_obj_t* parent, lv_coord_t y_offset);

/** @brief Mount slash-style Hero; can be called repeatedly, internally tears down then rebuilds. */
lv_obj_t* HomeHero_MountSlash(lv_obj_t* parent, lv_coord_t y_offset);

/** @brief Start clock/weather updates and listener; call after Mount. */
void HomeHero_Start();

/** @brief Stop timer and listener; can be called repeatedly. */
void HomeHero_Stop();

/** @brief Release UI resources; for use before the home page is deleted or rebuilt. */
void HomeHero_Teardown();
