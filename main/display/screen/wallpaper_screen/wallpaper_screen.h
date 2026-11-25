#pragma once

#include "lvgl.h"

// Wallpaper manager screen: shows SD card images, previews them and sets power-off/standby wallpapers and reading background.
class WallpaperScreen {
public:
    /** @brief Create the wallpaper manager page */
    static lv_obj_t* Create();
    /** @brief Open the wallpaper page from reading settings; return to the source settings page on exit. */
    static lv_obj_t* CreateForReading();
    /** @brief Cancel background decoding on standby and resume current page loading after wake */
    static void SetDecodePaused(bool paused);
};
