#pragma once

#include "assets/lang_screen.h"
#include "sd_paths.h"

#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/task.h>
#include <lvgl.h>

#include "cloud_screen/push/push_resources_library.h"
#include "reader/download_gate.h"
#include "reader/http_download_file.h"
#include "reader/reader_types.h"
#include "screen_common.h"
#include "power_policy.h"
#include "ui_scale.h"

constexpr const char* TAG = "CloudScreen";
constexpr const char* kScreenId = "cloud";

// Source values match 397 cloud_screen; scaled proportionally to 470 via UiSx/UiSy
constexpr lv_coord_t kPad = UiSx(12);
constexpr lv_coord_t kFooterH = UiSy(36);
constexpr lv_coord_t kCloudRowH = UiSy(80);
constexpr lv_coord_t kCloudRowLineGap = UiSy(6);
constexpr lv_coord_t kRowGap = UiSy(8);
constexpr lv_coord_t kThumbW = UiSx(48);
constexpr lv_coord_t kThumbH = UiSy(64);
constexpr lv_coord_t kThumbGap = UiSx(10);
constexpr int kThumbDecodeW = UiSx(48);
constexpr int kThumbDecodeH = UiSy(64);
constexpr lv_coord_t kRowPad = UiSx(10);
constexpr lv_coord_t kRowBorderW = UiSx(2);
constexpr lv_coord_t kRowRadius = UiSx(8);
constexpr lv_coord_t kActionH = UiSy(56);
constexpr int kPreviewMaxW = UiSx(240);
constexpr int kPreviewMaxH = UiSy(400);
constexpr uint32_t kCloudFetchStack = 8 * 1024;
constexpr uint32_t kWallpaperPreviewStack = 10 * 1024;
constexpr uint32_t kCoverThumbStack = 8 * 1024;
constexpr uint32_t kCloudDownloadStack = 5 * 1024;  // Internal DRAM: PSRAM stacks are forbidden while cache is disabled during SD writes
constexpr uint32_t kCloudDeleteStack = 8 * 1024;
constexpr int64_t kSyncThrottleUs = 3000000;  // Minimum manual refresh interval 3s
constexpr lv_coord_t kSyncBtnH = UiSy(44);
constexpr lv_coord_t kSyncDividerW = 2;    // Divider at the top of the bottom bar
constexpr lv_coord_t kSyncUnderlineH = 2;  // Underline for "Refresh"/multi-select actions
constexpr lv_coord_t kSyncUnderlinePadHor = UiSx(5); // Underline extends beyond both ends; 10px longer than the text width in total
constexpr lv_coord_t kSyncUnderlinePadBottom = UiSy(2);
constexpr lv_coord_t kMultiDotSize = UiSx(6);        // Separator dot diameter (about 2x a middle dot)
constexpr lv_coord_t kMultiBarGap = UiSx(10);
constexpr lv_coord_t kMultiActionPadHor = UiSx(4);
constexpr lv_coord_t kFooterBlockH = kSyncBtnH;  // In-frame refresh/multi-select bottom bar
constexpr lv_coord_t kListFrameBorderW = UiSx(2);  // Thin outer frame for list + refresh (excluding page number)
constexpr lv_coord_t kListFrameRadius = UiSx(10);
constexpr lv_coord_t kListFramePad = UiSx(10);
constexpr lv_coord_t kTabH = UiSy(48);
constexpr lv_coord_t kTabBorderW = UiSx(3);
constexpr lv_coord_t kTabInset = UiSx(3);
constexpr lv_coord_t kHeaderH = UiSy(36);
constexpr lv_coord_t kHeaderIcon = UiSx(32);
constexpr lv_coord_t kHeaderGap = UiSx(8);
constexpr lv_coord_t kStatusGap = UiSx(12);  // Spacing between title and fetch hint (same as daily checklist)
constexpr int kTabCount = 4;
constexpr int kFilterTabCount = 4; // Inside APP push frame: All / Wallpapers / Books / Fonts
constexpr lv_coord_t kFilterH = UiSy(40);
constexpr lv_coord_t kChipRadius = 999;  // Preview metadata pill
constexpr lv_coord_t kChipH = UiSy(36);        // Slightly taller than the text height to avoid touching edges
constexpr lv_coord_t kChipPadH = UiSx(16);     // Left/right padding; border larger than the text
constexpr lv_coord_t kPreviewGap = UiSy(12);
constexpr lv_coord_t kPreviewImgMaxH = UiSy(420);  // Preview image frame cap, to avoid filling the whole screen
constexpr lv_coord_t kPreviewBodyPadTop = UiSy(8);
constexpr lv_coord_t kPreviewBodyPadBot = UiSy(12);
constexpr lv_coord_t kPreviewImgHostRadius = UiSx(16);
constexpr lv_coord_t kPreviewMetaH = UiSy(40);
constexpr lv_coord_t kPreviewMetaGap = UiSx(8);
constexpr lv_coord_t kPageLblMargin = UiSx(16);
constexpr lv_coord_t kPageLblBottom = UiSy(4);
constexpr lv_coord_t kFooterOutsideH = kFooterH;
constexpr uint32_t kStatusClearMs = 1200;
constexpr lv_coord_t kCheckSize = UiSx(28);  // Multi-select trailing checkbox (same as checklist)
constexpr lv_coord_t kCheckGap = UiSx(10);
constexpr lv_coord_t kDialogCardMargin = UiSx(80);
constexpr lv_coord_t kDialogCardPad = UiSx(18);
constexpr lv_coord_t kDialogCardPadSmall = UiSx(14);
constexpr lv_coord_t kDialogRowGap = UiSy(14);
constexpr lv_coord_t kDialogRowGapSmall = UiSy(20);
constexpr lv_coord_t kDlBarH = UiSy(28);
constexpr lv_coord_t kDlBarRadius = UiSx(6);
constexpr lv_coord_t kDlBarIndRadius = UiSx(4);
constexpr lv_coord_t kCancelBtnW = UiSx(160);
constexpr lv_coord_t kCancelBtnH = UiSy(44);
constexpr lv_coord_t kActionBtnRowH = UiSy(48);
constexpr lv_coord_t kActionBtnW = UiSx(120);
constexpr lv_coord_t kActionBtnH = UiSy(44);
constexpr int64_t kSuppressRowClickUs = 400000;  // Only block the fake click on release after long-pressing a row, not rapid taps on other rows
constexpr int64_t kDlProgUiIntervalUs = 3000 * 1000;  // Progress page refreshes about every 3s

