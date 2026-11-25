#pragma once

#include <cstdint>
#include <atomic>

#include <driver/sdmmc_host.h>
#include <sdmmc_cmd.h>

#include "sd_paths.h"

/**
 * @brief SDMMC singleton: VFS mount + MSC raw card
 * @note Mount point SD_MOUNT_POINT; board pins come from config.h
 */
class SdCardManager {
public:
    static constexpr const char* kMountPoint = SD_MOUNT_POINT;

    static SdCardManager& GetInstance();

    SdCardManager(const SdCardManager&) = delete;
    SdCardManager& operator=(const SdCardManager&) = delete;

    /** @brief Mount FAT at SD_MOUNT_POINT (can be called repeatedly) */
    bool Mount();
    /** @brief Unmount VFS; also release the raw card if held */
    bool Unmount();

    /**
     * @brief After unmounting VFS, re-run sdmmc_card_init for TinyUSB MSC use
     * @return raw card, nullptr on failure
     */
    sdmmc_card_t* InitRawCardForMsc();
    /** @brief Release the card held by InitRawCardForMsc */
    void ReleaseRawCard();

    /** @brief Sync flags when MSC hands the card back to the local APP for mounting */
    void NotifyExternalAppMount(sdmmc_card_t* card);
    /** @brief Card is exported to the USB host (local VFS unavailable) */
    void NotifyExportedToHost();
    /** @brief Try to restore local VFS after USB is disabled */
    bool RemountVfsFromCard();

    /** @brief Query a mount state snapshot; actual file access must still go through the unified access permit */
    bool IsMounted() const;
    /** @brief Query a snapshot of whether a card object is held */
    bool HasCard() const;
    /**
     * @brief Query a snapshot of the latest init or mount error; ESP_OK after success or intentional unmount
     * @param mount_failed Optional output, true when the lower layer explicitly reports a partition mount failure
     */
    esp_err_t GetLastInitError(bool* mount_failed = nullptr) const {
        if (mount_failed) *mount_failed = last_mount_failed_.load(std::memory_order_relaxed);
        return last_init_error_.load(std::memory_order_relaxed);
    }
    /** @brief Whether an SD data read/write error has occurred since this boot */
    bool HasIoError() const { return io_error_.load(std::memory_order_relaxed); }
    /** @brief Get the borrowed card object; use only while holding sd_access::Transition */
    sdmmc_card_t* GetCard() const;
    const char* GetMountPoint() const;

private:
    SdCardManager() = default;

    static void CallHostDeinit(const sdmmc_host_t* host);
    static sdmmc_slot_config_t MakeSlotConfig();
    static void PreparePinsForMount();
    static bool CheckDmaBuffer(int slot, const void* buffer, size_t size);
    static esp_err_t DoTransaction(int slot, sdmmc_command_t* command);
    bool PrepareDmaBuffer(sdmmc_host_t& host);
    void ReleaseDmaBuffer();

    std::atomic<sdmmc_card_t*> card_{nullptr};
    std::atomic<bool> mounted_{false};
    std::atomic<bool> last_mount_failed_{false}; // Distinguish filesystem mount failure from raw card init failure
    std::atomic<esp_err_t> last_init_error_{ESP_OK}; // Keep the low-level init error for UI diagnostics
    std::atomic<bool> io_error_{false}; // Data read/write faults persist until reboot, to avoid repeated notices
    uint32_t init_freq_khz_ = SDMMC_FREQ_PROBING; // Clock for the current identification attempt; drops to 100 kHz after failure
    bool raw_owned_ = false;
    void* dma_buffer_ = nullptr; // Aligned transfer buffer reused for the card's lifetime
};
