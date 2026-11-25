#ifndef SSID_MANAGER_H
#define SSID_MANAGER_H

#include <mutex>
#include <string>
#include <vector>

struct SsidItem {
    std::string ssid; // Network name
    std::string password; // Network password; empty string means open network
};

class SsidManager {
public:
    /** @brief Get the Wi-Fi network configuration manager */
    static SsidManager& GetInstance() {
        static SsidManager instance;
        return instance;
    }
    enum class ReadResult {
        Ok, // Full file read
        Missing, // File genuinely does not exist
        Invalid, // File content invalid; can be repaired from valid NVS
        Error, // Storage unavailable or read failed
    };
    using ReadStorage = ReadResult (*)(std::string&);
    using WriteStorage = bool (*)(const std::string&);
    /** @brief Register the storage entry and run one boot-time sync; must be called before networking starts */
    void InitializeStorage(ReadStorage read, WriteStorage write);
    /** @brief Retry pending card writes; does not import card config at runtime */
    void RetryStorage();
    /** @brief Save a network; new networks go to the head of the list */
    void AddSsid(const std::string& ssid, const std::string& password);
    /** @brief Delete the network with the given name */
    void RemoveSsid(const std::string& ssid);
    /** @brief Make the network with the given name the default */
    void SetDefaultSsid(const std::string& ssid);
    /** @brief Clear saved networks */
    void Clear();
    /** @brief Get a thread-safe snapshot of the network configuration */
    std::vector<SsidItem> GetSsidList() const;

private:
    SsidManager();
    void LoadFromNvs();
    bool SaveToNvs(bool pending);
    void SaveChange(std::vector<SsidItem> previous);
    void SyncStorage();
    mutable std::mutex mutex_;
    std::vector<SsidItem> ssid_list_;
    bool nvs_ready_ = false;
    bool pending_ = false;
    ReadStorage read_ = nullptr;
    WriteStorage write_ = nullptr;
};
#endif
