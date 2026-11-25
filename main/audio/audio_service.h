#ifndef AUDIO_SERVICE_H
#define AUDIO_SERVICE_H

#include <memory>
#include <deque>
#include <condition_variable>
#include <chrono>
#include <mutex>
#include <atomic>
#include <string_view>
#include <string>

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/event_groups.h>
#include <esp_timer.h>
#include <model_path.h>

#include <opus_encoder.h>
#include <opus_decoder.h>
#include <opus_resampler.h>

#include "audio_codec.h"
#include "audio_processor.h"
#include "processors/audio_debugger.h"
#include "wake_word.h"
#include "protocol.h"


// Audio has two paths: MIC -> processor -> encode queue -> Opus -> send queue -> server,
// and server -> decode queue -> Opus -> playback queue -> speaker.
// MIC/speaker/processor share one set of tasks; Opus encode/decode uses another set.

#define OPUS_FRAME_DURATION_MS 60
#define MAX_ENCODE_TASKS_IN_QUEUE 2
#define MAX_PLAYBACK_TASKS_IN_QUEUE 2
// Originally 2400ms ~= 40 packets; Opus packets are often <512B and land in internal heap, cut to ~0.9s to reduce fragmentation and peak usage
#define MAX_DECODE_PACKETS_IN_QUEUE (2400 / OPUS_FRAME_DURATION_MS)
#define MAX_SEND_PACKETS_IN_QUEUE (2400 / OPUS_FRAME_DURATION_MS)
#define AUDIO_TESTING_MAX_DURATION_MS 10000
#define MAX_TIMESTAMPS_IN_QUEUE 3

#define AUDIO_POWER_TIMEOUT_MS 15000
#define AUDIO_POWER_CHECK_INTERVAL_MS 1000


#define AS_EVENT_AUDIO_TESTING_RUNNING      (1 << 0)
#define AS_EVENT_WAKE_WORD_RUNNING          (1 << 1)
#define AS_EVENT_AUDIO_PROCESSOR_RUNNING    (1 << 2)
#define AS_EVENT_PLAYBACK_NOT_EMPTY         (1 << 3)
#define AS_EVENT_OPUS_CAPTURE_RUNNING        (1 << 7) // Exclusive Opus capture
#define AS_EVENT_INPUT_EXITED               (1 << 4)
#define AS_EVENT_OUTPUT_EXITED              (1 << 5)
#define AS_EVENT_OPUS_EXITED                (1 << 6)

struct AudioServiceCallbacks {
    std::function<void(void)> on_send_queue_available;
    std::function<void(const std::string&)> on_wake_word_detected;
    std::function<void(bool)> on_vad_change;
    std::function<void(void)> on_audio_testing_queue_full;
};


enum AudioTaskType {
    kAudioTaskTypeEncodeToSendQueue, // After encoding, goes to the voice protocol send queue.
    kAudioTaskTypeEncodeToTestingQueue, // After encoding, saved to the audio test queue.
    kAudioTaskTypeEncodeToCapture, // Shared encoder task output goes to the exclusive Opus receiver.
    kAudioTaskTypeDecodeToPlaybackQueue, // After decoding, goes to the playback queue.
};

struct AudioTask {
    AudioTaskType type; // Processing mode and output ownership.
    uint32_t send_generation = 0; // Owning send queue generation; late encode results are dropped after a queue clear.
    uint32_t capture_generation = 0; // Exclusive Opus capture round, prevents late results leaking into another round.
    std::vector<int16_t> pcm; // PCM samples to be processed.
    uint32_t timestamp = 0; // Timestamp for server-side echo cancellation correlation.
};

struct DebugStatistics {
    uint32_t input_count = 0;
    uint32_t decode_count = 0;
    uint32_t encode_count = 0;
    uint32_t playback_count = 0;
};

class AudioService {
public:
    AudioService();
    ~AudioService();

    void Initialize(AudioCodec* codec);
    /** @brief Create audio input, output and codec tasks; not created again if already started */
    void Start();
    /** Tear down tasks and destroy AFE (leaving Ask AI / reboot / OTA / boot cleanup). */
    void Stop();
    void EncodeWakeWord();
    std::unique_ptr<AudioStreamPacket> PopWakeWordPacket();
    const std::string& GetLastWakeWord() const;
    bool IsVoiceDetected() const { return voice_detected_; }
    bool IsIdle();
    bool IsWakeWordRunning() const { return xEventGroupGetBits(event_group_) & AS_EVENT_WAKE_WORD_RUNNING; }
    bool IsStarted() const { return !service_stopped_; }
    bool IsAudioProcessorRunning() const { return xEventGroupGetBits(event_group_) & AS_EVENT_AUDIO_PROCESSOR_RUNNING; }
    bool IsAfeWakeWord();

    void EnableWakeWordDetection(bool enable);
    void EnableVoiceProcessing(bool enable);
    void EnableAudioTesting(bool enable);
    void EnableDeviceAec(bool enable);

    void SetCallbacks(AudioServiceCallbacks& callbacks);

