#ifndef HTTP_H
#define HTTP_H

#include <string>
#include <cstdint>
#include <map>
#include <functional>

class Http {
public:
    virtual ~Http() = default;

    // Set timeout
    virtual void SetTimeout(int timeout_ms) = 0;
    /** @brief Set the request's absolute deadline since boot (microseconds); backends that do not implement it fall back to the request timeout. */
    virtual void SetRequestDeadline(int64_t /*deadline_us*/) {}

    // Set HTTP request header
    virtual void SetHeader(const std::string& key, const std::string& value) = 0;

    // Set HTTP content
    virtual void SetContent(std::string&& content) = 0;

    // Set Keep-Alive
    virtual void SetKeepAlive(bool enable) = 0;

    // Open HTTP connection and send request
    virtual bool Open(const std::string& method, const std::string& url) = 0;

    // Close HTTP connection
    virtual void Close() = 0;

    // Thread-safe signal only; default backends finish at their request timeout.
    virtual void Cancel() {}

    // Read HTTP response data
    virtual int Read(char* buffer, size_t buffer_size) = 0;

    /**
     * @brief Write the HTTP request body; zero length ends the body
     * @return Number of body bytes written, zero on successful end, negative on failure
     */
    virtual int Write(const char* buffer, size_t buffer_size) = 0;

    // Get HTTP response status code
    virtual int GetStatusCode() = 0;

    // Get HTTP response header for the given key
    virtual std::string GetResponseHeader(const std::string& key) const = 0;

    // Get HTTP response body length
    virtual size_t GetBodyLength() = 0;

    // Get HTTP response body
    virtual std::string ReadAll() = 0;

    // Get the last error code
    virtual int GetLastError() = 0;
};

#endif // HTTP_H
