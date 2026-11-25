#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>
#include <esp_err.h>

// DVP capture entry; factory test preview and the Camera adapter share the hardware mutex and power lifecycle.
namespace dvp_camera {
struct Request {
    uint32_t timeout_ms = 8000; // Capture timeout limit
    bool (*cancelled)(void*) = nullptr; // Optional cancel callback
    void* context = nullptr; // Cancel callback context
};
struct DetectInfo {
    uint16_t pid = 0; // Sensor model ID
};
struct GrayImage {
    uint16_t width = 0; // Image width
    uint16_t height = 0; // Image height
    std::vector<uint8_t> pixels; // Grayscale pixels
};
/** @brief Detect the camera model */
esp_err_t Detect(DetectInfo& info, const Request& request);
/** @brief Capture a grayscale preview at native VGA resolution */
esp_err_t Capture(GrayImage& image, const Request& request);
/**
 * @brief Capture and encode a color JPEG, releasing camera hardware before return
 * @param out_data Receives image ownership, caller frees it with free
 * @param out_len Receives the JPEG byte count, zero on failure
 */
esp_err_t CaptureJpeg(uint8_t** out_data, size_t* out_len, const Request& request);
}
