#pragma once

#include <cstdint>

// Body 3x3 touch zones (NVS namespace "reader" / key "tap_zones"):
// Row-major cells 0..8; default left column previous page, middle column menu, right column next page.
// Actions: none / previous page / menu / next page / back / TOC / full refresh once / bookmark / font / settings.
// Reads use the RAM cache; the first Ensure must be on a DRAM stack; saving runs in an internal-RAM-stack task.

// Action numbers are stored in NVS; new actions must be appended and existing numbers must not change.
enum class BookTapZoneAction : uint8_t {
    kNone = 0, // No action
    kPrev = 1, // Previous page
    kMenu = 2, // Wake the menu
    kNext = 3, // Next page
    kBack = 4, // Back
    kToc = 5, // Open TOC
    kFullRefresh = 6, // Full EPD refresh once on the next frame
    kBookmarks = 7, // Open bookmarks
    kFontSettings = 8, // Open font settings
    kSettings = 9, // Open reading settings
    kCount = 10, // Action count
};

constexpr int kBookTapZoneCellCount = 9;

/** @brief Ensure touch zone config is loaded */
void BookTapZonesEnsureLoaded();

/** @brief Get the action of a cell */
BookTapZoneAction BookTapZonesActionAt(int cell);
/**
 * @brief Update a zone action and request an async save, keeping at least one menu wake zone
 * @param cell Zone index, range 0 to kBookTapZoneCellCount - 1
 * @param action Zone action
 * @return true when the config is accepted; false on invalid params or when removing the last menu zone
 * @note Returning true does not mean the async save has completed
 */
bool BookTapZonesSetAction(int cell, BookTapZoneAction action);
/** @brief Check whether the current zones match the default config. */
bool BookTapZonesIsDefault();
/** @brief Restore default zones and request an async save */
void BookTapZonesResetDefaults();

/** @brief Cell hit by screen coordinates; returns -1 if w/h<=0. Right/bottom open interval: col = min(2, x*3/w). */
int BookTapZonesHit(int x, int y, int w, int h);
