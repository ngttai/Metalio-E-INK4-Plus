#pragma once
#include <array>
#include <memory>
#include <optional>
#include <string>
#include <lvgl.h>
#include "app_store/app_api.h"
#include "app_store/app_store.h"
#include "power_policy.h"

struct AppAudioPlayer;
struct AppAudioRecorder;

namespace AppRuntimeServices {
struct Timer {
    lv_timer_t* handle = nullptr; // LVGL-managed timer
    uint32_t id = 0; // Non-zero ID visible to the app
    xz_app_click_t callback = nullptr; // ELF callback
    void* context = nullptr; // App callback data
    bool repeat = false; // Whether it repeats
    lv_obj_t* root = nullptr; // Used to suppress callbacks after leaving the page
};
struct State {
    lv_obj_t* root = nullptr; // App content root container
    lv_obj_t* keyboard = nullptr; // Currently managed keyboard
    std::string storage_key; // Private data directory name composed of the validated app name and ID
    std::array<Timer, 8> timers {}; // Fixed upper limit of foreground timers
    uint32_t next_id = 0; // Timer IDs not reused during the current run
    std::optional<PowerNeedHold> awake; // Holds the auto-standby inhibit reference only while running
    std::optional<PowerNeedHold> vibration_hold; // Blocks idle standby until a single vibration finishes
    uint64_t vibration_until = 0; // Monotonic millisecond deadline of this app vibration
    lv_timer_t* foreground_timer = nullptr; // Foreground timing and sensor subscription management
    uint64_t foreground_elapsed = 0; // Accumulated foreground milliseconds
    uint64_t foreground_last = 0; // Last host monotonic time
    bool foreground = false; // Whether it was in the foreground at the last check
    bool acceleration_requested = false; // App sampling request
    bool acceleration_running = false; // Applied driver subscription state
    uint32_t transition_sequence = 0; // Last frame submitted before the push-white request
    bool transition_pending = false; // Wait for the physical refresh of the target frame to complete
    bool open = false; // Whether new service requests are accepted
    bool closing = false; // Whether the exit callback is running
    xz_app_click_t on_exit = nullptr; // Callback run once on exit
    void* exit_context = nullptr; // Exit callback data
    xz_app_back_t on_back = nullptr; // App-internal back handling
    void* back_context = nullptr; // Back callback data
    std::shared_ptr<AppAudioRecorder> recorder; // Created on demand; does not reference ELF memory in the background
    std::shared_ptr<AppAudioPlayer> audio; // Host audio session; does not access ELF memory in the background
};
/** @brief Bind runtime base services and fill the ABI tail interfaces */
void Bind(State& state, xz_app_api_t& api, lv_obj_t* root, const AppStore::Item& item);
/** @brief Stop all callbacks and release managed resources; must be called before freeing the ELF and the UI */
void Close(State& state);
}
