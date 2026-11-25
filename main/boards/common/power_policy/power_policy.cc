#include "settings_screen/settings_log_upload.h"
#include "power_policy.h"

#include "power_policy_priv.h"
#include "power_hw.h"
#include "dual_network_board.h"
#include "application.h"
#include "assets/lang_config.h"
#include "settings.h"
#include "standby_screen/standby_screen.h"
#include "cloud_screen/cloud_screen.h"
#include "screen_common.h"
#include <wifi_station.h>

#include <esp_log.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <atomic>

static const char* TAG = "PowerPolicy";

constexpr const char* kPowerNvsNs = "power";
constexpr const char* kIdleMhzNvsKey = "idle_mhz";
constexpr const char* kNetGraceNvsKey = "net_grace_s";
constexpr const char* kStandbyOffNvsKey = "standby_off_s";
constexpr int kIdleMhzDefault = 320;

namespace pwr {

Board* board = nullptr;
SemaphoreHandle_t mu = nullptr;
uint8_t need_ref[static_cast<int>(PowerNeed::kCount)] = {};
DeviceState device_state = kDeviceStateUnknown;
Mode mode = Mode::Full;
bool wifi_stopped_by_policy = false;
bool wifi_stop_pending = false;
bool wifi_start_pending = false;
bool main_rail_off_by_policy = false;
bool main_rail_off_pending = false;
bool main_rail_on_pending = false;
bool standby_show_pending = false;           // lv_async Show outside the lock (same as power key)
bool restore_provisioning_ui_pending = false;
bool touch_asleep = false;
int idle_cpu_mhz = kIdleMhzDefault;
int queued_cpu_mhz = 0;
int net_grace_sec = kNetGraceSecDefault;
int standby_to_shutdown_sec = kStandbyToShutdownSecDefault;
int64_t last_user_activity_us = 0;
int64_t standby_elapsed_us = 0;
int64_t standby_awake_mark_us = 0;
bool standby_ui_requested = false;
bool shutdown_requested = false;
esp_timer_handle_t tick = nullptr;
TaskHandle_t lp_task = nullptr;
bool lp_session_active = false;
bool standby_wake_exit = false;

}  // namespace pwr

