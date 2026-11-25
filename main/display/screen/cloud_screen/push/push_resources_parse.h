#pragma once

#include "cloud_screen/push/push_resources_priv.h"
#include "cloud_screen/push/wallpaper_cloud_library.h"

namespace reader {

/** @brief Parse JSON unsigned 64-bit field */
bool ParseUint64Field(const cJSON* node, uint64_t* out);
/** @brief Parse push resource type */
PushResourceType ParseResourceType(const char* s);
/** @brief Sanitize file base name */
std::string SanitizeBasename(const std::string& raw);
/** @brief .ttf/.otf -> fonts_ttf (for reading settings "Import TTF"); .ef etc. -> fonts */
bool IsTtfOrOtfBasename(const std::string& file);
/** @brief Whether the local font path is allowed */
bool IsAllowedFontLocalPath(const std::string& path);
/** @brief Parse a single push resource JSON */
bool ParsePushResourceObject(const cJSON* obj, CloudPushResource& out);
/** @brief Convert to cloud book task */
CloudBookTask ToBookTask(const CloudPushResource& item);
/** @brief Convert to cloud wallpaper task */
CloudWallpaperTask ToWallpaperTask(const CloudPushResource& item);
/** @brief Download pushed font to local storage */
bool DownloadFont(const CloudPushResource& item, std::string& err_out,
                  CloudDownloadProgressFn on_progress, void* progress_user, DownloadGate* gate);

}  // namespace reader
