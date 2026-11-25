#include "txt_chapter.h"

#include "text_encoding.h"

#include <cstring>

namespace reader {
namespace {

bool IsAsciiDigit(uint32_t cp) {
    return cp >= '0' && cp <= '9';
}

bool IsCnNumeral(uint32_t cp) {
    switch (cp) {
        case 0x96F6u:  // zero
        case 0x3007u:  // 〇
        case 0x25CBu:  // ○
        case 0x4E00u:  // one
        case 0x4E8Cu:  // two
        case 0x4E09u:  // three
        case 0x56DBu:  // four
        case 0x4E94u:  // five
        case 0x516Du:  // six
        case 0x4E03u:  // seven
        case 0x516Bu:  // eight
        case 0x4E5Du:  // nine
        case 0x5341u:  // ten
        case 0x767Eu:  // hundred
        case 0x5343u:  // thousand
        case 0x4E07u:  // ten thousand
        case 0x4E24u:  // two (liang)
            return true;
        default:
            return false;
    }
}

bool IsNumeral(uint32_t cp) {
    return IsAsciiDigit(cp) || IsCnNumeral(cp);
}

bool IsWs(uint32_t cp) {
    return cp == ' ' || cp == '\t' || cp == 0x3000u;  // Full-width space
}

// Consume a run of digits (Arabic or Chinese), at least 1; returns bytes consumed, 0 on failure.
size_t ConsumeNumerals(const uint8_t* data, size_t len, size_t i) {
    size_t start = i;
    size_t n_cp = 0;
    while (i < len) {
        uint32_t cp = 0;
        const size_t n = Utf8Next(data + i, len - i, &cp);
        if (n == 0 || !IsNumeral(cp)) {
            break;
        }
        i += n;
        ++n_cp;
        if (n_cp > 12) {
            return 0;
        }
    }
    return n_cp > 0 ? (i - start) : 0;
}

size_t SkipWs(const uint8_t* data, size_t len, size_t i) {
    while (i < len) {
        uint32_t cp = 0;
        const size_t n = Utf8Next(data + i, len - i, &cp);
        if (n == 0 || !IsWs(cp)) {
            break;
        }
        i += n;
    }
    return i;
}

bool IsChapterUnit(uint32_t cp) {
    // Chinese chapter units
    switch (cp) {
        case 0x7AE0u:  // zhang (chapter)
        case 0x56DEu:  // hui (chapter)
        case 0x8282u:  // jie (section)
        case 0x8BB2u:  // jiang (lecture)
        case 0x7BC7u:  // pian (part)
        case 0x8BDDu:  // hua (episode)
        case 0x96C6u:  // ji (episode)
            return true;
        default:
            return false;
    }
}

bool IsVolumeUnit(uint32_t cp) {
    return cp == 0x5377u /*juan (volume)*/ || cp == 0x90E8u /*bu (part)*/;
}

// ^di <ws>? <num> <ws>? <zhang|hui|...> ; returns prefix byte length on success, otherwise 0
size_t DiNUnitPrefixLen(const uint8_t* data, size_t len) {
    size_t i = 0;
    uint32_t cp = 0;
    size_t n = Utf8Next(data + i, len - i, &cp);
    if (n == 0 || cp != 0x7B2Cu) {  // di (ordinal prefix)
        return 0;
    }
    i += n;
    i = SkipWs(data, len, i);
    const size_t num_n = ConsumeNumerals(data, len, i);
    if (num_n == 0) {
        return 0;
    }
    i += num_n;
    i = SkipWs(data, len, i);
    n = Utf8Next(data + i, len - i, &cp);
    if (n == 0 || !(IsChapterUnit(cp) || IsVolumeUnit(cp))) {
        return 0;
    }
    return i + n;
}

// ^juan <ws>? <num> ; returns prefix byte length on success, otherwise 0
size_t JuanNPrefixLen(const uint8_t* data, size_t len) {
    size_t i = 0;
    uint32_t cp = 0;
    size_t n = Utf8Next(data + i, len - i, &cp);
    if (n == 0 || cp != 0x5377u) {  // juan (volume)
        return 0;
    }
    i += n;
    i = SkipWs(data, len, i);
    const size_t num_n = ConsumeNumerals(data, len, i);
    return num_n > 0 ? (i + num_n) : 0;
}

bool MatchJuanN(const uint8_t* data, size_t len) {
    return JuanNPrefixLen(data, len) > 0;
}

bool IsNameSep(uint32_t cp) {
    return IsWs(cp) || cp == ':' || cp == 0xFF1Au /*：*/ || cp == '-' || cp == 0x2014u ||
           cp == 0x2013u || cp == 0x3001u /*、*/ || cp == 0xFF0Cu /*，*/ || cp == ',';
}

uint8_t AsciiLower(uint8_t c) {
    return c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c;
}

size_t ConsumeRoman(const uint8_t* data, size_t len, size_t i) {
    const size_t start = i;
    for (int n = 0; n < 3 && i < len && AsciiLower(data[i]) == 'm'; ++n) ++i;
    static const char* kDigits[] = {"cdm", "xlc", "ivx"};
    for (const char* digit : kDigits) {
        if (i >= len) break;
        if (AsciiLower(data[i]) == digit[0] && i + 1 < len &&
            (AsciiLower(data[i + 1]) == digit[1] || AsciiLower(data[i + 1]) == digit[2])) {
            i += 2;
            continue;
        }
        if (AsciiLower(data[i]) == digit[1]) ++i;
        for (int n = 0; n < 3 && i < len && AsciiLower(data[i]) == digit[0]; ++n) ++i;
    }
    return i - start;
}

static size_t AsciiKeywordPrefixLen(const uint8_t* data, size_t len, const char* kw) {
    size_t i = 0;
    for (; kw[i] != '\0'; ++i) if (i >= len || AsciiLower(data[i]) != kw[i]) return 0;
    uint32_t cp = 0;
    if (i >= len || Utf8Next(data + i, len - i, &cp) == 0 || !IsWs(cp)) return 0;
    i = SkipWs(data, len, i);
    const size_t start = i;
    if (i < len && IsAsciiDigit(data[i])) {
        while (i < len && IsAsciiDigit(data[i])) ++i;
        if (i - start > 4) return 0;
    } else i += ConsumeRoman(data, len, i);
    if (i == start) return 0;
    if (i == len) return i;
    Utf8Next(data + i, len - i, &cp);
    if (cp == '.') return i + 1;
    return IsNameSep(cp) ? i : 0;
}

static size_t RomanHeadingPrefixLen(const uint8_t* data, size_t len) {
    const size_t count = ConsumeRoman(data, len, 0);
    if (!count || count >= len || data[count] != '.') return 0;
    for (size_t i = 0; i < count; ++i) if (data[i] < 'A' || data[i] > 'Z') return 0;
    if (count + 1 == len) return count + 1;
    return SkipWs(data, len, count + 1) == len ? count + 1 : 0;
}

static size_t EnglishHeadingPrefixLen(const uint8_t* data, size_t len) {
    static const char* kWords[] = {"chapter", "part", "volume", "book", "act", "section"};
    for (const char* word : kWords) {
        const size_t prefix = AsciiKeywordPrefixLen(data, len, word);
        if (prefix) return prefix;
    }
    return RomanHeadingPrefixLen(data, len);
}

// Prologue/wedge/extra... (whole-word prefix, may be followed by a short subtitle)
bool MatchSpecialHeading(const uint8_t* data, size_t len) {
    static const char* kWords[] = {
        "序章", "序言", "楔子", "引子", "引言", "前言", "绪论", "后记", "尾声", "终章",
        "番外篇", "番外", "外传", "附录", "导读", "内容简介", "跋", "序", nullptr};
    for (int w = 0; kWords[w] != nullptr; ++w) {
        const char* kw = kWords[w];
        size_t kb = 0;
        while (kw[kb] != '\0') {
            ++kb;
        }
        if (kb > len) {
            continue;
        }
        bool ok = true;
        for (size_t i = 0; i < kb; ++i) {
            if (data[i] != static_cast<uint8_t>(kw[i])) {
                ok = false;
                break;
            }
        }
        if (!ok) {
            continue;
        }
        if (kb == len) {
            return true;
        }
        uint32_t cp = 0;
        const size_t n = Utf8Next(data + kb, len - kb, &cp);
        if (n == 0) {
            return false;
        }
        // Followed by whitespace or a common separator
        if (IsWs(cp) || cp == ':' || cp == 0xFF1Au /*：*/ || cp == '-' || cp == 0x2014u ||
            cp == 0x2013u) {
            return true;
        }
        return false;
    }
    return false;
}

bool IsQuantityPrefix(const uint8_t* data, size_t len) {
    static const char* kChineseUnits[] = {
        "年", "月", "日", "岁", "个", "元", "秒", "分钟", "小时", "米", "厘米", "毫米",
        "公里", "公斤", "千克", "毫升", "升", "摄氏度"};
    for (const char* unit : kChineseUnits) {
        const size_t n = std::strlen(unit);
        if (len >= n && std::memcmp(data, unit, n) == 0) return true;
    }
    static const char* kAsciiUnits[] = {
        "kb", "mb", "gb", "tb", "kib", "mib", "gib", "hz", "khz", "mhz", "ghz",
        "v", "mv", "a", "ma", "mah", "w", "kw", "mm", "cm", "km", "kg", "ml"};
    for (const char* unit : kAsciiUnits) {
        size_t n = 0;
        while (unit[n] != '\0' && n < len && AsciiLower(data[n]) == unit[n]) ++n;
        if (unit[n] == '\0' &&
            (n == len || AsciiLower(data[n]) < 'a' || AsciiLower(data[n]) > 'z')) return true;
    }
    return false;
}

bool MatchNumericShort(const uint8_t* data, size_t len) {
    size_t i = 0;
    while (i < len && IsAsciiDigit(data[i])) ++i;
    if (i == 0 || i > 4) return false;
    if (i == len) return true;
    i = SkipWs(data, len, i);
    if (i == len || IsQuantityPrefix(data + i, len - i)) return false;
    uint32_t cp = 0;
    Utf8Next(data + i, len - i, &cp);
    if (cp == '(' || cp == 0xFF08u) {
        // Accept chapter titles that use only a number plus a parenthesized note; parenthesized number lists are rejected.
        const size_t n = Utf8Next(data + i, len - i, &cp);
        uint32_t first = 0, last = 0;
        if (i + n >= len) return false;
        Utf8Next(data + i + n, len - i - n, &first);
        size_t j = i;
        while (j < len) j += Utf8Next(data + j, len - j, &last);
        return !IsAsciiDigit(first) && (last == ')' || last == 0xFF09u);
    }
    // Numeric chapter titles must be followed by text; dates, times, decimals, list punctuation and percentages do not match.
    return (cp >= 'A' && cp <= 'Z') || (cp >= 'a' && cp <= 'z') ||
           (cp >= 0x3400u && cp <= 0x9FFFu) || (cp >= 0x20000u && cp <= 0x323AFu);
}

// View after stripping common leading/trailing wrapper characters (original string unchanged, only the pointer range is adjusted)
void StripWrap(const uint8_t*& data, size_t& len) {
    auto peel = [&](uint32_t open_cp, uint32_t close_cp) {
        if (len < 2) {
            return;
        }
        uint32_t a = 0, b = 0;
        const size_t na = Utf8Next(data, len, &a);
        if (na == 0 || a != open_cp) {
            return;
        }
        // Find the last code point
        size_t i = 0;
        size_t last = 0;
        size_t last_n = 0;
        while (i < len) {
            uint32_t cp = 0;
            const size_t n = Utf8Next(data + i, len - i, &cp);
            if (n == 0) {
                break;
            }
            last = i;
            last_n = n;
            b = cp;
            i += n;
        }
        if (b != close_cp || last_n == 0) {
            return;
        }
        data += na;
        len = last - na;
    };
    peel(0x3010u, 0x3011u);  // 【】
    peel(0x300Cu, 0x300Du);  // 「」
    peel(0x300Eu, 0x300Fu);  // 『』
    peel('(', ')');
    peel(0xFF08u, 0xFF09u);  // （）
}

}  // namespace

bool IsTxtChapterTitleLine(const char* utf8, size_t len) {
    if (utf8 == nullptr || len < 1 || len > kMaxTxtChapterTitleBytes) {
        return false;
    }
    const uint8_t* data = reinterpret_cast<const uint8_t*>(utf8);
    size_t n = len;
    StripWrap(data, n);
    if (n < 1) {
        return false;
    }
    size_t chars = 0;
    unsigned parentheses = 0;
    bool prose_punctuation = false;
    uint32_t previous = 0;
    for (size_t i = 0; i < n;) {
        uint32_t cp = 0;
        i += Utf8Next(data + i, n - i, &cp);
        if (++chars > kMaxTxtChapterTitleChars) return false;
        if (cp == '(' || cp == 0xFF08u) {
            ++parentheses;
        } else if ((cp == ')' || cp == 0xFF09u) && parentheses > 0) {
            --parentheses;
        } else if (parentheses == 0) {
            // Author notes are allowed inside parentheses; sentence-final punctuation and semicolons outside parentheses are treated as body-text features.
            if (cp == 0x3002u || cp == ';' || cp == 0xFF1Bu) prose_punctuation = true;
            if (cp == '.' && i == n &&
                ((previous >= 'A' && previous <= 'Z') || (previous >= 'a' && previous <= 'z'))) {
                prose_punctuation = true;
            }
        }
        previous = cp;
    }

    // Explicit ordinals allow title punctuation and HTML entities; grammatical elements directly after the ordinal are treated as body-text references.
    const size_t ordinal = DiNUnitPrefixLen(data, n);
    if (ordinal > 0) {
        uint32_t next = 0;
        Utf8Next(data + ordinal, n - ordinal, &next);
        if (prose_punctuation && (next == ',' || next == 0xFF0Cu)) return false;
        if (prose_punctuation) {
            static const char* kReferences[] = {"的", "中", "内", "里", "讲述", "介绍", "说明", "已经", "分内容"};
            for (const char* word : kReferences) {
                const size_t bytes = std::strlen(word);
                if (n - ordinal >= bytes && std::memcmp(data + ordinal, word, bytes) == 0) return false;
            }
        }
        return true;
    }
    if (MatchJuanN(data, n)) return true;
    if (EnglishHeadingPrefixLen(data, n)) return true;
    if (prose_punctuation) return false;
    if (MatchSpecialHeading(data, n)) {
        return true;
    }
    // Short numeric chapter title (e.g. "1 Qinghe Palace, Part 1")
    if (MatchNumericShort(data, n)) {
        return true;
    }
    return false;
}

bool SplitChapterHeading(const std::string& title, std::string& ordinal, std::string& name) {
    ordinal.clear();
    name.clear();
    if (title.empty()) {
        return false;
    }
    const uint8_t* data = reinterpret_cast<const uint8_t*>(title.data());
    size_t n = title.size();
    StripWrap(data, n);
    if (n < 1) {
        return false;
    }
    size_t prefix = DiNUnitPrefixLen(data, n);
    if (prefix == 0) {
        prefix = JuanNPrefixLen(data, n);
    }
    if (prefix == 0) prefix = EnglishHeadingPrefixLen(data, n);
    if (prefix == 0) return false;
    ordinal.assign(reinterpret_cast<const char*>(data), prefix);
    size_t i = prefix;
    while (i < n) {
        uint32_t cp = 0;
        const size_t cn = Utf8Next(data + i, n - i, &cp);
        if (cn == 0 || !IsNameSep(cp)) {
            break;
        }
        i += cn;
    }
    if (i < n) {
        name.assign(reinterpret_cast<const char*>(data + i), n - i);
        while (!name.empty() &&
               (name.back() == ' ' || name.back() == '\t' || name.back() == '\r')) {
            name.pop_back();
        }
    }
    return true;
}

std::string FormatChapterHeadingDisplay(const std::string& title) {
    std::string ordinal;
    std::string name;
    if (!SplitChapterHeading(title, ordinal, name)) {
        return title;
    }
    if (name.empty()) {
        return ordinal;
    }
    return ordinal + "\n" + name;
}

static std::string HeadingKey(const std::string& text) {
    std::string key;
    for (unsigned char c : text) {
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            if (!key.empty() && key.back() != ' ') key += ' ';
        } else key += static_cast<char>(AsciiLower(c));
    }
    while (!key.empty() && (key.back() == ' ' || key.back() == '.')) key.pop_back();
    return key;
}

