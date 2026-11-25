#pragma once

/** @brief Show the global quick control panel; ignored during OTA upgrade and standby; must be called in the LVGL context */
void ScreenFrontlightShow();
/** @brief Close the global quick control panel; must be called in the LVGL context */
void ScreenFrontlightHide();
/** @brief Query whether the global quick control panel is shown; must be called in the LVGL context */
bool ScreenFrontlightIsVisible();
/** @brief Check whether a touch point is handled by a vertical adjustment slider, to avoid conflict with the swipe-up dismiss gesture; must be called in the LVGL context */
bool ScreenFrontlightOwnsDrag(int x, int y);
