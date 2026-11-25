#include "http_client.h"
#include "network_interface.h"
#include <esp_log.h>
#include <esp_timer.h>
#include <cstring>
#include <cstdlib>
#include <cstdio>
#include <chrono>
#include <algorithm>
#include <cctype>

static const char *TAG = "HttpClient";

int HttpClient::RemainingTimeoutMs() const {
    if (!request_deadline_us_) return timeout_ms_;
    return int(std::max<int64_t>(0, std::min<int64_t>(timeout_ms_, (request_deadline_us_ - esp_timer_get_time()) / 1000)));
}

HttpClient::HttpClient(NetworkInterface* network, int connect_id) : network_(network), connect_id_(connect_id) {
    event_group_handle_ = xEventGroupCreate();
}

HttpClient::~HttpClient() {
    // First wake a receive task that may be blocked in OnTcpData, then join. Destroying tcp_ last is the second line of defense.
    connected_ = false;
    eof_ = true;
    write_cv_.notify_all();
    cv_.notify_all();
    if (tcp_) {
        tcp_->Disconnect();
        tcp_.reset();
    }
    if (event_group_handle_ != nullptr) {
        vEventGroupDelete(event_group_handle_);
        event_group_handle_ = nullptr;
    }
}

void HttpClient::SetTimeout(int timeout_ms) {
    timeout_ms_ = timeout_ms;
}

void HttpClient::SetHeader(const std::string& key, const std::string& value) {
    // Convert key to lowercase for storage and lookup, but keep the original key for output
    std::string lower_key = key;
    std::transform(lower_key.begin(), lower_key.end(), lower_key.begin(), ::tolower);
    headers_[lower_key] = HeaderEntry(key, value);
}

void HttpClient::SetContent(std::string&& content) {
    content_ = std::move(content);
}

void HttpClient::SetKeepAlive(bool enable) {
    keep_alive_ = enable;
}

bool HttpClient::IsConnectionReusable(const std::string& host, int port) const {
    // Check whether the connection can be reused:
    // 1. Connected
    // 2. Same host and port
    // 3. No connection error
    // 4. Previous response supports Keep-Alive
    // 5. Previous request completed (data fully received)
    return connected_ && 
           host_ == host && 
           port_ == port && 
           !connection_error_ &&
           server_keep_alive_ &&
           IsDataComplete();
}

bool HttpClient::ParseUrl(const std::string& url) {
    // Parse URL: protocol://host:port/path
    size_t protocol_end = url.find("://");
    if (protocol_end == std::string::npos) {
        return false;
    }

    protocol_ = url.substr(0, protocol_end);
    std::transform(protocol_.begin(), protocol_.end(), protocol_.begin(), ::tolower);

    size_t host_start = protocol_end + 3;
    size_t path_start = url.find("/", host_start);
    size_t port_start = url.find(":", host_start);

    // Default port
    if (protocol_ == "https") {
        port_ = 443;
    } else {
        port_ = 80;
    }

    if (path_start == std::string::npos) {
        path_ = "/";
        if (port_start != std::string::npos) {
            host_ = url.substr(host_start, port_start - host_start);
            std::string port_str = url.substr(port_start + 1);
            char* endptr;
            long port = strtol(port_str.c_str(), &endptr, 10);
            if (endptr != port_str.c_str() && *endptr == '\0' && port > 0 && port <= 65535) {
                port_ = static_cast<int>(port);
            } else {
                ESP_LOGE(TAG, "Invalid port");
                return false;
            }
        } else {
            host_ = url.substr(host_start);
        }
    } else {
        path_ = url.substr(path_start);
        if (port_start != std::string::npos && port_start < path_start) {
            host_ = url.substr(host_start, port_start - host_start);
            std::string port_str = url.substr(port_start + 1, path_start - port_start - 1);
            char* endptr;
            long port = strtol(port_str.c_str(), &endptr, 10);
            if (endptr != port_str.c_str() && *endptr == '\0' && port > 0 && port <= 65535) {
                port_ = static_cast<int>(port);
            } else {
                ESP_LOGE(TAG, "Invalid port");
                return false;
            }
        } else {
            host_ = url.substr(host_start, path_start - host_start);
        }
    }

    return true;
}

