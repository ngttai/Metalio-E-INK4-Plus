#ifndef DUAL_NETWORK_BOARD_H
#define DUAL_NETWORK_BOARD_H

#include "board.h"

#include <memory>
#include <driver/gpio.h>

enum class NetworkType {
    WIFI = 0,
    CELLULAR = 1
};

// Dual network board class, can switch between WiFi and 4G
class DualNetworkBoard : public Board {
private:
    // Base class pointer stores the currently active board
    std::unique_ptr<Board> current_board_;
    NetworkType network_type_ = NetworkType::CELLULAR;

    // Cellular(NT26) pin configuration
    gpio_num_t cellular_tx_pin_;
    gpio_num_t cellular_rx_pin_;
    gpio_num_t cellular_dtr_pin_;
    gpio_num_t cellular_ri_pin_;

    // Save network type to Settings
    void SaveNetworkTypeToSettings(NetworkType type);

    // Initialize the board for the current network type
    void InitializeCurrentBoard();

public:
    // Explicit constructor with SRDY/RI pin.
    DualNetworkBoard(gpio_num_t cellular_tx_pin,
        gpio_num_t cellular_rx_pin,
        gpio_num_t cellular_dtr_pin,
        gpio_num_t cellular_ri_pin,
        int32_t default_net_type);

    virtual ~DualNetworkBoard() = default;

    // Load network type from Settings (namespace "network", key "type": 0=WiFi, 1=4G)
    static NetworkType LoadNetworkTypeFromSettings(int32_t default_net_type);

    // Switch to the given network type; no-op if already the target type
    void SwitchToNetworkType(NetworkType type);

    // Get the current network type
    NetworkType GetNetworkType() const { return network_type_; }
    /** @brief Get the unavailable hint for the current network type */
    const char* GetNetworkErrorText(const char* fallback) override { return current_board_->GetNetworkErrorText(fallback); }

    // Get a reference to the currently active board
    Board& GetCurrentBoard() const { return *current_board_; }

    AudioCodec* GetAudioCodec() override { return nullptr; }
    const char* GetNetworkBusyStatusText() override { return current_board_->GetNetworkBusyStatusText(); }
    void SetNetworkEventCallback(NetworkEventCallback callback) override { current_board_->SetNetworkEventCallback(std::move(callback)); }
    // Override Board interface
    virtual std::string GetBoardType() override;
    virtual void StartNetwork() override;
    virtual bool EnsureNetworkReady(int timeout_ms = 30000) override;
    virtual void RefreshNetworkWaitDeadline(int timeout_ms = 30000) override;
    virtual void PauseNetworkIfNotReady() override;
    virtual bool IsNetworkReady() override;
    virtual bool IsWifiConfigMode() override;
    virtual NetworkInterface* GetNetwork() override;
    virtual const char* GetNetworkStateIcon() override;
    virtual void SetPowerSaveMode(bool enabled) override;
    virtual std::string GetBoardJson() override;
    virtual std::string GetDeviceStatusJson() override;
};

#endif // DUAL_NETWORK_BOARD_H
