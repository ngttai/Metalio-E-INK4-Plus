#pragma once

#include <cstddef>
#include <cstdint>
#include <algorithm>
#include <string_view>

namespace reader {

static inline bool ReaderEnglishLetter(uint32_t cp) {
    return (cp >= 'a' && cp <= 'z') || (cp >= 'A' && cp <= 'Z');
}

struct ReaderEnglishBreak {
    size_t prefix = 0; // Source bytes kept in the current line, excluding the display hyphen
    bool move_word = false; // Current line already has content; move the whole word to the next line
    bool hyphen = false; // Append a display hyphen at the word break
};

// ponytail: split words by remaining letter count without a syllable dictionary; words longer than a full line may be segmented.
template <typename GlyphWidth>
static ReaderEnglishBreak ReaderPlanEnglishBreak(std::string_view word, int available,
                                                size_t source_capacity, bool empty_line,
                                                const GlyphWidth& glyph_width) {
    const int hyphen_width = glyph_width('-');
    size_t prefix = 0, prefix_letters = 0, letters = 0, plain_prefix = 0;
    int width = 0;
    for (size_t i = 0; i < word.size(); ++i) {
        width += glyph_width(static_cast<unsigned char>(word[i]));
        if (ReaderEnglishLetter(static_cast<unsigned char>(word[i]))) ++letters;
        if (width <= available && i + 1 <= source_capacity) plain_prefix = i + 1;
        if (width + hyphen_width <= available && i + 2 <= source_capacity &&
            ReaderEnglishLetter(static_cast<unsigned char>(word[i])) &&
            i + 1 < word.size() && ReaderEnglishLetter(static_cast<unsigned char>(word[i + 1]))) {
            prefix = i + 1;
            prefix_letters = letters;
        }
    }
    if (plain_prefix == word.size()) return {word.size(), false, false};
    if (!empty_line && (prefix == 0 || letters - prefix_letters > 5)) return {0, true, false};
    if (prefix != 0) return {prefix, false, true};
    return {std::max<size_t>(1, plain_prefix), false, false};
}

inline int VerticalAdvance(uint32_t cp, int cell, int glyph_advance = 0) {
    switch (cp) {
        case ',': case '.': case 0xFF0C: case 0x3001: case 0x3002:
            return (cell + 1) / 2;
        case ' ': case '\t': case 0xA0:
            return glyph_advance > 0 ? glyph_advance : (cell + 1) / 2;
        default: return cell;
    }
}

inline bool VerticalOpening(uint32_t cp) {
    switch (cp) {
        case '(': case '[': case '{': case 0xFF08: case 0xFF3B: case 0xFF5B:
        case 0x2018: case 0x201C: case 0x3008: case 0x300A: case 0x300C:
        case 0x300E: case 0x3010: case 0x3014: case 0x3016: case 0x3018:
        case 0x301A: case 0xFE41: case 0xFE43:
            return true;
        default: return false;
    }
}

inline bool VerticalClosing(uint32_t cp) {
    switch (cp) {
        case ',': case '.': case ':': case ';': case '!': case '?':
        case ')': case ']': case '}': case 0xFF09: case 0xFF3D: case 0xFF5D:
        case 0xFF0C: case 0x3001: case 0x3002: case 0xFF1A: case 0xFF1B:
        case 0xFF01: case 0xFF1F: case 0x2019: case 0x201D: case 0x3009:
        case 0x300B: case 0x300D: case 0x300F: case 0x3011: case 0x3015:
        case 0x3017: case 0x3019: case 0x301B: case 0xFE42: case 0xFE44:
            return true;
        default: return false;
    }
}

inline bool VerticalCanBreak(uint32_t before, uint32_t after) {
    return !VerticalOpening(before) && !VerticalClosing(after) &&
        !(before == after && (before == 0x2014 || before == 0x2026));
}

// Accumulate tightening capacity per actual whitespace gap, keeping 1px clearance and 1px margin for title bolding.
struct TextSpacingState {
    int capacity = 0; // Total pixels the current line can safely tighten
    int tail_blank = 0; // Trailing whitespace reclaimable when the last character is small punctuation
    int advance = 0; // Accumulated advance from the previous inked glyph to the current character
    int right = 0; // Right edge of the previous inked glyph, excluding the edge pixel
    int gaps = 0; // Number of gaps after the previous inked glyph
    int slots = 0; // Number of gaps usable for justification
    bool ink = false; // A non-empty glyph has been seen
    bool seen = false; // A character has been seen
    bool known = true; // All glyph bounds of the current line are known

    void Observe(int glyph_advance, int offset, int box_width, bool glyph_known,
                 int gap_limit, bool expand, int trailing_blank = 0) {
        tail_blank = glyph_known ? trailing_blank : 0;
        if (seen && expand) ++slots;
        seen = true;
        known = known && glyph_known;
        if (!known) capacity = 0;
        if (box_width > 0) {
            if (ink && known) {
                capacity += std::min(std::max(0, advance + offset - right - 2), gap_limit * gaps);
            }
            ink = true;
            right = offset + box_width;
            advance = glyph_advance;
            gaps = 1;
        } else if (ink) {
            advance += glyph_advance;
            ++gaps;
        }
    }
};

inline bool CanFitTrailingPunctuation(uint32_t cp, int width, int available,
                                      const TextSpacingState& spacing) {
    return (VerticalClosing(cp) || cp == 0x2014 || cp == 0x2026) &&
        width > available && width - available <= spacing.capacity + spacing.tail_blank;
}

// Record only the last valid break point; source offset and UTF-8 length are stored separately for GBK TXT compatibility.
// ponytail: when an unbreakable character exceeds the line or column capacity, wrap at capacity to avoid overflow or endless backtracking.
struct VerticalBreakState {
    size_t glyphs = 0; // Code points in the current line or column, excluding the paragraph indent
    uint32_t previous = 0; // Previous code point; zero means start of line or column
    uint32_t offset = 0; // Source offset of the valid break point
    size_t text_size = 0; // UTF-8 bytes before the valid break point
    bool valid = false; // The current line or column has a valid break point

    void Observe(uint32_t cp, uint32_t source_offset, size_t bytes, bool english_words = false) {
        if (previous && VerticalCanBreak(previous, cp) &&
            !(english_words && ((ReaderEnglishLetter(previous) && (ReaderEnglishLetter(cp) || cp == '\'')) ||
                (previous == '\'' && ReaderEnglishLetter(cp))))) {
            offset = source_offset;
            text_size = bytes;
            valid = true;
        }
        previous = cp;
        ++glyphs;
    }
};

inline uint32_t VerticalGlyph(uint32_t cp) {
    switch (cp) {
        case 0x201C: return 0x300E;
        case 0x201D: return 0x300F;
        case 0x2018: return 0x300C;
        case 0x2019: return 0x300D;
        default: return cp;
    }
}

inline bool VerticalRotate(uint32_t cp) {
    switch (cp) {
        case '(': case ')': case '[': case ']': case '{': case '}':
        case 0xFF08: case 0xFF09: case 0xFF3B: case 0xFF3D: case 0xFF5B: case 0xFF5D:
        case 0x3008: case 0x3009: case 0x300A: case 0x300B: case 0x300C: case 0x300D:
        case 0x300E: case 0x300F: case 0x3010: case 0x3011: case 0x3014: case 0x3015:
        case 0x3016: case 0x3017: case 0x3018: case 0x3019: case 0x301A: case 0x301B:
        case 0x2014: case 0x2026: return true;
        default: return false;
    }
}

} // namespace reader
