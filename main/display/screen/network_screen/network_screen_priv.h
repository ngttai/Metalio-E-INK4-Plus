#pragma once
#include "cloud_screen/ap/ap_transfer.h"

#include "network_screen/network_screen.h"

#include "screen_common.h"
#include "ui_scale.h"

#include <cstdint>
#include <atomic>
#include <string>
#include <vector>

#include <esp_event.h>
#include <esp_netif.h>
#include <esp_wifi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/event_groups.h>
#include <freertos/task.h>
#include <lvgl.h>

constexpr const char* TAG = "NetworkScreen";
constexpr const char* kScreenId = "network";

constexpr size_t kMaxSsidLen = 32;
constexpr size_t kMaxPasswordLen = 64;
constexpr int kPageSizeFallback = 7;
constexpr int kRestartCountdownSec = 3;

// Source values match 397 network_screen; scaled proportionally to 470 via UiSx/UiSy
constexpr lv_coord_t kBodyPad = UiSx(12);
constexpr lv_coord_t kBodyRowGap = UiSy(8);
constexpr lv_coord_t kTabRowH = UiSy(48);
constexpr lv_coord_t kTabGap = UiSx(8);
constexpr lv_coord_t kTabBtnW = UiSx(120);
constexpr lv_coord_t kTabBtnH = UiSy(44);
constexpr lv_coord_t kFootRowGap = UiSy(6);
constexpr lv_coord_t kActionRowH = UiSy(44);
constexpr lv_coord_t kActionBtnW = UiSx(100);
constexpr lv_coord_t kActionBtnH = UiSy(40);
constexpr lv_coord_t kOverlayCardMargin = UiSx(80);
constexpr lv_coord_t kOverlayCardMinH = UiSy(96);
constexpr lv_coord_t kOverlayCardRadius = UiSx(12);
constexpr lv_coord_t kOverlayCardPad = UiSx(16);
constexpr lv_coord_t kOverlayBorderW = UiSx(2);
constexpr lv_coord_t kBtnRadius = UiSx(6);
constexpr lv_coord_t kBtnBorderW = UiSx(2);
constexpr lv_coord_t kRowPadHor = UiSx(4);
constexpr lv_coord_t kRowPadVer = UiSy(6);  // Gap between SSID and bottom divider; single line vertically centered by symmetric top/bottom padding
constexpr lv_coord_t kSavedActionBtnH = UiSy(40);  // Height of saved row "Set default/Delete" buttons
constexpr lv_coord_t kSavedDefBtnW = UiSx(88);
constexpr lv_coord_t kSavedDelBtnW = UiSx(72);
constexpr lv_coord_t kPwdPagePad = UiSx(12);
constexpr lv_coord_t kPwdPageRowGap = UiSy(10);
constexpr lv_coord_t kPwdBoxH = UiSy(64);
constexpr lv_coord_t kPwdBoxPadH = UiSx(10);
constexpr lv_coord_t kPwdBoxPadV = UiSy(10);
constexpr lv_coord_t kPwdBtnRowH = UiSy(48);
constexpr lv_coord_t kPwdBtnW = UiSx(140);
constexpr lv_coord_t kPwdBtnH = UiSy(44);

constexpr EventBits_t kBitScanDone = BIT0;
constexpr EventBits_t kBitConnected = BIT1;
constexpr EventBits_t kBitDisconnected = BIT2;

enum class Tab : uint8_t { kNearby = 0, kSaved = 1 };

struct ApItem {
    std::string ssid;
    int8_t rssi = -127;
    wifi_auth_mode_t authmode = WIFI_AUTH_OPEN;
};

struct UiWidgets {
    lv_obj_t* screen = nullptr;
    lv_obj_t* list_panel = nullptr;  // Scan/saved main panel
    lv_obj_t* status_lbl = nullptr;
    lv_obj_t* nearby_tab_btn = nullptr;
    lv_obj_t* saved_tab_btn = nullptr;
    lv_obj_t* scan_btn = nullptr;
    lv_obj_t* list = nullptr;
    lv_obj_t* page_lbl = nullptr;
    lv_obj_t* clear_btn = nullptr;
    // Password page (full screen, not a popup): SSID + input on top, keyboard below
    lv_obj_t* pwd_page = nullptr;
    lv_obj_t* pwd_ssid_lbl = nullptr;
    lv_obj_t* pwd_box = nullptr;   // Input box border container
    lv_obj_t* pwd_lbl = nullptr;   // Same as the dial page: display via label, avoiding heavyweight textarea
    lv_obj_t* pwd_keyboard = nullptr;
    lv_obj_t* status_overlay = nullptr;
    lv_obj_t* status_msg = nullptr;
};

struct NearbyClickCtx {
    char ssid[kMaxSsidLen + 1] = {};
    int authmode = 0;
};

struct SavedActionCtx {
    std::string ssid; // Locate by network name, so indices don't become stale after list reordering
};

struct ConnectCtx {
    std::string ssid;
    std::string password;
};

struct AsyncStatusMsg {
    uint32_t generation = 0; // Generation of the originating page
    char text[160] = {};
};

