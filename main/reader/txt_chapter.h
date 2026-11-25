#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "book_toc.h"

namespace reader {

constexpr size_t kMaxTxtChapterTitleChars = 60; // Maximum number of characters in a chapter title
constexpr size_t kMaxTxtChapterTitleBytes = kMaxTxtChapterTitleChars * 4; // UTF-8 worst-case byte count

/**
 * @brief Determine whether a trimmed Chinese/English UTF-8 single line is a chapter title, at most 60 characters
 * @note Supports Chinese ordinals, special chapter names, English ordinals and number-led titles; the device uses hand-written matching.
 */
bool IsTxtChapterTitleLine(const char* utf8, size_t len);

/** @brief Determine whether a UTF-8 string is a chapter title */
inline bool IsTxtChapterTitleLine(const std::string& s) {
    return IsTxtChapterTitleLine(s.data(), s.size());
}

/**
 * @brief Split a Chinese/English chapter ordinal from the following chapter name; Roman numerals supported
 * @param title Original flush-left chapter title
 * @param ordinal Output ordinal line (e.g. "Chapter 18")
 * @param name Output chapter name, may be empty (empty means no second line is shown)
 * @return Whether an ordinal prefix was recognized
 */
bool SplitChapterHeading(const std::string& title, std::string& ordinal, std::string& name);

/**
 * @brief Body display: ordinal on its own line, followed on the next line by the chapter name if any; unchanged if it cannot be split
 */
std::string FormatChapterHeadingDisplay(const std::string& title);

enum class TxtHeadingKind {
    kNone, // Normal body text
    kChapter, // Chapter start title
    kSubtitle, // Subtitle directly following a chapter start title
};

/** @brief Bounded recognition of English indented titles, subtitles and part names declared in Contents. */
class TxtChapterDetector {
public:
    /** @brief Determine whether the current paragraph start needs bounded title detection. */
    bool MayStart(uint32_t cp) const;
    /** @brief Consume one complete logical line; lines exceeding the budget are treated as body text. */
    TxtHeadingKind Classify(const std::string& text, bool indented, uint32_t source_offset, bool complete = true);
    /** @brief Record a blank line, ending subtitle association or the contents list. */
    void BlankLine();
private:
    std::vector<std::string> contents_; // Up to 128 part names provided by the book's Contents
    bool collecting_ = false, subtitle_pending_ = false, blank_before_ = true; // Bounded cross-line state
    unsigned blank_count_ = 0; // Number of consecutive blank lines after the contents list
};

}  // namespace reader
