#pragma once

#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include <lvgl.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include "config.h"
#include "reader_types.h"
#include "screen_common.h"
#include "sd_paths.h"
#include "ui_scale.h"

constexpr const char* TAG = "WallpaperScreen";
constexpr const char* kScreenId = "wallpaper";
constexpr const char* kPosixDir = SD_PATH_WALLPAPER;

// Source values aligned to 397 wallpaper_screen; scaled proportionally to 470 via UiSx/UiSy
constexpr lv_coord_t kPad = UiSx(16);
constexpr lv_coord_t kBorderW = UiSx(2);
constexpr lv_coord_t kFooterH = UiSy(36);
constexpr lv_coord_t kActionH = UiSy(52);
constexpr lv_coord_t kDeleteH = UiSy(48);
constexpr lv_coord_t kPreviewGap = UiSy(12); // Settings page vertical spacing
constexpr lv_coord_t kWpMultiBtnH = UiSy(36);
constexpr lv_coord_t kWpUnderlineH = 2;
constexpr lv_coord_t kWpUnderlinePadHor = UiSx(5);
constexpr lv_coord_t kWpMultiDotSize = UiSx(6);
constexpr lv_coord_t kWpCheckSize = UiSx(24);
constexpr int64_t kWpSuppressRowClickUs = 400000;
constexpr uint64_t kWpCheckPaintDebounceUs = 280000;
constexpr int kGridCols = 3;
constexpr int kGridRows = 3;
constexpr lv_coord_t kGridColGap = UiSx(16);
constexpr lv_coord_t kGridRowGap = UiSy(20);
constexpr lv_coord_t kCoverRadius = UiSx(12);
constexpr lv_coord_t kBtnRadius = 999; // Pill
constexpr lv_coord_t kGridFrameBorder = 2; // Grid thumbnail frame; >=2px reduces DU ghosting
constexpr lv_coord_t kGridCellWDefault = UiSx(120);
constexpr lv_coord_t kGridCoverHDefault = UiSy(160);
constexpr lv_coord_t kPreviewMetaH = UiSy(36);
constexpr lv_coord_t kPreviewBtnRowH = UiSy(48);
constexpr lv_coord_t kPreviewChipH = UiSy(32);
// Preview and thumbnails use L8; do not use full-screen I1 directly, it easily results in a white background.
constexpr int kPreviewMaxW = UiSx(280);
constexpr int kPreviewMaxH = UiSy(420);
constexpr uint32_t kSaveStack = 12 * 1024;

/** @brief Usable side length inside the border */
inline int FrameInner(lv_coord_t outer, lv_coord_t border) {
    const lv_coord_t inset = 2 * border;
    return static_cast<int>(outer > inset ? outer - inset : 1);
}

enum class UiMode : uint8_t { kList = 0, kPreview = 1 };

struct FileEntry {
    char name[SD_FILE_NAME_CAPACITY] = {};
    char title[SD_FILE_NAME_CAPACITY] = {};
    char path[SD_FILE_PATH_CAPACITY] = {};
    int64_t mtime = 0; // File version used for thumbnail cache invalidation
    size_t size_bytes = 0;
    reader::ImageDecodeError thumb_error = reader::ImageDecodeError::kNone; // Most recent thumbnail decode result
};

struct WallpaperUiState {
    struct Widgets {
        lv_obj_t* screen = nullptr;
        lv_obj_t* list_body = nullptr;
        lv_obj_t* list_host = nullptr;
        lv_obj_t* list_empty = nullptr;
        lv_obj_t* page_lbl = nullptr; // Page number; bottom right in multi-select
        lv_obj_t* multi_bar = nullptr; // Cancel / Select all / Remove
        lv_obj_t* status_label = nullptr;
        lv_obj_t* preview_body = nullptr;
        lv_obj_t* preview_title = nullptr;
        lv_obj_t* preview_meta = nullptr;
        lv_obj_t* preview_status = nullptr;
        lv_obj_t* preview_img = nullptr;
        lv_obj_t* preview_img_host = nullptr;
        lv_obj_t* actions_row = nullptr;
        lv_obj_t* actions_normal_row = nullptr;
        lv_obj_t* actions_adjust_row = nullptr;
        lv_obj_t* enable_shutdown_btn = nullptr;
        lv_obj_t* enable_shutdown_lbl = nullptr;
        lv_obj_t* enable_standby_btn = nullptr;
        lv_obj_t* enable_standby_lbl = nullptr;
        lv_obj_t* enable_reading_btn = nullptr;
        lv_obj_t* enable_reading_lbl = nullptr;
        lv_obj_t* adjust_btn = nullptr;
        lv_obj_t* adjust_lbl = nullptr;
        lv_obj_t* rotate_left_btn = nullptr;
        lv_obj_t* rotate_right_btn = nullptr;
        lv_obj_t* mirror_btn = nullptr;
        lv_obj_t* bottom_slot = nullptr;
        lv_obj_t* delete_btn = nullptr;
        lv_obj_t* delete_lbl = nullptr;
        lv_obj_t* save_row = nullptr;
        lv_obj_t* cancel_btn = nullptr;
        lv_obj_t* save_btn = nullptr;
        lv_obj_t* save_lbl = nullptr;
        lv_obj_t* dialog_mask = nullptr;
    } ui;