std::string HttpClient::BuildHttpRequest() {
    std::string request;

    // Request line
    request += method_ + " " + path_ + " HTTP/1.1\r\n";

    // Host header
    request += "Host: " + host_;
    if ((protocol_ == "http" && port_ != 80) || (protocol_ == "https" && port_ != 443)) {
        request += ":" + std::to_string(port_);
    }
    request += "\r\n";

    // User-defined headers (emitted with original key)
    for (const auto& [lower_key, header_entry] : headers_) {
        request += header_entry.original_key + ": " + header_entry.value + "\r\n";
    }

    // Content-related headers (added only if not set by the user)
    bool user_set_content_length = headers_.find("content-length") != headers_.end();
    bool user_set_transfer_encoding = headers_.find("transfer-encoding") != headers_.end();
    bool has_content = content_.has_value() && !content_->empty();
    if (has_content && !user_set_content_length) {
        request += "Content-Length: " + std::to_string(content_->size()) + "\r\n";
    } else if ((method_ == "POST" || method_ == "PUT") && !user_set_content_length && !user_set_transfer_encoding) {
        if (request_chunked_) {
            request += "Transfer-Encoding: chunked\r\n";
        } else {
            request += "Content-Length: 0\r\n";
        }
    }

    // Connection control (added only if not set by the user)
    if (headers_.find("connection") == headers_.end()) {
        if (keep_alive_) {
            request += "Connection: keep-alive\r\n";
        } else {
            request += "Connection: close\r\n";
        }
    }

    // End of headers
    request += "\r\n";

    // Request body
    if (has_content) {
        request += *content_;
    }

    return request;
}

bool HttpClient::Open(const std::string& method, const std::string& url) {
    if (cancelled_.load()) return false;
    method_ = method;
    url_ = url;
    
    if (!ParseUrl(url)) {
        return false;
    }

    // Check whether the existing connection can be reused
    bool can_reuse = IsConnectionReusable(host_, port_);
    
    if (can_reuse) {
        // Reset only the request state, keep the connection (does not clear content_)
        ResetRequestState();
    } else {
        // Even if the old connection was closed by the peer, join the receive task before switching to a new Tcp object
        if (tcp_) {
            connected_ = false;
            write_cv_.notify_all();
            cv_.notify_all();
            tcp_->Disconnect();
        }
        
        // Reset all state (does not clear content_)
        ResetRequestState();
        
        // Establish a new TCP connection
        if (protocol_ == "https") {
            tcp_ = network_->CreateSsl(connect_id_);
        } else {
            tcp_ = network_->CreateTcp(connect_id_);
        }

        if (!tcp_ || cancelled_.load()) return false;
        if (request_deadline_us_) {
            tcp_->SetRequestDeadline(request_deadline_us_);
        }

        // Set TCP data receive callback
        tcp_->OnStream([this](const std::string& data) {
            OnTcpData(data);
        });

        // Set TCP disconnect callback
        tcp_->OnDisconnected([this]() {
            OnTcpDisconnected();
        });
        
        if (!tcp_->Connect(host_, port_)) {
            last_error_ = tcp_->GetLastError();
            ESP_LOGE(TAG, "TCP connection failed, code=0x%x", last_error_);
            return false;
        }
        
        connected_ = true;
    }
    
    if (cancelled_.load()) return false;
    request_chunked_ = (method_ == "POST" || method_ == "PUT") && !content_.has_value();

    // Build and send the HTTP request
    std::string http_request = BuildHttpRequest();
    if (tcp_->Send(http_request) <= 0) {
        ESP_LOGE(TAG, "Send HTTP request failed");
        connected_ = false;
        write_cv_.notify_all();
        cv_.notify_all();
        tcp_->Disconnect();
        return false;
    }

    // Clear content_ and headers_ after sending to avoid misuse by the next request
    content_ = std::nullopt;
    headers_.clear();

    return true;
}

