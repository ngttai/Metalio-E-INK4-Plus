#pragma once

#include <lvgl.h>

/** @brief Create a live network signal bar; sampling stops when the widget is deleted; only one visible signal bar is supported at a time. */
void SettingsNetworkSignal_Build(lv_obj_t* parent);
