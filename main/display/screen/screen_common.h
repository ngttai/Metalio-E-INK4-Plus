#pragma once

#include "lvgl.h"

#include <atomic>

struct EpdStatusBar {
    lv_obj_t* bar = nullptr;
    lv_obj_t* overlay = nullptr;
    lv_obj_t* network_label = nullptr;
    lv_obj_t* mute_label = nullptr;
    lv_obj_t* battery_pct_label = nullptr;
    lv_obj_t* battery_label = nullptr;
    lv_obj_t* status_label = nullptr;
    lv_obj_t* notification_label = nullptr;
    lv_obj_t* low_battery_popup = nullptr;
    lv_coord_t height = 0;
};

/** @brief Get the common top status bar height */
lv_coord_t ScreenStatusBarHeight();

/** @brief Create the common status bar */
EpdStatusBar ScreenCreateStatusBar(lv_obj_t* scr);
/**
 * @brief Create a unified top-centered toast; the caller manages its content and lifetime
 * @note Must be called on the LVGL thread or while holding the UI lock
 */
lv_obj_t* ScreenCreateToast(lv_obj_t* parent, const char* text);
/**
 * @brief Show a black rounded toast with white text below the top status bar, auto-hidden after 3 seconds
 * @param text Toast text, copied at call time; a null pointer or empty string shows nothing
 * @note Must be called on the LVGL thread or while holding the UI lock; repeated calls replace the toast and restart the timer
 */
void ScreenShowToast(const char* text);
/** @brief Replace and load a new screen */
void ScreenLoadReplace(lv_obj_t* new_scr);
/** @brief Navigate to a new screen created by a factory; defers creation while ink is settling, and can specify the back factory of the source page. */
void ScreenNavigateTo(lv_obj_t* (*create)(), lv_obj_t* (*return_to)() = nullptr);
/** @brief Go back to the previous screen */
void ScreenNavigateBack();
/** @brief Mark whether the current screen is home */
void ScreenSetIsHome(bool is_home);
/** @brief Whether the current screen is home */
bool ScreenIsHome();
/** @brief Request going back to home; the screen is built after ink settles */
void ScreenGoHome();
/** @brief Asynchronously request going home */
void ScreenRequestHome();
/** @brief Asynchronously request going back to the previous screen */
void ScreenRequestBack();

/** @brief Non-blocking post to the bounded UI queue; on success the UI callback takes ownership of the argument */
bool ScreenLvAsync(void (*cb)(void*), void* user_data = nullptr);
/** @brief Post an urgent UI task */
bool ScreenLvAsyncUrgent(void (*cb)(void*), void* user_data = nullptr);
/** @brief Process UI messages in the Tick that holds the LVGL lock, independent of the app main loop */
void ScreenLvAsyncDrain();

struct ScreenPaintCoalesce {
    std::atomic<uint32_t> seq{0};
    std::atomic<uint32_t> done{0};
    std::atomic<bool> queued{false};
    void (*paint)() = nullptr;
    std::atomic<void*> defer_timer{nullptr}; // Allow the UI and retry callbacks to race on creation; keep only one timer
};

/** @brief Coalesce repeated redraw requests; during a physical update keep the latest request and defer the rebuild */
void ScreenPaintCoalesceRequest(ScreenPaintCoalesce* c);
/** @brief Refresh after input stops */
void ScreenPaintCoalesceRequestDebounced(ScreenPaintCoalesce* c, uint64_t delay_us);
/** @brief Reset the coalesced redraw state */
void ScreenPaintCoalesceReset(ScreenPaintCoalesce* c);

/** @brief Apply the dot-pattern background style; size and position are laid out by the caller, the global display entry handles boundary clipping */
void ScreenApplyDotBackdrop(lv_obj_t* obj);

/** @brief Apply the common dialog card style; size and layout are set by the caller, padding is the card inner padding */
void ScreenStyleDialogCard(lv_obj_t* card, lv_coord_t padding);
