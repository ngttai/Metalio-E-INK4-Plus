#include <atomic>
#include <cstring>
#include <mutex>
#include <vector>
#include <esp_log.h>
#include <esp_timer.h>
#include <esp_heap_caps.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/idf_additions.h>
#include "metalio_audio.h"
#include "panel_vcom.h"
#include "audio_codec.h"
#include "board.h"
#include "config.h"
#include "epd_board_metalio_eink4_plus.h"
#include "power_policy.h"
#include "simple_uart.hpp"

#define TAG "MetalioAudio"

static char s_bt_version[64] = {}; // Most recently received valid version, protected by the response mutex

namespace {
constexpr int kRetries = 3; // Max retries after the first failure
constexpr int kAckTimeoutMs = 1000; // Wait limit for a mode success response
constexpr int64_t kBootSettleUs = 700000; // Settling time after power is re-applied
std::atomic<bool> s_powered{true}; // Bluetooth chip power state
std::atomic<unsigned> s_power_epoch{0}; // Current power cycle
std::atomic<unsigned> s_ready_epoch{~0U}; // Power cycle in which mode success was confirmed
std::atomic<unsigned> s_completed_epoch{~0U}; // Power cycle in which this retry round has ended
std::atomic<int64_t> s_power_restored_us{0}; // Time power was last restored
std::atomic<bool> s_requested{false}; // Init task is queued or running
std::atomic<TaskHandle_t> s_worker{nullptr}; // Mode init background task
void (*s_boot_reset_done)() = nullptr; // Notify board scheduling when startup reset finishes
bool s_codec_started = false; // Initial output volume has been set
std::mutex s_reply_mutex; // Protects cross-task response state
char s_reply_line[128]{}; // Current UART response line
size_t s_reply_length = 0; // Current response line length
bool s_reply_overflow = false; // Current response line too long
bool s_applying = false; // Mode configuration in progress
bool s_expect_mode = false; // Mode command sent, waiting for confirmation
bool s_mode_ack = false; // Mode 1 success response received
bool s_command_error = false; // Failure response received during this configuration

void OnUartData(const std::vector<uint8_t>& data) {
    PanelVcomOnUartData(data);
    std::lock_guard<std::mutex> lock(s_reply_mutex);
    for (uint8_t c : data) {
        if (c == '\r' || c == '\n') {
            while (s_reply_length > 0 && s_reply_line[s_reply_length - 1] == ' ') {
                --s_reply_length;
            }
            s_reply_line[s_reply_length] = 0;
            constexpr const char* version_prefix = "AT+GVER=";
            const char* reply = s_reply_line;
            while (*reply == ' ') {
                ++reply;
            }
            if (!s_reply_overflow && strncmp(reply, version_prefix, strlen(version_prefix)) == 0) {
                const char* version = reply + strlen(version_prefix);
                const size_t length = strlen(version);
                if (length > 1 && length < sizeof(s_bt_version) && version[0] == 'V' &&
                    strspn(version, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789.-_+") == length) {
                    memcpy(s_bt_version, version, length + 1);
                }
            }
            if (!s_reply_overflow && s_applying) {
                const char* mode = strstr(s_reply_line, "SET MODE 1");
                if (s_expect_mode && mode && (mode[10] == 0 || mode[10] == ' ')) {
                    s_mode_ack = true;
                }
                if (strstr(s_reply_line, "ERROR") || strstr(s_reply_line, "FAIL")) {
                    s_command_error = true;
                }
            }
            s_reply_length = 0;
            s_reply_overflow = false;
        } else if (c >= 32 && c < 127) {
            if (s_reply_length + 1 < sizeof(s_reply_line)) {
                s_reply_line[s_reply_length++] = char(c);
            } else {
                s_reply_overflow = true;
            }
        }
    }
}

bool PowerUnchanged(unsigned epoch) {
    return s_powered.load() && s_power_epoch.load() == epoch;
}

bool ApplyMode(unsigned epoch) {
    auto& uart = SimpleUart::getInstance();
    std::lock_guard<std::recursive_timed_mutex> transaction(uart.commandMutex());
    struct ReplyScope {
        ~ReplyScope() {
            std::lock_guard<std::mutex> lock(s_reply_mutex);
            s_applying = false;
            s_expect_mode = false;
        }
    } scope;
    {
        std::lock_guard<std::mutex> lock(s_reply_mutex);
        s_expect_mode = false;
        s_mode_ack = false;
        s_command_error = false;
        s_applying = true;
        s_reply_length = 0;
        s_reply_overflow = false;
    }
    if (!PowerUnchanged(epoch) || !uart.sendString("AT+RX=2\r\n")) {
        return false;
    }
    vTaskDelay(pdMS_TO_TICKS(700));
    if (!PowerUnchanged(epoch)) {
        return false;
    }
    {
        std::lock_guard<std::mutex> lock(s_reply_mutex);
        if (s_command_error) {
            return false;
        }
        s_reply_length = 0;
        s_reply_overflow = false;
        s_expect_mode = true;
    }
    if (!uart.sendString("AT+MODE=1\r\n")) {
        return false;
    }
    const int64_t deadline = esp_timer_get_time() + kAckTimeoutMs * 1000;
    while (PowerUnchanged(epoch) && esp_timer_get_time() < deadline) {
        {
            std::lock_guard<std::mutex> lock(s_reply_mutex);
            if (s_command_error) {
                return false;
            }
            if (s_mode_ack) {
                return true;
            }
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    return false;
}

void NotifyBootResetDone() {
    const auto callback = s_boot_reset_done;
    s_boot_reset_done = nullptr;
    if (callback) callback();
}

void ModeWorker(void*) {
    bool boot_reset = true;
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        PowerNeedHold power(PowerNeed::PeripheralReset);
        unsigned epoch = s_power_epoch.load();
        bool success = false;
        for (int attempt = 0; attempt <= kRetries; ++attempt) {
            const char* stage = "reset";
            bool reset_ok = true;
            if (boot_reset) {
                // Do not reset P14 at boot; UART is already started in Init
                ESP_LOGI(TAG, "boot P14 BT reset skipped");
                epoch = s_power_epoch.load();
                boot_reset = false;
                NotifyBootResetDone();
            }
            if (reset_ok) {
                if (!PowerUnchanged(epoch)) {
                    break;
                }
                const int64_t settle = kBootSettleUs - (esp_timer_get_time() - s_power_restored_us.load());
                if (settle > 0) {
                    vTaskDelay(pdMS_TO_TICKS((settle + 999) / 1000));
                }
                if (ApplyMode(epoch)) {
                    success = true;
                    break;
                }
                stage = "mode_ack";
            }
            ESP_LOGW(TAG, "Audio initialization failed stage=%s attempt=%d/%d", stage, attempt + 1, kRetries + 1);
            if (attempt == kRetries || (reset_ok && !PowerUnchanged(epoch))) {
                break;
            }
            vTaskDelay(pdMS_TO_TICKS(1000));
        }
        if (s_power_epoch.load() == epoch) {
            s_ready_epoch.store(success ? epoch : ~0U);
            // After a failure in the same power cycle, do not start another retry round due to polling.
            s_completed_epoch.store(epoch);
        }
        NotifyBootResetDone();
        s_requested.store(false);
        if (!success) {
            ESP_LOGE(TAG, "Audio mode unavailable after initialization");
        }
    }
}
} // namespace

AudioCodec* MetalioAudio_GetCodec() {
    return Board::GetInstance().GetAudioCodec();
}

void MetalioAudio_RequestModeInit() {
    const auto worker = s_worker.load();
    if (!worker || !s_powered.load() || s_completed_epoch.load() == s_power_epoch.load()) {
        return;
    }
    bool expected = false;
    if (s_requested.compare_exchange_strong(expected, true)) {
        xTaskNotifyGive(worker);
    }
}

void MetalioAudio_Init(void (*on_boot_reset_done)()) {
    s_boot_reset_done = on_boot_reset_done;
    epd_board_metalio_eink4_plus_pa_set(false);
    // Do not reset P14 at boot; UART still begins early so UART-dependent paths such as version query are not blocked by ModeReady.
    auto& uart = SimpleUart::getInstance();
    if (!uart.begin(BT_AUDIO_TX_PIN, BT_AUDIO_RX_PIN, 115200, UART_NUM_1)) {
        s_completed_epoch.store(s_power_epoch.load());
        ESP_LOGE(TAG, "BT UART initialization failed");
        NotifyBootResetDone();
        return;
    }
    uart.registerObserver(OnUartData);
    TaskHandle_t worker = nullptr;
    if (xTaskCreatePinnedToCoreWithCaps(ModeWorker, "bt_mode_init", 4096, nullptr, 5, &worker, 0,
                                     MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) != pdPASS) {
        s_completed_epoch.store(s_power_epoch.load());
        ESP_LOGE(TAG, "Audio mode worker creation failed");
        NotifyBootResetDone();
        return;
    }
    s_worker.store(worker);
    MetalioAudio_RequestModeInit();
}

void MetalioAudio_OnPowerOff() {
    s_powered.store(false);
    s_power_epoch.fetch_add(1);
    s_ready_epoch.store(~0U);
    s_completed_epoch.store(~0U);
}

void MetalioAudio_OnPowerRestored() {
    s_power_restored_us.store(esp_timer_get_time());
    s_powered.store(true);
}

bool MetalioAudio_WaitModeReady(int timeout_ms, std::function<bool()> still_needed) {
    if (still_needed && !still_needed()) return false;
    MetalioAudio_RequestModeInit();
    const int64_t deadline = esp_timer_get_time() + int64_t(timeout_ms > 0 ? timeout_ms : 0) * 1000;
    while (!MetalioAudio_ModeReady()) {
        if (still_needed && !still_needed()) return false;
        if (!s_worker.load() || s_completed_epoch.load() == s_power_epoch.load() || esp_timer_get_time() >= deadline) {
            return false;
        }
        vTaskDelay(pdMS_TO_TICKS(10));
        MetalioAudio_RequestModeInit();
    }
    return !still_needed || still_needed();
}

bool MetalioAudio_EnsureStarted() {
    AudioCodec* codec = MetalioAudio_GetCodec();
    if (codec == nullptr) {
        return false;
    }
    if (!MetalioAudio_ModeReady()) {
        MetalioAudio_RequestModeInit();
        return false;
    }
    if (!s_codec_started) {
        codec->SetOutputVolume(80);
        s_codec_started = true;
    }
    codec->Start();
    return codec->HardwareReady();
}

bool MetalioAudio_ModeReady() {
    return s_powered.load() && s_ready_epoch.load() == s_power_epoch.load();
}

MetalioAudioState MetalioAudio_GetState() {
    if (!s_powered.load()) return MetalioAudioState::NotReady;
    const unsigned epoch = s_power_epoch.load();
    if (s_ready_epoch.load() == epoch) return MetalioAudioState::Ready;
    if (s_completed_epoch.load() == epoch) return MetalioAudioState::Failed;
    return s_requested.load() ? MetalioAudioState::Initializing : MetalioAudioState::NotReady;
}

esp_err_t MetalioAudio_QueryVersion() {
    auto& uart = SimpleUart::getInstance();
    std::unique_lock<std::recursive_timed_mutex> transaction(uart.commandMutex(), std::try_to_lock);
    if (!transaction.owns_lock()) {
        return ESP_ERR_TIMEOUT;
    }
    if (!s_powered.load() || !uart.isInitialized()) {
        return ESP_ERR_INVALID_STATE;
    }
    {
        std::lock_guard<std::mutex> lock(s_reply_mutex);
        s_bt_version[0] = '\0';
    }
    if (!uart.sendString("AT+GVER=1\r\n")) {
        return ESP_FAIL;
    }
    return ESP_OK;
}

bool MetalioAudio_GetVersion(char* version, size_t capacity) {
    if (version == nullptr || capacity == 0) {
        return false;
    }
    std::lock_guard<std::mutex> lock(s_reply_mutex);
    const size_t length = strlen(s_bt_version);
    if (length == 0 || length >= capacity) {
        version[0] = '\0';
        return false;
    }
    memcpy(version, s_bt_version, length + 1);
    return true;
}

esp_err_t MetalioAudio_SetPa(bool on) {
    return epd_board_metalio_eink4_plus_pa_set(on);
}

int MetalioAudio_InputRate() {
    AudioCodec* codec = MetalioAudio_GetCodec();
    return codec != nullptr ? codec->input_sample_rate() : AUDIO_INPUT_SAMPLE_RATE;
}

int MetalioAudio_ReadMic(int16_t* dest, int samples) {
    if (dest == nullptr || samples <= 0 || !MetalioAudio_EnsureStarted()) {
        return -1;
    }
    AudioCodec* codec = MetalioAudio_GetCodec();
    std::vector<int16_t> buf(static_cast<size_t>(samples));
    if (!codec->InputData(buf)) {
        return 0;
    }
    int got = static_cast<int>(buf.size());
    std::memcpy(dest, buf.data(), static_cast<size_t>(got) * sizeof(int16_t));
    return got;
}

int MetalioAudio_WriteSpk(const int16_t* data, int samples) {
    if (data == nullptr || samples <= 0 || !MetalioAudio_EnsureStarted()) {
        return -1;
    }
    epd_board_metalio_eink4_plus_pa_set(true);
    AudioCodec* codec = MetalioAudio_GetCodec();
    std::vector<int16_t> buf(data, data + samples);
    codec->OutputData(buf);
    return samples;
}
