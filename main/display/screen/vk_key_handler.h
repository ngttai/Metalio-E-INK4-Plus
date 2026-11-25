#pragma once

#include "lvgl.h"

/** @brief Page-level virtual keys: HOME/PREV/NEXT and BOOT dispatch and lifecycle */
typedef enum {
    VK_SCREEN_LIFECYCLE_LOAD = 0, // Page load: push to the back stack
    VK_SCREEN_LIFECYCLE_UNLOAD,   // Page unload: pop from the back stack
} vk_screen_lifecycle_t;

using ScreenFactory = lv_obj_t* (*)(); // Back stack page factory; must be a non-capturing static function
using VkKeyHandler = bool (*)(const char* key_name); // true = consumed by the page, skip the default policy
using BootKeyAction = bool (*)(); // BOOT callback; true = handled by the page

struct VkKeyScreenDesc {
    ScreenFactory factory = nullptr;                 // Back stack factory; e.g. ResumeDetail returns to the book detail
    VkKeyHandler on_key = nullptr;                   // Virtual key short press
    BootKeyAction on_boot_click = nullptr;           // BOOT single click
    BootKeyAction on_boot_long_press = nullptr;      // BOOT long press
    BootKeyAction on_boot_press_down = nullptr;      // BOOT press
    BootKeyAction on_boot_press_up = nullptr;        // BOOT release
    VkKeyHandler on_key_long_press = nullptr;        // Virtual key long press
    VkKeyHandler on_key_press_up = nullptr;          // Virtual key release
    BootKeyAction on_boot_double_click = nullptr;    // BOOT double click
};

/**
 * @brief Page lifecycle: push, pop
 * @param name Page name
 * @param event LOAD / UNLOAD
 */
void VkKey_OnScreenLifecycle(const char* name, vk_screen_lifecycle_t event);

/** @brief Current foreground page name; returns an empty string or nullptr if none (implementation-defined) */
const char* VkKey_ActiveScreen();

/** @brief Look up a page factory */
ScreenFactory VkKey_GetScreenFactory(const char* name);

/** @brief Register a page factory */
void VkKey_SetScreenFactory(const char* name, ScreenFactory factory);

/** @brief Look up the BOOT single-click callback */
BootKeyAction VkKey_GetBootClick(const char* name);
/** @brief Look up the BOOT long-press callback */
BootKeyAction VkKey_GetBootLongPress(const char* name);
/** @brief Look up the BOOT press callback */
BootKeyAction VkKey_GetBootPressDown(const char* name);
/** @brief Look up the BOOT release callback */
BootKeyAction VkKey_GetBootPressUp(const char* name);
/** @brief Look up the BOOT double-click callback */
BootKeyAction VkKey_GetBootDoubleClick(const char* name);

/** @brief Attach a page name to the virtual key table (lifecycle only, no custom callbacks) */
void VkKey_AttachScreen(lv_obj_t* scr, const char* name);
/**
 * @brief Attach a page and register key/BOOT callbacks
 * @note When factory=ResumeDetail: after entering Baiwen you can return to the current book detail
 */
void VkKey_AttachScreen(lv_obj_t* scr, const char* name, const VkKeyScreenDesc& desc);

/** @brief Dispatch a virtual key short press on the UI task; HOME by default returns to the previous page */
void VkKey_Dispatch(const char* key_name);
/** @brief Dispatch a virtual key long press on the UI task; HOME by default goes straight to the system home; true = consumed */
bool VkKey_OnLongPress(const char* key_name);
/** @brief Dispatch a virtual key release on the UI task; true = consumed */
bool VkKey_OnPressUp(const char* key_name);
enum class VkTouchPhase {
    kDown, // Pressed
    kLong, // Long-press threshold reached
    kUp, // Released
};
/** @brief The touch sampling task posts cover-key edges; does not access LVGL or wait for the UI. */
void VkKey_PostTouch(VkTouchPhase phase, const char* key_name);
/** @brief Process cover-key edges in order on the UI task, keeping long press and release paired. */
void VkKey_DrainTouch();

/** @brief Get the page input generation, used to invalidate cross-page backlogged events; may be read across tasks */
uint32_t VkKey_InputEpoch();
