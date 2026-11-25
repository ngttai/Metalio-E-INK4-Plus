#include "web_socket.h"
#include "network_interface.h"
#include <esp_log.h>
#include <cstdlib>
#include <cstring>
#include <esp_pthread.h>


#define TAG "WebSocket"

static std::string base64_encode(const unsigned char *data, size_t len) {
    const char *base64_chars = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string encoded;
    unsigned char char_array_3[3];
    unsigned char char_array_4[4];

    size_t i = 0;
    while (i < len) {
        size_t chunk_size = std::min((size_t)3, len - i);
        
        for (size_t j = 0; j < 3; j++) {
            char_array_3[j] = (j < chunk_size) ? data[i + j] : 0;
        }

        char_array_4[0] = (char_array_3[0] & 0xfc) >> 2;
        char_array_4[1] = ((char_array_3[0] & 0x03) << 4) + ((char_array_3[1] & 0xf0) >> 4);
        char_array_4[2] = ((char_array_3[1] & 0x0f) << 2) + ((char_array_3[2] & 0xc0) >> 6);
        char_array_4[3] = char_array_3[2] & 0x3f;

        for (size_t j = 0; j < 4; j++) {
            if (j <= chunk_size) {
                encoded.push_back(base64_chars[char_array_4[j]]);
            } else {
                encoded.push_back('=');
            }
        }

        i += chunk_size;
    }
    return encoded;
}


WebSocket::WebSocket(NetworkInterface* network, int connect_id) : network_(network), connect_id_(connect_id) {
    handshake_event_group_ = xEventGroupCreate();
}

WebSocket::~WebSocket() {
    // A close frame only updates protocol state; the underlying receive task must be reclaimed before callbacks and sync objects are destroyed.
    if (tcp_) {
        tcp_->Disconnect();
        tcp_.reset();
    }
    if (handshake_event_group_) {
        vEventGroupDelete(handshake_event_group_);
    }
}

void WebSocket::SetHeader(const char* key, const char* value) {
    headers_[key] = value;
}

void WebSocket::SetReceiveBufferSize(size_t size) {
    receive_buffer_size_ = size;
}

bool WebSocket::IsConnected() const {
    return connected_;
}

