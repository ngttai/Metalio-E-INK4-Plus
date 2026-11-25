#pragma once

#include <lvgl.h>
#include <atomic>

#include "reader/reader_types.h"

/** @brief Library/detail screen titles: firmware fontpack 30@2 */
const lv_font_t* Book_ListFont();
/** @brief Library list item: firmware fontpack UI default font (30@2) */
const lv_font_t* Book_ItemFont();
/** @brief Get the body TTF/OTF or .ef font; falls back to the default font on load failure. */
const lv_font_t* BookFont();
/** @brief Get the body pagination width-measuring view; glyph widths match the drawing font, for layout computation only. */
const lv_font_t* BookLayoutFont();
/** @brief Load the body font according to the NVS font and size preferences. */
void EnsureBookFont();
/** @brief Record the font and size to apply, verified and attached by safe reload; size parameter is 0 for EF. */
bool PrepareBookFont(const char* filename, int size_px);
/** @brief Reload the font after the layout task exits; if the pending font fails, keep the original font and preference. */
bool ReloadBookFont();
enum class BookFontReloadResult {
    kPending, // No completed request
    kApplied, // New font attached, current page needs updating
    kFailed, // Load failed, keep the original font
    kDiscarded, // Request expired or reading paused
};
/** @brief Open the font in the background after the old reading task exits; the UI does not wait for the font file to load. */
bool StartBookFontReload();
/** @brief Receive the background font result; when apply is false, discard the result and keep the pending selection. */
BookFontReloadResult PollBookFontReload(bool apply);
/** @brief Query whether a font load request is still unfinished; the original reading resources must stay alive meanwhile. */
bool BookFontReloadBusy();
/** @brief Release the replaced font after the new body widget is attached, so old labels do not reference freed glyph callbacks. */
void ReleaseRetiredBookFont();
/** @brief Release body dynamic font resources; a not-yet-applied font selection may be kept during standby. */
void ReleaseBookFont(bool cancel_prepared = true);
/** @brief Prewarm glyphs used by the current page */
bool PrewarmPageFont(const reader::Page* page, const std::atomic<bool>* cancelled = nullptr);
