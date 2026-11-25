/**
 * @file epd_font24.h
 * @brief ebook-compatible 24x24 1bpp bitmap font; whole library mmapped from the font_data partition
 */

#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define EPD_FONT24_SIZE 24 // Glyph edge length
#define EPD_FONT24_ASCII_ADVANCE 14 // ASCII advance (matches ebook)
#define EPD_FONT24_PARTITION_LABEL "font_data" // Partition name
#define EPD_LOGICAL_W 684 // Portrait logical width (same as ebook)
#define EPD_LOGICAL_H 1216 // Portrait logical height

/** Portrait logical coordinates -> native landscape FB (epd_draw_pixel directly under EPD_ROT_LANDSCAPE) */
static inline void epd_logical_to_physical(int xL, int yL, int* xP, int* yP) {
    *xP = yL;
    *yP = EPD_LOGICAL_W - 1 - xL;
}

/**
 * @brief mmap the font library from the font_data partition
 * @return true on success (magic/version check passed)
 */
bool epd_font24_init(void);

/** @brief Whether the font library is ready */
bool epd_font24_ready(void);

/**
 * @brief Draw a single character on the EPDiy FB (logical coordinates)
 * @param color black 0x00 / white 0xF0
 */
void epd_font24_draw_char(uint8_t* fb, int x, int y, uint16_t unicode, uint8_t color);

/**
 * @brief Draw a character; when scale>1 each dot is filled with a logical square (compare with the 1px path)
 */
void epd_font24_draw_char_scaled(uint8_t* fb, int x, int y, uint16_t unicode, uint8_t color,
                                 int scale);

/**
 * @brief Draw a UTF-8 string
 * @return cursor X after drawing
 */
int epd_font24_draw_string(uint8_t* fb, int x, int y, const char* text, uint8_t color);

/**
 * @brief Draw a UTF-8 string (with optional square scaling)
 * @return cursor X after drawing
 */
int epd_font24_draw_string_scaled(uint8_t* fb, int x, int y, const char* text, uint8_t color,
                                  int scale);

/**
 * @brief Draw a horizontally centered UTF-8 string
 */
void epd_font24_draw_string_centered(uint8_t* fb, int cx, int y, const char* text, uint8_t color,
                                     int fb_w);

/**
 * @brief Draw a horizontally centered UTF-8 string (with optional square scaling)
 */
void epd_font24_draw_string_centered_scaled(uint8_t* fb, int cx, int y, const char* text,
                                            uint8_t color, int fb_w, int scale);

#ifdef __cplusplus
}
#endif