bool WebSocket::Connect(const char* uri) {
    std::string uri_str(uri);
    std::string protocol, host, port, path;
    size_t pos = 0;
    size_t next_pos = 0;

    // Parse protocol
    next_pos = uri_str.find("://");
    if (next_pos == std::string::npos) {
        ESP_LOGE(TAG, "Invalid URI format");
        return false;
    }
    protocol = uri_str.substr(0, next_pos);
    pos = next_pos + 3;

    // Parse host
    next_pos = uri_str.find(':', pos);
    if (next_pos == std::string::npos) {
        next_pos = uri_str.find('/', pos);
        if (next_pos == std::string::npos) {
            host = uri_str.substr(pos);
            path = "/";
        } else {
            host = uri_str.substr(pos, next_pos - pos);
            path = uri_str.substr(next_pos);
        }
        port = (protocol == "wss") ? "443" : "80";
    } else {
        host = uri_str.substr(pos, next_pos - pos);
        pos = next_pos + 1;
        
        // Parse port
        next_pos = uri_str.find('/', pos);
        if (next_pos == std::string::npos) {
            port = uri_str.substr(pos);
            path = "/";
        } else {
            port = uri_str.substr(pos, next_pos - pos);
            path = uri_str.substr(next_pos);
        }
    }


    // Set WebSocket-specific headers
    SetHeader("Upgrade", "websocket");
    SetHeader("Connection", "Upgrade");
    SetHeader("Sec-WebSocket-Version", "13");
    
    // Generate a random Sec-WebSocket-Key
    char key[25];
    for (int i = 0; i < 16; ++i) {
        key[i] = rand() % 256;
    }
    std::string base64_key = base64_encode(reinterpret_cast<const unsigned char*>(key), 16);
    SetHeader("Sec-WebSocket-Key", base64_key.c_str());

    if (protocol == "wss" || protocol == "https") {
        tcp_ = network_->CreateSsl(connect_id_);
    } else {
        tcp_ = network_->CreateTcp(connect_id_);
    }

    connected_ = false;
    // Establish connection over tcp
    if (!tcp_->Connect(host, std::stoi(port))) {
        ESP_LOGE(TAG, "Failed to connect to server");
        return false;
    }

    // Send the WebSocket handshake request
    std::string request = "GET " + path + " HTTP/1.1\r\n";
    if (headers_.find("Host") == headers_.end()) {
        request += "Host: " + host + "\r\n";
    }
    for (const auto& header : headers_) {
        request += header.first + ": " + header.second + "\r\n";
    }
    request += "\r\n";

    const int sent = tcp_->Send(request);
    if (sent != static_cast<int>(request.size())) {
        ESP_LOGE(TAG, "WebSocket handshake write incomplete: expected_bytes=%u sent_bytes=%d",
                 static_cast<unsigned>(request.size()), sent);
        return false;
    }

    // Clear event bits
    xEventGroupClearBits(handshake_event_group_, HANDSHAKE_SUCCESS_BIT | HANDSHAKE_FAILED_BIT);
    
    // Set data receive callback to handle the handshake and subsequent WebSocket frames
    tcp_->OnStream([this](const std::string& data) {
        this->OnTcpData(data);
    });

    // Set disconnect callback
    tcp_->OnDisconnected([this]() {
        if (connected_) {
            connected_ = false;
            if (on_disconnected_) {
                on_disconnected_();
            }
        }
    });

    // Wait for handshake completion, 10 s timeout
    EventBits_t bits = xEventGroupWaitBits(
        handshake_event_group_,
        HANDSHAKE_SUCCESS_BIT | HANDSHAKE_FAILED_BIT,
        pdFALSE,  // Do not clear event bits
        pdFALSE,  // Wait for any event bit
        pdMS_TO_TICKS(10000)  // 10 s timeout
    );

    if (bits & HANDSHAKE_SUCCESS_BIT) {
        connected_ = true;
        if (on_connected_) {
            on_connected_();
        }
        return true;
    } else if (bits & HANDSHAKE_FAILED_BIT) {
        ESP_LOGE(TAG, "WebSocket handshake failed");
        if (on_error_) {
            on_error_(-1);
        }
        return false;
    } else {
        ESP_LOGE(TAG, "WebSocket handshake timeout");
        return false;
    }
}


bool WebSocket::Send(const std::string& data) {
    return Send(data.data(), data.size(), false);
}

bool WebSocket::Send(const void* data, size_t len, bool binary, bool fin) {
    if (len > 65535) {
        ESP_LOGE(TAG, "Data too large, maximum supported size is 65535 bytes");
        return false;
    }

    std::string frame;
    frame.reserve(len + 8);  // Maximum possible frame size (2-byte header + 2-byte length + 4-byte mask)

    // First byte: FIN bit + opcode
    uint8_t first_byte = (fin ? 0x80 : 0x00);
    if (binary) {
        first_byte |= 0x02;  // Binary frame
    } else if (!continuation_) {
        first_byte |= 0x01;  // Text frame
    } // Otherwise opcode is 0 (continuation frame)

    frame.push_back(static_cast<char>(first_byte));

    // Second byte: MASK bit + payload length
    if (len < 126) {
        frame.push_back(static_cast<char>(0x80 | len));  // Set MASK bit
    } else {
        frame.push_back(static_cast<char>(0x80 | 126));  // Set MASK bit
        frame.push_back(static_cast<char>((len >> 8) & 0xFF));
        frame.push_back(static_cast<char>(len & 0xFF));
    }

    // Generate a random 4-byte mask
    uint8_t mask[4];
    for (int i = 0; i < 4; ++i) {
        mask[i] = rand() & 0xFF;
    }
    frame.append(reinterpret_cast<const char*>(mask), 4);

    // Append and mask the payload
    const uint8_t* payload = static_cast<const uint8_t*>(data);
    for (size_t i = 0; i < len; ++i) {
        frame.push_back(static_cast<char>(payload[i] ^ mask[i % 4]));
    }

    // Update continuation_ state
    continuation_ = !fin;

    // Send frame
    std::lock_guard<std::mutex> lock(send_mutex_);
    const int sent = tcp_->Send(frame);
    if (sent != static_cast<int>(frame.size())) {
        ESP_LOGE(TAG, "WebSocket data frame write incomplete: expected_bytes=%u sent_bytes=%d",
                 static_cast<unsigned>(frame.size()), sent);
        return false;
    }
    return true;
}