    bool PushPacketToDecodeQueue(std::unique_ptr<AudioStreamPacket> packet, bool wait = false);
    std::unique_ptr<AudioStreamPacket> PopPacketFromSendQueue();
    bool ReadAudioData(std::vector<int16_t>& data, int sample_rate, int samples);
    /**
     * @brief Exclusively capture 16 kHz mono audio and output it through the shared Opus encoder task; start/stop must be called serially by the Application audio task.
     * @param callback Complete Opus packet, packet byte count and corresponding sample count; data is valid only during the callback, an empty packet means capture or encoding failed. Return false from the callback to stop; do not call start/stop inside the callback.
     * @param error Optional failure description, distinguishing busy, not ready and out of memory.
     * @return true when the audio service is started, the microphone is idle and the passthrough processor is ready.
     */
    bool StartOpusCapture(std::function<bool(const uint8_t*, size_t, size_t)> callback, std::string* error = nullptr);
    /**
     * @brief Stop capture and wait for queued and in-progress Opus encoding and callbacks to finish.
     * @return No return value; after return the recording buffer used by the callback can be safely freed.
     */
    void StopOpusCapture();
    void ResetDecoder();
    /**
     * @brief Clear the PCM and Opus queues and wake waiters, keeping the worker tasks
     */
    void FlushQueues();
    /** @brief Parse embedded OGG/Opus and enqueue it for decoding and playback (for burn-in factory test sounds) */
    void PlaySound(const std::string_view& ogg);
    void SetModelsList(srmodel_list_t* models_list);

private:
    // opus_codec: large stack in PSRAM (wake_word encode pattern); TCB in INTERNAL.
    static constexpr size_t kOpusCodecStackWords = 2048 * 13;
    AudioCodec* codec_ = nullptr;
    bool codec_started_ = false;
    AudioServiceCallbacks callbacks_;
    std::mutex opus_capture_mutex_; // Protects receiver and capture routing ownership
    std::function<bool(const uint8_t*, size_t, size_t)> opus_capture_callback_; // Current exclusive Opus packet receiver
    std::atomic<uint32_t> opus_capture_generation_{0}; // Identifies input reads that started before stop
    // Stop seals input first, then waits for encoding and callbacks to drain; the callback lock must not cover Feed or queue waits.
    std::mutex capture_feed_mutex_; // Serializes capture input and processor start/stop
    bool capture_encoding_ = false; // Protected by the audio queue lock, marks the exclusive encode in progress.
    std::unique_ptr<AudioProcessor> capture_processor_; // Passthrough processor allocated only during exclusive capture
    std::unique_ptr<AudioProcessor> audio_processor_;
    std::unique_ptr<WakeWord> wake_word_;
    std::unique_ptr<AudioDebugger> audio_debugger_;
    std::unique_ptr<OpusEncoderWrapper> opus_encoder_;
    std::unique_ptr<OpusDecoderWrapper> opus_decoder_;
    OpusResampler input_resampler_;
    OpusResampler reference_resampler_;
    OpusResampler output_resampler_;
    DebugStatistics debug_statistics_;
    srmodel_list_t* models_list_ = nullptr;

    EventGroupHandle_t event_group_;

    // Audio encode / decode
    TaskHandle_t audio_input_task_handle_ = nullptr;
    TaskHandle_t audio_output_task_handle_ = nullptr;
    TaskHandle_t opus_codec_task_handle_ = nullptr;
    StackType_t* opus_codec_stack_ = nullptr;
    StaticTask_t* opus_codec_tcb_ = nullptr;
    std::mutex audio_queue_mutex_;
    uint32_t send_generation_ = 0; // Protected by audio_queue_mutex_.
    std::condition_variable audio_queue_cv_;
    std::deque<std::unique_ptr<AudioStreamPacket>> audio_decode_queue_;
    std::deque<std::unique_ptr<AudioStreamPacket>> audio_send_queue_;
    std::deque<std::unique_ptr<AudioStreamPacket>> audio_testing_queue_;
    std::deque<std::unique_ptr<AudioTask>> audio_encode_queue_;
    std::deque<std::unique_ptr<AudioTask>> audio_playback_queue_;
    // For server AEC
    std::deque<uint32_t> timestamp_queue_;

    bool wake_word_initialized_ = false;
    bool audio_processor_initialized_ = false;
    bool voice_detected_ = false;
    std::atomic<bool> service_stopped_{true};
    bool audio_input_need_warmup_ = false;

    esp_timer_handle_t audio_power_timer_ = nullptr;
    std::chrono::steady_clock::time_point last_input_time_;
    std::chrono::steady_clock::time_point last_output_time_;

    /** @brief Dispatch mono audio frames from exclusive capture */
    void HandleCapturedAudio(std::vector<int16_t>&& data);
    /** @brief Notify that the current capture input failed */
    void FailOpusCapture(uint32_t generation);
    /** @brief Dispatch complete Opus packets in the shared codec task; an empty packet means this round failed */
    void HandleCapturedOpus(const std::vector<uint8_t>& packet, size_t samples, uint32_t generation);
    void AudioInputTask();
    void ParkStoppedTask(EventBits_t bit);
    void AudioOutputTask();
    void OpusCodecTask();
    void PushTaskToEncodeQueue(AudioTaskType type, std::vector<int16_t>&& pcm);
    void SetDecodeSampleRate(int sample_rate, int frame_duration);
    void CheckAndUpdateAudioPowerState();
};

#endif
