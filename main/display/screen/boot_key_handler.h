#pragma once

/** @brief BOOT key pressed */
void BootKey_OnPressDown();
/** @brief BOOT key released */
void BootKey_OnPressUp();
/** @brief BOOT key short single click */
void BootKey_OnClick();
/** @brief BOOT key double click */
void BootKey_OnDoubleClick();
/** @brief BOOT key long press */
void BootKey_OnLongPress();

/** @brief Power key short press: enter low-power standby overlay */
void PowerKey_OnClick();

/** @brief Whether the BOOT key is still held */
bool BootKey_IsHeld();
/** @brief Whether this press has already triggered a long press (used to suppress short press) */
bool BootKey_DidLongPress();
