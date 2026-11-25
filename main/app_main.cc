/**
 * @brief Metalio-E-Ink4-Plus: NVS -> Application::Start (network/activation/OTA/MainEventLoop)
 * @note Display Tick runs in the lv_epdiy_tick task after LvAdapterEpdiy::Init, so the status bar can refresh during boot networking/activation
 */
#include "application.h"
#include "ntp_server.h"
#include "epd_board_metalio_eink4_plus.h"
#include "power_hw.h"
#include "ble_page_turner.h"
#include "pager_key_handler.h"

#include <esp_event.h>
#include <esp_log.h>
#include <nvs_flash.h>

#define TAG "eink4p_main"

extern "C" void app_main(void) {
    // SDK frequency-scaling config logs frequently with screen refreshes; keep only warnings and errors for that module by default.
    esp_log_level_set("pm", ESP_LOG_WARN);
    power_hw_log_sleep_reset();
    epd_board_metalio_eink4_plus_boot_release_holds();

    ESP_ERROR_CHECK(esp_event_loop_create_default());

    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);
    NtpServer::GetInstance().Initialize();

    ESP_LOGI(TAG, "Metalio-E-Ink4-Plus bring-up");
    BlePageTurner::Init(PagerKey_Receive);
    Application::GetInstance().Start();

    // At runtime the message dispatcher and display task take over; after return the SDK reclaims the startup task stack.
}
