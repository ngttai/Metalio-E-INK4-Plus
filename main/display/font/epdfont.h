#pragma once

#include <cstddef>
#include <cstdint>

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

/** epdfont v1 - lightweight SD card bitmap font (index resident, bitmaps loaded on demand/per page). */

#define EPDFONT_MAGIC "EPDFONT\0"
#define EPDFONT_VERSION 1

/** Low 4 bits of header.flags are bpp (1 or 2). */
#define EPDFONT_FLAG_BPP_MASK 0x000F

#pragma pack(push, 1)
typedef struct {
    char magic[8];
    uint16_t version;
    uint16_t flags;
    uint16_t line_height;
    uint16_t base_line;
    int16_t ascender;
    int16_t descender;
    uint32_t interval_count;
    uint32_t glyph_count;
    uint32_t intervals_offset;
    uint32_t glyphs_offset;
    uint32_t bitmaps_offset;
    uint8_t reserved[24];
} epdfont_header_t;

typedef struct {
    uint32_t first;
    uint32_t last;
    uint32_t glyph_index;
} epdfont_interval_t;

/** adv_w / ofs are both in pixels (not LVGL 8.4 fixed point). */
typedef struct {
    uint8_t width;
    uint8_t height;
    uint16_t adv_w;
    int16_t ofs_x;
    int16_t ofs_y;
    uint16_t bmp_len;
    uint32_t bmp_off;
    uint16_t reserved;
} epdfont_glyph_t;
#pragma pack(pop)

typedef struct epdfont_t epdfont_t;

/**
 * Open a .ef on SD (POSIX path, e.g. /sdcard/metalio/e-ink/fonts/misans_25.ef).
 * Returns a handle on success; NULL on failure.
 */
epdfont_t* epdfont_open(const char* path);

void epdfont_close(epdfont_t* font);

/** LVGL font object (same lifetime as epdfont_t). */
const lv_font_t* epdfont_get_lv_font(const epdfont_t* font);

uint8_t epdfont_get_bpp(const epdfont_t* font);
uint32_t epdfont_glyph_count(const epdfont_t* font);

/**
 * Pre-render warmup: collect code points from UTF-8 text and read them into the page cache sequentially in batch.
 * Calling on page turn avoids random SD seeks during drawing.
 */
bool epdfont_prewarm_utf8(epdfont_t* font, const char* utf8, size_t len);

/** Clear the page cache (keeps metrics; next prewarm rebuilds bitmaps). */
void epdfont_clear_page_cache(epdfont_t* font);

#ifdef __cplusplus
}
#endif
