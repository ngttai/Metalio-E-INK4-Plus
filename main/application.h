#ifndef _APPLICATION_H_
#define _APPLICATION_H_

#include <freertos/FreeRTOS.h>
#include <freertos/event_groups.h>
#include <freertos/task.h>
#include <esp_timer.h>

#include <string>
#include <mutex>
#include <memory>
#include <atomic>

#include "protocol.h"
#include "ota.h"
#include "audio_service.h"
#include "device_state_event.h"
#include "yunxin_text_inbox.h"


#define MAIN_EVENT_SEND_AUDIO (1 << 1)
#define MAIN_EVENT_WAKE_WORD_DETECTED (1 << 2)
#define MAIN_EVENT_VAD_CHANGE (1 << 3)
#define MAIN_EVENT_ERROR (1 << 4)
#define MAIN_EVENT_CHECK_NEW_VERSION_DONE (1 << 5)
#define MAIN_EVENT_CLOCK_TICK (1 << 6)
#define MAIN_EVENT_RELEASE_AUDIO (1 << 7) // Retry the shared audio release request
#define MAIN_EVENT_STOP_VOICE (1 << 8) // Retry the voice session stop request
#define MAIN_EVENT_STOP_LISTENING (1 << 9) // Retry the stop listening request
#define MAIN_EVENT_PREPARE_VOICE (1 << 10) // Retry the voice session prepare request


enum AecMode {
    kAecOff,
    kAecOnDeviceSide,
    kAecOnServerSide,
};

class Application {
public:
    static Application& GetInstance() {
        static Application instance;
        return instance;
    }
    // Delete copy constructor and assignment operator
    Application(const Application&) = delete;
    Application& operator=(const Application&) = delete;

    void Start();
    void MainEventLoop();
    DeviceState GetDeviceState() const { return device_state_; }
    bool IsVoiceDetected() const { return audio_service_.IsVoiceDetected(); }
    enum class TaskDomain : uint8_t {
        Voice, // Protocol and voice session state, kept serialized
        Network, // Networking, activation and firmware requests
        Storage, // Storage operations on an internal RAM stack
        Audio, // Acquire, start and stop of the local recording service
        Cleanup, // Network cancellation and resource reclamation
    };
    /** @brief Post a service task without waiting for execution or a free queue slot; returns false on failure; captured data is released with the callback */
    bool Schedule(std::function<void()> callback, TaskDomain domain = TaskDomain::Voice);
    void SetDeviceState(DeviceState state);
    void Alert(const char* status, const char* message, const char* emotion = "");
    void DismissAlert();
    void AbortSpeaking(AbortReason reason);
    // Baiwen AI BOOT in-page roles: StartListening/StopListening/AbortSpeakingToIdle.
    void StartListening();
    void StopListening();
    enum class ImageQuestionResult {
        Sent, // This round's question has been submitted.
        Replaced, // This round was superseded by a new action or the page is no longer valid.
        Failed, // The question was not submitted; the photo can be kept for retry.
    };
    /** @brief Prepare the Baiwen WebSocket session and request the page to upload a single photo once ready */
    bool AskBaiwenImage();
    /**
     * @brief Complete this round's question in the voice task; a new round invalidates the old question
     * @param recorded true ends recording; false with an empty image_id cancels this round
     * @return true if posted successfully; the actual result is returned via completed
     */
    bool CompleteBaiwenQuestion(uint32_t turn, bool recorded, const std::string& image_id,
                               std::function<void(ImageQuestionResult)> completed = {});
    void AbortSpeakingToIdle();
    void Reboot();
    /** @brief Save the current cloud service's speech playback switch from the voice task, clearing pending speech when muted */
    void SetLocalChatTtsEnabled(bool enabled);
    void WakeWordInvoke(const std::string& wake_word);
    bool UpgradeFirmware(Ota& ota, const std::string& url = "");
    bool UpgradeFirmwareUrl(const std::string& url, const std::string& current_version,
                            const std::string& new_version);
    void SendMcpMessage(const std::string& payload);
    void SetAecMode(AecMode mode);
    AecMode GetAecMode() const { return aec_mode_; }
    AudioService& GetAudioService() { return audio_service_; }

    // Screen-level voice session: activated on entering the page; audio and protocol closed on leaving, releasing task stack usage.
    void StartXiaozhiVoice(bool enter_listening = false);
    void StopXiaozhiVoice();
    bool IsXiaozhiVoiceActive() const { return xiaozhi_voice_active_; }
    // Whether the boot main flow has finished (networking/OTA etc.).
    bool IsBootReady() const { return boot_ready_.load(std::memory_order_acquire); }
    bool IsBootWorkActive() const { return boot_work_active_.load(std::memory_order_acquire); }

