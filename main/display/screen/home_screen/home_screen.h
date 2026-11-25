#pragma once

#include "lvgl.h"

// Home page: status bar + Hero + app grid; supports multiple card styles.
class HomeScreen {
public:
    static constexpr int kCardStyleWhite = 0;
    static constexpr int kCardStyleGray = 1;
    static constexpr int kCardStyleBorder = 2;
    static constexpr int kCardStyleSlash = 3;
    static constexpr int kCardStylePixel = 4; // Pixel Vision

    /** @brief Create home page */
    static lv_obj_t* Create();

    /** @brief Asynchronously return to the first home page; if already on home only switch the app page; returns true if posted. */
    static bool GoToFirstPage();

    /** @brief Read home card style; invalid values fall back to default */
    static int LoadCardStyle();
    /** @brief Persist home card style */
    static void SaveCardStyle(int style);
};
