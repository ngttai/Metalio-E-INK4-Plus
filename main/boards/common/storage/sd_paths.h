#pragma once

/**
 * @file sd_paths.h
 * @brief Unified device SD data layout under /sdcard/metalio/e-ink/
 *
 * Mount point is `/sdcard` (SdCardManager); app data is placed by feature under
 * `/sdcard/metalio/e-ink/<feature>/`.
 *
 * | Path | Purpose |
 * |------|-----|
 * | .../<Chinese upload guide>.txt | Read before upload (Chinese; generated at boot if missing) |
 * | .../Read_Before_Upload.txt | Read before upload (English; generated at boot if missing) |
 * | .../settings/wificonfig.json | Wi-Fi config, saved in sync with NVS |
 * | .../books | E-books .epub/.txt/.ebook; new auxiliary files stored separately, old sidecar files kept for compatibility |
 * | .../fonts | Reading .ef fonts and extension font packs .fontpack |
 * | .../fonts_ttf | Reading .ttf/.otf (loaded directly or converted to .ef) |
 * | .../apps | Store app install manifests, ELF and recovery backups |
 * | .../settings/apps | App persistent state isolated by app name and ID |
 * | .../temp/app_store | Download and install work files archived by app name and ID |
 * | .../temp/bwchat/images | A2UI image session cache (cleared at boot) |
 * | .../temp/bwchat/messages | Baiwen AI local session JSON (cleared at boot; not written without card) |
 * | .../wallpaper | Wallpaper library (shutdown/standby selection records only the file name in NVS; missing/bad shutdown image falls back to built-in bg_shutdown.a2i1) |
 */

#include <sys/stat.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include <esp_log.h>

#include "cloudzao_endpoints.h"