enum CloudXferMode : int {
    kCloudModeApp = 0,  // Cloud inbox, filtered by type inside the frame
    kCloudModeAp = 1,   // Open hotspot file page
    kCloudModeUsb = 2,  // Emulated USB drive
    kCloudModeWifi = 3, // LAN file transfer
};

struct UiState {
    struct Chrome {
        lv_obj_t* screen = nullptr;
        lv_obj_t* main_body = nullptr;  // List area; hidden during preview (page number sits at the bottom, not in here)
        lv_obj_t* list_body = nullptr;
        lv_obj_t* footer = nullptr;  // In-frame refresh/multi-select bottom bar
        lv_obj_t* sync_btn = nullptr;
        lv_obj_t* sync_lbl = nullptr;
        lv_obj_t* multi_bar = nullptr;  // Cancel / Select all / Delete / Save
        lv_obj_t* page_lbl = nullptr;  // At the bottom, aligned with the wallpaper page number
        lv_obj_t* radio_status_lbl = nullptr; // At the bottom: AP opening / WiFi connecting / failure reason
        lv_obj_t* tab_btns[kTabCount] = {};
        lv_obj_t* tab_lbls[kTabCount] = {};
        lv_obj_t* filter_row = nullptr; // Type filter inside APP push frame
        lv_obj_t* filter_btns[kFilterTabCount] = {};
        lv_obj_t* filter_lbls[kFilterTabCount] = {};
        lv_obj_t* header_row = nullptr;
        lv_obj_t* list_frame = nullptr;
        lv_obj_t* binding_panel = nullptr; // Scan-to-bind panel in the App push content area
        lv_obj_t* section_title = nullptr;
        lv_obj_t* status_lbl = nullptr;
        lv_obj_t* wifi_panel = nullptr; // Content area shared by WIFI list, password and connection info
        lv_obj_t* ap_panel = nullptr;
        lv_obj_t* ap_ssid_lbl = nullptr;
        lv_obj_t* ap_url_lbl = nullptr;
        lv_obj_t* ap_status_lbl = nullptr;
        lv_obj_t* ap_qr_wifi = nullptr;
        lv_obj_t* ap_qr_url = nullptr;
        lv_obj_t* usb_panel = nullptr;
    } chrome;

