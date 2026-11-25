#pragma once

#include <lvgl.h>

/** @brief Build the Pixel Vision home page, reusing the home app entries and in-memory data cache */
void HomePixel_Build(lv_obj_t* screen, lv_coord_t status_height);
/** @brief Stop Pixel Vision refresh and clear widget references; can be called repeatedly */
void HomePixel_Stop();

/** @brief Only update the bottom app page of the pixel theme, keeping the info above */
void HomePixel_FillAppsPage();
