#pragma once

#include <functional>

// ESP32-S3 / P4 / S31: expose the SD card to a PC via TinyUSB MSC (virtual USB disk).
// S3: occupies the USB OTG FS PHY when enabled (mutually exclusive with USJ). S31: HS UTMI, separate from USJ.
// Provide an empty implementation when CONFIG_TINYUSB_MSC_ENABLED is off; the UI only shows it as unavailable.
class UsbVirtualDisk {
public:
    enum class UiHint {
        Idle,
        Switching,
        Enabling,
        Disabling,
        EnabledHost,
        EnabledLocal,
        Disabled,
        EnableFailed,
        DisableFailed,
        NoSdCard,
        FormatRequired,
        HostBusy,
    };

    using UiNotifyFn = std::function<void()>;

    static UsbVirtualDisk& GetInstance();

    UsbVirtualDisk(const UsbVirtualDisk&) = delete;
    UsbVirtualDisk& operator=(const UsbVirtualDisk&) = delete;

    /** @brief Initialize the request queue and keep USJ; the worker task is created only when a business request arrives. */
    void Init();

    bool IsSupported() const;
    bool IsGadgetActive() const;
    bool IsBusy() const;
    bool IsSdExportedToHost() const;
    UiHint GetUiHint() const;

    // Button toggle: enable / disable the virtual USB disk (async; while busy, tap again to change the desired state).
    void Toggle();

    // If currently enabled (or switching), disable asynchronously; called when leaving the settings page.
    void DisableIfActive();

    // UI registration; called outside the LVGL thread after the worker completes, UI side refreshes via lv_async_call.
    void SetUiNotify(UiNotifyFn fn);

    // Chinese prompt text.
    static const char* HintText(UiHint hint);

private:
    UsbVirtualDisk() = default;
};
