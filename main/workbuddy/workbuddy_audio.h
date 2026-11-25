#pragma once
#include <cstdint>
#include <cstddef>
#include <functional>
#include <memory>
#include <string>
#include "power_policy.h"

namespace workbuddy {
/** @brief Manage WorkBuddy audio ownership and capture teardown; all methods are called serially by the audio worker task */
class AudioCapture {
public:
    AudioCapture() = default;
    AudioCapture(const AudioCapture&) = delete;
    AudioCapture& operator=(const AudioCapture&) = delete;
    /** @brief Acquire audio resources and register the Opus sink; returns false on failure, with error distinguishing not ready, busy and start failure. */
    bool Start(std::function<bool(const uint8_t*, size_t, size_t)> receiver, std::function<bool()> still_needed, std::string& error);
    /** @brief Stop capture and release this module's audio and power holds; safe to call repeatedly */
    void Stop();
private:
    bool acquired_ = false; // Whether the shared audio service is held
    bool capturing_ = false; // Whether the current Opus capture route is owned
    std::unique_ptr<PowerNeedHold> power_; // Hardware power hold during recording
};
}
