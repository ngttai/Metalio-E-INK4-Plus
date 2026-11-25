#pragma once
#include <memory>
#include <string>
#include "app_api.h"

struct AppAudioRecorder;

/** @brief Create the app private single recording slot; probe for a saved recording in the background */
std::shared_ptr<AppAudioRecorder> AppRecordCreate(const std::string& storage_key);

/** @brief Query recording formats and input parameters supported by the current hardware */
int AppRecordCaps(xz_app_audio_caps_t* result);

/** @brief Accept a new recording, write to a temporary file, and replace the previous one after a successful stop */
int AppRecordStart(const std::shared_ptr<AppAudioRecorder>& recorder);

/** @brief Pause or resume writing; input keeps draining while paused and microphone ownership is kept */
int AppRecordPause(const std::shared_ptr<AppAudioRecorder>& recorder, bool paused);

/** @brief Request recording stop and save asynchronously */
int AppRecordStop(const std::shared_ptr<AppAudioRecorder>& recorder);

/** @brief Get state, valid recording duration and saved file path */
int AppRecordStatus(const std::shared_ptr<AppAudioRecorder>& recorder, xz_app_record_status_t* result);

/** @brief Query whether still preparing, recording or saving */
bool AppRecordBusy(const std::shared_ptr<AppAudioRecorder>& recorder);

/** @brief Update foreground state; on losing foreground, finish and save the current recording */
void AppRecordForeground(const std::shared_ptr<AppAudioRecorder>& recorder, bool foreground);

/** @brief Close the host session, save and return resources in the background, without referencing ELF memory */
void AppRecordClose(const std::shared_ptr<AppAudioRecorder>& recorder);
