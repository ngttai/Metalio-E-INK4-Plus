#ifndef BOARD_H
#define BOARD_H

#include <http.h>
#include <web_socket.h>
#include <mqtt.h>
#include <udp.h>
#include <string>
#include <network_interface.h>
#include <esp_err.h>

#include "backlight.h"
#include "camera.h"
#include "assets.h"

// Network event enum: unified callbacks for the business layer.
enum class NetworkEvent {
    Scanning,
    Connecting,
    Connected,
    Disconnected,
    WifiConfigModeEnter,
    WifiConfigModeExit,
    ModemDetecting,
    ModemErrorNoSim,
    ModemErrorRegDenied,
    ModemErrorInitFailed,
    ModemErrorTimeout
};

// Power saving level.
enum class PowerSaveLevel {
    LOW_POWER,
    BALANCED,
    PERFORMANCE,
};

// Network event callback: event / data, data may contain extra info such as SSID.
using NetworkEventCallback = std::function<void(NetworkEvent event, const std::string& data)>;


void* create_board();
class AudioCodec;
class Display;
class Board {
private:
    Board(const Board&) = delete; // Disable copy constructor
    Board& operator=(const Board&) = delete; // Disable assignment operator

protected:
    Board();
    std::string GenerateUuid();

    // Software-generated unique device ID
    std::string uuid_;

public:
    static Board& GetInstance() {
        static Board* instance = static_cast<Board*>(create_board());
        return *instance;
    }

    virtual ~Board() = default;
    virtual std::string GetBoardType() = 0;
    virtual std::string GetUuid() { return uuid_; }
    virtual Backlight* GetBacklight() { return nullptr; }
    virtual AudioCodec* GetAudioCodec() = 0;
    virtual bool GetTemperature(float& esp32temp);
    virtual Display* GetDisplay();
    virtual Camera* GetCamera();
    virtual NetworkInterface* GetNetwork() = 0;
    virtual void StartNetwork() = 0;
    /**
     * @brief Ensure the network is ready for business use (WiFi: associated and has an IP)
     * @param timeout_ms Max wait; default 30s
     * @return true if ready
     * @note After the power policy turns WiFi off, Ask AI/OTA etc. must call this before sending HTTP/WS
     * @note WiFi: Pause STA (stop scanning) if still not connected with timeout_ms>=30s; short slice failures do not stop it
     */
    virtual bool EnsureNetworkReady(int timeout_ms = 30000) {
        (void)timeout_ms;
        return true;
    }
    /**
     * @brief Refresh the network wait deadline (non-blocking); if an Ensure is already waiting, extend the shared deadline
     * @param timeout_ms Additional milliseconds to wait from now
     */
    virtual void RefreshNetworkWaitDeadline(int timeout_ms = 30000) { (void)timeout_ms; }
    /**
     * @brief Stop the network when the wait budget is used up and still not ready (WiFi: Pause STA); called at the end of the short slice loop
     */
    virtual void PauseNetworkIfNotReady() {}
    /**
     * @brief Whether the network is ready (WiFi: associated and has an IP), does not trigger reconnect
     */
    virtual bool IsNetworkReady() { return true; }
    /** @brief Return a hint for why the network is currently unavailable, default text if no specific reason */
    virtual const char* GetNetworkErrorText(const char* fallback) { return fallback; }
    /**
     * @brief SoftAP provisioning in progress (no internet); business should fail immediately, do not wait in EnsureNetworkReady
     */
    virtual bool IsWifiConfigMode() { return false; }
    virtual const char* GetNetworkStateIcon() = 0;
    /**
     * @brief Top bar status text while scanning/associating; returns nullptr when idle (continue showing the clock etc.)
     */
    virtual const char* GetNetworkBusyStatusText() { return nullptr; }
    virtual bool GetBatteryLevel(int &level, bool& charging, bool& discharging);
    virtual std::string GetSystemInfoJson();
    virtual void SetPowerSaveMode(bool enabled) = 0;
    virtual std::string GetBoardJson() = 0;
    virtual std::string GetDeviceStatusJson() = 0;
    virtual void SetNetworkEventCallback(NetworkEventCallback callback) { (void)callback; }
    // Called after OTA / successful network time sync: the board may write system time to RTC or other peripherals.
    virtual void OnNetworkTimeSynced() {}
    // Short vibration haptic feedback (virtual keys/taps etc.); empty implementation on boards without a motor.
    // Business code should use HapticPulseIfEnabled() so the key vibration switch in settings is respected.
    virtual void PulseVibration(int duration_ms = 50) {}
    // Motor always on/off (production burn-in etc.); bypasses the key vibration switch. Empty implementation on boards without a motor.
    virtual void SetVibration(bool on) { (void)on; }

    // Touch chip sleep: write register 0xA5=0x03; wake only via hardware RST
    virtual esp_err_t TouchEnterSleep() { return ESP_ERR_NOT_SUPPORTED; }
    // Exit sleep: hardware RST pulse
    virtual esp_err_t TouchWakeByReset() { return ESP_ERR_NOT_SUPPORTED; }
};

// Register board class: defines the create_board() factory for Board::GetInstance
#define DECLARE_BOARD(BOARD_CLASS_NAME) \
void* create_board() { \
    return new BOARD_CLASS_NAME(); \
}

#endif // BOARD_H
