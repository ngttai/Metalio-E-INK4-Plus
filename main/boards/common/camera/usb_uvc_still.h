#pragma once

#include <cstddef>
#include <cstdint>

#include <esp_err.h>

// USB UVC still capture: page-level Host session, Host installed only once and reused residently.
// Call order: switch MUX -> StartSession -> CaptureOne -> StopSession -> turn off OTG.
// Do not run concurrently with the virtual USB drive; Start/Capture/Detect/Stop must not be called on the LVGL thread.
// After free_all completes, do not switch MUX or cut power again, otherwise IDF hub abort is triggered.
class UsbUvcStill {
public:
    struct JpegBuffer {
        uint8_t* data = nullptr;
        size_t len = 0;

        void Release();
        bool empty() const { return data == nullptr || len == 0; }
    };

    /** Probe result: UVC address + first resolution as ID. */
    struct DetectInfo {
        bool ok = false;
        uint8_t dev_addr = 0;
        uint8_t stream_index = 0;
        uint16_t h_res = 0;
        uint16_t v_res = 0;
        size_t format_count = 0;
        char id_str[40]{};
    };

    static void SelectUsbMux(bool camera);
    static bool IsBusy();
    static bool IsSessionActive();

    /** Install Host+UVC; if Host is already installed, only restore UVC. Wait for DEVICE_CONNECTED within enum_wait_ms. */
    static esp_err_t StartSession(uint32_t enum_wait_ms = 5000);

    /**
     * Safe deactivate: close stream + switch back to flash + wait for hub disconnect + uninstall UVC + wait for ALL_FREE.
     * Host/PHY/usb_lib stay resident (avoids uninstall abort).
     */
    static void StopSession();

    /**
     * If the session is open: read the connected device's format list into out.
     * If not open: temporarily StartSession to probe and keep the session (caller must still StopSession).
     */
    static esp_err_t Detect(DetectInfo& out, uint32_t timeout_ms = 8000);

    /** Blocking capture of one JPEG frame (StartSession required; assumes MUX already switched to the camera). */
    static esp_err_t CaptureOne(JpegBuffer& out, uint32_t timeout_ms = 20000);

    static const char* ErrMessage(esp_err_t err);
};