static bool EnglishSubtitle(const std::string& text) {
    size_t letters = 0, characters = 0;
    bool capitals = true, title_case = true;
    const auto* bytes = reinterpret_cast<const uint8_t*>(text.data());
    for (size_t i = 0; i < text.size();) {
        uint32_t cp = 0; i += Utf8Next(bytes + i, text.size() - i, &cp);
        if (++characters > kMaxTxtChapterTitleChars) return false;
        if (cp == ';' || cp == 0x3002 || cp == 0xFF1B) return false;
    }
    for (size_t i = 0; i < text.size();) {
        if (!((text[i] >= 'A' && text[i] <= 'Z') || (text[i] >= 'a' && text[i] <= 'z'))) { ++i; continue; }
        const size_t start = i;
        while (i < text.size() && ((text[i] >= 'A' && text[i] <= 'Z') || (text[i] >= 'a' && text[i] <= 'z'))) {
            capitals = capitals && !(text[i] >= 'a' && text[i] <= 'z'); ++letters; ++i;
        }
        if (text[start] >= 'a' && text[start] <= 'z') {
            const std::string word = text.substr(start, i - start);
            static const char* kSmallWords[] = {"a", "an", "the", "of", "to", "in", "and", "for", "with", "on"};
            bool small = false;
            for (const char* allowed : kSmallWords) if (word == allowed) small = true;
            title_case = title_case && small;
        }
    }
    return letters >= 2 && (capitals || title_case);
}

