#pragma once

#include "screen_common.h"
#include "ui_scale.h"
#include "vk_key_handler.h"

#include "lv_adapter_display.h"

#include <cstdint>

constexpr const char* TAG = "ScreenCommon";
constexpr const char* kHomeScreen = "home"; // Home screen name
constexpr int kMaxBack = 8; // Back stack depth
// Source values match 397 screen_common; scaled proportionally to 470 via UiSx/UiSy
constexpr lv_coord_t kStatusPadV = UiSy(8);
constexpr lv_coord_t kStatusPadH = UiSx(8);
constexpr lv_coord_t kStatusTextNudgeY = UiSy(4); // Vertical fine-tune of the top bar text
constexpr lv_coord_t kStatusNetHitW = UiSx(56);
constexpr lv_coord_t kStatusNetHitMinH = UiSy(44);
constexpr lv_coord_t kStatusTextReserveW = UiSx(200);
constexpr lv_coord_t kBatteryPctMarginL = UiSx(6);
constexpr lv_coord_t kBatteryPctNudgeY = UiSy(2);
constexpr lv_coord_t kBatteryIconMarginL = UiSx(-2);
constexpr lv_coord_t kLowBatteryBottom = UiSy(8);
constexpr lv_coord_t kLowBatteryRadius = UiSx(4);
constexpr uint64_t kPaintCoalescePendingFallbackUs = 120000; // Fallback timeout for coalesced redraw

extern bool ScreenCommon_on_home; // Whether on the home screen
extern ScreenFactory ScreenCommon_back_stack[kMaxBack]; // Back stack
extern int ScreenCommon_back_depth; // Back stack depth

/** @brief Clear the back stack */
void ScreenCommon_ClearBackStack();
/** @brief Push a back factory */
void ScreenCommon_PushBackFactory(ScreenFactory factory);
