#pragma once

#include <cstddef>
#include <cstdint>

#ifdef __cplusplus
extern "C" {
#endif

// Reading prefs (NVS namespace "reader"):
// - font: .ef file name under SD fonts directory or TTF/OTF file name under fonts_ttf directory
// - font_size: pixel size for directly loaded TTF/OTF; 0 for .ef
// - spacing: line spacing level, independent of paragraph spacing
// - para_gap: paragraph spacing level (small 32 / standard 56 / large 80 / extra large 104px, default standard)
// - margin / margin_px: legacy margin set and unified pixel value, inherited by edges not set individually
// - margin_top / margin_bottom / margin_left / margin_right: independent pixel values per edge
// - foot_msk: body bottom bar display bitmap (0 = whole bar hidden; compatible with legacy hide_prog)
// - aa: true 4-gray anti-aliasing for reading (L8 sidecar + gray LUT)
// - underline: body underline 0 off / 1 solid / 2 dashed
// - shelf_view: bookshelf cover grid / folder list
// - shelf_pct: whether bookshelf/home covers and list show the progress badge (default off)
// - orient: body orientation -1 auto / 0 portrait / 1 left landscape / 2 right landscape / 3 inverted portrait (reading page only; portrait restored after leaving)
// - text_dir: vertical column order 0 left to right / 1 right to left
// Reads use the RAM cache; the first Ensure must be on a DRAM stack; saving runs in an internal-RAM-stack task.

enum {
    kBookReaderSpacingPresetCount = 4,
    kBookReaderParaGapPresetCount = 4,
    kBookReaderMarginPresetCount = 4,
    kBookReaderUnderlineOff = 0,
    kBookReaderUnderlineSolid = 1,
    kBookReaderUnderlineDashed = 2,
    kBookReaderUnderlineModeCount = 3,
    kBookReaderFooterTitle = 1 << 0,     // Chapter name
    kBookReaderFooterProgress = 1 << 1,  // Percentage + page number
    kBookReaderFooterBattery = 1 << 2,   // Battery
    kBookReaderFooterTime = 1 << 3,      // Time
    kBookReaderFooterAll = kBookReaderFooterTitle | kBookReaderFooterProgress |
                           kBookReaderFooterBattery | kBookReaderFooterTime,
    kBookReaderFooterDefault = kBookReaderFooterTitle | kBookReaderFooterProgress,
};

enum {
    kBookReaderShelfViewCover = 0, // Cover grid
    kBookReaderShelfViewList = 1,  // Folder list
};

enum {
    kBookReaderOrientAuto = -1, // Auto-rotate by gravity direction
    kBookReaderOrientPortrait = 0,  // Portrait
    kBookReaderOrientLandLeft = 1,  // Landscape left
    kBookReaderOrientLandRight = 2, // Landscape right
    kBookReaderOrientPortraitDown = 3, // Inverted portrait
    kBookReaderOrientCount = 4, // Number of manual orientation options
};

/** @brief Ensure reading prefs are loaded from NVS */
void BookReaderPrefsEnsureLoaded(void);

/** @brief Current font file name (basename only); returns default if not Ensured. Never returns NULL. */
const char* BookReaderPrefsFontFile(void);
/** @brief Set the body font and write to NVS; TTF/OTF needs a 20-80px size, .ef uses default 0. */
void BookReaderPrefsSetFontFile(const char* filename, int size_px = 0);
/** @brief Pixel size of the current TTF/OTF; returns 0 for .ef. */
int BookReaderPrefsFontSize(void);
/** @brief Full path of the body font */
char* BookReaderPrefsFontFullPath(char* out, size_t out_len);

/** @brief Line spacing level */
int BookReaderPrefsSpacingPreset(void);
/** @brief Set line spacing level */
void BookReaderPrefsSetSpacingPreset(int preset);
/** @brief Line spacing level text */
const char* BookReaderPrefsSpacingLabel(int preset);
/** @brief Preferred inter-line spacing as a percentage of the font line box; actual spacing adapts to the content area. */
int BookReaderPrefsLineSpacingPercent(void);
/** @brief Paragraph spacing level */
int BookReaderPrefsParaGapPreset(void);
/** @brief Set and save paragraph spacing level */
void BookReaderPrefsSetParaGapPreset(int preset);
/** @brief Extra paragraph spacing beyond normal line spacing, in pixels; default standard level 56. */
int BookReaderPrefsParaGap(void);

/** @brief Page margin level 0..N-1 */
int BookReaderPrefsMarginPreset(void);
/** @brief Set margin level */
void BookReaderPrefsSetMarginPreset(int preset);
/** @brief Margin level text */
const char* BookReaderPrefsMarginLabel(int preset);
/** @brief Left margin */
int BookReaderPrefsMarginLeft(void);
/** @brief Right margin */
int BookReaderPrefsMarginRight(void);
/** @brief Top margin */
int BookReaderPrefsMarginTop(void);
/** @brief Bottom margin */
int BookReaderPrefsMarginBottom(void);
/** @brief Margins on all four edges */
void BookReaderPrefsMarginBox(int preset, int* left, int* right, int* top, int* bottom);

/** @brief true = whole bottom bar hidden (foot_msk==0) */
int BookReaderPrefsHideProgress(void);

/** @brief Body bottom bar display bitmap (see kBookReaderFooter*) */
int BookReaderPrefsFooterMask(void);
/** @brief Set bottom bar info bitmask */
void BookReaderPrefsSetFooterMask(int mask);
/** @brief Toggle a single bit; returns the latest mask */
int BookReaderPrefsToggleFooterBit(int bit);

/** @brief Reading anti-aliasing pref (off by default) */
int BookReaderPrefsAntialias(void);
/** @brief Set and save the reading anti-aliasing switch */
void BookReaderPrefsSetAntialias(int enabled);
/**
 * @brief Sync the EPD glyph AA waveform hint per body visibility and reading prefs
 */
void BookReaderPrefsSyncGlyphAa(int text_visible);

/** @brief Body underline: kBookReaderUnderlineOff / Solid / Dashed */
int BookReaderPrefsUnderlineMode(void);
/** @brief Set underline mode */
void BookReaderPrefsSetUnderlineMode(int mode);

/** @brief Bookshelf display: kBookReaderShelfViewCover / List */
int BookReaderPrefsShelfView(void);
/** @brief Set bookshelf view mode */
void BookReaderPrefsSetShelfView(int view);

/** @brief Body orientation mode, including auto and manual orientations */
int BookReaderPrefsOrient(void);
/** @brief Set body orientation */
void BookReaderPrefsSetOrient(int orient);

/** @brief 1 = show bookshelf/home progress badge; default 0 */
int BookReaderPrefsShowShelfProgress(void);
/** @brief Set whether to show the progress badge */
void BookReaderPrefsSetShowShelfProgress(int enabled);

#ifdef __cplusplus
}
#endif

