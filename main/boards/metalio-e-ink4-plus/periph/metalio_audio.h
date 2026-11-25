#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <esp_err.h>

class AudioCodec;

/**
 * @brief Return the board AudioCodec (forwards Board::GetAudioCodec)
 */
AudioCodec* MetalioAudio_GetCodec();

/**
 * @brief Initialize UART and start background mode configuration; no P14 reset at boot
 * @param on_boot_reset_done Called once when the startup flow ends; also called on init failure to release waiters
 */
void MetalioAudio_Init(void (*on_boot_reset_done)());
/**
 * @brief Request background init; not restarted after retries are exhausted in the same power cycle
 */
void MetalioAudio_RequestModeInit();
constexpr int kMetalioAudioInitWaitMs = 20000; // Max time background callers wait for init

/**
 * @brief Invalidate the confirmed audio mode when power is turned off
 */
void MetalioAudio_OnPowerOff();
/**
 * @brief Record the power restore time, so background init can wait for power to stabilize
 */
void MetalioAudio_OnPowerRestored();

/**
 * @brief Wait for AT mode 1 to be ready
 * @param timeout_ms Max wait in ms; waiting is only for background tasks
 * @param still_needed Optional condition to keep waiting; waiting ends immediately when it becomes false
 * @return true if ready and the keep-waiting condition still holds
 */
bool MetalioAudio_WaitModeReady(int timeout_ms = 2000, std::function<bool()> still_needed = {});

/**
 * @brief Start the codec if the mode is ready, otherwise request background init and return immediately
 * @return true if started; false if not ready yet or start failed
 */
bool MetalioAudio_EnsureStarted();

/**
 * @brief An explicit SET MODE 1 success response has been received in the current power cycle
 */
bool MetalioAudio_ModeReady();

enum class MetalioAudioState {
    NotReady, // Init not started or hardware not yet powered
    Initializing, // Resetting or waiting for mode response
    Ready, // Mode confirmed for the current power cycle
    Failed // Init failed in the current power cycle
};

/** @brief Query the audio init state of the current power cycle, without triggering init or reset. */
MetalioAudioState MetalioAudio_GetState();

/** @brief Send a Bluetooth version query without blocking; returns ESP_ERR_TIMEOUT when a UART transaction is busy. */
esp_err_t MetalioAudio_QueryVersion();
/** @brief Copy the most recently received valid Bluetooth version; a new query clears the old value; returns false if none received yet or buffer too small. */
bool MetalioAudio_GetVersion(char* version, size_t capacity);

/**
 * @brief Set the board power amplifier enable state
 * @return ESP_OK on success, the board driver error on failure
 */
esp_err_t MetalioAudio_SetPa(bool on);

/**
 * @brief Input sample rate in Hz
 */
int MetalioAudio_InputRate();

/**
 * @brief Read audio input PCM; channel layout is determined by the board codec
 * @return Actual number of samples; ≤0 on timeout/failure
 */
int MetalioAudio_ReadMic(int16_t* dest, int samples);

/**
 * @brief Write speaker PCM (mono int16); enables PA internally
 * @return Number of samples written; ≤0 on failure
 */
int MetalioAudio_WriteSpk(const int16_t* data, int samples);
