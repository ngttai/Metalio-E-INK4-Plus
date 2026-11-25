#pragma once
#include <lvgl.h>

enum class ScreenKeyboardEvent {
    kInsert, // Insert a character.
    kBackspace, // Delete the last character.
    kClear, // Clear the input.
    kConfirm, // Check-mark confirm.
    kLayout, // Keyboard size update.
};
using ScreenKeyboardCallback = void (*)(ScreenKeyboardEvent, const char*, void*); // Input event callback.
/** @brief Create an e-ink keyboard consistent with the Wi-Fi input; returns a null pointer on failure */
lv_obj_t* ScreenKeyboardCreate(lv_obj_t* parent, ScreenKeyboardCallback callback, void* context = nullptr);
/** @brief Restore the English lowercase layout and rebuild the keys */
void ScreenKeyboardReset(lv_obj_t* keyboard);
/** @brief Stop input feedback and cancel the pending confirm, keeping the keyboard object */
void ScreenKeyboardPause(lv_obj_t* keyboard);
