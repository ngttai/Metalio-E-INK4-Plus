#pragma once

#include <cstdint>
#include <mutex>

#include <driver/gpio.h>
#include <esp_timer.h>

/**
 * @brief Frontlight drive mode
 */
enum class FrontlightDriveMode {
    kPwm = 0, // LEDC PWM dimming (default)
    kGpio,    // GPIO high/low on/off (on when brightness>0)
};

/**
 * @brief Frontlight color temperature channel combination
 */
enum class FrontlightCct {
    kWarm = 0, // Warm only
    kCool,     // Cool only
    kBoth,     // Cool and warm both on
    kOff,      // All off
};

/**
 * @brief Dual-channel frontlight (cool/warm) singleton: PWM or GPIO drive, brightness 0-100 ramped
 */
class Frontlight {
public:
    /**
     * @brief Get the singleton
     */
    static Frontlight& GetInstance();

    /**
     * @brief Initialize hardware, default PWM, off, brightness 0
     * @param cool_pin Cool light EN/PWM pin
     * @param warm_pin Warm light EN/PWM pin
     * @param freq_hz PWM frequency in Hz, PWM mode only
     * @return true on success; returns true directly if already initialized
     */
    bool Init(gpio_num_t cool_pin, gpio_num_t warm_pin, uint32_t freq_hz = 20000);

    /**
     * @brief Turn off output and release GPIO/LEDC; Init may be called again
     */
    void Deinit();

    /** @brief Defer physical output while keeping brightness and color temperature; the current state is applied when released */
    void SetOutputDeferred(bool deferred);

    /**
     * @brief Switch PWM / GPIO drive; keep current brightness and color temperature
     * @param mode Target drive mode
     */
    void SetDriveMode(FrontlightDriveMode mode);

    /**
     * @brief Current drive mode
     */
    FrontlightDriveMode drive_mode() const {
        std::lock_guard<std::recursive_mutex> lock(mutex_);
        return drive_mode_;
    }

    /**
     * @brief Restore brightness from NVS (default 40, range 0-100); applied instantly, no ramp
     */
    void RestoreBrightness();

    /** @brief Restore the UI brightness target without enabling hardware output */
    void PrepareBrightnessRestore();

    /**
     * @brief Set target brightness (0-100), transitioned gradually by a timer
     * @param brightness Target brightness
     * @param permanent Write to NVS when true
     */
    void SetBrightness(uint8_t brightness, bool permanent = false);

    /**
     * @brief Current brightness (instantaneous value during the ramp)
     */
    uint8_t brightness() const {
        std::lock_guard<std::recursive_mutex> lock(mutex_);
        return brightness_;
    }

    /**
     * @brief Target brightness
     */
    uint8_t target_brightness() const {
        std::lock_guard<std::recursive_mutex> lock(mutex_);
        return target_brightness_;
    }

    /**
     * @brief Set the color temperature channel combination, output immediately at the current brightness
     * @param cct Warm / cool / both / off
     */
    void SetCct(FrontlightCct cct);

    /**
     * @brief Set the cool/warm mix ratio: 0 pure cool, 50 both on, 100 pure warm
     * @param percent Warm light ratio, range 0-100
     */
    void SetWarmth(uint8_t percent);

    /** @brief Get the cool/warm mix ratio; the ratio is kept even when the frontlight is off */
    uint8_t warmth() const {
        std::lock_guard<std::recursive_mutex> lock(mutex_);
        return warmth_;
    }

    /**
     * @brief Warm → cool → both → off → warm
     */
    void ToggleCct();

    /**
     * @brief Current color temperature combination
     */
    FrontlightCct cct() const {
        std::lock_guard<std::recursive_mutex> lock(mutex_);
        return cct_;
    }

    /**
     * @brief Turn off output immediately (stop ramp, brightness to 0), keep PWM/GPIO drive attached, for turning off light in standby/light sleep
     */
    void ForceAllLow();

    /**
     * @brief Whether initialized
     */
    bool initialized() const {
        std::lock_guard<std::recursive_mutex> lock(mutex_);
        return initialized_;
    }

private:
    mutable std::recursive_mutex mutex_; // Protects state shared by UI, brightness timer and power task
    bool output_deferred_ = false; // Physical output is forbidden until the startup power reset completes
    Frontlight();
    ~Frontlight();
    Frontlight(const Frontlight&) = delete;
    Frontlight& operator=(const Frontlight&) = delete;

    void OnTransitionTimer();
    void ApplyOutput(uint8_t brightness);
    bool SetupHardware();
    void TeardownHardware();

    esp_timer_handle_t transition_timer_ = nullptr; // Brightness ramp timer
    gpio_num_t cool_pin_ = GPIO_NUM_NC;             // Cool light pin
    gpio_num_t warm_pin_ = GPIO_NUM_NC;             // Warm light pin
    uint32_t freq_hz_ = 20000;                      // PWM frequency
    FrontlightDriveMode drive_mode_ = FrontlightDriveMode::kPwm; // Drive mode
    FrontlightCct cct_ = FrontlightCct::kOff;       // Color temperature combination (default off)
    uint8_t warmth_ = 50;                          // Warm light ratio; the center setting keeps the original dual-channel output cap
    uint8_t brightness_ = 0;                        // Current brightness
    uint8_t target_brightness_ = 0;                 // Target brightness
    int8_t step_ = 1;                               // Step per tick
    bool initialized_ = false;                      // Initialized
};
