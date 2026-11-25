#pragma once

#include <string>

#include "camera.h"
#include "usb_uvc_still.h"

/**
 * USB UVC still capture -> Camera abstraction, for MCP self.camera.take_photo / Ask AI BOOT double-click.
 * Capture: OTG+MUX -> session -> grab JPEG -> immediately release USB safely (JPEG kept in memory).
 * Explain: vision HTTP only (fields same as Esp32Camera), no longer touches Host/MUX.
 * CaptureStillJpeg: after Capture, transfers JPEG ownership (caller frees), for local A2UI illustrations.
 */
class UvcStillCamera : public Camera {
public:
    UvcStillCamera() = default;
    ~UvcStillCamera() override;

    void SetExplainUrl(const std::string& url, const std::string& token) override;
    bool Capture() override;
    bool SetHMirror(bool enabled) override;
    bool SetVFlip(bool enabled) override;
    std::string Explain(const std::string& question) override;
    bool CaptureStillJpeg(uint8_t** out_data, size_t* out_len) override;

private:
    void ReleaseJpeg();
    void ReleaseHardware();

    std::string explain_url_;
    std::string explain_token_;
    UsbUvcStill::JpegBuffer jpeg_;
    bool mux_held_ = false;
    bool otg_held_ = false;
};