#ifdef __cplusplus
extern "C" {
#endif

/** VFS mount point; changes must be synced with SdCardManager */
#ifndef SD_MOUNT_POINT
#define SD_MOUNT_POINT "/sdcard"
#endif

#define SD_FILE_NAME_MAX_BYTES 246 // UTF-8 byte limit of user file names, including extension
#define SD_FILE_NAME_CAPACITY (SD_FILE_NAME_MAX_BYTES + 1) // File name buffer, including terminator
#define SD_FILE_PATH_CAPACITY (512 + sizeof(SD_MOUNT_POINT)) // Full path capacity, consistent with the transfer service

/** @brief Check user file name length and characters FAT does not allow */
static inline int SdIsValidFileName(const char* name) {
    if (name == NULL || name[0] == '\0') return 0;
    const size_t len = strlen(name);
    if (len > SD_FILE_NAME_MAX_BYTES || name[len - 1] == '.' || name[len - 1] == ' ') return 0;
    for (const unsigned char* p = (const unsigned char*)name; *p; ++p) {
        if (*p < 32 || *p == 127 || strchr("/\\:*?\"<>|", *p) != NULL) return 0;
    }
    return 1;
}

/** @brief Get the prefix length that does not split UTF-8 characters and stays within the byte budget */
static inline size_t SdUtf8PrefixLength(const char* text, size_t max_bytes) {
    size_t len = strlen(text);
    if (len <= max_bytes) return len;
    len = max_bytes;
    while (len > 0 && ((unsigned char)text[len] & 0xc0) == 0x80) --len;
    return len;
}

/** Product data root directory */
#ifndef SD_APP_ROOT
#define SD_APP_ROOT "/sdcard/metalio/e-ink"
#endif

#define SD_PATH_SETTINGS SD_APP_ROOT "/settings" // User configuration
#define SD_PATH_WIFI_CONFIG SD_PATH_SETTINGS "/wificonfig.json" // Wireless network configuration

#define SD_PATH_SYSTEM SD_PATH_SETTINGS "/system" // System persistent data
#define SD_PATH_LOGS SD_PATH_SYSTEM "/logs"
#define SD_PATH_RUNTIME_LOG SD_PATH_LOGS "/metalio_logs.txt"
#define SD_PATH_COREDUMP SD_PATH_LOGS "/metalio_coredump.elf"

#define SD_PATH_RECORDINGS  SD_APP_ROOT "/recordings"   // Recordings
#define SD_PATH_BOOKS       SD_APP_ROOT "/books"        // E-books
#define SD_PATH_FONTS       SD_APP_ROOT "/fonts"        // Reading .ef fonts
#define SD_PATH_FONT_EXT    SD_PATH_FONTS "/extended-fonts.fontpack" // Extension font packs for missing UI and reading glyphs
#define SD_PATH_FONT_SRC    SD_APP_ROOT "/fonts_ttf"    // TTF/OTF pending conversion
#define SD_PATH_A2UI_CACHE  SD_PATH_BWCHAT_TEMP "/images"   // A2UI image cache
#define SD_PATH_CHAT_LOG    SD_PATH_BWCHAT_TEMP "/messages"     // Baiwen session JSON
#define SD_PATH_WALLPAPER    SD_APP_ROOT "/wallpaper"    // Wallpaper library
#define SD_PATH_TEMP SD_APP_ROOT "/temp" // Temporary work file root directory
#define SD_PATH_APPS SD_APP_ROOT "/apps" // Apps installed from the store
#define SD_PATH_APP_STATE SD_PATH_SETTINGS "/apps" // App private persistent data
#define SD_PATH_APP_STORE_TEMP SD_PATH_TEMP "/app_store" // Store download and install work files
#define SD_PATH_BOOK_STATE SD_PATH_SETTINGS "/books" // Progress, duration and bookmarks
#define SD_PATH_BOOK_TEMP SD_PATH_TEMP "/books" // Reader app cache
#define SD_PATH_BOOK_WORK SD_PATH_BOOK_TEMP "/work" // Reading session work files
#define SD_PATH_BOOK_CACHE SD_PATH_BOOK_TEMP "/cache" // Rebuildable covers and indexes
#define SD_PATH_BWCHAT_TEMP SD_PATH_TEMP "/bwchat" // Baiwen AI session cache
#define SD_PATH_WALLPAPER_APP_TEMP SD_PATH_TEMP "/wallpaper" // Wallpaper app cache
#define SD_PATH_WALLPAPER_TEMP SD_PATH_WALLPAPER_APP_TEMP "/work" // Image decode coefficient fallback file
#define SD_PATH_WALLPAPER_META SD_PATH_WALLPAPER_APP_TEMP "/meta" // Wallpaper name metadata
#define SD_PATH_TRANSFER_TEMP SD_PATH_TEMP "/transfer" // Transfer app cache
#define SD_PATH_TRANSFER_WORK SD_PATH_TRANSFER_TEMP "/work" // Download and preview work files

#define SD_PATH_BOOK_FONT      SD_PATH_FONTS "/misans_40_2.ef"              // Default reading font
#define SD_PATH_BOOK_FONT_ALT  SD_PATH_FONTS "/font_misans_regular_25_2.ef" // Fallback reading font

#define SD_PATH_BG_SHUTDOWN    SD_PATH_WALLPAPER "/bg_shutdown.a2i1" // Shutdown wallpaper file name

#define SD_PATH_UPLOAD_README_ZH  SD_APP_ROOT "/文件上传前必读说明.txt" // Upload guide (Chinese)
#define SD_PATH_UPLOAD_README_EN  SD_APP_ROOT "/Read_Before_Upload.txt" // Upload guide (English)

/**
 * @brief Strip the VFS mount point prefix so UI paths match the USB MSC card root
 * @note E.g. show `metalio/e-ink/books`, so users do not create an extra `/sdcard` directory.
 */
static inline const char* SdUserPath(const char* posix_abs) {
    if (posix_abs == NULL || posix_abs[0] == '\0') {
        return "";
    }
    const size_t n = sizeof(SD_MOUNT_POINT) - 1;
    if (strncmp(posix_abs, SD_MOUNT_POINT, n) == 0) {
        if (posix_abs[n] == '/') {
            return posix_abs + n + 1;
        }
        if (posix_abs[n] == '\0') {
            return ".";
        }
    }
    return posix_abs;
}

static inline int SdEnsureDir(const char* path) {
    struct stat st;
    if (path == NULL || path[0] == '\0') {
        return 0;
    }
    if (stat(path, &st) == 0) {
        return S_ISDIR(st.st_mode) ? 1 : 0;
    }
    if (mkdir(path, 0755) == 0) {
        return 1;
    }
    if (stat(path, &st) == 0) {
        return S_ISDIR(st.st_mode) ? 1 : 0;
    }
    return 0;
}

/** @brief Create the app root directory and try to create missing feature directories; returns 1 when the root is ready */
static inline int SdEnsureAppLayout(void) {
    static const char* kTag = "sd_paths";
    if (!SdEnsureDir(SD_MOUNT_POINT "/metalio") || !SdEnsureDir(SD_APP_ROOT)) {
        ESP_LOGW(kTag, "ensure app root %s failed errno=%d", SD_APP_ROOT, errno);
        return 0;
    }
    SdEnsureDir(SD_PATH_SETTINGS);
    SdEnsureDir(SD_PATH_BOOKS);
    SdEnsureDir(SD_PATH_FONTS);
    SdEnsureDir(SD_PATH_FONT_SRC);
    SdEnsureDir(SD_PATH_SYSTEM);
    SdEnsureDir(SD_PATH_LOGS);
    SdEnsureDir(SD_PATH_BOOK_STATE);
    SdEnsureDir(SD_PATH_TEMP);
    SdEnsureDir(SD_PATH_BOOK_TEMP);
    SdEnsureDir(SD_PATH_BOOK_WORK);
    SdEnsureDir(SD_PATH_BOOK_CACHE);
    SdEnsureDir(SD_PATH_BWCHAT_TEMP);
    SdEnsureDir(SD_PATH_WALLPAPER_APP_TEMP);
    SdEnsureDir(SD_PATH_WALLPAPER_TEMP);
    SdEnsureDir(SD_PATH_WALLPAPER_META);
    SdEnsureDir(SD_PATH_TRANSFER_TEMP);
    SdEnsureDir(SD_PATH_TRANSFER_WORK);
    SdEnsureDir(SD_PATH_A2UI_CACHE);
    SdEnsureDir(SD_PATH_CHAT_LOG);
    SdEnsureDir(SD_PATH_WALLPAPER);
    return 1;
}

/**
 * @brief Write body (UTF-8) if path does not exist; skip if a regular file already exists
 * @return 1 if it exists or was written, 0 on failure
 */
static inline int SdWriteTextIfAbsent(const char* path, const char* body, size_t body_len) {
    static const char* kTag = "sd_paths";
    struct stat st;
    if (path == NULL || body == NULL) {
        return 0;
    }
    if (stat(path, &st) == 0) {
        return S_ISREG(st.st_mode) ? 1 : 0;
    }
    FILE* f = fopen(path, "wb");
    if (f == NULL) {
        ESP_LOGW(kTag, "create %s failed errno=%d", path, errno);
        return 0;
    }
    const size_t w = fwrite(body, 1, body_len, f);
    fclose(f);
    if (w != body_len) {
        ESP_LOGW(kTag, "write %s short %u/%u", path, (unsigned)w, (unsigned)body_len);
        return 0;
    }
    ESP_LOGI(kTag, "created %s", path);
    return 1;
}

/**
 * @brief Create the missing Chinese/English "Read before upload" files under metalio/e-ink; each file independent, skipped if present
 * @return 1 if both are ready (or written this round), 0 if the directory is unavailable or either write fails
 */
static inline int SdEnsureUploadReadme(void) {
    static const char* kTag = "sd_paths";
    if (!SdEnsureDir(SD_MOUNT_POINT "/metalio") || !SdEnsureDir(SD_APP_ROOT)) {
        ESP_LOGW(kTag, "ensure %s for upload readme failed errno=%d", SD_APP_ROOT, errno);
        return 0;
    }
    // Remove old misplaced paths/old file names
    unlink(SD_MOUNT_POINT "/README_UPLOAD.txt");
    unlink(SD_APP_ROOT "/上传前必读说明.txt");

    // UTF-8 BOM; tool site URL comes from cloudzao_endpoints.c (if empty in the open-source build, write a no-link notice)
    char zh[512];
    char en[640];
    if (cloudzao_book_tools_url[0] != '\0') {
        snprintf(zh, sizeof(zh),
                 "\xEF\xBB\xBF"
                 "书籍和字体在上传前建议经过此网站 %s "
                 "的工具转换后再上传到SD对应目录中，可大幅提升书籍打开效率和阅读体验。\r\n",
                 cloudzao_book_tools_url);
        snprintf(en, sizeof(en),
                 "\xEF\xBB\xBF"
                 "Before uploading books and fonts, convert them with the tools at "
                 "%s, then copy them into the corresponding "
                 "SD folders. This can greatly improve book open efficiency and reading experience.\r\n",
                 cloudzao_book_tools_url);
    } else {
        snprintf(zh, sizeof(zh),
                 "\xEF\xBB\xBF"
                 "书籍和字体在上传前建议经过转换工具处理后再上传到SD对应目录中，"
                 "可大幅提升书籍打开效率和阅读体验。\r\n");
        snprintf(en, sizeof(en),
                 "\xEF\xBB\xBF"
                 "Before uploading books and fonts, convert them with the appropriate tools, "
                 "then copy them into the corresponding SD folders. This can greatly improve "
                 "book open efficiency and reading experience.\r\n");
    }

    const int zh_ok = SdWriteTextIfAbsent(SD_PATH_UPLOAD_README_ZH, zh, strlen(zh));
    const int en_ok = SdWriteTextIfAbsent(SD_PATH_UPLOAD_README_EN, en, strlen(en));
    return (zh_ok && en_ok) ? 1 : 0;
}

#ifdef __cplusplus
}
#endif
