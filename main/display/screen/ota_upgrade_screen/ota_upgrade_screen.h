#pragma once

// OTA full-screen upgrade page: overlays the current page, shows version info and upgrade progress.
class OtaUpgradeScreen {
public:
    /** @brief Show the full-screen upgrade page and wait for the first frame; input stays locked even after timeout. */
    static bool Show(const char* current_version, const char* new_version);

    /** @brief Update upgrade progress; thread-safe and allows high-frequency calls. */
    static void SetProgress(int percent);

    /** @brief Update the bottom hint text. */
    static void SetHint(const char* hint);

    /** @brief Close the upgrade page and unlock keys; for the failure path. */
    static void Dismiss();

    /** @brief Whether the input gate is enabled during the upgrade. */
    static bool IsActive();
};