void HttpClient::Cancel() {
    // Never reset/disconnect tcp_ concurrently with the owning worker.
    {
        std::lock_guard<std::mutex> lock(read_mutex_);
        cancelled_.store(true);
    }
    write_cv_.notify_all();
    // ReadAll waits with mutex_, while Read/receive backpressure use read_mutex_.
    // Release read_mutex_ and wake backpressure before taking mutex_.
    {
        std::lock_guard<std::mutex> lock(mutex_);
    }
    cv_.notify_all();
    xEventGroupSetBits(event_group_handle_, EC801E_HTTP_EVENT_ERROR);
}

void HttpClient::Close() {
    connected_ = false;
    server_keep_alive_ = false;
    eof_ = true;
    write_cv_.notify_all();
    cv_.notify_all();
    if (tcp_) {
        // Must join: connected_ being false only means the peer closed; the receive task may still be in a callback
        tcp_->Disconnect();
        tcp_.reset();  // Avoid a second Disconnect in the destructor
        ESP_LOGI(TAG, "HTTP connection closed");
    }
}

void HttpClient::OnTcpData(const std::string& data) {
    std::lock_guard<std::mutex> lock(mutex_);

    // Check body_chunks_ size; if it exceeds 8KB
    {
        std::unique_lock<std::mutex> read_lock(read_mutex_);
        write_cv_.wait(read_lock, [this, size=data.size()] {
            size_t total_size = size;
            for (const auto& chunk : body_chunks_) {
                total_size += chunk.data.size();
            }
            return cancelled_.load() || total_size < MAX_BODY_CHUNKS_SIZE || !connected_;
        });
    }

    if (cancelled_.load()) return;
    rx_buffer_.append(data);
    ProcessReceivedData();
    cv_.notify_one();
}

void HttpClient::OnTcpDisconnected() {
    std::lock_guard<std::mutex> lock(mutex_);
    connected_ = false;
    server_keep_alive_ = false;  // Connection closed, reset Keep-Alive flag

    // Check whether data has been fully received
    if (!cancelled_.load() && headers_received_ && !IsDataComplete()) {
        // If headers were received but data is incomplete, mark as connection error
        connection_error_ = true;
        ESP_LOGE(TAG, "Connection closed prematurely, expected %u bytes but only received %u bytes",
                 content_length_, total_body_received_);
    } else {
        // Data complete or body not yet started; normal end
        eof_ = true;
    }

    cv_.notify_all();  // Notify all waiting read operations
}