    struct Preview {
        lv_obj_t* body = nullptr;
        lv_obj_t* title = nullptr;  // File name, two-line ellipsis, above the pill
        lv_obj_t* meta = nullptr;   // Type/size pill row
        lv_obj_t* status = nullptr;
        lv_obj_t* img = nullptr;
        lv_obj_t* img_host = nullptr;
        lv_obj_t* download_btn = nullptr;
        lv_obj_t* download_lbl = nullptr;
        uint32_t epoch = 0;
        int idx = -1;
        bool open = false;
        reader::RasterImage* raster = nullptr;
    } preview;

    struct Data {
        std::vector<reader::CloudPushResource> items;
        std::vector<int> filtered;  // items indices, filtered by Tab
        std::vector<uint8_t> selected;  // Same length as items; 1 = selected in multi-select
        std::vector<std::string> batch_save_ids;  // Batch save queue (taskId)
        std::vector<std::unique_ptr<reader::RasterImage>> thumbs;
        std::vector<std::shared_ptr<reader::HttpTempFile>> cover_cache; // On-disk cover cache, same length as items
        uint32_t thumb_epoch = 0;
        int mode = kCloudModeAp;  // CloudXferMode
        int filter_tab = 0;        // APP push: 0 all, 1 wallpapers, 2 books, 3 fonts
        int page = 0;
        int page_size = 6;
        bool loading = false;
        bool waiting_net = false;
        bool fetch_done = false;
        bool covers_loading = false; // Render list rows once this batch's cover cache and thumbnails are ready
        bool multi = false;
        bool batch_busy = false;
        bool delete_busy = false;  // Multi-select DELETE push-resources in progress
        int64_t suppress_row_click_until_us = 0;
        int suppress_row_click_idx = -1; // Paired with until: only swallow the CLICKED on release of that row
        std::string error;
        char status_text[80] = {};
    } data;

    struct Xfer {
        bool download_busy = false;
        bool dl_cancel_pending = false;  // Tapping the row cancels the current download (drops HTTP)
        std::string dl_cancel_key;
        reader::PushResourceType download_type = reader::PushResourceType::kUnknown;
        std::string download_key;       // Current download taskId
        uint32_t op_generation = 1;
        uint32_t download_gen = 0;
        int pending_index = -1;
        int action_index = -1;
        // Download-exclusive progress page (dotted background): shared by single file and batch
        lv_obj_t* dl_page = nullptr;
        lv_obj_t* dl_bar = nullptr;
        lv_obj_t* dl_pct_lbl = nullptr;
        lv_obj_t* dl_count_lbl = nullptr;
        lv_obj_t* dl_title_lbl = nullptr;
        bool dl_page_open = false;
        bool dl_user_abort = false;  // Progress page cancel / back: abandon the whole batch, don't continue
        int dl_job_total = 0;
        int dl_job_done = 0;
        int dl_shown_percent = -1;
    } xfer;

    struct Dialogs {
        lv_obj_t* storage_error_mask = nullptr; // Memory card fault reboot popup
        lv_obj_t* dialog_mask = nullptr;
        lv_obj_t* action_mask = nullptr;
    } dialogs;
};


struct CloudFetchDoneMsg {
    uint32_t op_gen = 0;
    bool ok = false;
    std::vector<reader::CloudPushResource> items;
    char error[64] = {};
};

struct CloudFetchWork {
    uint32_t op_gen = 0;
};

struct CloudDownloadWork {
    // Covers queueing as well as HTTP/file work; delete releases on every exit.
    PowerNeedHold power{PowerNeed::OtaDownload};
    uint32_t op_gen = 0;
    reader::CloudPushResource item;
    std::string save_path; // Save path confirmed by the user
    bool overwrite = false; // User explicitly authorized overwrite
    std::shared_ptr<reader::HttpTempFile> cover_cache; // Cover cache shared with the list
};

