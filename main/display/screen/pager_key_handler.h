#pragma once

#include "ble_page_turner.h"

/** @brief Post a BLE key event to a bounded queue without touching the UI */
void PagerKey_Receive(BlePageTurner::Action action, BlePageTurner::KeyPhase phase);
/** @brief On the UI task, reuse cover-key short press and power-key standby handling */
void PagerKey_Drain();