void WebSocket::Ping() {
    SendControlFrame(0x9, nullptr, 0);
}

void WebSocket::Close() {
    if (connected_) {
        SendControlFrame(0x8, nullptr, 0);
    }
}

void WebSocket::OnConnected(std::function<void()> callback) {
    on_connected_ = callback;
}

void WebSocket::OnDisconnected(std::function<void()> callback) {
    on_disconnected_ = callback;
}

void WebSocket::OnData(std::function<void(const char*, size_t, bool binary)> callback) {
    on_data_ = callback;
}

void WebSocket::OnError(std::function<void(int)> callback) {
    on_error_ = callback;
}

int WebSocket::GetLastError() {
    if (tcp_) {
        return tcp_->GetLastError();
    }
    return 0;  // No error if TCP connection doesn't exist
}

void WebSocket::FailHandshake(const char* reason) {
    ESP_LOGE(TAG, "%s", reason);
    xEventGroupSetBits(handshake_event_group_, HANDSHAKE_FAILED_BIT);
}

void WebSocket::OnTcpData(const std::string& data) {
    // Append new data to the receive buffer
    receive_buffer_.append(data);
    const size_t max_rx = receive_buffer_size_ * 4;
    if (receive_buffer_.size() > max_rx) {
        ESP_LOGE(TAG, "receive buffer overflow");
        if (!handshake_completed_) {
            FailHandshake("receive buffer overflow");
        } else {
            connected_ = false;
            if (on_error_) {
                on_error_(-1);
            }
        }
        return;
    }

    if (!handshake_completed_) {
        // Check the handshake response
        size_t pos = receive_buffer_.find("\r\n\r\n");
        if (pos != std::string::npos) {
            std::string handshake_response = receive_buffer_.substr(0, pos + 4);
            receive_buffer_ = receive_buffer_.substr(pos + 4);
            
            if (handshake_response.find("HTTP/1.1 101") != std::string::npos) {
                handshake_completed_ = true;
                // Set handshake success event
                xEventGroupSetBits(handshake_event_group_, HANDSHAKE_SUCCESS_BIT);
            } else {
                FailHandshake("WebSocket handshake failed");
                return;
            }
        } else {
            // Handshake response not fully received
            return;
        }
    }
    
    // Process WebSocket frames
    static std::vector<char> current_message;
    static bool is_fragmented = false;
    static bool is_binary = false;
    
    size_t buffer_offset = 0;
    const char* buffer = receive_buffer_.c_str();
    size_t buffer_size = receive_buffer_.size();
    
    while (buffer_offset < buffer_size) {
        if (buffer_size - buffer_offset < 2) break; // Need more data

        uint8_t opcode = buffer[buffer_offset] & 0x0F;
        bool fin = (buffer[buffer_offset] & 0x80) != 0;
        uint8_t mask = buffer[buffer_offset + 1] & 0x80;
        uint64_t payload_length = buffer[buffer_offset + 1] & 0x7F;

        size_t header_length = 2;
        if (payload_length == 126) {
            if (buffer_size - buffer_offset < 4) break; // Need more data
            payload_length = (buffer[buffer_offset + 2] << 8) | buffer[buffer_offset + 3];
            header_length += 2;
        } else if (payload_length == 127) {
            if (buffer_size - buffer_offset < 10) break; // Need more data
            payload_length = 0;
            for (int i = 0; i < 8; ++i) {
                payload_length = (payload_length << 8) | buffer[buffer_offset + 2 + i];
            }
            header_length += 8;
        }

        uint8_t mask_key[4] = {0};
        if (mask) {
            if (buffer_size - buffer_offset < header_length + 4) break; // Need more data
            memcpy(mask_key, buffer + buffer_offset + header_length, 4);
            header_length += 4;
        }

        if (buffer_size - buffer_offset < header_length + payload_length) break; // Need more data

        if (payload_length > receive_buffer_size_) {
            ESP_LOGE(TAG, "WebSocket frame too large: %u (limit %u)",
                     static_cast<unsigned>(payload_length),
                     static_cast<unsigned>(receive_buffer_size_));
            connected_ = false;
            if (on_error_) {
                on_error_(-1);
            }
            return;
        }

        // Decode payload
        std::vector<char> payload(payload_length);
        memcpy(payload.data(), buffer + buffer_offset + header_length, payload_length);
        if (mask) {
            for (size_t i = 0; i < payload_length; ++i) {
                payload[i] ^= mask_key[i % 4];
            }
        }

        // Handle frame
        switch (opcode) {
            case 0x0: // Continuation frame
            case 0x1: // Text frame
            case 0x2: // Binary frame
                if (opcode != 0x0 && is_fragmented) {
                    ESP_LOGE(TAG, "Received new message frame while still fragmenting");
                    break;
                }
                if (opcode != 0x0) {
                    is_fragmented = !fin;
                    is_binary = (opcode == 0x2);
                    current_message.clear();
                }
                current_message.insert(current_message.end(), payload.begin(), payload.end());
                if (fin) {
                    if (on_data_) {
                        on_data_(current_message.data(), current_message.size(), is_binary);
                    }
                    current_message.clear();
                    is_fragmented = false;
                }
                break;
            case 0x8: // Close frame
                connected_ = false;
                if (on_disconnected_) {
                    on_disconnected_();
                }
                break;
            case 0x9: // Ping
                SendControlFrame(0xA, payload.data(), payload_length);
                break;
            case 0xA: // Pong
                break;
            default:
                ESP_LOGE(TAG, "Unknown opcode: %d", opcode);
                break;
        }

        buffer_offset += header_length + payload_length;
    }

    // Keep unprocessed data
    if (buffer_offset > 0) {
        receive_buffer_ = receive_buffer_.substr(buffer_offset);
    }
}



