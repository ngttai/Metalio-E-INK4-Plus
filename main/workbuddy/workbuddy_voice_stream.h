#pragma once

#include "workbuddy_client.h"
#include <atomic>
#include <functional>
#include <memory>
#include <mutex>

namespace workbuddy {

/** @brief Owns one realtime recognition round; the encoder callback only writes the bounded Opus packet queue, all network operations run in the worker task. */
class VoiceStream {
public:
    /** @brief Create an independent realtime voice session; @param error Config, credential or memory error; @return Session created with the locally saved credential, null on failure. */
    static std::shared_ptr<VoiceStream> Create(std::string& error);
    /** @brief Release audio buffers not yet sent; @return None; the caller must stop the recording callback and network task first. */
    ~VoiceStream();
    /**
     * @brief Write a complete Opus packet into the bounded send queue.
     * @param packet A single raw Opus packet.
     * @param size Actual byte count of the packet body.
     * @param samples Raw sample count for this packet, used only for the minimum recording check.
     * @param error Failure reason; empty on normal cancel or end of input, does not overwrite the network task's result.
     * @return true on success; false means capture should stop.
     */
    bool PushOpus(const uint8_t* packet, size_t size, size_t samples, const char*& error);
    /** @brief After stopping the recording callback, tell the network task to drain buffers and send the end frame; @return None, no network wait. */
    void FinishInput();
    /** @brief Request the network worker task to cancel, without closing the socket in UI/recording callbacks; @return None. */
    void Cancel();
    /**
     * @brief Reclaim this round's audio cache so waiting for the PC reply and reading history no longer hold recording memory.
     * @return None; call only after Recognize returns and the recording callback stops, or when worker task creation fails; safe to call repeatedly.
     */
    void ReleaseAudioBuffer();
    /**
     * @brief Connect to realtime ASR and send Opus packets; after the final result returns, the caller submits one PC command.
     * @param gate Page cancellation gate.
     * @param on_ready Notifies the Application task to start the microphone once upstream is ready.
     * @param on_text Latest full text and whether it is final; the callback must not touch LVGL.
     * @return Final recognized text or an explicit error; a disconnect never substitutes interim text for the final result.
     */
    TurnResult Recognize(DownloadGate& gate, const std::function<void()>& on_ready,
                         const std::function<void(const std::string&, bool)>& on_text);

private:
    /** @param url Realtime endpoint; @param token This device's secret, placed only in the request header. */
    VoiceStream(std::string url, std::string token);
    static constexpr size_t kCapacity = 32 * 1024; // Capacity of the bounded Opus packet queue in PSRAM, in bytes
    static constexpr size_t kMaxPacketBytes = 6400; // Server-allowed maximum body size per packet, in bytes
    std::string url_; // Realtime voice service address
    std::string token_; // Current device credential, used only in the request header
    uint8_t* ring_ = nullptr; // Opus packet queue and send staging area in PSRAM
    std::mutex mutex_; // Protects the audio queue and end state
    size_t read_ = 0; // Next read position of the ring queue
    size_t used_ = 0; // Bytes in the queue not yet sent
    uint64_t bytes_ = 0; // Opus body bytes enqueued this round
    uint64_t samples_ = 0; // Samples encoded this round, used only for the minimum recording check.
    bool finished_ = false; // Whether capture has ended and finish may be sent
    const char* input_error_ = nullptr; // First capture write error; normal end and cancel are not errors
    std::atomic<bool> cancelled_{false}; // Whether to stop accepting samples this round
};
}  // namespace workbuddy
