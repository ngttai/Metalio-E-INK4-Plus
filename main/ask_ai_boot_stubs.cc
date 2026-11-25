/**
 * @brief Thin stub for modules not yet ported (WiFi positioning)
 * @note SD is already implemented via SdCardManager, do not stub it again
 */
#include "device_wifi_location.h"

#include <esp_log.h>

#define TAG "ask_ai_stub"

namespace device_wifi_location {
void RequestBootReport() {
    ESP_LOGD(TAG, "device_wifi_location boot report stub");
}
} // namespace device_wifi_location