bool WebSocket::SendControlFrame(uint8_t opcode, const void* data, size_t len) {
    if (len > 125) {
        ESP_LOGE(TAG, "Control frame payload too large");
        return false;
    }

    std::string frame;
    frame.reserve(len + 6);  // Frame header + mask + payload

    // First byte: FIN bit + opcode
    frame.push_back(static_cast<char>(0x80 | opcode));

    // Second byte: MASK bit + payload length
    frame.push_back(static_cast<char>(0x80 | len));

    // Generate a random 4-byte mask
    uint8_t mask[4];
    for (int i = 0; i < 4; ++i) {
        mask[i] = rand() & 0xFF;
    }
    frame.append(reinterpret_cast<const char*>(mask), 4);

    // Append and mask the payload
    const uint8_t* payload = static_cast<const uint8_t*>(data);
    for (size_t i = 0; i < len; ++i) {
        frame.push_back(static_cast<char>(payload[i] ^ mask[i % 4]));
    }

    // Send frame
    std::lock_guard<std::mutex> lock(send_mutex_);
    const int sent = tcp_->Send(frame);
    if (sent != static_cast<int>(frame.size())) {
        ESP_LOGE(TAG, "WebSocket control frame write incomplete: expected_bytes=%u sent_bytes=%d",
                 static_cast<unsigned>(frame.size()), sent);
        return false;
    }
    return true;
}