    std::atomic<bool> screen_alive{false};
    bool sd_ready = false;
    UiMode mode = UiMode::kList;
    // Incremented on every Create / DELETE; async callbacks carry the epoch to keep stale results from causing UAF.
    std::atomic<uint32_t> epoch{0};
    std::atomic<uint32_t> decode_generation{0}; // Invalidate in-flight image decodes on return or standby
    std::atomic<bool> decode_paused{false}; // Image loading is disabled during standby
    std::string shutdown_name;
    std::string standby_name;
    ScreenPaintCoalesce wp_check_paint{};
    ScreenPaintCoalesce wallpaper_paint{};

    struct List {
        int loaded_page = -1; // Page index the current page data belongs to
        bool loading_shown = false; // Refresh the hint only once per wait
        int64_t requested_us = 0; // Keep the original page during the short cache handover
        bool loading = false; // Current directory page is loading
        bool failed = false; // Current directory page failed to load
        int list_page = 0;
        int list_per_page = kGridCols * kGridRows;
        bool multi = false;
        std::vector<std::string> selected; // Selected wallpaper file names, kept across pages
        int64_t suppress_click_until_us = 0;
        int suppress_click_idx = -1;
        lv_coord_t body_h = 0;
        lv_coord_t grid_cell_w = kGridCellWDefault;
        lv_coord_t grid_cover_h = kGridCoverHDefault;
        std::vector<FileEntry> files;
        std::vector<std::unique_ptr<reader::RasterImage>> thumbs;
    } list;

    struct Preview {
        int idx = -1;
        reader::RasterImage* raster = nullptr;
        reader::RasterImage* base = nullptr;  // Overlay baseline of adjust mode relative to the original preview
        bool adjust_open = false;
        bool enable_for_standby = false; // Display mode dialog corresponds to standby or power-off config
        reader::ImageDecodeError decode_error = reader::ImageDecodeError::kNone; // Decode error of the current preview
        uint8_t rot_cw = 0;   // Number of clockwise 90 deg turns relative to the original, 0..3
        bool mirror_h = false;  // Horizontal mirror of the original (mirror first, then rotate)
    } preview;

    struct Workers {
        std::atomic<bool> load_busy{false};
        std::atomic<bool> thumb_busy{false};
        std::atomic<bool> enable_busy{false};
        std::atomic<bool> delete_busy{false};
        std::atomic<bool> delete_cancel{false}; // Stop batch removal after the current wallpaper cleanup finishes
        std::atomic<bool> save_busy{false};
        TaskHandle_t load_task = nullptr;
        TaskHandle_t thumb_task = nullptr;
        TaskHandle_t enable_task = nullptr;
        TaskHandle_t delete_task = nullptr;
        TaskHandle_t save_task = nullptr;
    } workers;
};

/** @brief Wallpaper page UI singleton state */
WallpaperUiState& Wallpaper_State();
/** @brief Reading entry requests return; deferred while a save is in progress, the completion callback passes false to continue. */
bool Wallpaper_ReturnToReading(bool request);


/** @brief Switch wallpaper page UI mode */
void ShowMode(UiMode mode);
/** @brief Wallpaper page cover key short press */
bool Wallpaper_OnVkKey(const char* key);
/** @brief Wallpaper page cover key long press */
bool Wallpaper_OnVkKeyLongPress(const char* key);
/** @brief Wallpaper page cover key release */
bool Wallpaper_OnVkKeyPressUp(const char* key);
/** @brief Wallpaper page delete event */
void Wallpaper_OnScreenDeleted(lv_event_t* e);

struct WallpaperDecodeToken {
    uint32_t epoch; // Page lifecycle
    uint32_t generation; // Decode lifecycle
};
/** @brief Check whether wallpaper decoding was cancelled by leaving the page, returning or standby */
bool Wallpaper_DecodeCancelled(void* context);