void HttpClient::ProcessReceivedData() {
    while (!rx_buffer_.empty() && parse_state_ != ParseState::COMPLETE) {
        switch (parse_state_) {
            case ParseState::STATUS_LINE: {
                if (!HasCompleteLine(rx_buffer_)) return;  // Need more data

                std::string line = GetNextLine(rx_buffer_);

                if (ParseStatusLine(line)) {
                    parse_state_ = ParseState::HEADERS;
                } else {
                    SetError();
                    return;
                }
                break;
            }

            case ParseState::HEADERS: {
                if (!HasCompleteLine(rx_buffer_)) return;  // Need more data

                std::string line = GetNextLine(rx_buffer_);

                // Check for an empty line (end-of-headers marker)
                // GetNextLine already strips \r, so an empty line is just empty()
                if (line.empty()) {
                    // Check whether the server supports Keep-Alive
                    auto conn_it = response_headers_.find("connection");
                    if (conn_it != response_headers_.end()) {
                        std::string conn_value = conn_it->second.value;
                        std::transform(conn_value.begin(), conn_value.end(), conn_value.begin(), ::tolower);
                        if (conn_value.find("keep-alive") != std::string::npos) {
                            server_keep_alive_ = true;
                        } else if (conn_value.find("close") != std::string::npos) {
                            server_keep_alive_ = false;
                        }
                    }
                    
                    // Check for chunked encoding
                    auto it = response_headers_.find("transfer-encoding");
                    if (it != response_headers_.end() &&
                        it->second.value.find("chunked") != std::string::npos) {
                        response_chunked_ = true;
                        parse_state_ = ParseState::CHUNK_SIZE;
                    } else {
                        parse_state_ = ParseState::BODY;
                        auto cl_it = response_headers_.find("content-length");
                        if (cl_it != response_headers_.end()) {
                            char* endptr;
                            unsigned long length = strtoul(cl_it->second.value.c_str(), &endptr, 10);
                            if (endptr != cl_it->second.value.c_str() && *endptr == '\0') {
                                content_length_ = static_cast<size_t>(length);
                            } else {
                                ESP_LOGE(TAG, "Invalid Content-Length");
                                content_length_ = 0;
                            }
                        }
                    }
                    // End of headers
                    headers_received_ = true;
                    xEventGroupSetBits(event_group_handle_, EC801E_HTTP_EVENT_HEADERS_RECEIVED);
                } else {
                    if (!ParseHeaderLine(line)) {
                        SetError();
                        return;
                    }
                }
                break;
            }

            case ParseState::BODY: {
                if (response_chunked_) {
                    ParseChunkedBody(rx_buffer_);
                } else {
                    ParseRegularBody(rx_buffer_);
                }
                break;
            }

            case ParseState::CHUNK_SIZE: {
                if (!HasCompleteLine(rx_buffer_)) return;  // Need more data

                std::string line = GetNextLine(rx_buffer_);

                chunk_size_ = ParseChunkSize(line);
                chunk_received_ = 0;

                if (chunk_size_ == 0) {
                    parse_state_ = ParseState::CHUNK_TRAILER;
                } else {
                    parse_state_ = ParseState::CHUNK_DATA;
                }
                break;
            }

            case ParseState::CHUNK_DATA: {
                size_t available = std::min(rx_buffer_.size(), chunk_size_ - chunk_received_);
                if (available > 0) {
                    std::string chunk_data = rx_buffer_.substr(0, available);
                    AddBodyData(std::move(chunk_data));
                    total_body_received_ += available;
                    rx_buffer_.erase(0, available);
                    chunk_received_ += available;

                    if (chunk_received_ == chunk_size_) {
                        // Skip the CRLF after the chunk
                        if (rx_buffer_.size() >= 2 && rx_buffer_.substr(0, 2) == "\r\n") {
                            rx_buffer_.erase(0, 2);
                        }
                        parse_state_ = ParseState::CHUNK_SIZE;
                    }
                }
                if (available == 0) return;  // Need more data
                break;
            }

            case ParseState::CHUNK_TRAILER: {
                if (!HasCompleteLine(rx_buffer_)) return;  // Need more data

                std::string line = GetNextLine(rx_buffer_);

                if (line.empty()) {
                    parse_state_ = ParseState::COMPLETE;
                    eof_ = true;
                    xEventGroupSetBits(event_group_handle_, EC801E_HTTP_EVENT_COMPLETE);
                }
                // Ignore trailer headers
                break;
            }

            case ParseState::COMPLETE:
                return;
        }
    }

    // Check for completion (non-chunked mode)
    if (parse_state_ == ParseState::BODY && !response_chunked_ &&
        content_length_ > 0 && total_body_received_ >= content_length_) {
        parse_state_ = ParseState::COMPLETE;
        eof_ = true;
        xEventGroupSetBits(event_group_handle_, EC801E_HTTP_EVENT_COMPLETE);
    }
}

