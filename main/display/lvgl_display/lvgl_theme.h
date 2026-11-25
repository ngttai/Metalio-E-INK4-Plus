#pragma once

/** @brief LVGL theme stub */
class LvglTheme {
public:
    static LvglTheme& GetInstance() {
        static LvglTheme inst;
        return inst;
    }
};
