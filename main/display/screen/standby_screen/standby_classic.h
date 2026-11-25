#pragma once

#include <cstddef>

#include "lvgl.h"

// Classic standby UI (date / weather / todos). Called only by the StandbyScreen entry when no standby wallpaper is found.
// Weather RAM/NVS can be reused read-only by the home Hero etc. (StandbyClassic_CopyWeatherView + listener); do not share UI pointers.

struct StandbyClassicWeatherView {
    bool valid = false;
    bool has_temp = false;
    int temp = 0;
    char text[32] = {};
    char icon_code[8] = {};
    char lunar[24] = {};
};

/** @brief Build classic standby widgets on root; when as_overlay=true hide the back-home button and make todos non-clickable. */
void StandbyClassic_Build(lv_obj_t* root, bool as_overlay);

/** @brief Start date fill + weather/list refresh (must be after Build). */
void StandbyClassic_StartRuntime();

/** @brief Stop runtime refresh; may be called repeatedly. */
void StandbyClassic_StopRuntime();

/** @brief Clear UI pointers and todos (after the overlay is deleted or the page is unloaded). */
void StandbyClassic_Teardown();

/** @brief Ensure today's weather is cached (may read NVS; HTTP if missing); do not call in the LVGL task. */
void StandbyClassic_EnsureWeatherCached();

/** @brief Copy today's weather RAM while holding the lock; returns false if there is no valid cache. */
bool StandbyClassic_CopyWeatherView(StandbyClassicWeatherView* out);

/** @brief Callback on the LVGL task after the weather cache updates (in the same async as classic ApplyWeatherUi). */
using StandbyClassicWeatherUiListener = void (*)();
/** @brief Register a weather UI update listener */
void StandbyClassic_AddWeatherUiListener(StandbyClassicWeatherUiListener cb);
/** @brief Remove a weather UI update listener */
void StandbyClassic_RemoveWeatherUiListener(StandbyClassicWeatherUiListener cb);

/** @brief If today is not cached, schedule the core0 worker to fetch weather (may be called repeatedly, deduplicated internally). */
void StandbyClassic_RequestWeatherEnsure();

/**
 * @brief Lunar subline text: Chinese uses lunar_zh; English and others use today's short weekday name
 * @param lunar_zh Lunar date from the API (may be empty)
 */
void StandbyClassic_FormatLunarOrWeekday(char* out, size_t out_len, const char* lunar_zh);
