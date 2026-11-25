#ifndef TCP_H
#define TCP_H


#include <string>
#include <cstdint>
#include <functional>

class Tcp {
public:
    virtual ~Tcp() = default;
    virtual bool Connect(const std::string& host, int port) = 0;
    virtual void Disconnect() = 0;
    virtual int Send(const std::string& data) = 0;
    /** @brief Set this request's absolute deadline since boot, in microseconds; zero means no limit. */
    virtual void SetRequestDeadline(int64_t deadline_us) {
        request_deadline_us_ = deadline_us;
    }

    virtual void OnStream(std::function<void(const std::string& data)> callback) {
        stream_callback_ = callback;
    }
    
    virtual void OnDisconnected(std::function<void()> callback) {
        disconnect_callback_ = callback;
    }
    
    // Connection state queries
    bool connected() const { return connected_; }

    // Get the last error code
    virtual int GetLastError() = 0;

protected:
    int64_t request_deadline_us_ = 0;
    std::function<void(const std::string& data)> stream_callback_;
    std::function<void()> disconnect_callback_;
    
    // Connection state management
    bool connected_ = false;         // Whether data can be read/written normally
};

#endif // TCP_H
