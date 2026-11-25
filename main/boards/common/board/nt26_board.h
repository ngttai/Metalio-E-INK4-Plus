#ifndef NT26_BOARD_H
#define NT26_BOARD_H

#include <atomic>
#include <memory>
#include <mutex>
#include <uart_eth_modem.h>
#include "freertos/event_groups.h"
#include "board.h"

// P14 supplies the modem. Stop before power-off and rebuild after waking.
class Nt26Board : public Board {
protected:
    // shared_ptr: extends lifetime when SendAt and TearDown run concurrently, avoiding UAF after Stop
    std::shared_ptr<UartEthModem> modem_;
    gpio_num_t tx_pin_;
    gpio_num_t rx_pin_;
    gpio_num_t dtr_pin_; // mrdy_pin
    gpio_num_t ri_pin_;  // srdy_pin

    NetworkEventCallback network_event_callback_;
    EventGroupHandle_t network_wait_event_ = nullptr;

    // Lifecycle: PreparePowerOff / StartOrRestart / Ensure are mutually exclusive
    mutable std::mutex lifecycle_mu_;
    /** Serializes the whole StartOrRestart (including wait), so Ensure and rising edge recovery do not TearDown each other */
    std::timed_mutex start_mu_;
    std::atomic<bool> retry_needed_{false};
    std::atomic<int64_t> last_start_us_{0};
    std::mutex modem_operation_mu_;
    std::atomic<bool> powered_{true};
    std::atomic<int64_t> power_restored_us_{0};
    std::atomic<int> cached_csq_{99};
    std::atomic<bool> signal_busy_{false};
    std::atomic<int64_t> signal_sample_us_{-5000000};
    static void SignalSampleTask(void* arg);
    std::atomic<uint32_t> lifecycle_epoch_{0};
    std::atomic<bool> network_ready_{false};
    std::atomic<bool> network_busy_{false};
    std::atomic<bool> recover_busy_{false};

    virtual std::string GetBoardJson() override;

    void OnNetworkEvent(NetworkEvent event, const std::string& data = "", uint32_t expected_epoch = 0);

    /** Stop the module, wake waiters, clear ready; increment epoch. Stop is outside the lock to avoid deadlock with callbacks */
    void TearDownModem();
    /** Safely wake StartOrRestart's WaitBits (hold lock briefly to get the handle) */
    void SignalWaitBits(uint32_t bits);
    /** Start (or rebuild) the module and wait for Connected; shared by Ensure / rising edge recovery */
    bool StartOrRestartModem(int timeout_ms);
    /** P14 rising edge recovery task entry (needs access to recover_busy_) */
    static void CellularRecoverTask(void* arg);

public:
    Nt26Board(gpio_num_t tx_pin, gpio_num_t rx_pin, gpio_num_t dtr_pin, gpio_num_t ri_pin);
    virtual ~Nt26Board();
    virtual std::string GetBoardType() override;
    virtual void StartNetwork() override;
    virtual bool EnsureNetworkReady(int timeout_ms = 30000) override;
    virtual bool IsNetworkReady() override;
    virtual void SetNetworkEventCallback(NetworkEventCallback callback) override;
    virtual NetworkInterface* GetNetwork() override;
    virtual void SetPowerSaveMode(bool enabled) override;
    virtual const char* GetNetworkStateIcon() override;
    const char* GetNetworkBusyStatusText() override;
    virtual AudioCodec* GetAudioCodec() override { return nullptr; }
    virtual std::string GetDeviceStatusJson() override;

    // AT+CSQ: 0-31 valid, 99/-1 unknown; returns 99 when the modem is not ready.
    int GetSignalStrength();

    // Read the ICCID cached during boot network attach, no AT sent; returns empty when not ready or not cached.
    std::string GetIccid();

    /**
     * Call before P14 power loss (power still on): clean Stop + release the modem, so after power loss
     * software does not still think it is initialized, or UART/DMA tasks spin idle.
     */
    void PreparePowerOff();
    void OnPowerRestored();

    /**
     * Asynchronous recovery after P14 rising edge: rerun the Start flow if not initialized.
     * Single-flight: repeated rising edges do not stack tasks; shares lifecycle_mu_ with EnsureNetworkReady.
     */
    void RecoverAfterPowerOnAsync();

    // Forwards to UartEthModem::SendAt. Thread-safe (modem serializes internally with a mutex).
    // Returns ESP_ERR_INVALID_STATE when the modem is not yet initialized or the 4G network is not ready.
    // bypass_init_check=true: skip the local IsInitialized() check; as long as the modem
    // instance exists, forward directly to the underlying SendAt (UartEthModem still has its own
    // handshake / stop_flag protection). Meant for scenarios like SIM card switching: when the external card
    // is not inserted the modem never enters the "initialized" state, but the AT channel itself works,
    // and refusing to send would leave the user stuck forever on the empty slot.
    esp_err_t SendAtCommand(const std::string& cmd, std::string& response,
                            uint32_t timeout_ms = 5000,
                            bool bypass_init_check = false);

    // Send AT and keep collecting URCs until done_marker appears (e.g. "+ECPING: DONE").
    esp_err_t SendAtCommandCollectUntil(const std::string& cmd,
                                        std::string& response,
                                        uint32_t timeout_ms,
                                        const char* done_marker,
                                        bool bypass_init_check = false);
};

#endif // NT26_BOARD_H