struct CloudDownloadDoneMsg {
    uint32_t op_gen = 0;
    reader::PushResourceType type = reader::PushResourceType::kUnknown;
    bool ok = false;
    bool acked = false;
    bool cancelled = false;
    char key[160] = {};  // taskId
    char error[64] = {};
};

struct CloudDownloadProgressMsg {
    int percent = 0;
};

struct CloudDeleteWork {
    uint32_t op_gen = 0;
    std::vector<reader::CloudPushResource> items;
};

struct CloudDeleteDoneMsg {
    uint32_t op_gen = 0;
    int ok_n = 0;
    int fail_n = 0;
    std::vector<std::string> ok_ids;
    char error[96] = {};
};

struct SyncStoppedMsg {
    uint32_t op_gen = 0;
};

struct NetPrepDoneMsg {
    bool ok = false;
    uint32_t op_gen = 0;
};

struct WallpaperPreviewWork {
    int index = -1;
    uint32_t epoch = 0;
    char local_path[SD_FILE_PATH_CAPACITY] = {};
    char download_url[768] = {};
    bool use_local = false;
    std::shared_ptr<reader::HttpTempFile> cached_file; // Held until preview decode completes
};

struct WallpaperPreviewResultMsg {
    int index = -1;
    uint32_t epoch = 0;
    bool ok = false;
    char err[80] = {};
    reader::RasterImage* img = nullptr;
};

struct CoverThumbWorkItem {
    int index = -1;
    char url[768] = {};
};

struct CoverThumbOneMsg {
    uint32_t epoch = 0;
    int index = -1;
    reader::RasterImage* img = nullptr;
    std::shared_ptr<reader::HttpTempFile> cache; // Original cover cache, handed over together with the thumbnail
    bool done = false;  // Clear busy after the last item of this batch (or failure teardown)
};

struct CoverThumbFillWork {
    uint32_t epoch = 0;
    std::vector<CoverThumbWorkItem> items;
};

/** @brief Cloud transfer UI singleton state */
UiState& Cloud_State();

extern lv_timer_t* s_status_clear_timer;
extern DownloadGate s_dl_gate;
extern DownloadGate s_sync_gate;
extern int64_t s_last_user_sync_us;
extern std::atomic<bool> s_thumb_busy;
extern std::atomic<bool> s_thumb_abort;
extern std::atomic<bool> s_dl_owns_http;
extern std::atomic<bool> s_cloud_fetch_alive;
extern TaskHandle_t s_net_prep_task;
extern std::atomic<uint32_t> s_net_prep_attach_gen;
extern TaskHandle_t s_thumb_task;
extern std::atomic<bool> s_wallpaper_preview_busy;
extern TaskHandle_t s_wallpaper_preview_task;
extern TaskHandle_t s_delete_task;
extern std::atomic<int64_t> s_dl_prog_last_ui_us;
extern TaskHandle_t s_dl_task;
extern QueueHandle_t s_dl_q;
extern ScreenPaintCoalesce s_cloud_paint;
extern ScreenPaintCoalesce s_cloud_check_paint;

/** @brief Tear down cloud network-keep preparation */
void DetachCloudNetPrep(const char* why);
/** @brief Abort download latch from a non-LVGL path */
void AbortCloudGatesOffLvgl();
/** @brief Invalidate the current cloud transfer session */
void InvalidateSession();
/** @brief Stop transfer and hide progress UI */
void ApplyStopTransferUi();
/** @brief Request transfer stop */
void RequestStopTransfer(const char* why);
/** @brief Cloud transfer page cover key short press */
bool Cloud_OnVkKey(const char* key);
/** @brief Cloud transfer page cover key long press */
bool Cloud_OnVkKeyLongPress(const char* key);
/** @brief Cloud transfer page cover key release */
bool Cloud_OnVkKeyPressUp(const char* key);
/** @brief Cloud transfer page delete event */
void Cloud_OnScreenDeleted(lv_event_t* e);

/** @brief Stop transfer on the app thread and reboot the device */
void Cloud_RebootAfterStorageError();
