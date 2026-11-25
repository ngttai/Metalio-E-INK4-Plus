#pragma once

#include "lvgl.h"

/** @brief Auto test: hold to talk / release to play */
void SettingsTestAudio_BuildRow(lv_obj_t* parent, lv_obj_t* root_scr);
void SettingsTestAudio_OnLoad();
void SettingsTestAudio_Teardown();