namespace {

std::atomic<int> s_cpu_mhz_pending{0};
std::atomic<int> s_net_grace_pending{-1};
std::atomic<int> s_standby_off_pending{-1};
std::atomic<bool> s_timeout_writer_running{false};
bool s_hw_flushing = false; // Hardware serial-execution flag protected by the policy lock
std::atomic<bool> s_cpu_freq_async_queued{false};
std::atomic<bool> s_foreground_flush_queued{false}; // Coalesce foreground keep-network changes so the UI does not wait on network hardware

bool NeedHeld(PowerNeed n)
{
    return pwr::need_ref[static_cast<int>(n)] > 0;
}

bool AnyFullNeed()
{
    return NeedHeld(PowerNeed::PhoneCall) || NeedHeld(PowerNeed::BtAudio);
}

bool AnyNetNeed()
{
    // Transaction need for provisioning/activation state; foreground page keep-network does not override its existing idle-standby rule.
    return NeedHeld(PowerNeed::AudioSession) || NeedHeld(PowerNeed::LocalMic) ||
           NeedHeld(PowerNeed::OtaDownload) || NeedHeld(PowerNeed::UiKeepNet) ||
           NeedHeld(PowerNeed::PeripheralReset);
}

bool DeviceWantsPerf(DeviceState st)
{
    switch (st) {
        case kDeviceStateAudioTesting:
        case kDeviceStateConnecting:
        case kDeviceStateListening:
        case kDeviceStateSpeaking:
        case kDeviceStateUpgrading:
            return true;
        default:
            return false;
    }
}

/** PA: only for announcements/audio test; Connecting/Listening keep network but do not enable PA (avoid PA on->off when entering Baiwen) */
bool DeviceWantsPa(DeviceState st)
{
    switch (st) {
        case kDeviceStateSpeaking:
        case kDeviceStateAudioTesting:
            return true;
        default:
            return false;
    }
}

bool NeedsHardNetActiveLocked()
{
    if (NeedHeld(PowerNeed::LocalMic) || NeedHeld(PowerNeed::OtaDownload) ||
        NeedHeld(PowerNeed::PeripheralReset)) {
        return true;
    }
    return DeviceWantsPerf(pwr::device_state);
}

bool NeedsSoftKeepNetLocked()
{
    return NeedHeld(PowerNeed::AudioSession) || NeedHeld(PowerNeed::UiKeepNet) ||
           NeedHeld(PowerNeed::ForegroundNetwork);
}

bool AllowsUserIdleStandbyLocked()
{
    return pwr::device_state == kDeviceStateIdle || pwr::device_state == kDeviceStateStarting;
}

bool CanEnterAppIdleLocked()
{
    return pwr::device_state == kDeviceStateIdle;
}

bool IsProvisioningStateLocked()
{
    return pwr::device_state == kDeviceStateWifiConfiguring ||
           pwr::device_state == kDeviceStateActivating;
}

bool UserInactiveLongEnoughLocked()
{
    if (NeedsHardNetActiveLocked()) {
        return false;
    }
    // Virtual USB disk / explicit standby inhibit: block idle standby (PC mount or factory burn-in may go long without touch)
    if (NeedHeld(PowerNeed::UsbVirtualDisk) || NeedHeld(PowerNeed::StandbyInhibit)) {
        return false;
    }
    if (pwr::last_user_activity_us == 0) {
        return false;
    }
    return (esp_timer_get_time() - pwr::last_user_activity_us) >= pwr::UserIdleToStandbyUs();
}

bool WouldPauseWifiFromAppIdleLocked()
{
    if (NeedsHardNetActiveLocked() || NeedsSoftKeepNetLocked()) {
        return false;
    }
    return CanEnterAppIdleLocked();
}

int64_t InactiveUsLocked()
{
    if (pwr::last_user_activity_us == 0) {
        return 0;
    }
    return esp_timer_get_time() - pwr::last_user_activity_us;
}

// Normal idle: linger and standby timers run in parallel from last_user_activity
bool ParallelNetGraceHoldsLocked()
{
    return WouldPauseWifiFromAppIdleLocked() && InactiveUsLocked() < pwr::NetGraceUs();
}

// Provisioning/activation: run linger only after the standby threshold is reached
bool ProvisioningStandbyGraceHoldsLocked()
{
    if (!UserInactiveLongEnoughLocked()) {
        return false;
    }
    return pwr::net_grace_sec != 0 &&
           InactiveUsLocked() < pwr::UserIdleToStandbyUs() + pwr::NetGraceUs();
}

bool ShouldStayInStandbyUiLocked()
{
    if (StandbyScreen::IsActive()) {
        return true;
    }
    if (pwr::standby_wake_exit) {
        return false;
    }
    return pwr::standby_ui_requested;
}

pwr::Mode EvaluateProvisioningLocked()
{
    if (StandbyScreen::IsActive()) {
        return pwr::Mode::StandbyUi;
    }
    if (AnyNetNeed()) {
        pwr::ClearNetGraceLocked();
        return pwr::Mode::NetActive;
    }
    if (ShouldStayInStandbyUiLocked()) {
        return pwr::Mode::StandbyUi;
    }
    if (UserInactiveLongEnoughLocked()) {
        if (ProvisioningStandbyGraceHoldsLocked()) {
            return pwr::Mode::NetActive;
        }
        pwr::ClearNetGraceLocked();
        return pwr::Mode::StandbyUi;
    }
    return pwr::Mode::NetActive;
}

bool IsWifiBoard()
{
    auto* dual = dynamic_cast<DualNetworkBoard*>(pwr::board);
    return dual == nullptr || dual->GetNetworkType() == NetworkType::WIFI;
}

void RestoreWifiConfigUiAsync(void* /*arg*/)
{
    if (Application::GetInstance().GetDeviceState() != kDeviceStateWifiConfiguring) {
        return;
    }
    Application::GetInstance().Alert(Lang::Strings::WIFI_CONFIG_MODE, Lang::Strings::NEED_WIFI_CFG,
                                     "gear");
}

void RestoreProvisioningUiAsync(void* /*arg*/)
{
    const DeviceState st = Application::GetInstance().GetDeviceState();
    if (st == kDeviceStateWifiConfiguring) {
        RestoreWifiConfigUiAsync(nullptr);
    } else if (st == kDeviceStateActivating) {
        Application::GetInstance().ResumeActivationAfterStandby();
    }
}

/** Same shape as boot_key EnterStandbyAsync: no lambda; stop transfers before entering standby */
void EnterStandbyUiShowCb(void* /*arg*/)
{
    // The UI queue may run after a transfer has acquired its power need.
    // Never let an obsolete idle request cancel that transfer.
    xSemaphoreTake(pwr::mu, portMAX_DELAY);
    const bool still_idle = pwr::standby_ui_requested && pwr::mode == pwr::Mode::StandbyUi &&
        !NeedsHardNetActiveLocked() && !AnyFullNeed() &&
        !NeedHeld(PowerNeed::StandbyInhibit) && !NeedHeld(PowerNeed::UsbVirtualDisk);
    xSemaphoreGive(pwr::mu);
    if (!still_idle) return;
    SettingsLogUpload_RequestAbort("standby");
    CloudScreen::StopTransfer();
    StandbyScreen::Show();
}

pwr::Mode EvaluateLocked()
{
    if (AnyFullNeed()) {
        return pwr::Mode::Full;
    }
    if (IsProvisioningStateLocked()) {
        return EvaluateProvisioningLocked();
    }
    if (StandbyScreen::IsActive()) {
        return pwr::Mode::StandbyUi;
    }
    if (NeedsHardNetActiveLocked()) {
        pwr::ClearNetGraceLocked();
        return pwr::Mode::NetActive;
    }
    if (ShouldStayInStandbyUiLocked()) {
        return pwr::Mode::StandbyUi;
    }
    if (AllowsUserIdleStandbyLocked() && UserInactiveLongEnoughLocked()) {
        // Parallel timers: linger already consumed before AppIdle; on reaching standby threshold go straight to standby, do not bring network up again
        pwr::ClearNetGraceLocked();
        return pwr::Mode::StandbyUi;
    }
    if (NeedsSoftKeepNetLocked()) {
        pwr::ClearNetGraceLocked();
        return pwr::Mode::NetActive;
    }
    if (!CanEnterAppIdleLocked()) {
        return pwr::Mode::NetActive;
    }
    if (pwr::net_grace_sec == 0) {
        return pwr::Mode::NetActive;
    }
    // Policy has paused WiFi and nothing holds the network: stay in AppIdle (back to home, touch wake, exit standby, etc.)
    // Pages that need network bring it up themselves via UiKeepNet / EnsureNetworkReady in each page's OnResumeFromStandby
    if (pwr::wifi_stopped_by_policy && !NeedsSoftKeepNetLocked() && !NeedsHardNetActiveLocked()) {
        return pwr::Mode::AppIdle;
    }
    if (ParallelNetGraceHoldsLocked()) {
        return pwr::Mode::NetActive;
    }
    pwr::ClearNetGraceLocked();
    return pwr::Mode::AppIdle;
}

int NormalizeIdleMhz(int mhz)
{
    if (mhz == 160 || mhz == 240 || mhz == 320) {
        return mhz;
    }
    return kIdleMhzDefault;
}

int NormalizeNetGraceSec(int sec)
{
    if (sec == 0 || sec == 30 || sec == 60 || sec == 120) {
        return sec;
    }
    return pwr::kNetGraceSecDefault;
}

int NormalizeStandbyOffSec(int sec)
{
    if (sec == 30 * 60 || sec == 60 * 60 || sec == 3 * 60 * 60 || sec == 24 * 60 * 60) {
        return sec;
    }
    return pwr::kStandbyToShutdownSecDefault;
}

void LoadPowerPrefsFromNvs()
{
    Settings settings(kPowerNvsNs, false);
    pwr::idle_cpu_mhz = NormalizeIdleMhz(settings.GetInt(kIdleMhzNvsKey, kIdleMhzDefault));
    pwr::net_grace_sec =
        NormalizeNetGraceSec(settings.GetInt(kNetGraceNvsKey, pwr::kNetGraceSecDefault));
    pwr::standby_to_shutdown_sec =
        NormalizeStandbyOffSec(settings.GetInt(kStandbyOffNvsKey, pwr::kStandbyToShutdownSecDefault));
    ESP_LOGI(TAG, "power config idle_mhz=%d idle_stb_s=%d net_grace_s=%d stb_off_s=%d", pwr::idle_cpu_mhz,
             pwr::idle_to_standby_sec, pwr::net_grace_sec, pwr::standby_to_shutdown_sec);
}

// LVGL worker stack is in PSRAM: never write NVS directly in this task (it disables cache and triggers an assert).
void PersistIdleMhzTask(void* arg)
{
    const int mhz = static_cast<int>(reinterpret_cast<intptr_t>(arg));
    Settings settings(kPowerNvsNs, true);
    settings.SetInt(kIdleMhzNvsKey, mhz);
    ESP_LOGI(TAG, "nvs save idle_mhz=%d", mhz);
    vTaskDelete(nullptr);
}

void PersistPowerTimeoutTask(void* /*arg*/)
{
    for (;;) {
        const int sec = s_net_grace_pending.exchange(-1);
        const int standby_sec = s_standby_off_pending.exchange(-1);
        if (sec >= 0 || standby_sec >= 0) {
            // Process the update after committing and closing NVS, so an old value cannot overwrite the new one.
            {
                Settings settings(kPowerNvsNs, true);
                if (sec >= 0) settings.SetInt(kNetGraceNvsKey, sec);
                if (standby_sec >= 0) settings.SetInt(kStandbyOffNvsKey, standby_sec);
            }
            if (sec >= 0) ESP_LOGI(TAG, "nvs save net_grace_s=%d", sec);
            if (standby_sec >= 0) ESP_LOGI(TAG, "nvs save standby_off_s=%d", standby_sec);
            continue;
        }
        s_timeout_writer_running.store(false);
        if ((s_net_grace_pending.load() < 0 && s_standby_off_pending.load() < 0) || s_timeout_writer_running.exchange(true)) {
            break;
        }
    }
    vTaskDelete(nullptr);
}

void StartPowerTimeoutWriter()
{
    if ((s_net_grace_pending.load() >= 0 || s_standby_off_pending.load() >= 0) &&
        !s_timeout_writer_running.exchange(true)) {
        if (xTaskCreate(PersistPowerTimeoutTask, "power_time_nvs", 4096, nullptr, 5, nullptr) != pdPASS) {
            s_timeout_writer_running.store(false);
            ESP_LOGE(TAG, "xTaskCreate(power_time_nvs) failed");
        }
    }
}

void CpuFreqAsyncCb(void* /*arg*/)
{
    s_cpu_freq_async_queued.store(false, std::memory_order_release);
    const int mhz = s_cpu_mhz_pending.exchange(0);
    if (mhz != 0) {
        power_hw_cpu_freq_set(mhz);
    }
    if (s_cpu_mhz_pending.load() != 0 &&
        !s_cpu_freq_async_queued.exchange(true, std::memory_order_acq_rel)) {
        if (!ScreenLvAsync(CpuFreqAsyncCb)) {
            s_cpu_freq_async_queued.store(false, std::memory_order_release);
            ESP_LOGW(TAG, "cpu freq re-queue failed");
        }
    }
}

void TickCb(void* /*arg*/)
{
    power_hw_report_sleep_reset();
    if (pwr::mu == nullptr) {
        return;
    }
    xSemaphoreTake(pwr::mu, portMAX_DELAY);
    pwr::ReevaluateLocked();
    if (pwr::mode == pwr::Mode::StandbyUi && pwr::StandbyUiLongEnoughLocked()) {
        pwr::RequestShutdownLocked();
    }
    xSemaphoreGive(pwr::mu);
    pwr::FlushCpuFreqOutsideLock();
}

void FlushForegroundNetworkAsync()
{
    if (s_foreground_flush_queued.exchange(true)) return;
    if (!Application::GetInstance().Schedule([]() {
        // The hardware executor re-reads the latest pending state, so quickly leaving a page or re-entering standby will not replay stale needs.
        pwr::FlushCpuFreqOutsideLock();
        s_foreground_flush_queued.store(false);
    }, Application::TaskDomain::Network)) {
        // The need is stored in the refcount; the existing policy tick re-evaluates and executes it, so no acquire or release is lost.
        s_foreground_flush_queued.store(false);
    }
}

void SelfCheckThresholdsOnce()
{
    if (pwr::StandbyToShutdownUs() < pwr::UserIdleToStandbyUs()) {
        ESP_LOGE(TAG, "self-check: shutdown threshold must not be below idle-to-standby");
    }
}

}  // namespace

