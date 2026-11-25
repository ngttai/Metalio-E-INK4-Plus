#ifndef _OTA_H
#define _OTA_H

#include <functional>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include <esp_err.h>
#include "board.h"

/** Local firmware in the SD card root; if detected at boot it takes priority over network OTA */
inline constexpr const char kOtaSdFirmwarePath[] = "/sdcard/Metalio-E-Ink4-Plus.bin";

class Ota {
public:
    Ota();
    ~Ota();

    esp_err_t CheckVersion();
    esp_err_t CheckChatConfiguration();
    esp_err_t Activate();
    bool HasActivationChallenge() { return has_activation_challenge_; }
    bool HasNewVersion() { return has_new_version_; }
    bool HasMqttConfig() { return has_mqtt_config_; }
    bool HasWebsocketConfig() { return has_websocket_config_; }
    bool HasActivationCode() { return has_activation_code_; }
    bool HasServerTime() { return has_server_time_; }
    bool StartUpgrade(std::function<void(int progress, size_t speed)> callback);
    bool StartUpgradeFromUrl(const std::string& url, std::function<void(int progress, size_t speed)> callback);
    /** @brief Flash the app partition from a local file (path is usually kOtaSdFirmwarePath) */
    bool StartUpgradeFromFile(const std::string& path,
                              std::function<void(int progress, size_t speed)> callback);
    void MarkCurrentVersionValid();

    /**
     * @brief Read the app version from the firmware image header (only for the confirm dialog, not for the upgrade decision)
     * @return true on successful read
     */
    static bool PeekFirmwareVersionFromFile(const std::string& path, std::string& out_version);

    const std::string& GetFirmwareVersion() const { return firmware_version_; }
    const std::string& GetCurrentVersion() const { return current_version_; }
    const std::string& GetFirmwareUrl() const { return firmware_url_; }
    const std::string& GetActivationMessage() const { return activation_message_; }
    const std::string& GetActivationCode() const { return activation_code_; }
    std::string GetCheckVersionUrl();

private:
    esp_err_t CheckResponse(bool chat_only);
    esp_err_t CheckResponseOnce(bool chat_only, int64_t deadline_us);
    bool chat_only_ = false;
    std::string activation_message_;
    std::string activation_code_;
    bool has_new_version_ = false;
    bool has_mqtt_config_ = false;
    bool has_websocket_config_ = false;
    bool has_server_time_ = false;
    bool has_activation_code_ = false;
    bool has_serial_number_ = false;
    bool has_activation_challenge_ = false;
    std::string current_version_;
    std::string firmware_version_;
    std::string firmware_url_;
    std::string activation_challenge_;
    std::string serial_number_;
    int activation_timeout_ms_ = 30000;

    bool Upgrade(const std::string& firmware_url);
    bool UpgradeFromFile(const std::string& path);
    std::function<void(int progress, size_t speed)> upgrade_callback_;
    std::vector<int> ParseVersion(const std::string& version);
    bool IsNewVersionAvailable(const std::string& currentVersion, const std::string& newVersion);
    std::string GetActivationPayload();
    std::unique_ptr<Http> SetupHttp();
};

#endif // _OTA_H
