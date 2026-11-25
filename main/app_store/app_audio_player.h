#pragma once
#include <memory>
#include "app_api.h"
#include "app_store.h"

struct AppAudioPlayer;

/** @brief Create a host audio session bound to the loaded app; does not start background playback */
std::shared_ptr<AppAudioPlayer> AppAudioCreate(const AppStore::Item& item);

/** @brief Query the formats, sources and output parameters actually supported by the host */
int AppAudioGetCaps(xz_app_audio_caps_t* result);

/** @brief Accept a playback request and open the file, decode and output in the background */
int AppAudioPlay(std::shared_ptr<AppAudioPlayer>& player, const xz_app_audio_config_t* config);

/** @brief Pause or resume current playback; pausing closes the file and returns the audio hardware */
int AppAudioPause(const std::shared_ptr<AppAudioPlayer>& player, bool paused);

/** @brief Request stop of current playback; the background task cleans up itself, without referencing ELF callbacks */
int AppAudioStop(const std::shared_ptr<AppAudioPlayer>& player);

/** @brief Update foreground state; file and audio access are paused when leaving the page or in standby */
void AppAudioSetForeground(const std::shared_ptr<AppAudioPlayer>& player, bool foreground);

/** @brief Asynchronously update system volume, range 0-100 */
int AppAudioSetVolume(uint32_t volume);

/** @brief Query playback state and system volume, copied according to the caller's struct capacity */
int AppAudioGetStatus(const std::shared_ptr<AppAudioPlayer>& player, xz_app_audio_status_t* result);

/** @brief Query whether the background playback session is still alive, including pause and stop cleanup */
bool AppAudioBusy(const std::shared_ptr<AppAudioPlayer>& player);
