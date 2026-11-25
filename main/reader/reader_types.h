#pragma once

#include <cstdint>
#include <algorithm>
#include <string>
#include <functional>
#include "book_read_error.h"
#include <vector>

#include "lvgl.h"

namespace reader {

enum class BookFormat : uint8_t {
    kUnknown = 0,
    kTxt,
    kEpub,
    kEbook,
};

enum class ContentKind : uint8_t {
    kText = 0,
    kImage,
};

struct BookInfo {
    std::string path;       // Absolute path, e.g. /sdcard/metalio/e-ink/books/foo.epub
    std::string title;      // Display name (file name or OPF title)
    std::string author;
    BookFormat format = BookFormat::kUnknown;
    size_t file_size = 0;
    int64_t mtime = 0;      // File modification time (seconds); library list sorts newest first
};

// A piece of content in a chapter/body: plain text or image (path inside EPUB / external file path)
struct ContentBlock {
    ContentKind kind = ContentKind::kText;
    std::string text;       // kText
    std::string image_href; // kImage: path relative to the EPUB root or absolute file path
    int image_width = 0, image_height = 0; // kImage: known source image size, 0 if unknown
    bool chapter_title = false; // Chapter title paragraph: bold and centered after pagination; may contain "Chapter N" then a line break and the chapter name
    bool continuation = false; // Subsequent fragment of the same body paragraph
    bool continues = false; // The same body paragraph continues after this fragment
};

using ContentBlockSink = std::function<bool(ContentBlock&&)>; // Consume body text synchronously; return false to stop reading

// One drawing unit on a page
struct PageItem {
    uint32_t source_block = UINT32_MAX;
    uint32_t source_begin = 0, source_end = 0;
    ContentKind kind = ContentKind::kText;
    std::string text;
    std::string image_href;
    lv_coord_t image_w = 0;
    lv_coord_t image_h = 0;
    // First line of a paragraph: renderer pads left by two glyph widths (independent of source spaces/U+3000 glyphs)
    bool para_indent = false;
    // Add spacing before the paragraph (first line, including non-indented chapter titles); renderer inserts a vertical spacer when not at page top
    bool para_gap_before = false;
    // Chapter title line: bold and centered; "Chapter N" and the chapter name may be split into lines; misdetection does not drop text
    bool chapter_title = false;
    bool justify = false; // Wrapped body continuation line or column, justified; paragraph ends and chapter titles are not stretched
    bool hyphenated = false; // Line ends with a hyphen added by layout, not part of the source text
    bool centered = false; // Center the body placeholder text without chapter title style
};

struct Page {
    std::vector<PageItem> items;
};

struct TextStyle {
    bool inline_images = true; // Show images inside the book; when off, show image placeholder text at the source position
    int line_gap = -1; // Preferred inter-line gap in pixels; negative keeps relative line spacing
    int letter_gap = 0; // Extra advance per glyph in pixels
    int indent_chars = 2; // First-line indent in characters
    int underline_offset = 0; // Pixel offset of the decoration line relative to its default position
    int aa_strength = 1; // Anti-aliasing strength: 0 weak, 1 medium, 2 strong
};

// Reader layout defaults (match the BookReaderPrefs standard tier; injected via BookSession::SetLineSpacing)
constexpr int kReaderLineSpacingPercentDefault = 10; // Standard line density, computed from the font line box ratio
constexpr lv_coord_t kReaderParaGapDefault = 56; // Default paragraph spacing added beyond line spacing for normal paragraphs, in pixels
constexpr lv_coord_t kReaderChapterTitleAfterGap = 10; // Extra spacing between a chapter title and the following text
constexpr int kReaderUnderlineGap = 2; // Clearance in pixels between glyphs and the horizontal underline or vertical decoration line
constexpr int kReaderUnderlineThickness = 2; // Line width in pixels of the horizontal underline

inline int ReaderGlyphInkBottom(const lv_font_t* font, const lv_font_glyph_dsc_t& glyph) {
    return static_cast<int>(font->line_height) - static_cast<int>(font->base_line) - glyph.ofs_y - 1;
}

inline int ReaderUnderlineTop(int ink_bottom) {
    return ink_bottom + kReaderUnderlineGap + 1;
}

struct TextLineLayout {
    lv_coord_t extent = 0; // Length of the full reader viewport along the line-wrapping direction
    lv_coord_t line_height = 0; // Glyph line box including the underline
    int count = 0; // Maximum number of lines or columns in one viewport
    lv_coord_t CellHeight(int row) const {
        if (count <= 0 || row < 0 || row >= count) return 0;
        return static_cast<lv_coord_t>((static_cast<int64_t>(row + 1) * extent) / count -
            (static_cast<int64_t>(row) * extent) / count);
    }
    lv_coord_t TextOffset(int row) const { return std::max<lv_coord_t>(0, (CellHeight(row) - line_height) / 2); }
};

/** @brief Build a line layout that distributes leftover space evenly from the font line box, relative density and full viewport. */
inline TextLineLayout MakeTextLineLayout(const lv_font_t* font, lv_coord_t extent,
                                         int spacing_percent, bool vertical = false, int line_gap = -1) {
    TextLineLayout layout;
    layout.extent = std::max<lv_coord_t>(0, extent);
    const int line_h = font && font->line_height > 0 ? font->line_height : 24;
    // Always reserve decoration space in the line so toggling the underline does not change text position or pagination.
    // Vertical text additionally reserves 1px line width plus 1px for the title's rightward bolding.
    const int frame = line_h + (vertical ? kReaderUnderlineGap + 2 : kReaderUnderlineGap + kReaderUnderlineThickness);
    layout.line_height = static_cast<lv_coord_t>(frame);
    const int gap = line_gap >= 0 ? line_gap : static_cast<int>(
        (static_cast<int64_t>(line_h) * std::max(0, spacing_percent) + 50) / 100);
    const int desired = std::max(frame, line_h + gap);
    if (layout.extent >= frame) layout.count = std::max(1, static_cast<int>(layout.extent) / std::max(1, desired));
    return layout;
}

/** @brief Paragraph spacing added beyond normal line spacing; chapter titles add the after-chapter spacing. */
inline lv_coord_t ReaderParagraphGap(lv_coord_t para_gap, bool previous_title) {
    return static_cast<lv_coord_t>(std::max<lv_coord_t>(0, para_gap) +
        (previous_title ? kReaderChapterTitleAfterGap : 0));
}

enum class ImageDecodeError : uint8_t {
    kNone = 0, // Decode succeeded
    kInvalidData = 1, // Data corrupted or incomplete
    kUnsupported = 2, // Format, encoding or size not supported
    kNoMemory = 3, // Memory allocation failed or decode budget exceeded
    kFileIo = 4, // File open or read failed
    kCancelled = 5, // Cancelled by caller
    kInvalidArgument = 6, // Invalid decode parameters
    kFailed = 7, // Decoder failure without a specific category
};

// Decoded cover/image (L8, suitable for I1 e-ink)
struct RasterImage {
    lv_image_dsc_t dsc{};
    std::vector<uint8_t> pixels;  // Owns the pixels; dsc.data points here
    uint16_t width = 0;
    uint16_t height = 0;

    bool empty() const { return pixels.empty() || width == 0 || height == 0; }

    void Reset() {
        pixels.clear();
        width = 0;
        height = 0;
        dsc = {};
    }

    void BindDsc() {
        dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
        dsc.header.cf = LV_COLOR_FORMAT_L8;
        dsc.header.flags = 0;
        dsc.header.w = width;
        dsc.header.h = height;
        dsc.header.stride = width;
        dsc.data_size = pixels.size();
        dsc.data = pixels.data();
    }
};

inline const char* FormatLabel(BookFormat f) {
    switch (f) {
        case BookFormat::kTxt:
            return "TXT";
        case BookFormat::kEpub:
            return "EPUB";
        case BookFormat::kEbook:
            return "EBOOK";
        default:
            return "?";
    }
}

}  // namespace reader
