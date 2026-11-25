#pragma once

#include "reader_types.h"
#include "sd_paths.h"

#include <cstdint>
#include <string>
#include <vector>

namespace reader {

constexpr const char* kDefaultBooksDir = SD_PATH_BOOKS;

/** @brief Invalidate the directory page after file transfer or deletion, without triggering a scan */
void InvalidateBookLibraryCache();
/** @brief Return the content change generation of the books directory */
uint32_t BookLibraryRevision();

BookFormat DetectFormatByPath(const char* path);

// Use the file name without extension from the path as the default title.
std::string TitleFromPath(const char* path);

/** Bookshelf list mode: single-level directory entry (folder or recognized book). */
struct BookDirEntry {
    enum class Kind : uint8_t { kFolder = 0, kBook };
    Kind kind = Kind::kFolder;
    std::string name;  // Display name: directory name for folders; file name with extension for books
    std::string path;  // Absolute path
    BookInfo book;     // Valid when kind==kBook
};

}  // namespace reader
