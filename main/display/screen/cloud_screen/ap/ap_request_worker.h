#pragma once

#include <esp_http_server.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/semphr.h>

/** @brief AP internal bounded async request task; start and stop are called serially by the wireless scheduler. */
class ApRequestWorker {
public:
    ApRequestWorker() = default;
    ApRequestWorker(const ApRequestWorker&) = delete;
    ApRequestWorker& operator=(const ApRequestWorker&) = delete;
    static constexpr unsigned kMaxClients = 4; // Client connection limit shared with the HTTP server
    /** @brief Create PSRAM queue and worker task; use internal RAM stack when NVS is involved. */
    bool Start(const char* name, bool internal_stack = false);
    /** @brief Take over SDK async request; on failure request ownership is not retained. */
    esp_err_t Submit(httpd_req_t* req, esp_err_t (*handler)(httpd_req_t*));
    /** @brief Defer reclaiming connection resources; on false the caller reclaims them. */
    bool Cleanup(void (*cleanup)(void*), void* context);
    /** @brief Stop accepting new requests and wake all blocked network reads/writes. */
    void CancelRequests();
    /** @brief Wait for all previously posted requests and cleanup tasks to finish. */
    void Drain();
    /** @brief Drain the queue, exit the task and free queue buffers; HTTP server must be stopped first. */
    void Stop();

private:
    enum class Kind {
        Request, // SDK async request
        Cleanup, // Session resource reclaim
        Barrier, // Drain acknowledgement
        Stop, // Task exit
    };
    struct Job {
        Kind kind = Kind::Request; // Request, resource reclaim or lifecycle barrier
        httpd_req_t* req = nullptr; // SDK async request completed by the worker task
        esp_err_t (*handler)(httpd_req_t*) = nullptr; // Original business handler
        void (*cleanup)(void*) = nullptr; // Resource reclaim after connection close
        void* context = nullptr; // Session argument for the cleanup function
    };
    static void Run(void* arg);
    void RemoveFd(int fd);
    static constexpr unsigned kDepth = 8; // Request count is bounded by HTTP max connections; extra capacity is for reclaim and barriers
    StaticQueue_t queue_storage_{}; // Queue control block, uses only a little internal RAM
    StaticSemaphore_t mutex_storage_{}, done_storage_{}; // Lifecycle mutex and barrier control block
    QueueHandle_t queue_ = nullptr; // Bounded work queue
    SemaphoreHandle_t mutex_ = nullptr, done_ = nullptr; // Request registry lock and completion barrier
    uint8_t* buffer_ = nullptr; // PSRAM queue storage buffer
    bool accepting_ = false; // Request accept switch protected by mutex_
    int fds_[kMaxClients]{}; // Pending requests; capacity matches AP max client connections
};
