#pragma once

#include <atomic>
#include <ft2build.h>
#include FT_FREETYPE_H

/** @brief Open a FreeType font from SD; different sizes of the same source file share a bounded read cache. */
bool TtfOpenFace(FT_Library library, const char* path, FT_Face* face,
                 std::atomic<bool>* io_failed = nullptr, FT_Error* error = nullptr);
