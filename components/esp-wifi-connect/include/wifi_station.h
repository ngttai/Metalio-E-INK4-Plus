#ifndef _WIFI_STATION_H_
#define _WIFI_STATION_H_

#include <string>
#include <vector>
#include <functional>
#include <atomic>

#include <esp_event.h>
#include <esp_timer.h>
#include <esp_netif.h>
#include <esp_wifi_types_generic.h>
#include <sdkconfig.h>

#if CONFIG_BOARD_TYPE_METALIO_E_INK4_PLUS || CONFIG_BOARD_TYPE_METALIO_E_INK4_PLUS_GLOBAL
constexpr int8_t kMetalioWifiMaxTxPower = 48; // TX power request cap, in units of 0.25 dBm, equals 12 dBm
#endif

struct WifiApRecord {
    std::string ssid;
    std::string password;
    int channel;
    wifi_auth_mode_t authmode;
    uint8_t bssid[6];
};

class WifiStation {
public:
    static WifiStation& GetInstance();
    void AddAuth(const std::string &&ssid, const std::string &&password);
    void Start();
    void Stop();
    /** @brief Set and save the user Wi-Fi switch; when off, background auto-recovery is blocked; no switch on save failure */
    esp_err_t SetUserEnabled(bool enabled);
    /** @brief Query whether the user allows Wi-Fi; last setting restored after reboot; allowed if unset */
    bool IsUserEnabled() const { return user_enabled_.load(); }
    /**
     * @brief Standby light sleep: stop only the radio, keep netif/events to avoid repeated destroy/create
     */
    void PauseForLp();
    /**
     * @brief Standby wake: restore the radio and reconnect
     * @return ESP_OK on success
     */
    esp_err_t ResumeFromLp();
    /**
     * @brief Whether in the light-sleep paused state
     */
    bool IsLpPaused() const { return lp_paused_; }
    bool IsConnected();
    /**
     * @brief STA started but not connected (scanning/associating/reconnecting); false while light-sleep paused
     */
    bool IsLinkInProgress();
    /**
     * @brief Not connected and in the scanning phase (as opposed to associating/reconnecting)
     */
    bool IsScanning();
    bool WaitForConnected(int timeout_ms = 10000);
    // Status queries tolerate disconnect/stop racing with the driver call.
    // On failure, ap_info is cleared and callers must treat it as unavailable.
    bool TryGetApInfo(wifi_ap_record_t& ap_info);
    static constexpr int8_t kRssiUnavailable = -128;
    static constexpr uint8_t kChannelUnavailable = 0;
    int8_t GetRssi();
    std::string GetSsid() const { return ssid_; }
    std::string GetIpAddress() const { return ip_address_; }
    uint8_t GetChannel();
    void SetPowerSaveMode(bool enabled);

    void OnConnect(std::function<void(const std::string& ssid)> on_connect);
    void OnConnected(std::function<void(const std::string& ssid)> on_connected);
    void OnScanBegin(std::function<void()> on_scan_begin);

private:
    WifiStation();
    ~WifiStation();
    WifiStation(const WifiStation&) = delete;
    WifiStation& operator=(const WifiStation&) = delete;

    EventGroupHandle_t event_group_;
    esp_timer_handle_t timer_handle_ = nullptr;
    esp_event_handler_instance_t instance_any_id_ = nullptr;
    esp_event_handler_instance_t instance_got_ip_ = nullptr;
    esp_netif_t* station_netif_ = nullptr;
    std::atomic<bool> lp_paused_{false}; // Blocks background connection across tasks after pause or stop
    std::atomic<bool> user_enabled_{true}; // User manual off takes precedence over auto-connect and standby resume
    bool fast_reconnect_on_start_ = false; // LP resume: connect directly on STA_START, skip scanning
    bool scanning_ = false; // Scanning (as opposed to associating/reconnecting while not connected)
    std::string ssid_;
    std::string password_;
    std::string ip_address_;
    int8_t max_tx_power_;
    uint8_t remember_bssid_;
    int reconnect_count_ = 0;
    std::function<void(const std::string& ssid)> on_connect_;
    std::function<void(const std::string& ssid)> on_connected_;
    std::function<void()> on_scan_begin_;
    std::vector<WifiApRecord> connect_queue_;

    void HandleScanResult();
    void StartConnect();
    static void WifiEventHandler(void* arg, esp_event_base_t event_base, int32_t event_id, void* event_data);
    static void IpEventHandler(void* arg, esp_event_base_t event_base, int32_t event_id, void* event_data);
};

#endif // _WIFI_STATION_H_
