#pragma once

#include "home_hero_priv.h"

/** @brief Get HomeHero UI state */
HomeHeroUiState& HomeHero_State();
/** @brief Slash large time font */
const lv_font_t* HomeHero_SlashTimeFont();
/** @brief Weather text font */
const lv_font_t* HomeHero_WeatherFont();
/** @brief Weekday display name */
const char* HomeHero_WeekdayName(int wday);
/** @brief Format classic clock date string */
void HomeHero_FormatClassicClock(char* time_buf, size_t time_len, char* date_buf, size_t date_len);
/** @brief Format slash clock fields */
void HomeHero_FormatSlashClock(char* hour_buf, size_t hour_len, char* min_buf, size_t min_len,
                               char* date_buf, size_t date_len, char* wday_buf, size_t wday_len);
/** @brief Refresh clock display */
void HomeHero_RefreshClock(bool force);
/** @brief Fill widgets from weather snapshot */
void HomeHero_FillWeatherWidgets(const StandbyClassicWeatherView& snap);
/** @brief Apply weather UI (icon and text) */
void HomeHero_ApplyWeatherUi();
/** @brief Weather change listener callback */
void HomeHero_OnWeatherListener();
/** @brief Clock timer callback */
void HomeHero_OnClockTimer(lv_timer_t* timer);
