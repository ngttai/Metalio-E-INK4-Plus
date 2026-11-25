#pragma once

#include <cstdint>
#include <string>

namespace reader {

struct TocEntry {
    std::string title; // Chapter title, keeping the source text
    uint16_t depth = 0; // Native TOC level; zero by default for TXT and old EBOOK
    uint32_t first_line = 0; // TXT display line index
    uint32_t first_byte_off = 0; // TXT source file byte anchor
    int first_page = 0; // Bound page number
};

} // namespace reader
