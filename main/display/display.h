#ifndef DISPLAY_H
#define DISPLAY_H

#include "emoji_collection.h"

#ifndef CONFIG_USE_EMOTE_MESSAGE_STYLE
#define HAVE_LVGL 1
#include <lvgl.h>
#endif

#include <esp_timer.h>
#include <esp_log.h>
#include <esp_pm.h>

#include <string>
#include <chrono>
#include <cstdint>

class Theme {
public:
    Theme(const std::string& name) : name_(name) {}
    virtual ~Theme() = default;

    inline std::string name() const { return name_; }
private:
    std::string name_;
};

// Idle status bar center text policy, set by the current Screen on page enter/leave.
enum class IdleStatusMode : uint8_t {
    kClock = 0,      // Periodically refresh HH:MM
    kFixedText = 1,  // Fixed text, e.g. "Standby" on the chat page
};

class Display {
public:
    Display();
    virtual ~Display();

    virtual void SetStatus(const char* status);
    virtual void ShowNotification(const char* notification, int duration_ms = 3000);
    virtual void ShowNotification(const std::string &notification, int duration_ms = 3000);
    virtual void SetEmotion(const char* emotion);
    virtual void SetChatMessage(const char* role, const char* content);
    virtual void SetTheme(Theme* theme);
    virtual Theme* GetTheme() { return current_theme_; }
    virtual void UpdateStatusBar(bool update_all = false);
    virtual void SetPowerSaveMode(bool on);

    // Screen sets the Idle status bar policy on page switch; restored to kClock after leaving.
    // fixed_text only takes effect for kFixedText; empty falls back to "Standby".
    void SetIdleStatusMode(IdleStatusMode mode, const char* fixed_text = nullptr);
    IdleStatusMode GetIdleStatusMode() const { return idle_status_mode_; }
    const char* GetIdleStatusFixedText() const { return idle_status_fixed_text_; }
    // Shared by UpdateStatusBar / ApplyIdle, decides whether clock text refresh is allowed.
    bool AllowsIdleStatusClock() const;

    inline int width() const { return width_; }
    inline int height() const { return height_; }

    /**
     * @brief E-ink inking critical section: set during refresh so WiFi etc. can cooperatively defer
     * @note Single gate only; hard conflicts pause in enter, soft CPU contention checks this flag to defer
     */
    static void SetPanelBusy(bool busy);
    /** @brief Whether inking is in progress */
    static bool IsPanelBusy();
    /**
     * @brief Wait until inking finishes or timeout
     * @param timeout_ms maximum wait; 0 probes once
     * @return true if idle
     */
    static bool WaitPanelIdle(int timeout_ms);

protected:
    int width_ = 0;
    int height_ = 0;

    Theme* current_theme_ = nullptr;
    IdleStatusMode idle_status_mode_ = IdleStatusMode::kClock;
    char idle_status_fixed_text_[32] = {};

    friend class DisplayLockGuard;
    virtual bool Lock(int timeout_ms = 0) = 0;
    virtual void Unlock() = 0;
};


class DisplayLockGuard {
public:
    explicit DisplayLockGuard(Display *display) : display_(display), locked_(display && display->Lock(1000)) {
        if (!locked_) {
            ESP_LOGE("Display", "Failed to lock display");
        }
    }
    ~DisplayLockGuard() {
        if (locked_) display_->Unlock();
    }
    explicit operator bool() const { return locked_; }
    DisplayLockGuard(const DisplayLockGuard&) = delete;
    DisplayLockGuard& operator=(const DisplayLockGuard&) = delete;

private:
    Display *display_;
    bool locked_; // Unlock only after this instance successfully acquired the lock
};

class NoDisplay : public Display {
private:
    virtual bool Lock(int timeout_ms = 0) override {
        return true;
    }
    virtual void Unlock() override {}
};

#endif
