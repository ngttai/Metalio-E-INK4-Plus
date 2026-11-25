#pragma once

#include "book_screen/book_cloud_library.h"

#include <cstdint>
#include <string>
#include <vector>

namespace reader {

struct CloudWallpaperTask {
    std::string task_id;
    std::string badge_image_id;
    std::string image_name;          // List display
    std::string original_filename;   // Original file name (used to compose the saved name)
    std::string download_url;
    uint64_t file_size = 0;
    std::string sha256;

    /** @brief Local save path */
    std::string LocalPath() const;
    /** @brief Whether the corresponding file already exists locally */
    bool IsDownloaded() const;
};

/** @brief List title: imageName_originalFilename */
std::string FormatWallpaperItemTitle(const std::string& image_name,
                                     const std::string& original_filename);
/** @brief Read wallpaper sidecar metadata */
bool ReadWallpaperMeta(const char* wallpaper_path, std::string& image_name_out,
                       std::string& original_filename_out);
/** @brief Write wallpaper sidecar metadata */
bool WriteWallpaperMeta(const char* wallpaper_path, const std::string& image_name,
                        const std::string& original_filename);

/** @brief Download cloud wallpaper to local storage */
bool DownloadCloudWallpaper(const CloudWallpaperTask& task, std::string& err_out,
                            CloudDownloadProgressFn on_progress = nullptr,
                            void* progress_user = nullptr, DownloadGate* gate = nullptr,
                            const char* save_path = nullptr, bool overwrite = false);
/** @brief Delete local cloud wallpaper file and metadata */
bool DeleteCloudWallpaperLocal(const CloudWallpaperTask& task, std::string& err_out);

}  // namespace reader
