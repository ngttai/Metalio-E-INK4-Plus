#pragma once

/**
 * fonts.fontpack lookup library
 *
 * Two backends:
 *  1) SD / FatFS: font_loader_init() + get_glyph_from_sd()
 *     file binary search + per-glyph copy into GlyphData (stack buffer)
 *  2) Flash partition mmap: font_loader_init_flash() + get_glyph()
 *     maps the font_data partition into CPU virtual address space (mostly the 0x3C000000 segment on ESP32-S3)
 *     index/bitmaps zero-copy, glyph data does not occupy physical SRAM
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FONTPACK_MAGIC_0 'E'
#define FONTPACK_MAGIC_1 'F'
#define FONTPACK_MAGIC_2 'N'
#define FONTPACK_MAGIC_3 'T'
#define FONTPACK_VERSION 1

/** Default Flash partition label (matches the partition table Name field, e.g. font_data). */
#ifndef FONTPACK_PARTITION_LABEL
#define FONTPACK_PARTITION_LABEL "font_data"
#endif

/** Max bytes of a single glyph bitmap on the SD path (used only by get_glyph_from_sd). */
#ifndef FONT_GLYPH_BMP_MAX
#define FONT_GLYPH_BMP_MAX 1024
#endif

#pragma pack(push, 1)

/** File header: exactly 32 bytes. */
typedef struct {
    char magic[4];          /* "EFNT" */
    uint16_t version;       /* 1 */
    uint16_t flags;         /* Reserved, write 0 */
    uint32_t total_items;   /* Number of index entries */
    uint64_t index_offset;  /* File offset of index section */
    uint64_t data_offset;   /* File offset of data section */
    uint32_t reserved;      /* Fill with 0 to make 32B */
} fontpack_header_t;

/** Index entry: exactly 16 bytes. Key = (unicode<<32)|(size<<16)|bpp */
typedef struct {
    uint64_t key;
    uint32_t data_offset; /* Absolute offset relative to file header */
    uint16_t data_size;   /* Total length of metadata + bitmap */
    uint16_t reserved;
} fontpack_index_entry_t;

/** On-disk glyph metadata: exactly 10 bytes, followed by bitmap. */
typedef struct {
    uint16_t width;
    uint16_t height;
    int16_t x_offset;
    int16_t y_offset;
    uint16_t advance;
} fontpack_glyph_meta_t;

#pragma pack(pop)

/**
 * Flash mmap zero-copy output: bitmap points into the read-only Flash window in the mapped region.
 * Pointer valid until font_loader_deinit() / re-init.
 */
typedef struct {
    uint16_t width;
    uint16_t height;
    int16_t x_offset;
    int16_t y_offset;
    uint16_t advance;
    uint16_t bmp_len;
    const uint8_t* bitmap; /* Zero-copy: points to mmap virtual address, do not free */
} GlyphInfo;

/**
 * SD path copy output: bitmap written into caller buffer.
 */
typedef struct {
    uint16_t width;
    uint16_t height;
    int16_t x_offset;
    int16_t y_offset;
    uint16_t advance;
    uint16_t bmp_len;
    uint8_t bitmap[FONT_GLYPH_BMP_MAX];
} GlyphData;

typedef enum {
    FONT_LOADER_OK = 0,
    FONT_LOADER_ERR_FILE = -1,      /* Open failed / partition does not exist */
    FONT_LOADER_ERR_FORMAT = -2,    /* Wrong magic/version/size */
    FONT_LOADER_ERR_NOT_FOUND = -3, /* Key not in index */
    FONT_LOADER_ERR_TOO_LARGE = -4, /* Glyph exceeds FONT_GLYPH_BMP_MAX (SD only) */
    FONT_LOADER_ERR_IO = -5,        /* fseek/fread / mmap failed */
    FONT_LOADER_ERR_STATE = -6,     /* Not initialized / repeated init */
} font_loader_err_t;

/* ---------- Common ---------- */

void font_loader_deinit(void);
bool font_loader_is_ready(void);
uint32_t font_loader_item_count(void);
int font_loader_last_error(void);

/** Build the 64-bit Key (consistent with Python packer). */
static inline uint64_t fontpack_make_key(uint32_t codepoint, uint16_t size, uint16_t bpp) {
    return ((uint64_t)codepoint << 32) | ((uint64_t)size << 16) | (uint64_t)bpp;
}

/* ---------- Flash mmap (recommended for long texts) ---------- */

/**
 * Find and mmap the partition named label (default FONTPACK_PARTITION_LABEL="font_data").
 * After mapping, pointers land in the Flash Cache window (commonly 0x3Cxxxxxx for ESP32-S3 data segment).
 * Font data does not occupy physical SRAM; only the handle and Header summary are kept.
 *
 * @param partition_label  NULL uses "font_data"
 * @return FONT_LOADER_OK or negative error code
 */
int font_loader_init_flash(const char* partition_label);

/**
 * O(log N) in-memory binary search (directly over mmap index) + zero-copy glyph parsing.
 * out_glyph->bitmap points into the Flash mapped region and can be read directly when drawing.
 */
bool get_glyph(uint32_t codepoint, uint16_t size, uint16_t bpp, GlyphInfo* out_glyph);

/** Current mmap base address (NULL if not flash-initialized). For debugging. */
const uint8_t* font_loader_mmap_base(void);

/** Number of mapped bytes. */
size_t font_loader_mmap_size(void);

/* ---------- SD / FatFS ---------- */

/**
 * Open path (e.g. /sdcard/metalio/e-ink/fonts/fonts.fontpack), read Header, keep FILE*.
 */
int font_loader_init(const char* path);

/**
 * File binary search, copy single glyph into out_glyph->bitmap.
 */
bool get_glyph_from_sd(uint32_t codepoint, uint16_t size, uint16_t bpp, GlyphData* out_glyph);

/**
 * @brief Open the extension font on demand to read a single glyph, close the file before returning; does not change the global Flash or SD backend
 * @note Caller owns the SD access transaction; missing file and missing glyph are normal results.
 * @return FONT_LOADER_OK or corresponding error code
 */
int font_loader_read_sd(const char* path, uint32_t codepoint, uint16_t size, uint16_t bpp,
                        GlyphData* out_glyph);

#ifdef __cplusplus
}
#endif
