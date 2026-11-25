#pragma once

#include "download_gate.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <memory>

namespace reader {

enum class HttpCacheApp { Transfer, Books, Wallpaper }; // App owning the temp file

using HttpDownloadCancelledFn = bool (*)(void* user);

/** @brief Shared HTTP disk cache; the file is deleted when the last reference is released */
struct HttpTempFile {
    std::string path; // Exclusive path of this cache
    ~HttpTempFile();
    HttpTempFile() = default;
    HttpTempFile(const HttpTempFile&) = delete;
    HttpTempFile& operator=(const HttpTempFile&) = delete;
};

/** @brief Download in chunks to a temp cache, without keeping the full response in memory */
std::shared_ptr<HttpTempFile> DownloadHttpToCache(const char* url, std::string& err_out,
    DownloadGate* gate = nullptr, HttpDownloadCancelledFn cancelled = nullptr, void* context = nullptr,
    HttpCacheApp app = HttpCacheApp::Transfer);

using HttpDownloadProgressFn = void (*)(int percent, void* user);

/**
 * @brief HTTP download to disk (write to SD while receiving; large PSRAM buffer)
 * @param expected_sha256 Empty or nullptr skips the comparison; a hash mismatch only warns and does not block saving
 * @param expected_total Pushed length, used only for progress and mismatch warnings; HTTP Content-Length is used for length validation and preferred for progress
 */
bool DownloadHttpToFile(const char* url, const char* tmp_path, const char* expected_sha256,
                        uint64_t expected_total,
                        HttpDownloadProgressFn on_progress, void* progress_user,
                        std::string& err_out, DownloadGate* gate,
                        HttpDownloadCancelledFn cancelled = nullptr, void* context = nullptr);

/** @brief Commit the downloaded temp file; restore the original if overwrite fails; reject a same-name target if overwrite is not authorized */
bool CommitDownloadedFile(const std::string& tmp_path, const std::string& final_path,
                          bool overwrite, std::string& err_out);

}  // namespace reader
