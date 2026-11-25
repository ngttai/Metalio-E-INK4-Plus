#pragma once

#include <lvgl.h>

#include "reader/reader.h"

inline constexpr lv_coord_t kReaderVerticalSideInset = 20; // Extra padding at the column start side for vertical body text, in pixels

/** @brief Sync reading AA with body visibility; the body is still visible when covered by the settings card */
void SyncReaderAaForImmersion(bool text_visible);
/** @brief Bind NVS layout preferences to BookSession */
void BindSessionLayoutPrefs(reader::BookSession& session);
/** @brief Compute the body drawable area; full-screen background mode keeps the normal UI viewport and compensates the panel coordinate offset. */
lv_area_t ReadContentArea();
/** @brief Get the full-page background extent; built-in backgrounds use the UI size, custom images use the full panel size. */
lv_area_t ReadBackgroundArea();
/** @brief Opening progress UI uses library margins; avoids Book_ContentWidth overflow from reader margin levels */
void ApplyOverlayListContentPads(lv_coord_t top_pad);
/** @brief Apply reading orientation and update body, reading menu and layout; must be called on the LVGL task */
void ApplyReaderOrient(int orient);
/** @brief Whether in full-page image mode (uses Peek when not Open, so the viewport can be set when building the screen) */
bool ReaderPageImagesHint();
/** @brief Do not set *_busy to false, otherwise other paths would wrongly ReleaseBookFont and fight page counting for the font */
void StopReadTimeCheckpointTimer();
/** @brief Start accumulating once the body is readable; must be called on the LVGL task */
void BeginReadingTimeTracking();
/** @brief Stop the old timer/wall clock before switching to a new session, avoiding callback UAF or missing this segment's seconds */
void EndReadingTimeTracking();
/** @brief Entering standby: stop accumulating; ResumeReadingTimeAfterStandby resumes after standby */
void PauseReadingTimeForStandby();
/** @brief Resume reading time accumulation after leaving standby */
void ResumeReadingTimeAfterStandby();

// IsReadOverlayChrome / ApplyReaderPageGeometry: depend on enums in priv, declared in book_screen_priv.h
