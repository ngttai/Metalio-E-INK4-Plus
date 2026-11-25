#pragma once

#include <string>

namespace sd_data {
/** @brief Build the book auxiliary data path; existing data keeps its location, otherwise the new directory is used. */
std::string BookPath(const char* book, const char* suffix);
/** @brief Build the wallpaper name metadata path; existing data keeps its location, otherwise the new directory is used. */
std::string WallpaperMetaPath(const char* wallpaper);
/** @brief Create an exclusive work file path for the reader app. */
std::string BookWorkPath(const char* kind, unsigned id);
/** @brief After mount, create missing directories, clean pagination work files and restore wallpaper save backups; does not scan the library. */
void Prepare();
/** @brief Clean temp files with the given prefix and eight hex digits; returns false on failure, retryable.
 * @note Caller must exclude active files with the same prefix.
 */
bool CleanWorkFiles(const char* root, const char* prefix);
/** @brief Delete book auxiliary data by known paths; does not delete the content or walk the book directory.
 * @note Old work files with unknown session numbers are not searched on single book deletion; they are cleaned when the owning directory is deleted.
 */
bool DeleteBookData(const char* book);
/** @brief Delete wallpaper name info and its old-location copy; does not delete the image. */
bool DeleteWallpaperData(const char* wallpaper);
/** @brief Sync auxiliary data path mapping after a file or directory move succeeds. */
bool Relocate(const char* from, const char* to);
}
