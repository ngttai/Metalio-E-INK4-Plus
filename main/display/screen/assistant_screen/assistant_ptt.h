#pragma once

#include "assistant_screen_priv.h"

/** @brief Turn page; dir=-1 previous page, +1 next page */
bool Assistant_TurnPage(int dir);
/** @brief Reset the touch PTT armed state */
void Assistant_ResetTouchPttState();
/** @brief Create the bottom bar touch PTT hit layer */
lv_obj_t* Assistant_CreateTouchPttHitLayer(lv_obj_t* scr);
/** @brief Tap on body text turns the page, does not trigger recording */
void OnTouchPageClicked(lv_event_t* event);
/** @brief Stop the status bar PTT waveform animation */
void Assistant_StopPttWaveAnim();
/** @brief Either the BOOT or touch source is still held */
bool Assistant_IsAnyPttHeld();
/** @brief Request syncing the status bar PTT/waveform */
void Assistant_RequestSyncPttOverlay();
/** @brief Stop Listening if no PTT is held anymore */
void Assistant_StopListeningIfNoPttHeld(const char* why);
/** @brief Show or hide the status bar waveform */
void Assistant_ApplyPttWave(bool show);
/** @brief Create the status bar waveform host widget */
lv_obj_t* Assistant_CreatePttWaveHost(lv_obj_t* parent, lv_coord_t bar_h);
/** @brief Cancel the touch PTT long-press arm timer */
void Assistant_CancelTouchPttArmTimer();
/** @brief Whether the PTT waveform should be shown (Listening and still held) */
bool Assistant_IsPttWaveWanted();
