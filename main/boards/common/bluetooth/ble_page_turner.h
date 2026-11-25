#pragma once

#include <cstdint>
#include <memory>
#include <vector>

namespace BlePageTurner {
constexpr int kMaxDevices = 6;

enum class Action : uint8_t {
    kPrevious, // Previous page
    kNext, // Next page
    kStandby, // Enter standby
};

enum class State : uint8_t {
    kIdle, // Waiting to scan
    kStarting, // Initializing BLE
    kConnecting, // Connecting and subscribing to notifications
    kConnected, // Notifications subscribed
    kError, // Operation failed, can rescan
};

enum class Model : uint8_t {
    kFree2, // Free 2
    kFree3R, // Free3-R
    kSmart1E, // Smart 1-E
    kHbtr002X, // HBTR002-X
    kHbtr003X, // HBTR003-X
    kCount, // Number of models, not used for persistence
};

/** @brief Get the page turner advertising name */
constexpr const char* ModelName(Model model) {
    switch (model) {
        case Model::kFree2: return "Free 2";
        case Model::kFree3R: return "Free3-R";
        case Model::kSmart1E: return "Smart 1-E";
        case Model::kHbtr002X: return "HBTR002-X";
        case Model::kHbtr003X: return "HBTR003-X";
        default: return "";
    }
}

/** @brief Check whether the model already has a learnable page-turn key protocol */
constexpr bool SupportsButtonLearning(Model model) {
    return model == Model::kFree2 || model == Model::kFree3R || model == Model::kSmart1E ||
        model == Model::kHbtr002X || model == Model::kHbtr003X;
}

struct Device {
    char address[18] = {}; // Device address
    Model model = Model::kFree2; // Model identified by scan
    int8_t rssi = -127; // Signal strength from the latest scan
    int saved_index = -1; // Corresponding saved device, -1 if not saved
};

struct SavedDevice {
    char address[18] = {}; // Saved device identity address
    uint8_t keys[2] = {1, 2}; // Input number bound to each function, 0 if not set
    Model model = Model::kFree2; // Saved device model
    bool nearby = false; // Found in the latest scan or currently connected
    int8_t rssi = -127; // Signal strength from the latest scan
};

struct Snapshot {
    State state = State::kIdle; // Current connection state
    bool enabled = false; // Auto-connect switch, stays on after a successful manual connection
    bool scanning = false; // Scan is independent of connection, nearby devices can be refreshed while connected
    bool searching = false; // Time-limited auto-connect in progress
    bool timed_out = false; // Auto-connect timed out and was turned off
    bool binding_pending = false; // Key bindings being saved
    bool operation_failed = false; // Last binding save failed
    char target_address[18] = {}; // Address of the device currently connected or connecting
    Model target_model = Model::kFree2; // Model currently connected or connecting
    Device devices[kMaxDevices]; // Bounded scan results
    int count = 0; // Number of scan results
    uint32_t revision = 0; // State change sequence number
    std::shared_ptr<const std::vector<SavedDevice>> saved; // Immutable device list published on state change
    int saved_count = 0; // Number of saved devices
    int active_saved = -1; // Saved index of the currently connected device
    bool learning = false; // Isolate business input during learning
    uint8_t learned_key = 0; // Most recently identified input number

    /** @brief Get the saved device list held by the current snapshot */
    const std::vector<SavedDevice>& Saved() const {
        static const std::vector<SavedDevice> empty;
        return saved ? *saved : empty;
    }
};

enum class KeyPhase : uint8_t {
    kClick, // Short press
    kCancel, // Cancel unfinished input
};
using CommandHandler = void (*)(Action action, KeyPhase phase); // BLE thread callback, must not operate the UI synchronously

/** @brief Initialize the page-turn input callback and load persisted settings, without starting a scan */
void Init(CommandHandler handler);
/** @brief Handle time-limited auto-connect; called by existing UI polling, non-blocking */
void Poll();
/** @brief Set the auto-connect switch; when off, fully release the BLE stack in the background and save the setting, re-initialize when turned on again */
bool SetEnabled(bool enabled);
/** @brief Pause Bluetooth activity on entering standby, search again per the original switch on exiting standby */
void SetStandby(bool standby);
/** @brief Get a copy of the page turner state and scan results */
Snapshot GetSnapshot();
/** @brief Asynchronously scan for recognizable page turners; background refresh keeps the previous results and removes undiscovered devices when done */
bool Scan(CommandHandler handler, bool keep_results = false);
/** @brief Cancel the device management scan; if auto-connect is off, release the BLE stack in the background after the scan exits */
void StopScan();
/** @brief Asynchronously connect a device from the scan list by address, so background refresh cannot shift entry indices */
bool Connect(const char* address);
/** @brief Asynchronously connect a saved device by address, no rescan needed */
bool ConnectSaved(const char* address);
/** @brief Asynchronously forget a device, its pairing keys and key config by address; an active connection will be disconnected */
bool Forget(const char* address);
/** @brief Start or end key learning for the current connection; clears the last identified result on start */
bool SetLearning(bool enabled);
/** @brief Save the input number for the given function; previous page and next page are mutually exclusive */
bool Bind(Action action, uint8_t key);
/** @brief Asynchronously cancel scan, connect, or disconnect the current device */
void Disconnect();
/** @brief Stop BLE and release the stack before light sleep; must be called from a non-UI, non-BLE task, light sleep should be deferred on failure */
bool PrepareSleep();
} // namespace BlePageTurner
