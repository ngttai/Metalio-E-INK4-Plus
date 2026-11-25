#pragma once

#include "lvgl.h"

#include "fontpack_lvgl.h"
#include "ui_scale.h"

#include <cstdint>

// Source values match 397 settings_screen; scaled proportionally to 470 via UiSx/UiSy
constexpr lv_coord_t kSettingsBodyPad = UiSx(10); // Settings page content area padding
constexpr lv_coord_t kSettingsTabW = UiSx(120); // Sidebar tab width
constexpr lv_coord_t kSettingsTabH = UiSy(44); // Sidebar tab height
constexpr lv_coord_t kSettingsTabGap = UiSy(8); // Tab spacing
constexpr lv_coord_t kSettingsSplitLineW = UiSx(2); // Section divider width
constexpr lv_coord_t kSettingsContentPad = UiSx(14); // Right content area padding
constexpr lv_coord_t kSettingsOptionH = UiSy(48); // Selectable option row height
constexpr lv_coord_t kSettingsOptionGap = UiSy(12); // Option spacing
constexpr lv_coord_t kSettingsBorderW = UiSx(2); // Border width
constexpr lv_coord_t kSettingsOptionRadius = UiSx(8);
constexpr lv_coord_t kSettingsOptionPad = UiSx(8);
constexpr lv_coord_t kSettingsBrightBtnW = UiSx(96);
constexpr lv_coord_t kSettingsInfoRowH = UiSy(56);
constexpr lv_coord_t kSettingsInfoRowGap = UiSy(8);
constexpr lv_coord_t kSettingsInfoRowPadH = UiSx(12);
constexpr lv_coord_t kSettingsInfoRowPadV = UiSy(8);

/** @brief Selectable button look: selected is white text on black / unselected is black text on white with border */
void SettingsStyleSelectable(lv_obj_t* btn, lv_obj_t* lbl, bool selected);

constexpr lv_coord_t kSettingsBrightnessButtonW = UiSx(48);
constexpr lv_coord_t kSettingsBrightnessButtonH = UiSy(38);
constexpr lv_coord_t kSettingsBrightnessSliderGap = UiSx(18);
void SettingsStyleBrightnessButton(lv_obj_t* button);

/** @brief Create a full-row selectable option */
lv_obj_t* SettingsCreateSelectableOption(lv_obj_t* parent, const char* title, lv_event_cb_t cb,
                                         intptr_t user_data);
