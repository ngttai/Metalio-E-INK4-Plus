#pragma once

#include "standby_classic_priv.h"

/** @brief Notify weather UI listeners */
void StandbyClassic_NotifyWeatherListeners();
/** @brief Parse weather JSON */
bool StandbyClassic_ParseWeatherJson(const std::string& body, WeatherSnap& out, std::string& err);
/** @brief Fetch the weather body via HTTP */
bool StandbyClassic_HttpGetWeather(std::string& body_out, std::string& err_out);
/** @brief Ensure today's weather is cached while holding the lock */
void StandbyClassic_EnsureWeatherCachedLocked();
/** @brief Schedule the weather fetch worker */
void StandbyClassic_ScheduleWeatherEnsure();
/** @brief Post a weather UI refresh to LVGL */
void StandbyClassic_PostWeatherUi();