namespace pwr {

void ClearNetGraceLocked()
{
}

const char* ModeName(Mode m)
{
    switch (m) {
        case Mode::Full:
            return "Full";
        case Mode::NetActive:
            return "NetActive";
        case Mode::KeepNet:
            return "KeepNet";
        case Mode::AppIdle:
            return "AppIdle";
        case Mode::StandbyUi:
            return "StandbyUi";
        default:
            return "?";
    }
}

void QueueCpuMhzLocked(int mhz)
{
    if (mhz == queued_cpu_mhz) {
        return;
    }
    queued_cpu_mhz = mhz;
    s_cpu_mhz_pending.store(mhz);
}

void FlushCpuFreqOutsideLock()
{
    if (s_cpu_mhz_pending.load() != 0) {
        // Prefer posting to the UI queue; on failure set the frequency directly in this task
        if (!s_cpu_freq_async_queued.exchange(true, std::memory_order_acq_rel)) {
            if (!ScreenLvAsync(CpuFreqAsyncCb)) {
                s_cpu_freq_async_queued.store(false, std::memory_order_release);
                const int mhz = s_cpu_mhz_pending.exchange(0);
                if (mhz != 0) {
                    power_hw_cpu_freq_set(mhz);
                }
            }
        }
    }

    // Network operations may block; a single executor runs them serially outside the lock, re-reading the latest request at each step.
    xSemaphoreTake(mu, portMAX_DELAY);
    if (s_hw_flushing) {
        xSemaphoreGive(mu);
        return;
    }
    s_hw_flushing = true;
    for (;;) {
        enum class Action {
            None,      // No pending operation
            RailOn,    // Restore shared power
            WifiStop,  // Pause WiFi
            WifiStart, // Resume WiFi
            RailOff,   // Turn off shared power
        };
        Action action = Action::None;
        if (main_rail_on_pending) {
            main_rail_on_pending = false;
            action = Action::RailOn;
        } else if (wifi_stop_pending) {
            wifi_stop_pending = false;
            action = Action::WifiStop;
        } else if (wifi_start_pending) {
            wifi_start_pending = false;
            action = Action::WifiStart;
        } else if (main_rail_off_pending) {
            main_rail_off_pending = false;
            action = Action::RailOff;
        }
        if (action == Action::None) {
            s_hw_flushing = false;
            xSemaphoreGive(mu);
            break;
        }
        xSemaphoreGive(mu);
        switch (action) {
            case Action::RailOn:
                power_hw_main_rail_set(true);
                break;
            case Action::WifiStop:
                power_hw_wifi_stop();
                break;
            case Action::WifiStart:
                power_hw_wifi_start();
                break;
            case Action::RailOff:
                power_hw_main_rail_set(false);
                break;
            case Action::None:
                break;
        }
        xSemaphoreTake(mu, portMAX_DELAY);
    }

    xSemaphoreTake(mu, portMAX_DELAY);
    const bool show_standby = standby_show_pending;
    standby_show_pending = false;
    const bool restore_prov = restore_provisioning_ui_pending;
    restore_provisioning_ui_pending = false;
    xSemaphoreGive(mu);
    if (show_standby) {
        // Same as power key: do not go through MainEventLoop, to avoid being blocked by Baiwen waiting on network
        if (!ScreenLvAsyncUrgent(EnterStandbyUiShowCb)) {
            ScreenLvAsync(EnterStandbyUiShowCb);
        }
    }
    if (restore_prov) {
        ScreenLvAsync(RestoreProvisioningUiAsync);
    }
}

bool HasPendingHardwareWork()
{
    if (mu == nullptr) return false;
    xSemaphoreTake(mu, portMAX_DELAY);
    const bool pending = s_hw_flushing || wifi_start_pending || wifi_stop_pending ||
                         main_rail_on_pending || main_rail_off_pending;
    xSemaphoreGive(mu);
    return pending;
}

void BeginPowerOffLocked()
{
    SettingsLogUpload_RequestAbort("shutdown");
    if (shutdown_requested) {
        return;
    }
    // First step of power-off: touch deep sleep (then draw power-off image/pulse); no-op if standby LP already put it to sleep
    EnsureTouchSleepLocked();
    shutdown_requested = true;
    // Power-off task holds MAIN_PWR itself; cancel any unexecuted power-down pending to avoid racing with pwr_off
    main_rail_off_pending = false;
    main_rail_on_pending = false;
    power_hw_begin_power_off();
}

/** Same condition as want_wifi_off: AppIdle / standby Overlay -> MAIN_PWR power down */
void QueueMainRailForModeLocked(bool want_off)
{
    if (shutdown_requested) {
        return;
    }
    if (want_off) {
        if (!main_rail_off_by_policy) {
            main_rail_off_by_policy = true;
            main_rail_on_pending = false;
            main_rail_off_pending = true;
        } else if (power_hw_main_rail_is_on()) {
            // Paths like EnsureNetworkReady used to bypass and power up: standby Overlay adds the power-down
            main_rail_off_pending = true;
        }
    } else if (main_rail_off_by_policy) {
        main_rail_off_by_policy = false;
        main_rail_off_pending = false;
        main_rail_on_pending = true;
    }
}

void ApplyLocked(Mode next)
{
    if (board == nullptr) {
        return;
    }

    const Mode prev = mode;
    const bool want_main_rail_off =
        (next == Mode::AppIdle) ||
        (next == Mode::StandbyUi && StandbyScreen::IsActive());

    if (IsWifiBoard()) {
        const bool want_wifi_off =
            !WifiStation::GetInstance().IsUserEnabled() || next == Mode::AppIdle ||
            (next == Mode::StandbyUi && StandbyScreen::IsActive());
        if (want_wifi_off) {
            if (!wifi_stopped_by_policy) {
                wifi_stopped_by_policy = true;
                wifi_start_pending = false;
                wifi_stop_pending = true;
            }
        } else if (wifi_stopped_by_policy && next != Mode::StandbyUi) {
            wifi_stopped_by_policy = false;
            wifi_stop_pending = false;
            wifi_start_pending = true;
            if (next == Mode::KeepNet) {
                ESP_LOGI(TAG, "WiFi kept for soft session (KeepNet)");
            }
        }
    }

    if (next == prev) {
        if (next == Mode::StandbyUi && !standby_wake_exit && !shutdown_requested) {
            ArmStandbyLpTaskLocked();
            if (StandbyScreen::IsActive()) {
                QueueMainRailForModeLocked(true);
            }
        }
        // Even if the level is unchanged, refresh PA by DeviceState: Idle<->Speaking etc. often stays in NetActive
        const bool want_pa =
            !NeedHeld(PowerNeed::PeripheralReset) &&
            !NeedHeld(PowerNeed::UiKeepNet) &&
            ((next == Mode::Full) || (next == Mode::NetActive && DeviceWantsPa(device_state)) ||
             (next != Mode::StandbyUi && NeedHeld(PowerNeed::LocalPlayback)));
        if (!NeedHeld(PowerNeed::UiKeepNet)) {
            power_hw_pa_set(want_pa);
        }
        return;
    }

    mode = next;
    ESP_LOGI(TAG, "mode %s -> %s", ModeName(prev), ModeName(next));

    if (prev == Mode::StandbyUi && next != Mode::StandbyUi) {
        standby_wake_exit = false;
    }

    if (prev == Mode::StandbyUi && next == Mode::NetActive && IsProvisioningStateLocked()) {
        restore_provisioning_ui_pending = true;
    }

    if (next == Mode::StandbyUi) {
        ResetStandbyElapsedLocked();
        RequestStandbyUiAsync();
        ArmStandbyLpTaskLocked();
    } else {
        ClearStandbyElapsedLocked();
        standby_ui_requested = false;
        standby_show_pending = false;
        WakeTouchLocked();
    }

    const int want_mhz = (next == Mode::AppIdle) ? idle_cpu_mhz : CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ;
    const bool want_pa =
        !NeedHeld(PowerNeed::PeripheralReset) &&
        !NeedHeld(PowerNeed::UiKeepNet) &&
        ((next == Mode::Full) || (next == Mode::NetActive && DeviceWantsPa(device_state)) ||
         (next != Mode::StandbyUi && NeedHeld(PowerNeed::LocalPlayback)));
    QueueCpuMhzLocked(want_mhz);

    if (!NeedHeld(PowerNeed::UiKeepNet)) {
        power_hw_pa_set(want_pa);
    }

    // MAIN_PWR shares the keep-network power-down lifecycle (including 4G board AppIdle, independent of WiFi pause)
    QueueMainRailForModeLocked(want_main_rail_off);
}

void ReevaluateLocked()
{
    ApplyLocked(EvaluateLocked());
}

}  // namespace pwr

