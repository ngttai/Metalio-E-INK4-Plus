#pragma once

#include "book_screen/book_cloud_library.h"

#include <cstdint>
#include <string>
#include <vector>

namespace reader {

enum class PushResourceType : uint8_t {
    kUnknown = 0,
    kBook = 1,
    kBadge = 2,
    kFont = 3,
};

struct CloudPushResource {
    PushResourceType type = PushResourceType::kUnknown;
    std::string task_id;
    std::string resource_id;
    std::string name; // List display name (API name)
    std::string resource_name; // Human-readable name (optional)
    std::string download_url; // Download URL
    std::string cover_image_url; // Cover URL
    uint64_t file_size = 0; // File size
    std::string sha256; // Checksum
    std::string format; // Format
    int page_count = 0; // Page count (books)
    std::string font_style; // Font style
    int font_weight = 0; // Font weight

    /** @brief Type display label */
    const char* TypeLabel() const;
    /** @brief Thumbnail URL (coverImageUrl only) */
    const std::string& CoverThumbUrl() const;
    /** @brief Whether there is a cover thumbnail URL */
    bool HasCoverThumb() const;
    /** @brief Local save path */
    std::string LocalPath() const;
    /** @brief Whether the corresponding file already exists locally */
    bool IsDownloaded() const;
};

/** @brief Fetch push resource list */
bool FetchPushResources(std::vector<CloudPushResource>& out, std::string& err_out,
                        DownloadGate* gate = nullptr);
/** @brief Download a single push resource */
bool DownloadPushResource(const CloudPushResource& item, std::string& err_out,
                          CloudDownloadProgressFn on_progress = nullptr,
                          void* progress_user = nullptr, DownloadGate* gate = nullptr,
                          const char* cover_path = nullptr,
                          const char* save_path = nullptr, bool overwrite = false);
/** @brief DELETE push-resources (shared by download receipt and user delete) */
bool DeletePushResourceRemote(const CloudPushResource& item, std::string& err_out);
/** @brief Download success receipt (equivalent to deleting the remote task) */
inline bool AckPushResourceDownloaded(const CloudPushResource& item, std::string& err_out) {
    return DeletePushResourceRemote(item, err_out);
}

}  // namespace reader