struct AsyncFailMsg {
    uint32_t generation = 0; // Generation of the originating page
    std::string title;
    std::string detail;
};

struct AsyncConnectionMsg {
    std::string ssid; // Connected network name
    uint32_t generation = 0; // Generation of the originating page
};

struct NetworkUiState {
    std::atomic<uint32_t> generation{0}; // Filter async results queued before a page switch
    UiWidgets ui{};
    std::vector<ApItem> scan_results;
    bool transfer_mode = false; // Provide LAN file transfer after connecting
    ApTransferInfo transfer_info{}; // URL of the started service
    std::atomic<bool> screen_active{false};
    bool wifi_initialized = false;
    bool ui_net_held = false;
    bool wifi_station_was_active = false;
    std::atomic<bool> scan_in_progress{false};
    std::atomic<bool> connect_in_progress{false};
    Tab tab = Tab::kNearby;
    int nearby_page = 0;
    int saved_page = 0;
    bool transfer_scan_pending = false; // Don't show the list until the scan result hint ends
    std::string transfer_scan_message; // Centered scan result hint
    lv_timer_t* transfer_scan_timer = nullptr; // Expand the list after the scan result hint ends
    int nearby_page_size = kPageSizeFallback;
    int saved_page_size = kPageSizeFallback;
    std::string retry_ssid; // Allow re-entering the saved network's password after connection failure
    std::string pending_ssid;
    wifi_auth_mode_t pending_authmode = WIFI_AUTH_OPEN;
    char password[kMaxPasswordLen + 1] = {};
    esp_netif_t* netif = nullptr;
    esp_event_handler_instance_t wifi_evt_inst = nullptr;
    esp_event_handler_instance_t ip_evt_inst = nullptr;
    EventGroupHandle_t evt_group = nullptr;
    uint8_t last_disconnect_reason = 0;
    lv_timer_t* restart_timer = nullptr;
    lv_timer_t* fail_close_timer = nullptr;
    int restart_remaining = 0;
    std::string restart_headline;
};

/** @brief Network screen UI singleton (clear in-progress first, then post to UI) */
NetworkUiState& Network_State();

/** @brief Rebuild current list page */
void Network_RebuildListPage();
/** @brief Auto-scan once on entry */
void Network_ScheduleScan();
/** @brief Schedule connecting to the given SSID */
void Network_ScheduleConnect(const std::string& ssid, const std::string& password);
/** @brief Open password page */
void Network_OpenPasswordPage(const std::string& ssid, wifi_auth_mode_t authmode);
/** @brief Close password page */
void Network_ClosePasswordPage();
/** @brief Close status mask */
void Network_CloseStatusOverlay();
/** @brief Open status mask */
void Network_OpenStatusOverlay(const char* msg);
/** @brief Open reboot countdown */
void Network_OpenRestartCountdown(const std::string& headline);
/** @brief Set Tab button selected style */
void Network_StyleTabBtn(lv_obj_t* btn, bool selected);
/** @brief Set scan button enabled style */
void Network_StyleScanBtn(bool enabled);
/** @brief Network screen UI font */
const lv_font_t* Network_UiFont();
/** @brief Whether the network screen is still alive */
bool Network_ScreenAlive();
/** @brief WiFi auth mode text */
const char* Network_AuthLabel(wifi_auth_mode_t mode);
/** @brief Disconnect reason text */
const char* Network_DisconnectReasonText(uint8_t reason);
/** @brief Remove object decorative border/shadow */
void Network_Strip(lv_obj_t* obj);
/** @brief Name can wrap to two lines: row height follows content, symmetric vertical padding avoids touching the divider, while keeping single/two lines vertically centered */
void Network_StyleWifiNameRow(lv_obj_t* row, lv_obj_t* name);
/** @brief Create uniformly styled button */
lv_obj_t* Network_MakeBtn(lv_obj_t* parent, const char* text, lv_coord_t w, lv_coord_t h, lv_event_cb_t cb,
                  void* user_data = nullptr);
/** @brief Post status text to the UI thread */
void Network_PostStatus(const char* text);
/** @brief Show scan result hint, then expand the WIFI grouped list when it ends */
void Network_PostScanResult(const char* text);
/** @brief Post list rebuild to the UI thread */
void Network_PostRebuildList();
/** @brief Post scan button enabled state */
void Network_PostScanBtnEnabled(bool enabled);
/** @brief Block AppIdle (no keep-network disconnect); standby timer still runs (Evaluate checks standby before SoftKeepNet) */
void Network_AcquireUiKeepNet();
/** @brief Release UI keep-network */
void Network_ReleaseUiKeepNet();
/** @brief Tear down WiFi scan/connect state when leaving the screen */
void Network_WifiTeardownForScreen();
/** @brief Total nearby network page count */
int Network_NearbyPageCount();
/** @brief Total saved network page count */
int Network_SavedPageCount();
/** @brief Build password input page */
void Network_BuildPasswordPage(lv_obj_t* parent, lv_coord_t top_y);
