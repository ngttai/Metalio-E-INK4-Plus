#pragma once

#include <lvgl.h>

/** @brief Register the touch_feed sampling callback (cover keys / on-screen early vibration) */
void LvAdapterEpdiy_TouchBind(void);

/** @brief LVGL indev read point (latched, no I2C) */
void LvAdapterEpdiy_TouchReadCb(lv_indev_t* indev, lv_indev_data_t* data);
