/*
 * Low-power policy: activity bits + user idle timer -> single-point evaluation -> power_hw atomic execution.
 * Business code calls PowerPolicy::GetInstance() directly; do not forward through Board.
 *
 * Level summary: Full=phone/BT; NetActive=full speed with network kept (PA handled separately);
 * AppIdle=WiFi off + idle down-clock (settings allow 160/240/320, default 320); may linger in NetActive before disconnect (30/60/120s or never).
 * PA: Full (phone/BT), Speaking, audio test or LocalPlayback; Connecting/Listening keep network but do not enable PA.
 * Translation page UiKeepNet does not take part in PA_en.
 * StandbyInhibit / UsbVirtualDisk: block idle standby, do not hard-hold network, do not enable PA.
 */
#pragma once

#include "device_state.h"

#include <cstdint>

class Board;

/** BOOT long-press threshold (ms): Baiwen PTT / enter page from home (standby Overlay ignores BOOT) */
inline constexpr uint16_t kBootLongPressMs = 500;
/** POWER long-press threshold (ms): hard power-off; standby light-sleep press duration uses the same value */
inline constexpr uint16_t kPowerLongPressMs = 3000;

/** Activity needs declared by business code to the power policy (stackable) */
enum class PowerNeed : uint8_t {
    PhoneCall = 0, // Cellular call: full power + PA
    BtAudio,       // BT call/audio: full power + PA
    AudioSession,  // Baiwen cloud channel: standby in NetActive; speaking enables PA via DeviceState
    LocalMic,      // Local recording/real-time translation mic capture: hard network hold, does not drive PA
    OtaDownload,   // OTA/short HTTP/cloud sync: hard network hold; while held, idle standby is not counted
    UiKeepNet,     // Translation page keeps network at full speed; this page does not take part in PA_en
    UsbVirtualDisk, // Virtual USB disk enabled: idle standby not counted (no hard network hold)
    StandbyInhibit, // Factory burn-in etc.: block idle standby; no hard network hold, does not drive PA (PA still follows DeviceState)
    PeripheralReset, // Shared power reset: stay active, keep network, force PA off
    ForegroundNetwork, // Foreground network pages and their queries: soft network keep, do not refresh idle timer, do not affect PA
    LocalPlayback, // Local audio playback: keep PA on, network not required
    kCount
};

class PowerPolicy {
public:
    /**
     * @brief Get the power policy singleton
     */
    static PowerPolicy& GetInstance();

    /**
     * @brief Register the Board at the end of board construction and start the evaluation timer
     * @param board Current board instance
     */
    void Init(Board* board);

    /**
     * @brief Declare an activity need (reentrant count)
     * @param need Need type
     */
    void Acquire(PowerNeed need);

    /**
     * @brief Release an activity need
     * @param need Need type
     */
    void Release(PowerNeed need);

    /** @brief Whether foreground network pages or their requests still hold references, so the standby task can wait for them to finish */
    bool HasForegroundNetworkWork() const;

    /**
     * @brief Sync device business state (listening/upgrade etc. drive hard network hold)
     * @param state Current DeviceState
     */
    void NotifyDeviceState(DeviceState state);

    /**
     * @brief Touch/key: reset idle timer; a screen tap during standby settle cancels light sleep
     */
    void NotifyUserActivity();

    /** Whether the touch chip is in deep sleep (standby LP); touch_feed must skip I2C reads to avoid error spam */
    bool IsTouchAsleep() const;

    /**
     * @brief Request an immediate recompute of the power level
     */
    void RequestReevaluate();

    /**
     * @brief Standby Overlay closed: clear standby request and recompute
     */
    void OnStandbyOverlayDismissed();

    /**
     * @brief POWER long press or standby timeout: perform hard power-off (calls power_hw internally)
     */
    void RequestPowerOff();

    /**
     * @brief Read the AppIdle target CPU frequency (MHz)
     * @return 160 / 240 / 320
     */
    int GetIdleCpuMhz() const;

    /**
     * @brief Set the AppIdle target CPU frequency and write it to NVS
     * @param mhz Only 160 / 240 / 320 accepted; other values fall back to default 320
     */
    void SetIdleCpuMhz(int mhz);

    /**
     * @brief How long (seconds) to stay connected after no keep-network need remains
     * @return 0 (never disconnect due to idle) / 30 / 60 / 120
     */
    int GetNetGraceSec() const;

    /**
     * @brief Set the linger time before disconnect and write it to NVS
     * @param sec Only 0 / 30 / 60 / 120 accepted; other values fall back to default 30; 0 does not affect network stop on standby
     */
    void SetNetGraceSec(int sec);

    /** @brief Get the cumulative standby auto power-off time in seconds, default 30 minutes */
    int GetStandbyToShutdownSec() const;

    /**
     * @brief Set the cumulative standby auto power-off time and save asynchronously
     * @param sec Accepts 1800, 3600, 10800 or 86400; other values revert to default 1800 seconds
     */
    void SetStandbyToShutdownSec(int sec);

    /**
     * @brief Power key short press enters standby: skip disconnect linger
     */
    void PreparePowerKeyStandby();

private:
    PowerPolicy() = default;
    PowerPolicy(const PowerPolicy&) = delete;
    PowerPolicy& operator=(const PowerPolicy&) = delete;
};

/**
 * @brief RAII holder of a PowerNeed; must leave scope (Release) before vTaskDelete
 */
class PowerNeedHold {
public:
    explicit PowerNeedHold(PowerNeed need) : need_(need)
    {
        PowerPolicy::GetInstance().Acquire(need_);
    }
    ~PowerNeedHold()
    {
        PowerPolicy::GetInstance().Release(need_);
    }
    PowerNeedHold(const PowerNeedHold&) = delete;
    PowerNeedHold& operator=(const PowerNeedHold&) = delete;

private:
    PowerNeed need_;
};
