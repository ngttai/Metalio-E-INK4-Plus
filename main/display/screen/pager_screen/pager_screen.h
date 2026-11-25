#pragma once

#include "lvgl.h"

class PagerScreen {
public:
    /** @brief Create the standalone pager device management page */
    static lv_obj_t* Create();
};
