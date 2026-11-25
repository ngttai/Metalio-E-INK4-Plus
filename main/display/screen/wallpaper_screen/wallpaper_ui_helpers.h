#pragma once

#include <string>
#include <cstddef>
#include <cstdint>

#include <lvgl.h>

namespace reader { enum class ImageDecodeError : uint8_t; }

/** @brief Wallpaper page UI font */
const lv_font_t* Wallpaper_UiFont();
/** @brief Stacked child rows must have hard-coded height: get_height(parent) is often 0 at creation, making the whole row invisible */
lv_coord_t Wallpaper_ContentWidth();
/** @brief Lay out in two rows by pixel width where possible, so long file names do not leave the first row blank. */
std::string Wallpaper_LayoutTitleTwoLines(const char* text, const lv_font_t* font, lv_coord_t max_w);
/** @brief Disable scrolling */
void Wallpaper_DisableScroll(lv_obj_t* obj);
/** @brief Close the current wallpaper dialog and return to the preview. */
void Wallpaper_CloseDialog();
/** @brief Format the wallpaper decode failure hint in the current language with a unified error code. */
void Wallpaper_FormatDecodeFailure(char* out, size_t capacity, reader::ImageDecodeError error);
/** @brief Case-insensitive suffix check */
bool EndsWithIgnoreCase(const char* name, const char* ext);
/** @brief Whether the image can be listed */
bool IsListableFile(const char* name);
/** @brief Action button style */
void StyleActionBtn(lv_obj_t* btn, lv_obj_t* lbl, bool filled, bool enabled);
/** @brief Refresh preview metadata */
void UpdatePreviewMeta();
/** @brief Refresh enable button state */
void UpdateEnableButtonUi();
/** @brief Refresh delete button state */
void UpdateDeleteButtonUi();
/** @brief Create the badge base; the padding between outer and inner frames is used to draw the icon. */
lv_obj_t* MakeTipBadge(lv_obj_t* parent);
/** @brief Badge for the power-off wallpaper: power button. */
void DrawPowerTipIcon(lv_obj_t* parent);
/** @brief Badge for the standby wallpaper: crescent moon. */
void DrawMoonTipIcon(lv_obj_t* parent);
/** @brief Wallpaper page centered hint */
void Wallpaper_ShowMessage(lv_obj_t* host, const char* text);