PowerPolicy& PowerPolicy::GetInstance()
{
    static PowerPolicy inst;
    return inst;
}

void PowerPolicy::Init(Board* board)
{
    ESP_ERROR_CHECK(power_hw_sleep_init());
    LoadPowerPrefsFromNvs();
    SelfCheckThresholdsOnce();
    pwr::board = board;
    // First read of Wi-Fi NVS must happen before peripheral tasks using PSRAM stacks start.
    if (IsWifiBoard()) WifiStation::GetInstance();
    pwr::shutdown_requested = false;
    pwr::lp_session_active = false;
    pwr::last_user_activity_us = esp_timer_get_time();
    if (pwr::mu == nullptr) {
        pwr::mu = xSemaphoreCreateMutex();
    }
    pwr::StartStandbyLpTask();
    if (pwr::tick == nullptr) {
        const esp_timer_create_args_t args = {
            .callback = &TickCb,
            .arg = nullptr,
            .dispatch_method = ESP_TIMER_TASK,
            .name = "pwr_pol",
            .skip_unhandled_events = true,
        };
        ESP_ERROR_CHECK(esp_timer_create(&args, &pwr::tick));
        ESP_ERROR_CHECK(esp_timer_start_periodic(pwr::tick, 1 * 1000 * 1000));
    }
    ESP_LOGI(TAG,
             "init ok (user-idle %d s -> standby, net_grace %d s, LP shutdown %d s, idle_mhz=%d, light_sleep=%d)",
             pwr::idle_to_standby_sec, pwr::net_grace_sec, pwr::standby_to_shutdown_sec, pwr::idle_cpu_mhz,
             pwr::kStandbyLpUseLightSleep ? 1 : 0);
}

