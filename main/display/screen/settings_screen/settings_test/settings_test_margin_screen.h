#pragma once

#include <lvgl.h>

class SettingsTestMarginScreen {
public:
    /** @brief Create the page for adjusting four margins and previewing the displayable area */
    static lv_obj_t* Create();
    /** @brief Pause the margin preview before the standby background capture, resume after wakeup */
    static void SetStandby(bool standby);
};
