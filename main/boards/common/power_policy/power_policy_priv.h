/*
 * Internal header of the power_policy directory: state and API shared by the scheduler and submodules.
 * Included only by power_policy.cc / power_policy_standby_lp.cc.
 */
#pragma once

#include "board.h"
#include "device_state.h"
#include "power_policy.h"

#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

#include <cstdint>

namespace pwr {

enum class Mode : uint8_t {
    Full = 0,   // Phone/BT: full speed + PA
    NetActive,  // Full speed + keep WiFi (PA handled separately)
    KeepNet,    // Reserved level (not selected by evaluation for now)
    AppIdle,    // PA off + WiFi off + idle down-clock
    StandbyUi,  // Light-sleep standby
};

inline constexpr int kNetGraceSecDefault = 30;                  // Default linger seconds before disconnect
inline constexpr uint64_t kLightSleepSliceUs = 60ULL * 1000 * 1000; // Max duration of a single light-sleep slice
inline constexpr bool kStandbyLpUseLightSleep = true; // true=light sleep; false=vTaskDelay (for UART debugging)

extern Board* board;                         // Current board instance
extern SemaphoreHandle_t mu;                 // Policy mutex
extern uint8_t need_ref[static_cast<int>(PowerNeed::kCount)]; // PowerNeed reentrant counts
extern DeviceState device_state;             // Most recent business state
extern Mode mode;                            // Current power level
extern bool wifi_stopped_by_policy;          // Whether this policy has paused WiFi
extern bool wifi_stop_pending;               // Pending Pause WiFi outside the lock
extern bool wifi_start_pending;              // Pending Resume WiFi outside the lock
extern bool main_rail_off_by_policy;         // Whether this policy has requested MAIN_PWR power down
extern bool main_rail_off_pending;           // Pending MAIN_PWR off outside the lock
extern bool main_rail_on_pending;            // Pending MAIN_PWR on outside the lock (includes BT mode 1)
extern bool standby_show_pending;            // Pending queued StandbyScreen::Show outside the lock
extern bool restore_provisioning_ui_pending; // Pending restore of provisioning/activation UI outside the lock
extern bool touch_asleep;                    // Whether the touch chip has been put into deep sleep
extern int idle_cpu_mhz;                     // AppIdle target CPU MHz
extern int queued_cpu_mhz;                   // Most recently posted/applied target MHz; 0=unknown
inline constexpr int idle_to_standby_sec = 5 * 60; // Fixed idle seconds before entering standby
extern int net_grace_sec;                    // Linger before disconnect (seconds); 0=never disconnect due to idle
inline constexpr int kStandbyToShutdownSecDefault = 30 * 60; // Default cumulative standby power-off time, in seconds
extern int standby_to_shutdown_sec; // Cumulative standby power-off time, in seconds
extern int64_t last_user_activity_us;        // Timestamp of the most recent user activity
extern int64_t standby_elapsed_us;           // Closed standby time (awake segments + completed light-sleep segments)
extern int64_t standby_awake_mark_us;        // Start of the current awake segment; 0=not in an awake segment
extern bool standby_ui_requested;            // Standby Overlay display requested
extern bool shutdown_requested;              // Hard power-off initiated
extern esp_timer_handle_t tick;              // 1s evaluation timer
extern TaskHandle_t lp_task;                 // Standby light-sleep task
extern bool lp_session_active;               // LP session in progress
extern bool standby_wake_exit;               // Exiting standby this round: block request bit from re-entering

/** @brief Idle -> standby threshold (microseconds) */
inline int64_t UserIdleToStandbyUs()
{
    return static_cast<int64_t>(idle_to_standby_sec) * 1000000LL;
}

/** @brief Linger threshold before disconnect (microseconds) */
inline int64_t NetGraceUs()
{
    return static_cast<int64_t>(net_grace_sec) * 1000000LL;
}

/** @brief Clear disconnect linger (kept for call-site compatibility; timing now derived from last_user_activity_us) */
void ClearNetGraceLocked();

/** @brief Cumulative light sleep -> power-off threshold (microseconds) */
inline int64_t StandbyToShutdownUs()
{
    return static_cast<int64_t>(standby_to_shutdown_sec) * 1000000LL;
}

/** @brief Level name (for logging) */
const char* ModeName(Mode m);

/** @brief Recompute and Apply under the lock */
void ReevaluateLocked();
/** @brief After releasing the lock, post/execute pending CPU frequency change and pending Pause/Resume WiFi */
void FlushCpuFreqOutsideLock();
/** @brief Query whether any network or shared-power operation is still pending or finishing */
bool HasPendingHardwareWork();
/** @brief Register target CPU MHz under the lock (skip if unchanged) */
void QueueCpuMhzLocked(int mhz);
/** @brief Initiate hard power-off under the lock (idempotent) */
void BeginPowerOffLocked();

/** @brief Wake the standby_lp task if not already in a session */
void ArmStandbyLpTaskLocked();
/** @brief Asynchronously Show the standby Overlay (idempotent) */
void RequestStandbyUiAsync();
/** @brief Clear standby accumulation and awake mark */
void ClearStandbyElapsedLocked();
/** @brief Reset standby timer to zero and open an awake segment */
void ResetStandbyElapsedLocked();
/** @brief If touch is asleep, wake it via hardware RST */
void WakeTouchLocked();
/** @brief If touch is not asleep, write A5 to enter deep sleep */
void EnsureTouchSleepLocked();
/** @brief Whether cumulative standby has reached the power-off threshold */
bool StandbyUiLongEnoughLocked();
/** @brief Standby timeout: log and BeginPowerOff */
void RequestShutdownLocked();
/** @brief Mark standby exit and clear accumulation (blocks re-entry) */
void PrepareStandbyWakeExitLocked();
/** @brief Prepare exit under the lock and asynchronously Dismiss the Overlay */
void RequestDismissStandbyOverlay();
/** @brief Create the standby_lp task at Init (idempotent) */
void StartStandbyLpTask();

}  // namespace pwr