void PowerPolicy::Acquire(PowerNeed need)
{
    if (need >= PowerNeed::kCount || pwr::mu == nullptr) {
        return;
    }
    xSemaphoreTake(pwr::mu, portMAX_DELAY);
    if (need == PowerNeed::PhoneCall || need == PowerNeed::BtAudio || need == PowerNeed::AudioSession ||
        need == PowerNeed::LocalMic || need == PowerNeed::OtaDownload || need == PowerNeed::UiKeepNet ||
        need == PowerNeed::PeripheralReset || need == PowerNeed::ForegroundNetwork) {
        pwr::ClearNetGraceLocked();
    }
    uint8_t& ref = pwr::need_ref[static_cast<int>(need)];
    if (ref < 255) {
        ++ref;
    }
    if (!StandbyScreen::IsActive() &&
        (NeedsHardNetActiveLocked() || AnyFullNeed() ||
         NeedHeld(PowerNeed::StandbyInhibit) || NeedHeld(PowerNeed::UsbVirtualDisk))) {
        pwr::standby_ui_requested = false;
        pwr::standby_show_pending = false;
    }
    pwr::ReevaluateLocked();
    xSemaphoreGive(pwr::mu);
    if (need == PowerNeed::ForegroundNetwork) FlushForegroundNetworkAsync();
    else pwr::FlushCpuFreqOutsideLock();
}

