#pragma once

#include "standby_screen/standby_classic.h"
#include "ui_scale.h"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <lvgl.h>

constexpr const char* TAG = "StandbyClassic";
// Source values match 397 standby_classic; scaled proportionally to 470 via UiSx/UiSy
constexpr lv_coord_t kSidePad = UiSx(28);
constexpr lv_coord_t kMetaGap = UiSx(16);
constexpr lv_coord_t kMetaSplitW = UiSx(2);
constexpr lv_coord_t kWeatherIcon = UiSx(70);
constexpr lv_coord_t kWeatherGap = UiSx(12);
constexpr lv_coord_t kCalendarIconW = UiSx(62);
constexpr lv_coord_t kCalendarIconH = UiSy(59);
constexpr lv_coord_t kCalendarGap = UiSx(12);
constexpr lv_coord_t kHomeBtnH = UiSy(60);
constexpr lv_coord_t kTodoRowPad = UiSx(10);
constexpr lv_coord_t kTodoGap = UiSy(8);
constexpr lv_coord_t kTodoLineGap = UiSy(6);
constexpr lv_coord_t kSectionGap = UiSy(48);
constexpr lv_coord_t kHeroSectionGap = UiSy(20);
constexpr lv_coord_t kHeroInnerGap = UiSy(4);
constexpr lv_coord_t kTopPad = UiSy(12);
// Width fills the drawable area; height keeps the source image 424x202 aspect ratio
constexpr lv_coord_t kCatW = DISPLAY_WIDTH;
constexpr lv_coord_t kCatH = (202 * DISPLAY_WIDTH + 424 / 2) / 424;
constexpr lv_coord_t kBubbleW = UiSx(316);
constexpr lv_coord_t kBubbleH = UiSy(94);
constexpr lv_coord_t kMenuIcon = UiSx(30);
constexpr lv_coord_t kBorderW = UiSx(2);
constexpr int kMaxTodos = 3;
constexpr int kHttpTimeoutMs = 15000;
constexpr int kWorkerStack = 10 * 1024;
constexpr const char* kWeatherNs = "weather";
constexpr int kMaxWeatherListeners = 2;

struct WeatherPhenom {
    const char* code;
    const char* zh;
    const char* en_day;
    const char* en_night;
};

struct WeatherSnap {
    bool valid = false;
    bool has_temp = false;
    int temp = 0;
    char text[32] = {};
    char icon_code[8] = {};
    char lunar[24] = {};
};

struct TodoItem {
    char title[96] = {};
    char status[16] = {};
    char plan_date[16] = {};
    char plan_time[16] = {};
};

struct StandbyClassicUiState {
    lv_obj_t* date_lbl = nullptr;
    lv_obj_t* lunar_lbl = nullptr;
    lv_obj_t* meta_split = nullptr;
    lv_obj_t* weather_row = nullptr;
    lv_obj_t* weather_icon = nullptr;
    lv_obj_t* weather_text = nullptr;
    lv_obj_t* weather_temp = nullptr;
    lv_obj_t* todo_host = nullptr;
    lv_obj_t* home_btn = nullptr;
};

extern const WeatherPhenom kPhenoms[];
/** @brief Get the classic standby UI state */
StandbyClassicUiState& StandbyClassic_State();
extern bool StandbyClassic_alive; // Whether classic standby is alive
extern bool StandbyClassic_as_overlay; // Whether in overlay mode
extern WeatherSnap StandbyClassic_weather; // RAM weather snapshot
extern char StandbyClassic_weather_day[9]; // Weather date YYYYMMDD
extern std::mutex StandbyClassic_weather_mu; // Weather lock
extern TaskHandle_t StandbyClassic_fetch_task; // Fetch task
extern std::atomic<bool> StandbyClassic_busy; // Fetch busy
extern std::vector<TodoItem> StandbyClassic_todos; // Todo cache
extern StandbyClassicWeatherUiListener StandbyClassic_weather_listeners[kMaxWeatherListeners]; // Listener table

/** @brief Weather text font */
const lv_font_t* StandbyClassic_WeatherFont();
/** @brief Todo area font */
const lv_font_t* StandbyClassic_TodoFont();
/** @brief Whether the condition code is known */
bool StandbyClassic_CodeKnown(const char* code);
/** @brief Map weather text to a condition code */
const char* StandbyClassic_MapTextToCode(const char* text);
/** @brief Localized weather condition text */
const char* StandbyClassic_LocalizedPhenomText(const WeatherSnap& snap);
/** @brief Short weekday name */
const char* StandbyClassic_WeekdayShortName(int wday);
/** @brief Format the condition code for display */
void StandbyClassic_FormatPhenomCode(char* out, size_t out_len, int n);
/** @brief Format today's date string */
bool StandbyClassic_FormatToday(char* out, size_t out_len);
/** @brief Whether the RAM weather is for today */
bool StandbyClassic_WeatherRamIsToday();
/** @brief Copy the RAM weather snapshot */
WeatherSnap StandbyClassic_WeatherRamCopy();
/** @brief Write the RAM weather snapshot */
void StandbyClassic_WeatherRamStore(const WeatherSnap& snap, const char* day);
/** @brief Load weather from NVS */
bool StandbyClassic_LoadWeatherFromNvs(WeatherSnap& out, char* day_out, size_t day_len);
/** @brief Write weather to NVS */
void StandbyClassic_SaveWeatherToNvs(const WeatherSnap& snap, const char* day);
/** @brief Apply weather to the UI */
void StandbyClassic_ApplyWeatherUi();
/** @brief Fill todos from checklist_cache */
void StandbyClassic_ApplyTodosFromCache();
/** @brief Schedule a weather fetch */
void StandbyClassic_ScheduleWeatherEnsure();
