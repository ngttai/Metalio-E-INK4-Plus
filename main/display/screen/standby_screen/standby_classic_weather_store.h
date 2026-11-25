#pragma once

#include "standby_classic_priv.h"

/** @brief Weather text font */
const lv_font_t* StandbyClassic_WeatherFont();
/** @brief Map weather text to a condition code */
const char* StandbyClassic_MapTextToCode(const char* text);
/** @brief Short weekday name */
const char* StandbyClassic_WeekdayShortName(int wday);
/** @brief Format today's date string */
bool StandbyClassic_FormatToday(char* out, size_t out_len);
/** @brief Look up the weather condition table entry by condition code */
const WeatherPhenom* StandbyClassic_FindPhenomByCode(const char* code);
/** @brief Get the classic standby UI state */
StandbyClassicUiState& StandbyClassic_State();
/** @brief Todo area font */
const lv_font_t* StandbyClassic_TodoFont();
/** @brief Copy the weather snapshot in RAM */
WeatherSnap StandbyClassic_WeatherRamCopy();
/** @brief Format the condition code for display */
void StandbyClassic_FormatPhenomCode(char* out, size_t out_len, int n);
/** @brief Localized weather condition text */
const char* StandbyClassic_LocalizedPhenomText(const WeatherSnap& snap);
/** @brief Whether the RAM weather is for today */
bool StandbyClassic_WeatherRamIsToday();
/** @brief Load weather from NVS */
bool StandbyClassic_LoadWeatherFromNvs(WeatherSnap& out, char* day_out, size_t day_len);
/** @brief Write the RAM weather snapshot */
void StandbyClassic_WeatherRamStore(const WeatherSnap& snap, const char* day);
/** @brief Write weather to NVS */
void StandbyClassic_SaveWeatherToNvs(const WeatherSnap& snap, const char* day);
/** @brief Whether the condition code is known */
bool StandbyClassic_CodeKnown(const char* code);
