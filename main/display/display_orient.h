#pragma once

#include <stdbool.h>

#include <lvgl.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    kDisplayUiPortrait = 0,  // Portrait (logical drawable area already minus margins)
    kDisplayUiLandLeft = 1,  // Landscape left
    kDisplayUiLandRight = 2, // Landscape right
    kDisplayUiPortraitDown = 3, // Upside-down portrait, keeps old orientation value compatibility
    kDisplayUiOrientCount = 4,
};

enum {
    kDisplayUiOffsetCount = 4, // Edge order is top, bottom, left, right
    kDisplayUiOffsetMax = 20, // Upper bound of absolute per-edge offset, in pixels
    kDisplayUiOffsetMin = -kDisplayUiOffsetMax, // Per-edge offset lower bound
};

/** @brief Get UI shift for the current orientation, order is top, bottom, left, right */
int DisplayUiOffset(int side);

/**
 * @brief Immediately set the UI shift for the given edge and request redraw, keeping logical resolution unchanged
 * @note Must be called in the LVGL task or with the adapter lock held; does not persist
 * @return true if the effective shift changed
 */
bool DisplayUiSetOffset(int side, int value);

/**
 * @brief Restore the saved default shifts and request redraw, keeping logical resolution unchanged
 * @note Must be called in the LVGL task or with the adapter lock held; does not persist
 * @return true if any shift changed
 */
bool DisplayUiResetOffsets(void);

/**
 * @brief Set the current four edge shifts as defaults, RAM only
 * @note Must be called in the LVGL task or with the adapter lock held; caller handles persistence
 */
void DisplayUiSetOffsetDefaults(void);

/** @brief Get horizontal net offset, positive to the right, negative to the left */
int DisplayUiOffsetX(void);

/** @brief Get vertical net offset, positive downward, negative upward */
int DisplayUiOffsetY(void);

/** @brief Get fixed portrait drawable width for normal UI */
int DisplayUiContentW(void);

/** @brief Get fixed portrait drawable height for normal UI */
int DisplayUiContentH(void);

/**
 * @brief Bind the LVGL display and panel physical size (call once at init only)
 */
void DisplayUiBind(lv_display_t* disp, int panel_w, int panel_h);

/**
 * @brief Switch UI orientation and update LVGL logical resolution
 * @return true if the orientation actually changed
 * @note Must be called in the LVGL task or with the adapter lock held
 */
bool DisplayUiSetOrient(int orient);

/**
 * @brief Toggle full-screen drawing; standby and shutdown screens do not apply normal UI inset and shift
 * @note Must be called in the LVGL task or with the adapter lock held
 */
void DisplayUiSetFullScreen(bool full_screen);

/** @brief Current UI orientation */
int DisplayUiGetOrient(void);

/** @brief Whether landscape (left or right) */
bool DisplayUiIsLandscape(void);

/** @brief Current logical width */
int DisplayUiLogW(void);

/** @brief Current logical height */
int DisplayUiLogH(void);

/**
 * @brief Logical coordinates -> panel physical coordinates
 */
void DisplayUiLogicalToPanel(int lx, int ly, int* px, int* py);

/**
 * @brief Touch-driver normalized native portrait coordinates -> current logical coordinates (cover keys still hit-test with native coordinates)
 */
void DisplayUiTouchToLogical(int tx, int ty, int* lx, int* ly);

#ifdef __cplusplus
}
#endif