    // Start the audio service on demand; does not start the Xiaozhi voice session.
    void EnsureAudioServiceRunning();
    enum class AudioClient : uint32_t {
        Assistant = 1, // AI voice session
        FactoryTest = 2, // Recording test
        AgingTest = 4, // Burn-in test
        WorkBuddy = 8, // WorkBuddy exclusive recording
        AppPlayback = 16, // ELF local playback, held by the host worker task
    };
    /** @brief Whether a networked app still holds or is returning audio resources; lets the standby task wait for hardware cleanup */
    bool HasNetworkAudioWork() const {
        constexpr uint32_t clients = static_cast<uint32_t>(AudioClient::Assistant) |
                                     static_cast<uint32_t>(AudioClient::WorkBuddy);
        return (audio_clients_.load(std::memory_order_acquire) & clients) != 0;
    }
    /** @brief Acquire the shared audio service; stale page requests can be cancelled via the callback */
    bool AcquireAudioService(AudioClient client, std::function<bool()> still_needed = {});
    /** @brief Release the caller's audio ownership; resources are freed when the last caller exits */
    void ReleaseAudioService(AudioClient client);
    /** @brief Non-blocking request to release audio ownership; when the queue is full the request is kept and retried by the scheduler tick */
    void RequestAudioServiceRelease(AudioClient client);

    /** @brief Acquire exclusive local playback; only for internal RAM stack tasks; other audio callers take priority */
    bool AcquireLocalPlayback(void* owner);

    /** @brief Acquire exclusive recording, fixed 16kHz, reusing local audio ownership management */
    bool AcquireLocalRecording(void* owner);

    /** @brief Read one frame of microphone PCM, dropping the loopback channel; returns false when ownership is lost */
    bool ReadLocalRecording(void* owner, std::vector<int16_t>& pcm);

    /** @brief Write mono PCM while still holding exclusive ownership; returns false after system audio acquires it */
    bool WriteLocalPlayback(void* owner, std::vector<int16_t>& pcm);

    /** @brief Release exclusive local playback; does not release hardware already taken over by other callers */
    void ReleaseLocalPlayback(void* owner);

    /** @brief Query whether local playback or recording still holds the audio hardware, for standby cleanup waiting */
    bool HasLocalPlaybackWork() const { return local_playback_owner_.load() != nullptr; }
    /**
     * @brief Stop the on-demand audio task and release hardware; Baiwen session path goes through StopXiaozhiVoice
     * @param force Before reboot, ignore burn-in audio ownership and clean up partially started hardware
     */
    void StopAudioServiceIfRunning(bool force = false);

    // After waking from standby light sleep: restore the activation UI and continue CheckVersion/Activate.
    void ResumeActivationAfterStandby();
    // While an unbound verification code remains, the Idle status bar shows the code instead of the clock.
    /** @brief Whether a verification code is still pending binding */
    bool HasPendingActivationCode() const;
    /** @brief Get a copy of the verification code usable across tasks */
    std::string GetPendingActivationCode() const;

    /**
     * @brief Pause activation polling (log upload, transfer hotspot or USB drive)
     * @note Paired with ResumeActivationPolling; no Activate/CheckVersion HTTP is issued while paused
     */
    void PauseActivationPolling();
    bool IsActivationPollingBusy();
    /** @brief True while the transfer hotspot or USB drive is in use */
    bool IsActivationPollingPaused() const {
        return activation_paused_.load(std::memory_order_acquire);
    }
    /** @brief Resume activation polling; continued by the clock tick once the network returns */
    void ResumeActivationPolling();

private:
    Application();
    ~Application();
    // Start() safe points: pause startup work while standby owns hardware.
    void BootStandbyCheckpoint();

    std::mutex activation_poll_mutex_;
    unsigned activation_pause_count_ = 0;
    bool activation_poll_busy_ = false;
    mutable std::mutex activation_state_mutex_; // Cross-domain text, verification code and version snapshot
    std::unique_ptr<Protocol> protocol_;
    EventGroupHandle_t event_group_ = nullptr;
    esp_timer_handle_t clock_timer_handle_ = nullptr;
    esp_timer_handle_t yunxin_text_timer_handle_ = nullptr;
    YunxinTextInbox yunxin_text_inbox_;
    std::atomic<DeviceState> device_state_{kDeviceStateUnknown};
    ListeningMode listening_mode_ = kListeningModeAutoStop;
    std::atomic<AecMode> aec_mode_{kAecOff};
    std::string last_error_message_;
    uint32_t last_error_generation_ = 0; // Protected by activation_state_mutex_; voice session the error belongs to
    AudioService audio_service_;

