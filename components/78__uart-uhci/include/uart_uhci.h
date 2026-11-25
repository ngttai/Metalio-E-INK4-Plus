/*
 * UART UHCI DMA Controller
 * 
 * Custom UHCI DMA controller that can start/stop DMA reception,
 * so the PM lock can be released in low-power mode.
 * 
 * Uses the GDMA owner mechanism for dynamic buffer management:
 * - A callback fires whenever a buffer is full
 * - Buffers returned by the user are automatically re-added to the DMA chain
 */

#pragma once

#include <atomic>
#include <cstdint>
#include <cstddef>

#include "esp_err.h"
#include "esp_pm.h"
#include "esp_attr.h"
#include "hal/uart_types.h"
#include "freertos/FreeRTOS.h"

// Forward declarations for ESP-IDF internal types
typedef struct gdma_channel_t *gdma_channel_handle_t;
typedef struct gdma_link_list_t *gdma_link_list_handle_t;
struct uhci_dev_t;

class UartUhci {
public:
    // RX buffer descriptor for buffer pool mode
    // RX buffer descriptor for buffer pool mode
    struct RxBuffer {
        uint8_t* data;          // Pointer to buffer data
        size_t capacity;        // Buffer capacity
        size_t size;            // Actual received data size
        uint32_t index;         // Buffer index in pool
    };

    // RX event data passed to callback
    // RX event data passed to the callback
    struct RxEventData {
        RxBuffer* buffer;       // Buffer containing received data
        size_t recv_size;       // Number of bytes received
    };

    // Callback types (return true to yield, called from ISR context)
    // Callback type (return true if a yield is needed; called in ISR context)
    // Note: These are function pointers, not std::function, for ISR safety
    using RxCallback = bool(*)(const RxEventData& data, void* user_data);
    
    // Overflow callback - called when DMA stops due to buffer exhaustion
    // Overflow callback - called when DMA stops because buffers are exhausted
    using OverflowCallback = bool(*)(void* user_data);

    // Buffer pool configuration
    // Buffer pool configuration
    struct BufferPoolConfig {
        size_t buffer_count;        // Number of buffers in pool
        size_t buffer_size;         // Size of each buffer
    };

    // Configuration structure
    // Configuration structure
    struct Config {
        uart_port_t uart_port;          // UART port number
        size_t dma_burst_size;          // DMA burst size (0 to disable, or power of 2)
        BufferPoolConfig rx_pool;       // RX buffer pool config
    };

    UartUhci();
    ~UartUhci();

    // Initialize the UHCI controller
    // Initialize the UHCI controller
    esp_err_t Init(const Config& config);

    // Deinitialize and release resources
    // Deinitialize and release resources
    void Deinit();

    // Register callbacks (must be called before StartReceive)
    // Register callback (must be called before StartReceive)
    void SetRxCallback(RxCallback callback, void* user_data);
    
    // Register overflow callback (called when DMA stops due to buffer exhaustion)
    // Register overflow callback (called when DMA stops because buffers are exhausted)
    void SetOverflowCallback(OverflowCallback callback, void* user_data);

    // Start continuous DMA receive using buffer pool
    // Acquires PM lock to prevent light sleep
    // Buffers are delivered via RxCallback, caller must return them via ReturnBuffer
    // Start continuous DMA reception using the buffer pool
    // Acquires the PM lock to prevent light sleep
    // Buffers are delivered via RxCallback; the caller must return them via ReturnBuffer
    esp_err_t StartReceive();

    // Stop DMA receive and release PM lock
    // Stop DMA reception and release the PM lock
    esp_err_t StopReceive();

    // Return a buffer back to the pool after processing
    // Must be called for each buffer received via RxCallback
    // Return a buffer to the pool after processing
    // Must be called for every buffer received via RxCallback
    void ReturnBuffer(RxBuffer* buffer);

    // Check if RX is currently running
    // Check whether RX is running
    bool IsReceiving() const { return rx_running_.load(); }

    // Check and clear buffer overflow flag (DMA stopped due to buffer exhaustion)
    // Check and clear the buffer overflow flag (DMA stopped because buffers were exhausted)
    bool CheckAndClearOverflow() {
        return buffer_overflow_.exchange(false);
    }
    
    // Check if overflow occurred (without clearing)
    // Check whether an overflow occurred (without clearing)
    bool HasOverflow() const { return buffer_overflow_.load(); }

    // Transmit data (blocking until FIFO is written)
    // Send data through the FIFO (synchronous, blocking)
    esp_err_t Transmit(const uint8_t* buffer, size_t size);

private:
    // Initialize GDMA channels
    esp_err_t InitGdma(const Config& config);
    void DeinitGdma();

    // Initialize RX buffer pool
    esp_err_t InitRxBufferPool(const BufferPoolConfig& config);
    void DeinitRxBufferPool();
    
    // Re-mount all buffers and restart DMA (used for initial start and overflow recovery)
    // flush_uart_fifo: if true, flush UART RX FIFO before restarting (for overflow recovery)
    void RemountAndRestartDma(bool flush_uart_fifo = false);

public:
    // Handle GDMA RX done callback (called from ISR)
    // desc_addr: completed descriptor address, is_normal_eof: normal EOF flag
    bool IRAM_ATTR HandleGdmaRxDone(uintptr_t desc_addr, bool is_normal_eof);
    
    // Handle GDMA descriptor error callback (called from ISR)
    // Triggered when DMA encounters descriptor error, e.g., owner check failed (buffer exhaustion)
    bool IRAM_ATTR HandleGdmaDescrErr();

private:

    // Member variables
    int uhci_num_{-1};
    uart_port_t uart_port_{UART_NUM_MAX};
    uhci_dev_t* uhci_dev_{nullptr};

    // TX direction (Synchronous FIFO mode)
    // No queues needed as it's now blocking and called from a dedicated task

    // RX direction - uses GDMA owner mechanism for dynamic buffer management
    gdma_channel_handle_t rx_dma_chan_{nullptr};
    gdma_link_list_handle_t rx_dma_link_{nullptr};
    RxBuffer* rx_buffer_pool_{nullptr};     // Array of buffer descriptors
    size_t rx_pool_size_{0};                // Number of buffers in pool
    size_t rx_buffer_size_{0};              // Size of each buffer
    uintptr_t rx_dma_link_head_addr_{0};    // DMA link list head address
    size_t rx_cache_line_{0};
    size_t rx_int_mem_align_{0};
    size_t rx_ext_mem_align_{0};
    std::atomic<bool> rx_running_{false};
    std::atomic<bool> buffer_overflow_{false};  // Set when DMA stops due to buffer exhaustion

    // PM lock
    esp_pm_lock_handle_t pm_lock_{nullptr};

    // Cache line sizes
    size_t int_mem_cache_line_{0};
    size_t ext_mem_cache_line_{0};

    // Callbacks
    RxCallback rx_callback_{nullptr};
    void* rx_callback_user_data_{nullptr};
    OverflowCallback overflow_callback_{nullptr};
    void* overflow_callback_user_data_{nullptr};
    
    // Last processed buffer index for in-order processing
    int last_rx_buf_idx_{-1};

    // Delete copy/move
    UartUhci(const UartUhci&) = delete;
    UartUhci& operator=(const UartUhci&) = delete;
};