/** @brief Get reading background: 0 white, 1 grid, 2 dots, 3 custom wallpaper. */
int BookReaderPrefsBackground();
/** @brief Set and persist the reading background mode. */
void BookReaderPrefsSetBackground(int mode);

// Page-turn mode keeps the saved value; default preserves the original behavior.
enum {
    kBookReaderPageTurnSlide = 0, // Swipe left/right
    kBookReaderPageTurnRipple = 1, // Ripple
    kBookReaderPageTurnWipe = 2, // Push-white along page-turn direction
};
int BookReaderPrefsPageTurn();
void BookReaderPrefsSetPageTurn(int mode);

enum {
    kBookReaderWritingHorizontal = 0, // Horizontal text
    kBookReaderWritingVertical = 1, // Vertical text
};
/** @brief Body horizontal or vertical text mode, independent of screen rotation */
int BookReaderPrefsWritingMode();
/** @brief Set and save the body layout mode */
void BookReaderPrefsSetWritingMode(int mode);

enum {
    kBookReaderTextLeftToRight = 0, // Left to right
    kBookReaderTextRightToLeft = 1, // Right to left
};
/** @brief Column direction for vertical text, default left to right */
int BookReaderPrefsTextDirection();
/** @brief Set and save the vertical column direction */
void BookReaderPrefsSetTextDirection(int direction);

/** @brief Get the in-page illustration switch, on by default. */
int BookReaderPrefsInlineImages();

/** @brief Set and save the in-page illustration switch. */
void BookReaderPrefsSetInlineImages(int value);

/** @brief Read the shake-to-turn switch, off by default. */
int BookReaderPrefsShakeTurn();
/** @brief Set and save the shake-to-turn switch. */
void BookReaderPrefsSetShakeTurn(int value);
/** @brief Read shake-to-turn sensitivity, levels 1-5, default 3; higher is more sensitive. */
int BookReaderPrefsShakeLevel();
/** @brief Set and save shake-to-turn sensitivity. */
void BookReaderPrefsSetShakeLevel(int value);
/** @brief Get auto page-turn interval in seconds, range 5-45 s; enabled state applies only to the current session. */
int BookReaderPrefsAutoTurnSeconds();
/** @brief Set and save the auto page-turn interval in seconds. */
void BookReaderPrefsSetAutoTurnSeconds(int seconds);

#include "reader/reader_types.h"

inline constexpr char kBookReaderDefaultFontFile[] = "misans_40_2.ef"; // Default reading bitmap font

enum class BookTextOption {
    ParaGap, // Paragraph spacing
    LetterGap, // Letter spacing
    LineGap, // Line spacing
    Margin, // Legacy unified margin, kept for config compatibility
    Indent, // First-line indent in characters
    UnderlineOffset, // Underline offset
    AaStrength, // Anti-aliasing strength
    MarginTop, // Top margin
    MarginBottom, // Bottom margin
    MarginLeft, // Left margin
    MarginRight, // Right margin
    Count, // Parameter count
};

/** @brief Read continuous layout params; negative paragraph spacing, line spacing and margins mean using the legacy level. */
int BookReaderPrefsTextValue(BookTextOption option);
/** @brief Update continuous layout params and submit an async save. */
bool BookReaderPrefsSetTextValue(BookTextOption option, int value);
/** @brief Get a layout param snapshot shared by pagination and drawing. */
reader::TextStyle BookReaderPrefsTextStyle();
/** @brief Restore reading settings without changing the current font and bookshelf prefs. */
void BookReaderPrefsResetReading();
