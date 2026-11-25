#pragma once

#include <driver/uart.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <cstring>
#include <functional>
#include <string>
#include <vector>
#include <mutex>

/**
 * @brief Simple UART singleton (BT AT; aligned with 397 SimpleUart, adapted for IDF 6.1)
 */
class SimpleUart {
public:
    /** @brief Get the Bluetooth UART instance */
    static SimpleUart& getInstance() {
        static SimpleUart instance;
        return instance;
    }

    SimpleUart(const SimpleUart&) = delete;
    SimpleUart& operator=(const SimpleUart&) = delete;

    /** @brief Initialize the UART driver and RX task; release acquired resources on failure */
    bool begin(int txPin, int rxPin, int baudRate, uart_port_t uartNum = UART_NUM_1) {
        if (m_initialized) {
            return false;
        }

        m_uartNum = uartNum;
        m_txPin = txPin;
        m_rxPin = rxPin;
        m_baudRate = baudRate;

        uart_config_t uartConfig = {};
        uartConfig.baud_rate = m_baudRate;
        uartConfig.data_bits = UART_DATA_8_BITS;
        uartConfig.parity = UART_PARITY_DISABLE;
        uartConfig.stop_bits = UART_STOP_BITS_1;
        uartConfig.flow_ctrl = UART_HW_FLOWCTRL_DISABLE;
        uartConfig.rx_flow_ctrl_thresh = 0;
        uartConfig.rx_glitch_filt_thresh = 0;
        uartConfig.source_clk = UART_SCLK_DEFAULT;
        uartConfig.flags.allow_pd = 0;

        if (uart_driver_install(m_uartNum, RX_BUFFER_SIZE, TX_BUFFER_SIZE, 10, &m_uartQueue, 0) !=
            ESP_OK) {
            return false;
        }
        if (uart_param_config(m_uartNum, &uartConfig) != ESP_OK ||
            uart_set_pin(m_uartNum, m_txPin, m_rxPin, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE) != ESP_OK) {
            uart_driver_delete(m_uartNum);
            m_uartQueue = nullptr;
            return false;
        }

        if (xTaskCreate(uartReceiveTask, "uart_rx_task", 4096, this, 10, &m_rxTaskHandle) != pdPASS) {
            uart_driver_delete(m_uartNum);
            m_uartQueue = nullptr;
            return false;
        }
        m_initialized = true;
        return true;
    }

    /** @brief Set the replaceable page data callback; pass an empty callback to cancel */
    void registerCallback(std::function<void(const std::vector<uint8_t>&)> callback) {
        std::lock_guard<std::mutex> lock(m_callbackMutex);
        m_callback = callback;
    }

    /** @brief Set the protocol response observer independent of the page callback, called by the UART RX task */
    void registerObserver(std::function<void(const std::vector<uint8_t>&)> observer) {
        std::lock_guard<std::mutex> lock(m_callbackMutex);
        m_observer = observer;
    }

    /** @brief Send the given number of bytes, returns whether fully written to the UART */
    bool sendData(const uint8_t* data, size_t length) {
        std::lock_guard<std::recursive_timed_mutex> lock(m_commandMutex);
        if (!m_initialized) {
            return false;
        }
        return uart_write_bytes(m_uartNum, reinterpret_cast<const char*>(data), length) ==
               static_cast<int>(length);
    }

    /** @brief Send string content */
    bool sendString(const std::string& data) {
        return sendData(reinterpret_cast<const uint8_t*>(data.c_str()), data.length());
    }

    /** @brief Send a null-terminated string */
    bool sendString(const char* data) {
        if (data == nullptr) {
            return false;
        }
        return sendData(reinterpret_cast<const uint8_t*>(data), strlen(data));
    }

    /** @brief Query whether the UART driver and RX task are initialized */
    bool isInitialized() const { return m_initialized; }

    /** @brief Get the UART mutex used by multi-command transactions and shared power reset */
    std::recursive_timed_mutex& commandMutex() { return m_commandMutex; }

private:
    SimpleUart() = default;

    ~SimpleUart() {
        if (m_rxTaskHandle != nullptr) {
            vTaskDelete(m_rxTaskHandle);
            m_rxTaskHandle = nullptr;
        }
        if (m_initialized) {
            uart_driver_delete(m_uartNum);
            m_initialized = false;
        }
    }

    static void uartReceiveTask(void* arg) {
        auto* uart = static_cast<SimpleUart*>(arg);
        uint8_t buffer[RX_BUFFER_SIZE];
        while (true) {
            int length =
                uart_read_bytes(uart->m_uartNum, buffer, RX_BUFFER_SIZE - 1, pdMS_TO_TICKS(100));
            if (length > 0) {
                std::vector<uint8_t> data(buffer, buffer + length);
                std::function<void(const std::vector<uint8_t>&)> callback, observer;
                {
                    std::lock_guard<std::mutex> lock(uart->m_callbackMutex);
                    callback = uart->m_callback;
                    observer = uart->m_observer;
                }
                if (observer) observer(data);
                if (callback) callback(data);
            }
        }
    }

    static constexpr size_t RX_BUFFER_SIZE = 1024;
    static constexpr size_t TX_BUFFER_SIZE = 1024;

    uart_port_t m_uartNum = UART_NUM_1;
    int m_txPin = 0;
    int m_rxPin = 0;
    int m_baudRate = 115200;
    bool m_initialized = false;
    TaskHandle_t m_rxTaskHandle = nullptr;
    QueueHandle_t m_uartQueue = nullptr;
    std::function<void(const std::vector<uint8_t>&)> m_callback; // Page-replaceable data callback
    std::function<void(const std::vector<uint8_t>&)> m_observer; // Observer that continuously handles protocol responses
    std::mutex m_callbackMutex; // Protects callback registration and RX task snapshot
    std::recursive_timed_mutex m_commandMutex; // Ensures no other command or reset is inserted during a storage transaction
};
