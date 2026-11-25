#pragma once

#include <esp_err.h>
#include <lvgl.h>

class YunxinBinding {
public:
    /** @brief Whether the current board and cloud service use international QR binding */
    static bool Enabled();
    /** @brief Whether the current international NetEase device still needs to complete QR binding */
    static bool NeedsBinding();
    /** @brief Create the binding panel in the page content area; returns null if already bound; destroyed with the parent; must be called on the UI thread */
    static lv_obj_t* CreatePanel(lv_obj_t* parent, void (*on_bound)() = nullptr);
    /** @brief Whether the next query time has been reached */
    static bool IsDue();
    /** @brief Query binding status and update the QR code; called only by the serial network task; writes active on success */
    static esp_err_t Check(bool& active);
};