bool TxtChapterDetector::MayStart(uint32_t cp) const {
    if (collecting_ || subtitle_pending_) return true;
    if (cp < 128) {
        const uint8_t first = AsciiLower(static_cast<uint8_t>(cp));
        if ((first >= '0' && first <= '9') || std::strchr("cpvbasixldm", first) || first == '(') return true;
        for (const auto& hint : contents_) if (!hint.empty() && hint.front() == first) return true;
        return false;
    }
    static const uint32_t kStarts[] = {0x7B2C,0x5377,0x5E8F,0x6954,0x5F15,0x524D,0x7EEA,0x540E,0x5C3E,0x7EC8,0x756A,0x5916,0x9644,0x5BFC,0x5185,0x8DCB,0x3010,0x300C,0x300E,0xFF08};
    for (uint32_t start : kStarts) if (cp == start) return true;
    return false;
}

void TxtChapterDetector::BlankLine() {
    blank_before_ = true; subtitle_pending_ = false;
    if (collecting_ && ++blank_count_ >= 2) collecting_ = false;
}

TxtHeadingKind TxtChapterDetector::Classify(const std::string& text, bool indented, uint32_t source_offset, bool complete) {
    const bool subtitle = subtitle_pending_, blank_before = blank_before_;
    subtitle_pending_ = false; blank_before_ = false; blank_count_ = 0;
    if (!complete || text.empty() || text.size() > kMaxTxtChapterTitleBytes) { collecting_ = false; return TxtHeadingKind::kNone; }
    size_t characters = 0;
    const auto* utf8 = reinterpret_cast<const uint8_t*>(text.data());
    for (size_t i = 0; i < text.size();) {
        i += Utf8Next(utf8 + i, text.size() - i, nullptr);
        if (++characters > kMaxTxtChapterTitleChars) { collecting_ = false; return TxtHeadingKind::kNone; }
    }
    const std::string key = HeadingKey(text);
    if (source_offset < 64 * 1024 && (key == "contents" || key == "table of contents")) { collecting_ = true; return TxtHeadingKind::kNone; }
    if (collecting_) {
        std::string hint = text;
        size_t end = hint.size(); while (end && hint[end - 1] == ' ') --end;
        size_t number = end; while (number && hint[number - 1] >= '0' && hint[number - 1] <= '9') --number;
        if (number < end && number && (hint[number - 1] == ' ' || hint[number - 1] == '\t' || hint[number - 1] == '.')) hint.resize(number);
        else if (!EnglishHeadingPrefixLen(reinterpret_cast<const uint8_t*>(hint.data()), hint.size())) return TxtHeadingKind::kNone;
        hint = HeadingKey(hint);
        if (!hint.empty() && contents_.size() < 128) {
            bool duplicate = false; for (const auto& old : contents_) duplicate = duplicate || old == hint;
            if (!duplicate) contents_.push_back(std::move(hint));
        }
        return TxtHeadingKind::kNone;
    }
    const auto* data = reinterpret_cast<const uint8_t*>(text.data());
    const size_t english = EnglishHeadingPrefixLen(data, text.size());
    if ((!indented || english) && IsTxtChapterTitleLine(text) &&
        (!RomanHeadingPrefixLen(data, text.size()) || blank_before)) {
        subtitle_pending_ = english && SkipWs(data, text.size(), english) == text.size();
        return TxtHeadingKind::kChapter;
    }
    if (subtitle && EnglishSubtitle(text)) return TxtHeadingKind::kSubtitle;
    for (const auto& hint : contents_) if (key == hint) return TxtHeadingKind::kChapter;
    return TxtHeadingKind::kNone;
}

}  // namespace reader
