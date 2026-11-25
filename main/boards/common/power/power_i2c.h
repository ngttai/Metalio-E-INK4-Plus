/**
 * @brief Shared synchronous I2C read/write for board power chips (with optional bus lock)
 */
#pragma once

#include <driver/i2c_master.h>
#include <esp_err.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    i2c_port_t port;                      // I2C port
    bool (*lock)(int timeout_ms);         // Optional bus lock; NULL means no locking
    void (*unlock)(void);                 // Paired with lock
    // Called with the bus lock held; owner caches and releases device handles.
    esp_err_t (*device)(i2c_port_t port, uint8_t addr, i2c_master_dev_handle_t* out);
} power_i2c_t;

/**
 * @brief Address write probe (START + write address + STOP)
 */
esp_err_t power_i2c_probe(const power_i2c_t* bus, uint8_t addr_7bit, int timeout_ms);

/**
 * @brief Write register: send reg first, then data[len]
 */
esp_err_t power_i2c_write_reg(const power_i2c_t* bus, uint8_t addr_7bit, uint8_t reg,
                              const uint8_t* data, size_t len, int timeout_ms);

/**
 * @brief Read len bytes after writing the register address
 */
esp_err_t power_i2c_write_read(const power_i2c_t* bus, uint8_t addr_7bit, uint8_t reg,
                               uint8_t* data, size_t len, int timeout_ms);

#ifdef __cplusplus
}
#endif