void PowerPolicy::Release(PowerNeed need)
{
    if (need >= PowerNeed::kCount || pwr::mu == nullptr) {
        return;
    }
    xSemaphoreTake(pwr::mu, portMAX_DELAY);
    const bool hard_before = NeedsHardNetActiveLocked();
    const bool usb_before = NeedHeld(PowerNeed::UsbVirtualDisk);
    const bool inhibit_before = NeedHeld(PowerNeed::StandbyInhibit);
    uint8_t& ref = pwr::need_ref[static_cast<int>(need)];
    if (ref > 0) {
        --ref;
    }
    // Refresh the idle timer after hard network hold / virtual USB disk / standby inhibit is released, to avoid immediate standby
    if ((hard_before && !NeedsHardNetActiveLocked()) ||
        (usb_before && !NeedHeld(PowerNeed::UsbVirtualDisk)) ||
        (inhibit_before && !NeedHeld(PowerNeed::StandbyInhibit))) {
        pwr::last_user_activity_us = esp_timer_get_time();
    }
    // Network-waiting tasks may finish Resume only after the standby request; correct the actual STA state before the final release.
    if (need == PowerNeed::ForegroundNetwork && StandbyScreen::IsActive() && IsWifiBoard() &&
        !WifiStation::GetInstance().IsLpPaused()) {
        pwr::wifi_stopped_by_policy = false;
    }
    pwr::ReevaluateLocked();
    xSemaphoreGive(pwr::mu);
    if (need == PowerNeed::ForegroundNetwork) FlushForegroundNetworkAsync();
    else pwr::FlushCpuFreqOutsideLock();
}

