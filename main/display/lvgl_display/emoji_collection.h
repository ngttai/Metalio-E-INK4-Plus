#pragma once

#include <lvgl.h>

/** @brief Emoji collection stub (e-ink does not use color emoji images) */
class EmojiCollection {
public:
    void AddEmoji(const char* /*name*/, const lv_image_dsc_t* /*image*/) {}
    const void* GetEmoji(const char* /*name*/) const {
        return nullptr;
    }
};
