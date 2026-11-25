#pragma once

#include <atomic>
#include <ctime>
#include <mutex>
#include <string>

class NtpServer {
public:
    struct Result {
        std::string timezone; // Timezone identifier of the IP's region; the cache may only hold the offset
        int offset_seconds = 0; // Current UTC offset, including DST
        bool timezone_from_cache = false; // Geolocation failed this time; reuse the previous offset
        time_t utc_time = 0; // UTC time after successful time sync
        struct tm local_time = {}; // Local time converted using the current offset
    };

    /** @brief Get the network time sync singleton */
    static NtpServer& GetInstance();
    /** @brief Load the saved timezone offset before restoring the RTC */
    void Initialize();
    /**
     * @brief Query the IP timezone and sync time via NTP; on success returns timezone and time
     * @param ip Empty string queries the current public egress; otherwise only IPv4 or IPv6 addresses are accepted
     * @param result Receives the sync result on success
     * @return true if the timezone is available and NTP sync succeeded
     * @note The cache may be used only when querying the current public egress fails; the call updates system UTC and the display timezone
     */
    bool Sync(const std::string& ip, Result& result);
    /** @brief Save and apply the current timezone offset provided by the cloud or geolocation API */
    bool SetTimezone(int offset_seconds, const std::string& timezone = "");
    /** @brief Get the current UTC offset in seconds; returns zero if unknown */
    int UtcOffset() const { return offset_seconds_.load(); }

private:
    NtpServer() = default;
    bool SetTimezoneLocked(int offset_seconds, const std::string& timezone);
    bool QueryTimezone(const std::string& ip, std::string& timezone, int& offset);
    std::mutex mutex_;
    std::atomic<int> offset_seconds_{0};
    std::string timezone_;
    bool timezone_valid_ = false;
};