bool PowerPolicy::HasForegroundNetworkWork() const
{
    if (pwr::mu == nullptr) return false;
    xSemaphoreTake(pwr::mu, portMAX_DELAY);
    const bool held = NeedHeld(PowerNeed::ForegroundNetwork);
    xSemaphoreGive(pwr::mu);
    return held;
}

void PowerPolicy::NotifyDeviceState(DeviceState state)
{
    if (pwr::mu == nullptr) {
        return;
    }
    xSemaphoreTake(pwr::mu, portMAX_DELAY);
    const bool perf_before = DeviceWantsPerf(pwr::device_state);
    pwr::device_state = state;
    // During listening/speaking DeviceWantsPerf blocks standby but does not refresh the idle timer; refresh it on dropping to Idle so light sleep is not entered right after release
    if (perf_before && !DeviceWantsPerf(state)) {
        pwr::last_user_activity_us = esp_timer_get_time();
    }
    pwr::ReevaluateLocked();
    xSemaphoreGive(pwr::mu);
    pwr::FlushCpuFreqOutsideLock();
}

void PowerPolicy::NotifyUserActivity()
{
    if (pwr::mu == nullptr) {
        return;
    }
    xSemaphoreTake(pwr::mu, portMAX_DELAY);
    const int64_t now = esp_timer_get_time();

    if (pwr::touch_asleep && pwr::board != nullptr) {
        if (pwr::board->TouchWakeByReset() == ESP_OK) {
            pwr::touch_asleep = false;
        }
    }

    if (pwr::mode == pwr::Mode::StandbyUi) {
        // Match 397 light-sleep semantics: exit standby only via POWER (EXT1/P17); when touch deep sleep is not wired, do not dismiss on accidental screen taps
        xSemaphoreGive(pwr::mu);
        return;
    }

    pwr::last_user_activity_us = now;
    pwr::ClearNetGraceLocked();
    xSemaphoreGive(pwr::mu);
}

bool PowerPolicy::IsTouchAsleep() const
{
    if (pwr::mu == nullptr) {
        return false;
    }
    xSemaphoreTake(pwr::mu, portMAX_DELAY);
    const bool asleep = pwr::touch_asleep;
    xSemaphoreGive(pwr::mu);
    return asleep;
}

void PowerPolicy::PreparePowerKeyStandby()
{
    if (pwr::mu == nullptr) {
        return;
    }
    xSemaphoreTake(pwr::mu, portMAX_DELAY);
    pwr::ClearNetGraceLocked();
    xSemaphoreGive(pwr::mu);
}

