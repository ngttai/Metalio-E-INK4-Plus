#pragma once

#include "audio_codec.h"

#include <driver/gpio.h>
#include <mutex>
#include <atomic>

/**
 * @brief I2S duplex for the external Bluetooth audio chip (ESP is Slave)
 */
class BTAudioCodec : public AudioCodec {
protected:
    std::mutex data_if_mutex_;
    std::mutex read_mutex_; // Protects receive operations and resource release
    std::mutex lifecycle_mutex_; // Serializes init and release
    std::atomic<bool> hardware_ready_{false}; // Both duplex channels enabled
    bool tx_enabled_ = false; // TX channel enabled
    bool rx_enabled_ = false; // RX channel enabled
    void ReleaseChannelsLocked();

    int Write(const int16_t* data, int samples) override;
    int Read(int16_t* dest, int samples) override;

public:
    ~BTAudioCodec() override;
    /** @brief Query whether duplex hardware is initialized and enabled */
    bool HardwareReady() const override { return hardware_ready_.load(); }
    /** @brief Release I2S channels and DMA resources after reads/writes complete */
    void ReleaseHardware() override;
};

/**
 * @brief Full-duplex I2S channel
 */
class BTAudioCodecDuplex : public BTAudioCodec {
public:
    BTAudioCodecDuplex(int input_sample_rate, int output_sample_rate, gpio_num_t bclk,
                       gpio_num_t ws, gpio_num_t dout, gpio_num_t din);
    /** @brief Initialize duplex I2S on demand; repeated calls are idempotent */
    void Start() override;
private:
    gpio_num_t bclk_, ws_, dout_, din_;
};
