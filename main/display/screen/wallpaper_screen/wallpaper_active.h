#pragma once

#include <cstddef>
#include <string>

// Wallpaper enable state: NVS stores file name and display mode, UI reads the in-memory cache.
// Do not access NVS in the LVGL task; the cache is maintained by hydrate / Set*.

/** @brief Name of the currently enabled power-off wallpaper; empty if not hydrated or file missing. */
std::string Wallpaper_GetActiveFilename();

/** @brief Name of the currently enabled standby wallpaper; empty if not hydrated or file missing. */
std::string Wallpaper_GetStandbyFilename();
/** @brief Current reading background file name; empty if not configured or file missing. */
std::string Wallpaper_GetReadingFilename();
/** @brief Set the reading background file; call only from non-LVGL tasks. */
bool Wallpaper_SetReadingFromFile(const char* path, std::string& err_out);
/** @brief Clear the reading background file selection; call only from non-LVGL tasks. */
void Wallpaper_ClearReadingWallpaper();
/** @brief Resolve the reading background path; call only from background tasks. */
bool Wallpaper_TryResolveReadingWallpaperPath(char* out_path, size_t out_len);

/** @brief Whether a standby wallpaper is configured; selection is kept while SD is not mounted and validated by hydrate after mounting. */
bool Wallpaper_HasStandbySelection();

/** @brief Query whether the given wallpaper overlays the current UI; true means standby, false means power-off. */
bool Wallpaper_IsOverlay(bool for_standby);

/** @brief Whether this is the power-off wallpaper file name */
bool Wallpaper_IsActiveFilename(const char* filename);
/** @brief Whether this is the standby wallpaper file name */
bool Wallpaper_IsStandbyFilename(const char* filename);

/**
 * @brief Set the power-off wallpaper; call only from non-LVGL tasks
 * @param overlay If true, overlay the current UI; otherwise show a full-screen wallpaper
 */
bool Wallpaper_SetActiveFromFile(const char* path_or_name, std::string& err_out, bool overlay = false);

/**
 * @brief Set the standby wallpaper; call only from non-LVGL tasks
 * @param overlay If true, overlay the current UI; otherwise show a full-screen wallpaper
 */
bool Wallpaper_SetStandbyFromFile(const char* path_or_name, std::string& err_out, bool overlay = false);

/** @brief Clear the power-off wallpaper enable state and restore the default power-off image. */
void Wallpaper_ClearShutdownWallpaper();

/** @brief Clear the standby wallpaper enable state and restore the default standby page. */
void Wallpaper_ClearStandbyWallpaper();

/** @brief When deleting a wallpaper, also clear all enable states referencing that file. */
void Wallpaper_ClearActiveIfMatches(const char* filename);

/** @brief Resolve the currently enabled power-off wallpaper path; returns true if the file exists. */
bool Wallpaper_TryResolveActiveWallpaperPath(char* out_path, size_t out_len);

/** @brief Resolve the currently enabled standby wallpaper path; returns true if the file exists. */
bool Wallpaper_TryResolveStandbyWallpaperPath(char* out_path, size_t out_len);

using Wallpaper_HydrateDoneFn = void (*)(void* user);
/** @brief Hydrate the wallpaper selection cache from NVS; if already ready, only invoke the callback. */
void Wallpaper_RequestHydrateFromNvs(Wallpaper_HydrateDoneFn done, void* user);

/** @brief Hydrate the cache synchronously; only allowed from non-LVGL tasks. */
void Wallpaper_HydrateFromNvsNow();
