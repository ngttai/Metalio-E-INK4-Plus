#ifndef _ESP_SSL_H_
#define _ESP_SSL_H_

#include "tcp.h"
#include <esp_tls.h>
#include <atomic>

#include <freertos/FreeRTOS.h>
#include <freertos/event_groups.h>
#include <freertos/task.h>

#define ESP_SSL_EVENT_RECEIVE_TASK_EXIT 1 // TLS receive task has exited.

class EspSsl : public Tcp {
public:
    /** @brief Create the TLS connection and receive-task synchronization resources */
    EspSsl();
    /** @brief Wait for the receive task to exit and release TLS resources */
    ~EspSsl();

    /** @brief Establish the TLS connection and start the receive task; failure reason is returned by GetLastError */
    bool Connect(const std::string& host, int port) override;
    /** @brief Request the receive task to stop, wait for it to exit, then release the connection; may be called repeatedly */
    void Disconnect() override;
    /** @brief Send all data; returns byte count on success, the underlying error value on failure */
    int Send(const std::string& data) override;

    /** @brief Get the error code of the most recent connect or receive operation */
    int GetLastError() override;

private:
    esp_tls_t* tls_client_ = nullptr; // Single release point for the TLS context and socket.
    EventGroupHandle_t event_group_ = nullptr; // Receive task exit notification.
    TaskHandle_t receive_task_handle_ = nullptr; // Receive task handle; cleared after it exits.
    int last_error_ = 0; // Error code of the most recent operation.
    std::atomic<bool> disconnecting_{false}; // On active close, wait for the receive task to exit without recording the teardown as a receive fault.

    void ReceiveTask();
};

#endif // _ESP_SSL_H_