bool HttpClient::ParseStatusLine(const std::string& line) {
    // HTTP/1.1 200 OK
    const char* whitespace = " \t\r\n\f\v";
    const size_t version = line.find_first_not_of(whitespace);
    if (version == std::string::npos) return false;
    const size_t end_version = line.find_first_of(whitespace, version);
    if (end_version == std::string::npos) return false;
    const size_t begin_status = line.find_first_not_of(whitespace, end_version);
    if (begin_status == std::string::npos) return false;
    const size_t end_status = line.find_first_of(whitespace, begin_status);
    const std::string status_str = line.substr(begin_status, end_status - begin_status);

    // Safely parse the status code
    char* endptr;
    long status = strtol(status_str.c_str(), &endptr, 10);

    if (endptr == status_str.c_str() || *endptr != '\0' || status < 100 || status > 999) {
        ESP_LOGE(TAG, "Parse status code failed");
        return false;
    }

    status_code_ = static_cast<int>(status);
    return true;
}

bool HttpClient::ParseHeaderLine(const std::string& line) {
    size_t colon_pos = line.find(':');
    if (colon_pos == std::string::npos) {
        return false;
    }

    std::string key = line.substr(0, colon_pos);
    std::string value = line.substr(colon_pos + 1);

    // Trim leading and trailing whitespace
    key.erase(0, key.find_first_not_of(" \t"));
    key.erase(key.find_last_not_of(" \t") + 1);
    value.erase(0, value.find_first_not_of(" \t"));
    value.erase(value.find_last_not_of(" \t\r\n") + 1);

    // Convert to lowercase key for storage and lookup, also keep the original key
    std::string lower_key = key;
    std::transform(lower_key.begin(), lower_key.end(), lower_key.begin(), ::tolower);

    response_headers_[lower_key] = HeaderEntry(key, value);

    return true;
}

void HttpClient::ParseChunkedBody(const std::string& data) {
    // Chunked body is handled by the state machine in ProcessReceivedData
}

void HttpClient::ParseRegularBody(const std::string& data) {
    if (!data.empty()) {
        AddBodyData(data);  // Append data using the new method
        total_body_received_ += data.size();  // Accumulate received byte count
        rx_buffer_.clear();
    }
}

size_t HttpClient::ParseChunkSize(const std::string& chunk_size_line) {
    // Parse chunk size (hexadecimal)
    std::string size_str = chunk_size_line;

    // Strip CRLF and any extensions
    size_t semi_pos = size_str.find(';');
    if (semi_pos != std::string::npos) {
        size_str = size_str.substr(0, semi_pos);
    }

    size_str.erase(size_str.find_last_not_of(" \t\r\n") + 1);

    // Safely parse the hex chunk size
    char* endptr;
    unsigned long chunk_size = strtoul(size_str.c_str(), &endptr, 16);

    if (endptr == size_str.c_str() || *endptr != '\0') {
        ESP_LOGE(TAG, "Parse chunk size failed");
        return 0;
    }

    return static_cast<size_t>(chunk_size);
}

std::string HttpClient::GetNextLine(std::string& buffer) {
    size_t pos = buffer.find('\n');
    if (pos == std::string::npos) {
        return "";  // No complete line
    }

    std::string line = buffer.substr(0, pos);
    buffer.erase(0, pos + 1);

    // Remove CR
    if (!line.empty() && line.back() == '\r') {
        line.pop_back();
    }

    return line;
}

bool HttpClient::HasCompleteLine(const std::string& buffer) {
    return buffer.find('\n') != std::string::npos;
}

void HttpClient::SetError() {
    ESP_LOGE(TAG, "HTTP parse error");
    xEventGroupSetBits(event_group_handle_, EC801E_HTTP_EVENT_ERROR);
}

