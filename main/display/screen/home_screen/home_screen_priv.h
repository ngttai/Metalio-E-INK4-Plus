#pragma once

#include "home_screen.h"
#include "ui_scale.h"
#include "display_orient.h"

#include <cstdint>
#include <string>
#include <vector>

#include <lvgl.h>

// The px source values below match 397 home_screen.cc, mapped to the 470 drawable area via UiSx/UiSy
// Top bar height always comes from ScreenCreateStatusBar; don't define a separate HOME_STATUS_BAR_H
constexpr lv_coord_t HOME_APPS_PAD_TOP = UiSy(16);
constexpr lv_coord_t HOME_APPS_PAD_BOT = UiSy(16);
constexpr lv_coord_t HOME_APPS_LIFT = UiSy(48);
constexpr lv_coord_t HOME_APP_CARD_MARGIN_H = UiSx(38);
constexpr lv_coord_t HOME_APP_CARD_GAP_COL = UiSx(28);
constexpr lv_coord_t HOME_APP_CARD_GAP_ROW = UiSy(41);
// Three columns fill the drawable width (same structure as 38/116/28 filling 480 on 397)
static inline lv_coord_t HomeAppCardWidth() {
    return (DisplayUiContentW() - 2 * HOME_APP_CARD_MARGIN_H - 2 * HOME_APP_CARD_GAP_COL) / 3;
}
constexpr lv_coord_t HOME_APP_CARD_H = UiSy(136);
constexpr lv_coord_t HOME_APP_CARD_ICON_PAD_TOP = UiSy(10);
constexpr lv_coord_t HOME_APP_CARD_NAME_PAD_BOT = UiSy(10);
constexpr lv_coord_t HOME_APP_CARD_BORDER_W = UiSx(4);
constexpr lv_coord_t HOME_PAGE_INDICATOR_H = UiSy(36);
#define HOME_APPS_VISIBLE_ROWS 2 // 3 columns x 2 rows per page
#define HOME_SLASH_ROWS 3
constexpr lv_coord_t HOME_SLASH_SIDE_PAD = UiSx(16);
constexpr lv_coord_t HOME_SLASH_ROW_GAP = UiSy(10);
constexpr lv_coord_t HOME_SLASH_BOTTOM_PAD = UiSy(38);
constexpr lv_coord_t HOME_SLASH_SLANT = UiSx(22);
constexpr lv_coord_t HOME_SLASH_COL_GAP = HOME_SLASH_ROW_GAP;
constexpr lv_coord_t HOME_SLASH_PAD_OUTER = UiSx(18);
constexpr lv_coord_t HOME_SLASH_PAD_V = UiSy(8);
constexpr lv_coord_t HOME_SLASH_PAD_SLANT = UiSx(10);
constexpr lv_coord_t HOME_SLASH_PAD_COL = UiSx(14);
constexpr lv_coord_t HOME_SLASH_NAME_NUDGE_R = UiSx(12);
constexpr lv_coord_t HOME_SLASH_BORDER_W = UiSx(4);
constexpr lv_coord_t HOME_SLASH_ROW_MIN_H = UiSy(110);
#define HOME_APP_CARD_STYLE_DEFAULT HomeScreen::kCardStyleBorder // Default home theme: black outline

constexpr const char* TAG = "HomeScreen";
constexpr const char* kScreenId = "home";
constexpr lv_coord_t kCardRadius = UiSx(20);
constexpr int kColsPerRow = 3;
constexpr int kRowsPerPage = HOME_APPS_VISIBLE_ROWS;
constexpr int kAppsPerPage = kColsPerRow * kRowsPerPage;
constexpr int kDitherW = 8;
constexpr int kDitherH = 8;
constexpr uint8_t kBayer4[4][4] = {
    {0, 8, 2, 10},
    {12, 4, 14, 6},
    {3, 11, 1, 9},
    {15, 7, 13, 5},
};
constexpr int kBayerThreshold = 2;

struct AppEntry {
    const char* icon_path;
    const char* (*name)();
    lv_obj_t* (*create)();
    std::string installed_id; // Installed app ID; empty for built-in apps
    std::string installed_name; // Installed app Chinese name
    std::string installed_name_en; // Installed app English name
};

extern uint8_t Home_gray_dither_l8[kDitherW * kDitherH];
extern lv_image_dsc_t Home_gray_dither_img;
extern bool Home_gray_dither_ready;
extern std::vector<AppEntry> kApps;
extern std::vector<AppEntry> kSlashApps;
extern int kTotalApps;
extern int kSlashAppCount;
/** @brief Get built-in or installed app name for the current language */
const char* Home_AppLabel(const AppEntry& entry);
extern lv_obj_t* Home_apps;
extern lv_obj_t* Home_page_lbl;
extern lv_obj_t* Home_scr;
extern int Home_page;
extern bool Home_slash_layout;
extern lv_coord_t Home_slash_apps_h;
extern int Home_card_style;
extern bool Home_card_style_ready;

/** @brief Gray halftone texture image */
const lv_image_dsc_t* Home_GrayDitherImg();
/** @brief Set app card appearance by style */
void Home_ApplyCardStyle(lv_obj_t* cell, int style);
/** @brief App name: Checklist */
const char* Home_AppNameTask();
/** @brief App name: Baiwen */
const char* Home_AppNameAssistant();
/** @brief App name: Library */
const char* Home_AppNameBook();
/** @brief App name: Wallpaper */
const char* Home_AppNameWallpaper();
/** @brief App name: Cloud */
const char* Home_AppNameCloud();
/** @brief App name: Settings */
const char* Home_AppNameSettings();
/** @brief Create classic-layout app cell */
lv_obj_t* Home_CreateAppCell(lv_obj_t* parent, const AppEntry& entry, int card_style);
/** @brief Create slash-layout app cell */
void Home_CreateSlashAppCell(lv_obj_t* row, const AppEntry& entry, int row_i, int col, lv_coord_t row_h,
                             lv_coord_t cell_w);
/** @brief Fill slash-layout app page */
void Home_FillSlashAppsPage();

/** @brief Return icon of a built-in or installed app; a theme fallback resource can be specified */
const void* Home_AppIcon(const AppEntry& entry, const char* fallback = nullptr);
