#pragma once

#include "assistant_screen_priv.h"

/** @brief Get the font line height (including estimated line spacing) */
lv_coord_t Assistant_FontLineHeight(const lv_font_t* font);
/** @brief UI bold font (fontpack) */
const lv_font_t* Assistant_UiFontBold();
/** @brief Return letter spacing by variant name */
lv_coord_t Assistant_VariantLetterSpace(const char* variant);
/** @brief Disable the object's scrollbar and scrolling */
void Assistant_DisableScroll(lv_obj_t* obj);
/** @brief UI regular font (fontpack) */
const lv_font_t* Assistant_UiFont();
/** @brief Glyph width of a single code point */
lv_coord_t Assistant_GlyphWidth(const lv_font_t* font, uint32_t cp);
/** @brief Select the UI font by bold flag */
const lv_font_t* Assistant_FontFor(bool bold);
/** @brief Ensure the a2ui host is attached to the screen */
void Assistant_EnsureA2ui(lv_obj_t* scr);
