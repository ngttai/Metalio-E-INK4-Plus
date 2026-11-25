#ifndef CAMERA_H
#define CAMERA_H

#include <cstddef>
#include <cstdint>
#include <string>

class Camera {
public:
    virtual ~Camera() = default;
    virtual void SetExplainUrl(const std::string& url, const std::string& token) = 0;
    virtual bool Capture() = 0;
    virtual bool SetHMirror(bool enabled) = 0;
    virtual bool SetVFlip(bool enabled) = 0;
    virtual std::string Explain(const std::string& question) = 0;

    /**
     * Capture one still frame and hand JPEG ownership to the caller (*out_data must be freed).
     * Unsupported by default; UVC board implementation: internally uses Capture's OTG/MUX lifecycle.
     */
    virtual bool CaptureStillJpeg(uint8_t** out_data, size_t* out_len) {
        if (out_data) {
            *out_data = nullptr;
        }
        if (out_len) {
            *out_len = 0;
        }
        return false;
    }
};

#endif // CAMERA_H
