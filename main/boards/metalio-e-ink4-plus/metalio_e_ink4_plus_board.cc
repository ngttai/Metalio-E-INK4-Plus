/**
 * @file metalio_e_ink4_plus_board.cc
 * @brief Metalio E-Ink4-Plus: DualNetworkBoard + Bluetooth chip audio + EPDiy
 */

#include "dual_network_board.h"
#include "dvp_camera_adapter.h"
#include "dvp_camera.h"

#include "bt_audio_codec.h"
#include "bq27220_gauge.h"
#include "config.h"
#include "frontlight.h"
#include "metalio_accel.h"
#include "metalio_audio.h"
#include "panel_vcom.h"
#include "metalio_display_setup.h"
#include "metalio_epd.h"
#include "metalio_keys.h"
#include "metalio_power.h"
#include "metalio_rtc.h"
#include "metalio_sd.h"
#include "wifi_config_storage.h"
#include "metalio_sys_mon.h"
#include "metalio_touch.h"
#include "metalio_touch_upgrade.h"
#include "metalio_vibe.h"
#include "power_policy.h"
#include "settings.h"
#include "wallpaper_screen/wallpaper_active.h"

#include <esp_log.h>

#define TAG "MetalioEInk4Plus"

namespace {

FrontlightCct NormalizeFrontlightCct(int value) {
    if (value < static_cast<int>(FrontlightCct::kWarm) ||
        value > static_cast<int>(FrontlightCct::kOff)) {
        return FrontlightCct::kOff;
    }
    return static_cast<FrontlightCct>(value);
}

void ApplySavedFrontlight() {
    auto& fl = Frontlight::GetInstance();
    Settings settings("frontlight", false);
    const FrontlightCct cct =
        NormalizeFrontlightCct(static_cast<int>(settings.GetInt("cct", static_cast<int>(FrontlightCct::kOff))));
    fl.SetCct(cct);
    fl.RestoreBrightness();
    ESP_LOGI(TAG, "frontlight cct=%d brightness=%u", static_cast<int>(cct), fl.target_brightness());
}

} // namespace

class MetalioEInk4PlusBoard : public DualNetworkBoard {
public:
    MetalioEInk4PlusBoard()
        : DualNetworkBoard(NT26_TX_PIN, NT26_RX_PIN, NT26_MRDY_PIN, NT26_SRDY_PIN, 0) {
        if (!MetalioEpd_Init()) {
            ESP_LOGE(TAG, "epd init fail");
            return;
        }
        if (!MetalioTouch_UpgradeOnBoot()) {
            ESP_LOGE(TAG, "touch upgrade failed; continuing with touch probe");
        }
        MetalioPower_Init();
        // Restore logical settings first; the first physical output waits for the Bluetooth shared power reset to finish.
        auto& fl = Frontlight::GetInstance();
        fl.Init(FL_COOL_PIN, FL_WARM_PIN);
        fl.SetOutputDeferred(true);
        ApplySavedFrontlight();

        MetalioRtc_Init();
        MetalioAccel_Init();
        metalio_touch_init(); // Before Display: attach LVGL callbacks only after INT+feed are ready
        display_ = MetalioDisplay_Create();

        MetalioVibe_Init();
        MetalioSd_Init();
        WifiConfigStorage_Init();
        // After SD mount, fill in the local wallpaper cache; must happen before the power key opens the standby entry.
        Wallpaper_HydrateFromNvsNow();
        MetalioKeys_Init();

        MetalioPeriph_StartSystemMonitor();
        PowerPolicy::GetInstance().Init(this);

        if (display_ != nullptr) {
            MetalioDisplay_SetSystemReady(display_);
        }
        MetalioAudio_Init([] {
            Frontlight::GetInstance().SetOutputDeferred(false);
            ESP_LOGI(TAG, "frontlight startup output released after audio reset sequence");
        });
        PanelVcomInit();
        ESP_LOGI(TAG, "board ready display=%s sd=%s gauge=%s",
                 display_ ? "ok" : "FAIL", MetalioSd_Ok() ? "ok" : "FAIL",
                 Bq27220Gauge::GetInstance().IsReady() ? "ok" : "N/A");
    }

    /** @brief Return the identifier of the board type selected for the current build */
    std::string GetBoardType() override {
        return BOARD_TYPE;
    }

    Display* GetDisplay() override {
        return display_;
    }

    /** @brief Return the DVP camera instance after the first successful detection; the detection result is kept until reboot */
    Camera* GetCamera() override {
        static Camera* camera = []() -> Camera* {
            dvp_camera::DetectInfo info;
            const esp_err_t err = dvp_camera::Detect(info, {});
            if (err != ESP_OK) {
                ESP_LOGW(TAG, "Camera unavailable; MCP camera tool disabled: %s", esp_err_to_name(err));
                return nullptr;
            }
            static DvpCamera detected_camera;
            return &detected_camera;
        }();
        return camera;
    }

    /** @brief Return the board audio instance; hardware resources are acquired on demand when entering audio features */
    AudioCodec* GetAudioCodec() override {
        static BTAudioCodecDuplex audio_codec(AUDIO_INPUT_SAMPLE_RATE, AUDIO_OUTPUT_SAMPLE_RATE,
                                              AUDIO_I2S_BCLK, AUDIO_I2S_WS, AUDIO_I2S_DOUT,
                                              AUDIO_I2S_DIN);
        return &audio_codec;
    }

    bool GetBatteryLevel(int& level, bool& charging, bool& discharging) override {
        return Bq27220Gauge::GetInstance().GetCachedBatteryLevel(level, charging, discharging);
    }

    void PulseVibration(int duration_ms = 50) override {
        MetalioVibe_PulseFor(duration_ms);
    }

    void SetVibration(bool on) override {
        MetalioVibe_Set(on);
    }

    esp_err_t TouchEnterSleep() override {
        return ESP_ERR_NOT_SUPPORTED;
    }

    esp_err_t TouchWakeByReset() override {
        return ESP_ERR_NOT_SUPPORTED;
    }

private:
    Display* display_ = nullptr;
};

DECLARE_BOARD(MetalioEInk4PlusBoard);
