#ifndef HTTP_CLIENT_H
#define HTTP_CLIENT_H

#include "http.h"
#include "tcp.h"
#include <freertos/FreeRTOS.h>
#include <freertos/event_groups.h>

#include <atomic>
#include <map>
#include <string>
#include <functional>
#include <mutex>
#include <condition_variable>
#include <optional>
#include <memory>
#include <deque>
#include <cstring>

#define EC801E_HTTP_EVENT_HEADERS_RECEIVED (1 << 0)
#define EC801E_HTTP_EVENT_BODY_RECEIVED (1 << 1)
#define EC801E_HTTP_EVENT_ERROR (1 << 2)
#define EC801E_HTTP_EVENT_COMPLETE (1 << 3)

class NetworkInterface;

class HttpClient : public Http {
public:
    HttpClient(NetworkInterface* network, int connect_id = 0);
    ~HttpClient();

    void SetTimeout(int timeout_ms) override;
    /** @brief Set this request's absolute deadline since boot, in microseconds; zero means no limit. */
    void SetRequestDeadline(int64_t deadline_us) override {
        request_deadline_us_ = deadline_us;
    }
    void SetHeader(const std::string& key, const std::string& value) override;
    void SetContent(std::string&& content) override;
    bool Open(const std::string& method, const std::string& url) override;
    void Close() override;
    void Cancel() override;
    int Read(char* buffer, size_t buffer_size) override;
    int Write(const char* buffer, size_t buffer_size) override;
    
    // Keep-Alive support
    void SetKeepAlive(bool enable);
    bool IsConnectionReusable(const std::string& host, int port) const;

    int GetStatusCode() override;
    std::string GetResponseHeader(const std::string& key) const override;
    size_t GetBodyLength() override;
    std::string ReadAll() override;
    int GetLastError() override;

private:
    // Data chunk structure for queue buffering
    struct DataChunk {
        std::string data;
        size_t offset = 0;  // Current read offset
        
        // Use move constructor to avoid copying
        DataChunk(std::string&& d) : data(std::move(d)), offset(0) {}
        DataChunk(const std::string& d) : data(d), offset(0) {}
        
        size_t available() const {
            return data.size() - offset;
        }
        
        size_t read(char* buffer, size_t size) {
            size_t bytes_to_read = std::min(size, available());
            if (bytes_to_read > 0) {
                memcpy(buffer, data.data() + offset, bytes_to_read);
                offset += bytes_to_read;
            }
            return bytes_to_read;
        }
        
        bool empty() const {
            return offset >= data.size();
        }
    };

    // Header entry structure for efficient storage and lookup
    struct HeaderEntry {
        std::string original_key;  // Key with original case preserved (used when emitting HTTP headers)
        std::string value;         // Header value
        
        HeaderEntry() = default;
        HeaderEntry(const std::string& key, const std::string& val) 
            : original_key(key), value(val) {}
    };

    std::atomic<bool> cancelled_{false};
    NetworkInterface* network_;
    int connect_id_;
    EventGroupHandle_t event_group_handle_;
    std::mutex mutex_;
    std::condition_variable cv_;
    
    // Dedicated lock and buffer queue for read operations
    std::mutex read_mutex_;
    std::deque<DataChunk> body_chunks_;
    std::condition_variable write_cv_;
    // Too small back-pressures TCP when downloading large files; matches the 32KB read chunk of DownloadHttpToFile
    const size_t MAX_BODY_CHUNKS_SIZE = 48 * 1024;
    
    int status_code_ = -1;
    int timeout_ms_ = 30000;
    int64_t request_deadline_us_ = 0;
    int RemainingTimeoutMs() const;
    std::string rx_buffer_;
    std::map<std::string, HeaderEntry> headers_;  // Key is lowercase for fast lookup
    std::string url_;
    std::string method_;
    std::string protocol_;
    std::string host_;
    std::string path_;
    int port_ = 80;
    std::optional<std::string> content_ = std::nullopt;
    std::map<std::string, HeaderEntry> response_headers_;  // Key is lowercase for fast lookup
    
    // Removed the old body_ variable; body_chunks_ queue is used now
    size_t body_offset_ = 0;
    size_t content_length_ = 0;
    size_t total_body_received_ = 0;  // Total response body bytes received
    bool eof_ = false;
    bool connected_ = false;
    bool headers_received_ = false;
    bool request_chunked_ = false;
    bool response_chunked_ = false;
    bool connection_error_ = false;  // New: marks whether the connection was dropped abnormally
    bool keep_alive_ = false;  // New: whether Keep-Alive is enabled (disabled by default)
    bool server_keep_alive_ = false;  // New: whether the server supports Keep-Alive
    int last_error_ = 0;  // Stores the last error code
    
    // HTTP protocol parsing state
    enum class ParseState {
        STATUS_LINE,
        HEADERS,
        BODY,
        CHUNK_SIZE,
        CHUNK_DATA,
        CHUNK_TRAILER,
        COMPLETE
    };
    ParseState parse_state_ = ParseState::STATUS_LINE;
    size_t chunk_size_ = 0;
    size_t chunk_received_ = 0;

    // The receive task calls back into this; must be destroyed last so the locks and parsing state above remain valid.
    std::unique_ptr<Tcp> tcp_;

    // Private methods
    bool ParseUrl(const std::string& url);
    std::string BuildHttpRequest();
    void OnTcpData(const std::string& data);
    void OnTcpDisconnected();
    void ProcessReceivedData();
    bool ParseStatusLine(const std::string& line);
    bool ParseHeaderLine(const std::string& line);
    void ParseChunkedBody(const std::string& data);
    void ParseRegularBody(const std::string& data);
    size_t ParseChunkSize(const std::string& chunk_size_line);
    std::string GetNextLine(std::string& buffer);
    bool HasCompleteLine(const std::string& buffer);
    void SetError();
    
    // New: method to append data to the read queue
    void AddBodyData(const std::string& data);
    void AddBodyData(std::string&& data);  // Move version
    
    // New: check whether data has been fully received
    bool IsDataComplete() const;
    
    // New: reset request state (for connection reuse)
    void ResetRequestState();
};

#endif
