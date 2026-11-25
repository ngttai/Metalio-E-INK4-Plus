#pragma once

#include "lvgl.h"

// Settings -> Test -> Touch test: full-screen test points, a point disappears when tapped; random points follow after the fixed points.
class SettingsTestTouchScreen {
public:
    /** @brief Create the touch test page */
    static lv_obj_t* Create();
};
