#pragma once
#include "book_session.h"

namespace reader {
namespace book_progress_cache {
/** @brief Query the on-demand progress cache; a miss does not access SD */
bool TryGet(const char* book_abs_path, BookSession::ProgressPeek& out);
/** @brief Update a single book's cache; keeps at most 64 books, evicting old entries when exceeded */
void Upsert(const char* book_abs_path, const BookSession::ProgressPeek& peek);
/** @brief Delete a single book's cache */
void Erase(const char* book_abs_path);
}
}
