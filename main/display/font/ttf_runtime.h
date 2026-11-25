#pragma once
#include <atomic>

#include <lvgl.h>

struct TtfRuntime;

/** @brief Open an on-demand rendered TTF/OTF font; returns null pointer on failure. */
TtfRuntime* TtfRuntimeOpen(const char* path, int size_px);
/** @brief Close the font file and release the glyph cache and background task. */
void TtfRuntimeClose(TtfRuntime* font);
/** @brief Get the LVGL font object whose lifetime matches the runtime font. */
const lv_font_t* TtfRuntimeFont(const TtfRuntime* font);
/** @brief Get the font view used only for pagination width measurement; falls back to the body font when the advance cache is unavailable. */
const lv_font_t* TtfRuntimeLayoutFont(const TtfRuntime* font);
/** @brief Batch prewarm code points of the current page, reusing the capacity-limited glyph cache; missing glyphs are not errors. */
bool TtfRuntimePrewarm(TtfRuntime* font, const uint32_t* codepoints, size_t count,
                       const std::atomic<bool>* cancelled = nullptr);
