#pragma once

#include "camera.h"

#include <cstdlib>
#include <memory>
#include <mutex>

/** @brief Connect board-level DVP still capture to the MCP vision service */
class DvpCamera : public Camera {
public:
    /** @brief Set the vision service URL and optional credentials delivered by MCP init */
    void SetExplainUrl(const std::string& url, const std::string& token) override;
    /** @brief Capture a color JPEG, replacing a photo not yet uploaded */
    bool Capture() override;
    /** @brief Horizontal mirror not supported yet */
    bool SetHMirror(bool /*enabled*/) override { return false; }
    /** @brief Vertical flip not supported yet */
    bool SetVFlip(bool /*enabled*/) override { return false; }
    /** @brief Upload the captured photo and question, return the vision service result and release the photo */
    std::string Explain(const std::string& question) override;
    /** @brief Capture a still JPEG and transfer ownership, caller frees it with free */
    bool CaptureStillJpeg(uint8_t** out_data, size_t* out_len) override;

private:
    std::mutex mutex_; // Protects service config and the photo pending upload
    std::string explain_url_; // MCP vision service URL
    std::string explain_token_; // Optional Bearer credential
    std::unique_ptr<uint8_t, decltype(&std::free)> jpeg_{nullptr, std::free}; // JPEG pending upload
    size_t jpeg_len_ = 0; // Valid length of the JPEG pending upload
};
