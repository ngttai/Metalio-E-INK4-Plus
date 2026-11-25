#pragma once

#include "network_screen_priv.h"

/**
 * @brief Network page singleton state
 * @note Clear in-progress before posting to UI, so a queued Rebuild doesn't still see scanning and overwrite the result list
 */
NetworkUiState& Network_State();

/** @brief Open full-screen status mask */
void Network_OpenStatusOverlay(const char* msg);
/** @brief Create uniformly styled button */
lv_obj_t* Network_MakeBtn(lv_obj_t* parent, const char* text, lv_coord_t w, lv_coord_t h, lv_event_cb_t cb,
                          void* user_data);
/** @brief Whether the password input page is open */
bool Network_IsPasswordPageOpen();
/** @brief Close status mask */
void Network_CloseStatusOverlay();
/** @brief Whether the network page is still alive */
bool Network_ScreenAlive();
/** @brief Estimate entries per page from row height */
int Network_ComputeListPageSize(lv_coord_t row_h);
/** @brief Set Tab button selected style */
void Network_StyleTabBtn(lv_obj_t* btn, bool selected);
/** @brief WiFi auth mode text */
const char* Network_AuthLabel(wifi_auth_mode_t mode);
/** @brief Page unload: stop scan / release keep-network, etc. */
void Network_OnScreenUnload(lv_event_t* e);
/** @brief Remove scrollbar and scroll momentum */
void Network_Strip(lv_obj_t* obj);
/**
 * @brief WiFi name row style: can wrap to two lines, row height follows content, symmetric vertical padding, single/two lines vertically centered
 */
void Network_StyleWifiNameRow(lv_obj_t* row, lv_obj_t* name);
/** @brief Recompute nearby/saved entries per page from current row height */
void Network_RefreshPageSizes();
/** @brief Nearby list row height estimate: fill the space above the Refresh button before paging */
lv_coord_t Network_NearbyRowHEstimate();
/** @brief Saved row height estimate: includes action buttons, avoiding overfilling a page */
lv_coord_t Network_SavedRowHEstimate();
/** @brief Disconnect reason text */
const char* Network_DisconnectReasonText(uint8_t reason);
/** @brief Reboot countdown timer callback */
void Network_RestartTimerCb(lv_timer_t* timer);
/** @brief Open reboot countdown mask */
void Network_OpenRestartCountdown(const std::string& headline);
/** @brief Network page UI body font */
const lv_font_t* Network_UiFont();
/** @brief Update status mask text (when the mask is open) */
void Network_SetStatusOverlayText(const char* msg);
/** @brief Reboot task entry */
void Network_RebootTask(void* arg);
/** @brief UI body text height */
lv_coord_t Network_UiLineH();
/** @brief Refresh button style (disabled while scanning, etc.) */
void Network_StyleScanBtn(bool enabled);