int HttpClient::Read(char* buffer, size_t buffer_size) {
    if (cancelled_.load()) return -1;
    std::unique_lock<std::mutex> read_lock(read_mutex_);
    if (cancelled_.load()) return -1;

    // Return an error if the connection dropped abnormally
    if (connection_error_) {
        return -1;
    }

    // Return 0 if end of file reached and no more data
    if (eof_ && body_chunks_.empty()) {
        return 0;
    }

    // If data is available, return it directly
    while (!body_chunks_.empty()) {
        auto& front_chunk = body_chunks_.front();
        size_t bytes_read = front_chunk.read(buffer, buffer_size);

        if (bytes_read > 0) {
            // If the current chunk has been fully read, remove it
            if (front_chunk.empty()) {
                body_chunks_.pop_front();
            }
            // Notify waiting write operations
            write_cv_.notify_one();
            return static_cast<int>(bytes_read);
        }

        // If the chunk is empty, remove it and move to the next
        body_chunks_.pop_front();
    }

    // If the connection is closed, check for errors
    if (!connected_) {
        if (connection_error_) {
            return -1;  // Connection dropped abnormally
        }
        return 0;  // Normal end
    }

    // Wait for data or connection close
    auto timeout = std::chrono::milliseconds(RemainingTimeoutMs());
    bool received = cv_.wait_for(read_lock, timeout, [this] {
        return cancelled_.load() || !body_chunks_.empty() || eof_ || !connected_ || connection_error_;
    });

    if (cancelled_.load()) return -1;
    if (!received) {
        ESP_LOGE(TAG, "Wait for HTTP content receive timeout");
        return -1;
    }

    // Check the connection error state again
    if (connection_error_) {
        return -1;
    }

    // Check again whether data is available
    while (!body_chunks_.empty()) {
        auto& front_chunk = body_chunks_.front();
        size_t bytes_read = front_chunk.read(buffer, buffer_size);

        if (bytes_read > 0) {
            // If the current chunk has been fully read, remove it
            if (front_chunk.empty()) {
                body_chunks_.pop_front();
            }
            // Notify waiting write operations
            write_cv_.notify_one();
            return static_cast<int>(bytes_read);
        }

        // If the chunk is empty, remove it and move to the next
        body_chunks_.pop_front();
    }

    // Connection closed or EOF reached, return 0
    return 0;
}

int HttpClient::Write(const char* buffer, size_t buffer_size) {
    if (cancelled_.load()) return -1;
    if (!connected_) {
        ESP_LOGE(TAG, "Cannot write: connection closed");
        return -1;
    }

    if (request_chunked_) {
        // Chunked mode
        if (buffer_size == 0) {
            // Send the terminating chunk
            std::string end_chunk = "0\r\n\r\n";
            return tcp_->Send(end_chunk) == int(end_chunk.size()) ? 0 : -1;
        }

        // Send chunk
        char header[sizeof(size_t) * 2 + 3];
        snprintf(header, sizeof(header), "%zx\r\n", buffer_size);
        std::string chunk_data(header);
        chunk_data.append(buffer, buffer_size);
        chunk_data += "\r\n";
        // Return the payload length so the caller does not count chunk framing bytes as written data.
        return tcp_->Send(chunk_data) == int(chunk_data.size()) ? int(buffer_size) : -1;
    } else {
        // Non-chunked mode: send raw data directly
        if (buffer_size == 0) {
            return 0;  // No data to send
        }

        return tcp_->Send(std::string(buffer, buffer_size));
    }
}

int HttpClient::GetStatusCode() {
    if (cancelled_.load()) return -1;
    if (!headers_received_) {
        // Wait for headers to be received
        auto bits = xEventGroupWaitBits(event_group_handle_,
                                        EC801E_HTTP_EVENT_HEADERS_RECEIVED | EC801E_HTTP_EVENT_ERROR,
                                        pdFALSE, pdFALSE,
                                        pdMS_TO_TICKS(RemainingTimeoutMs()));

        if (bits & EC801E_HTTP_EVENT_ERROR) {
            return -1;
        }
        if (!(bits & EC801E_HTTP_EVENT_HEADERS_RECEIVED)) {
            ESP_LOGE(TAG, "Wait for HTTP headers receive timeout");
            return -1;
        }
    }

    return cancelled_.load() ? -1 : status_code_;
}

