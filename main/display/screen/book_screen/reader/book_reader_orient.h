#pragma once

/** @brief Get the actual orientation of the reading page; auto mode uses the most recently confirmed orientation */
int ReaderDisplayOrient();

/** @brief Start/stop auto orientation detection per current prefs; must be called on the LVGL task */
void SyncReaderAutoOrient();

/** @brief Stop auto orientation detection and release sampling; must be called on the LVGL task */
void StopReaderAutoOrient();
