#pragma once

#include <functional>

// OTA upgrade confirmation dialog: system-level overlay that handles upgrade confirm and ignore logic.
class OtaConfirmDialog {
public:
    enum class Mode {
        Boot,
        About,
        Sd, // Local SD card firmware: two-button confirm, text shows only the current version
    };

    enum class Choice {
        Failed, // UI failed to be created or was closed externally; must not be treated as a user choice
        Upgrade,
        IgnorePersist,
        RemindLater,
    };

    using ChoiceCallback = std::function<void(Choice)>;

    /** @brief Block waiting for the user's choice; for the boot-time upgrade confirmation flow. */
    static Choice ShowBlocking(const char* current_version, const char* new_version, Mode mode);

    /** @brief Show non-blocking and invoke a callback after the user chooses; for the About page. */
    static bool ShowAsync(const char* current_version, const char* new_version, Mode mode,
                          ChoiceCallback cb);

    /** @brief Close the upgrade page and unlock keys (failure path) */
    static void Dismiss();
    /** @brief Whether the activation/gate state is active */
    static bool IsActive();
};
