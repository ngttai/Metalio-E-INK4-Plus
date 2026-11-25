#pragma once

#include "lvgl.h"

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Vibration preference: NVS namespace "display" / key "haptic", enabled by default.
// Intensity: key "haptic_lvl" (0 weak / 1 medium / 2 strong), weak by default.
// Reads the RAM cache; after writing memory, a background task persists asynchronously; do not write flash directly in the LVGL task.
bool HapticIsEnabled(void);
void HapticSetEnabled(bool enabled);

/** Vibration intensity: 0 weak (default) / 1 medium / 2 strong */
int HapticGetIntensity(void);
void HapticSetIntensity(int intensity);

// Triggers Board::PulseVibration() when enabled; no-op on boards without a motor.
void HapticPulseIfEnabled(void);

// A new press edge: touch_feed calls this before try/vibrate, incrementing press_seq and clearing placeholder state.
void HapticBeginPress(void);

// Current press already decided to vibrate: take the placeholder and pulse, avoiding repeated triggers.
void HapticPulseOnFingerDown(void);

// On-screen press: vibrate early only on hot zone hit, without taking the LVGL lock; HapticBeginPress must be called first.
bool HapticTryPulseAtUiPoint(int16_t x, int16_t y);

// Master switch for hot zone early vibration: can be disabled on full-screen mask pages to avoid false vibration.
void HapticSetZoneEarlyPulseEnabled(bool enabled);

// Attach a PRESSED fallback short vibration and register the widget's screen rect for touch_feed early vibration.
void HapticAttachClick(lv_obj_t* obj);

// Undo HapticAttachClick: remove hot zone and events to avoid leftover false vibration across the page.
void HapticDetachClick(lv_obj_t* obj);

#ifdef __cplusplus
}
#endif
