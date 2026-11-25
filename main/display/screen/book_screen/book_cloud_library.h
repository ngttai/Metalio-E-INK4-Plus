#pragma once

#include "reader/download_gate.h"
#include "reader/reader_types.h"

#include <cstdint>
#include <string>

namespace reader {

struct CloudBookTask {
    std::string task_id;
    std::string book_id;
    std::string name;  // Raw API name, e.g. "Romance of the Three Kingdoms.ebook"
    std::string title;
    std::string format;
    std::string download_url;
    std::string cover_image_url;  // Detail preview/shelf sidecar uses coverImageUrl; not the list RAM thumbnail
    uint64_t file_size = 0;
    std::string sha256;
    int page_count = 0;

    /** @brief Task file extension (lowercase) */
    std::string FileExtension() const;
    /** @brief Local save path */
    std::string LocalPath() const;
    /** @brief Whether the corresponding file already exists locally */
    bool IsDownloaded() const;
};

using CloudDownloadProgressFn = void (*)(int percent, void* user);

/** @brief Download a cloud book locally (optionally writing a sidecar to the cover cache path) */
bool DownloadCloudBook(const CloudBookTask& task, std::string& err_out,
                       CloudDownloadProgressFn on_progress = nullptr, void* progress_user = nullptr,
                       DownloadGate* gate = nullptr, const char* cover_path = nullptr, const char* save_path = nullptr, bool overwrite = false);
/** @brief Delete the local cloud book file */
bool DeleteCloudBookLocal(const CloudBookTask& task, std::string& err_out);

/** @brief Format file size text */
std::string FormatCloudFileSize(uint64_t bytes);

}  // namespace reader