std::string HttpClient::GetResponseHeader(const std::string& key) const {
    // Convert to lowercase for lookup
    std::string lower_key = key;
    std::transform(lower_key.begin(), lower_key.end(), lower_key.begin(), ::tolower);
    
    auto it = response_headers_.find(lower_key);
    if (it != response_headers_.end()) {
        return it->second.value;
    }
    return "";
}

size_t HttpClient::GetBodyLength() {
    if (!headers_received_) {
        GetStatusCode();  // This waits for headers to be received
    }

    if (response_chunked_) {
        return 0;  // Length unknown in chunked mode
    }

    return content_length_;
}

void HttpClient::AddBodyData(const std::string& data) {
    if (data.empty()) return;

    std::lock_guard<std::mutex> read_lock(read_mutex_);
    body_chunks_.emplace_back(data);  // Use constructor to avoid an extra copy
    cv_.notify_one();  // Notify that new data is available
    write_cv_.notify_one();  // Notify write operations
}

void HttpClient::AddBodyData(std::string&& data) {
    if (data.empty()) return;

    std::lock_guard<std::mutex> read_lock(read_mutex_);
    body_chunks_.emplace_back(std::move(data));  // Use move semantics to avoid copying
    cv_.notify_one();  // Notify that new data is available
    write_cv_.notify_one();  // Notify write operations
}

std::string HttpClient::ReadAll() {
    std::unique_lock<std::mutex> lock(mutex_);

    // Wait for completion or error
    auto timeout = std::chrono::milliseconds(RemainingTimeoutMs());
    bool completed = cv_.wait_for(lock, timeout, [this] {
        return cancelled_.load() || eof_ || connection_error_;
    });

    if (cancelled_.load()) return "";
    if (!completed) {
        ESP_LOGE(TAG, "Wait for HTTP content receive complete timeout");
        return "";  // Return empty string on timeout
    }

    // If the connection dropped abnormally, return empty string and record the error
    if (connection_error_) {
        ESP_LOGE(TAG, "Cannot read all data: connection closed prematurely");
        return "";
    }

    // Collect all data
    std::string result;
    std::lock_guard<std::mutex> read_lock(read_mutex_);
    for (const auto& chunk : body_chunks_) {
        result.append(chunk.data);
    }

    return result;
}

bool HttpClient::IsDataComplete() const {
    // For chunked encoding, parse_state_ being COMPLETE means reception is complete
    if (response_chunked_) {
        return parse_state_ == ParseState::COMPLETE;
    }

    // For fixed length, check whether the full content-length was received
    if (content_length_ > 0) {
        return total_body_received_ >= content_length_;
    }

    // Without content-length and not chunked, consider it complete when the connection closes
    // This usually applies to HTTP/1.0 or responses with content-length 0
    return true;
}

int HttpClient::GetLastError() {
    if (tcp_) {
        return tcp_->GetLastError();
    }
    return last_error_;
}

void HttpClient::ResetRequestState() {
    // Reset request state but keep the connection
    status_code_ = -1;
    response_headers_.clear();
    {
        std::lock_guard<std::mutex> read_lock(read_mutex_);
        body_chunks_.clear();
    }
    body_offset_ = 0;
    content_length_ = 0;
    total_body_received_ = 0;
    eof_ = false;
    headers_received_ = false;
    response_chunked_ = false;
    request_chunked_ = false;  // Reset request chunked flag
    connection_error_ = false;
    parse_state_ = ParseState::STATUS_LINE;
    chunk_size_ = 0;
    chunk_received_ = 0;
    rx_buffer_.clear();

    // Note: content_ and headers_ are not cleared
    // content_ is cleared after Open() sends the request
    // headers_ is reconfigured by the user before each request

    xEventGroupClearBits(event_group_handle_,
                         EC801E_HTTP_EVENT_HEADERS_RECEIVED |
                         EC801E_HTTP_EVENT_BODY_RECEIVED |
                         EC801E_HTTP_EVENT_ERROR |
                         EC801E_HTTP_EVENT_COMPLETE);
}
