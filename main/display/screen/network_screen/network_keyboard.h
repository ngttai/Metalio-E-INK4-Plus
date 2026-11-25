#pragma once

#include "network_screen_priv.h"

/** @brief Password page cancel */
void Network_OnPwdCancel(lv_event_t* e);
/** @brief Clear the current password buffer */
void Network_ClearPassword();
/** @brief Refresh password and trailing static I cursor */
void Network_RefreshPasswordDisplay();
/** @brief Build WiFi password input page */
void Network_BuildPasswordPage(lv_obj_t* parent, lv_coord_t top_y);
/** @brief Open the password page for the given SSID */
void Network_OpenPasswordPage(const std::string& ssid, wifi_auth_mode_t authmode);
/** @brief Password page connect button */
void Network_OnPwdConnect(lv_event_t* e);
/** @brief Close the password page and clean up temporary UI */
void Network_ClosePasswordPage();
/** @brief Delete one character from the password buffer */
void Network_BackspacePassword();
/** @brief Append text to the password buffer */
void Network_AppendToPassword(const char* text);