    std::atomic<bool> has_network_time_{false};
    std::string current_version_;
    bool audio_initialized_ = false;
    std::recursive_mutex audio_service_mutex_; // Serializes service start, acquisition and release
    std::atomic<uint32_t> audio_clients_{0}; // Bitmask of current audio callers; stays set until the networked app finishes cleanup
    std::atomic<void*> local_playback_owner_{nullptr}; // Local playback ownership protected by the audio service lock
    std::atomic<bool> audio_running_{false};
    bool voice_models_ready_ = false;
    bool protocol_ready_ = false;
    std::atomic<bool> chat_config_loading_{false};
    std::atomic<bool> chat_config_ready_{false};
    std::atomic<bool> boot_version_checked_{false};
    std::atomic<bool> chat_activation_pending_{false};
    std::atomic<bool> xiaozhi_voice_active_{false};
    bool aborted_ = false;
    uint32_t baiwen_question_turn_ = 0; // Accessed only by the voice task; identifies recording and single-image question rounds.
    std::string baiwen_image_id_; // Currently submitted image question, used to correlate server errors.
    bool baiwen_stop_waiting_ = false; // Released this round; waiting for the photo upload before submitting the end message.
    std::atomic<bool> boot_ready_{false}; // Set to true after Start() completes
    std::atomic<bool> boot_work_active_{true};
    // Entering Baiwen before boot finishes: record the intent; StartXiaozhiVoice automatically after boot_ready.
    std::atomic<bool> pending_xiaozhi_voice_{false};
    std::atomic<bool> pending_xiaozhi_listen_{false};
    std::atomic<bool> audio_mode_wait_pending_{false}; // Background wait for audio mode readiness scheduled
    std::atomic<uint32_t> voice_generation_{0}; // Invalidate old start and audio-ready callbacks on leaving the page or in standby
    uint32_t voice_session_generation_ = 0; // Accessed only by the voice task; prevents a late stop from closing a new session
    std::atomic<int> clock_ticks_{0};
    std::atomic<EventBits_t> voice_events_{0}; // Coalesced events pending for the voice task
    std::atomic<bool> voice_events_queued_{false}; // Only one voice event handler posted at a time
    std::atomic<bool> activation_work_queued_{false}; // Activation task in-flight flag
    std::atomic<bool> status_work_queued_{false}; // Status bar update coalescing flag
    std::atomic<bool> storage_retry_queued_{false}; // Wi-Fi config persistence retry flag
    std::atomic<uint32_t> audio_release_pending_{0}; // Undelivered audio caller release requests
    std::atomic<bool> audio_release_queued_{false}; // Only one audio release handler posted at a time
    std::string activation_code_;
    std::atomic<bool> activation_kick_{false};
    std::atomic<bool> activation_paused_{false}; // Log upload etc.: blocks Activate/CheckVersion

    void DispatchVoiceEvents();
    void DispatchClockTick();
    void DispatchAudioReleases();
    void ReleaseAudioClients(uint32_t clients);
    bool IsVoiceTask() const;
    void StartXiaozhiVoiceOnTask(bool enter_listening, uint32_t generation);
    /** @brief Intercept listening requests from a non-activated device and show a prompt */
    bool RejectUnactivatedListening();
    void StopXiaozhiVoiceOnTask();
    void OnAudioModeReady(uint32_t generation, bool ready);
    void ClearActivationCode();
    void RestoreActivationStatus();

    void OnWakeWordDetected();
    void CheckNewVersion(Ota& ota);
    void SyncNetworkTime();
    /** @brief At boot detect firmware in the SD root and upgrade first; reboots on success, returns false on cancel/failure */
    bool TrySdCardFirmwareUpgrade();
    void CheckAssetsVersion();
    void ShowActivationCode(const std::string& code);
    void SetListeningMode(ListeningMode mode);
    // Screen-level session: open the audio channel and enter AutoStop/Realtime listening; stays Idle on failure.
    bool EnterContinuousListening();
    // Idle status bar: clock pages (including Baiwen) may refresh HH:MM; fixed-text pages use GetIdleStatusFixedText instead.
    void ApplyIdleStatusBar();
    // Interruptible delay; returns false on Idle, true on activation_kick; waits in place while paused.
    bool DelayMsInterruptible(int ms);
    /** @brief Block until resumed (or Idle) while Activating and paused */
    void WaitWhileActivationPaused();

    void EnsureVoiceModelsReady();
    void ReceiveYunxinText(const char* text);
    void QueueYunxinTextUpdate();
    void QueueYunxinTextBoundary(std::function<void()> after);
    void ApplyYunxinText(const YunxinTextInbox::Snapshot& snapshot);
    void EnsureProtocolReady();
    void CheckChatActivation();
    void TeardownProtocol();
    // After boot completes: if still on the Baiwen page, fulfill the pending page-entry/listening intent.
    void FlushPendingXiaozhiVoice();
};


class TaskPriorityReset {
public:
    TaskPriorityReset(BaseType_t priority) {
        original_priority_ = uxTaskPriorityGet(NULL);
        vTaskPrioritySet(NULL, priority);
    }
    ~TaskPriorityReset() {
        vTaskPrioritySet(NULL, original_priority_);
    }

private:
    BaseType_t original_priority_;
};

#endif // _APPLICATION_H_