void PowerPolicy::RequestReevaluate()
{
    if (pwr::mu == nullptr) {
        return;
    }
    xSemaphoreTake(pwr::mu, portMAX_DELAY);
    pwr::ReevaluateLocked();
    xSemaphoreGive(pwr::mu);
    pwr::FlushCpuFreqOutsideLock();
}

void PowerPolicy::RequestPowerOff()
{
    SettingsLogUpload_RequestAbort("power_off");
    if (pwr::mu == nullptr) {
        power_hw_begin_power_off();
        return;
    }
    xSemaphoreTake(pwr::mu, portMAX_DELAY);
    ESP_LOGW(TAG, "RequestPowerOff");
    pwr::BeginPowerOffLocked();
    xSemaphoreGive(pwr::mu);
}

void PowerPolicy::OnStandbyOverlayDismissed()
{
    if (pwr::mu == nullptr) {
        return;
    }
    xSemaphoreTake(pwr::mu, portMAX_DELAY);
    pwr::standby_ui_requested = false;
    pwr::ClearStandbyElapsedLocked();
    pwr::standby_wake_exit = true;
    pwr::last_user_activity_us = esp_timer_get_time();
    pwr::ClearNetGraceLocked();
    pwr::ReevaluateLocked();
    pwr::standby_wake_exit = false;
    xSemaphoreGive(pwr::mu);
    pwr::FlushCpuFreqOutsideLock();
}

int PowerPolicy::GetIdleCpuMhz() const
{
    return pwr::idle_cpu_mhz;
}

int PowerPolicy::GetNetGraceSec() const
{
    if (pwr::mu == nullptr) {
        return pwr::net_grace_sec;
    }
    xSemaphoreTake(pwr::mu, portMAX_DELAY);
    const int sec = pwr::net_grace_sec;
    xSemaphoreGive(pwr::mu);
    return sec;
}

void PowerPolicy::SetIdleCpuMhz(int mhz)
{
    mhz = NormalizeIdleMhz(mhz);
    if (pwr::mu == nullptr) {
        if (pwr::idle_cpu_mhz == mhz) {
            return;
        }
        pwr::idle_cpu_mhz = mhz;
    } else {
        xSemaphoreTake(pwr::mu, portMAX_DELAY);
        if (pwr::idle_cpu_mhz == mhz) {
            xSemaphoreGive(pwr::mu);
            return;
        }
        pwr::idle_cpu_mhz = mhz;
        if (pwr::mode == pwr::Mode::AppIdle) {
            pwr::QueueCpuMhzLocked(mhz);
        }
        xSemaphoreGive(pwr::mu);
        pwr::FlushCpuFreqOutsideLock();
    }
    if (xTaskCreate(PersistIdleMhzTask, "idle_mhz_nvs", 4096,
                    reinterpret_cast<void*>(static_cast<intptr_t>(mhz)), 5, nullptr) != pdPASS) {
        ESP_LOGE(TAG, "xTaskCreate(idle_mhz_nvs) failed");
    }
}

void PowerPolicy::SetNetGraceSec(int sec)
{
    sec = NormalizeNetGraceSec(sec);
    if (pwr::mu != nullptr) {
        xSemaphoreTake(pwr::mu, portMAX_DELAY);
    }
    if (pwr::net_grace_sec != sec) {
        pwr::net_grace_sec = sec;
        s_net_grace_pending.store(sec);
        if (pwr::mu != nullptr) {
            // Atomically update policy and cancel old requests; in-flight network stop is compensated by the serial executor's recovery.
            pwr::ReevaluateLocked();
        }
    }
    if (pwr::mu != nullptr) {
        xSemaphoreGive(pwr::mu);
        pwr::FlushCpuFreqOutsideLock();
    }
    StartPowerTimeoutWriter();
}

int PowerPolicy::GetStandbyToShutdownSec() const
{
    if (pwr::mu == nullptr) return pwr::standby_to_shutdown_sec;
    xSemaphoreTake(pwr::mu, portMAX_DELAY);
    const int sec = pwr::standby_to_shutdown_sec;
    xSemaphoreGive(pwr::mu);
    return sec;
}

void PowerPolicy::SetStandbyToShutdownSec(int sec)
{
    sec = NormalizeStandbyOffSec(sec);
    if (pwr::mu != nullptr) xSemaphoreTake(pwr::mu, portMAX_DELAY);
    if (pwr::standby_to_shutdown_sec != sec) {
        pwr::standby_to_shutdown_sec = sec;
        s_standby_off_pending.store(sec);
    }
    if (pwr::mu != nullptr) xSemaphoreGive(pwr::mu);
    StartPowerTimeoutWriter();
}
