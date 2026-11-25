#pragma once
#include <string>
#ifndef EBOOK_EMULATOR
#include "sd_data_layout.h"
#endif

namespace reader {
/** @brief Build the reading auxiliary data path; the simulator keeps the host-side sidecar file layout. */
static inline std::string BookStoragePath(const char* book, const char* suffix) {
    #ifdef EBOOK_EMULATOR
    return book ? std::string(book) + suffix : std::string{};
    #else
    return sd_data::BookPath(book, suffix);
    #endif
}
/** @brief Build the pagination work path; on device stored centrally in the reader app's temp directory. */
static inline std::string BookStorageWorkPath(const std::string& book, const char* kind, unsigned id) {
    #ifdef EBOOK_EMULATOR
    return book + "." + kind + "-" + std::to_string(id) + ".tmp";
    #else
    (void)book;
    return sd_data::BookWorkPath(kind, id);
    #endif
}
}
