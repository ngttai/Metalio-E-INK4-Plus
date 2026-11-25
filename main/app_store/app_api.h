#pragma once
#include <stdint.h>
#include <stddef.h>

#define XZ_APP_ABI_VERSION 1 // Application interface version

// After checking optional field bounds, function pointers must still be checked for non-null.
#define XZ_APP_HAS_FIELD(api, member) ((api) && (api)->struct_size >= offsetof(xz_app_api_t, member) + sizeof((api)->member))
typedef void (*xz_app_click_t)(void* context); // Button click callback
typedef int (*xz_app_back_t)(void* context); // Non-zero return means the app handled the back key
typedef enum {
    XZ_APP_ALIGN_LEFT, // Left aligned
    XZ_APP_ALIGN_CENTER, // Centered
    XZ_APP_ALIGN_RIGHT // Right aligned
} xz_app_text_align_t;
typedef struct {
    uint16_t font_size; // Font size; zero keeps the current size
    uint8_t text_align; // xz_app_text_align_t alignment
    uint8_t radius; // Corner radius
    uint8_t border_width; // Border width
    uint8_t primary; // Non-zero uses white text on black
} xz_app_style_t;
typedef enum {
    XZ_APP_OK = 0, // Success
    XZ_APP_ERR_INVALID = -1, // Invalid argument
    XZ_APP_ERR_NOT_READY = -2, // Environment not ready
    XZ_APP_ERR_NOT_FOUND = -3, // Object does not exist
    XZ_APP_ERR_LIMIT = -4, // Resource limit reached
    XZ_APP_ERR_IO = -5, // Storage failure
    XZ_APP_ERR_MEMORY = -6, // Allocation failure
    XZ_APP_ERR_UNSUPPORTED = -7, // Format or feature not supported
    XZ_APP_ERR_BUSY = -8 // Resource in use by another service
} xz_app_result_t;

typedef enum {
    XZ_APP_CAP_TIME = 1u << 0, // Local time and monotonic timing
    XZ_APP_CAP_TIMER = 1u << 1, // Managed foreground timer
    XZ_APP_CAP_STORAGE = 1u << 2, // Private storage
    XZ_APP_CAP_WIDGETS = 1u << 3, // Basic widgets
    XZ_APP_CAP_EXIT = 1u << 4, // Exit callback
    XZ_APP_CAP_NOTICE = 1u << 5, // Top toast
    XZ_APP_CAP_KEEP_AWAKE = 1u << 6, // Prevents idle auto-standby; does not prevent power-key standby
    XZ_APP_CAP_DRAWING = 1u << 7, // Managed black-and-white drawing
    XZ_APP_CAP_ACCELERATION = 1u << 8, // Three-axis acceleration, not angular velocity
    XZ_APP_CAP_BACK = 1u << 9, // In-app back navigation
    XZ_APP_CAP_SCREEN_CHANGE = 1u << 10, // Switch screen after flushing white
    XZ_APP_CAP_VIBRATION = 1u << 11, // Managed timed vibration
    XZ_APP_CAP_AUDIO = 1u << 12, // Managed foreground audio playback
    XZ_APP_CAP_RECORDING = 1u << 13 // Managed foreground recording, saved to the app private data directory
} xz_app_capability_t;

typedef struct {
    int64_t unix_seconds; // UTC timestamp in seconds
    int16_t year; // Local Gregorian year
    uint8_t month; // Month, 1-12
    uint8_t day; // Day, 1-31
    uint8_t hour; // Hour, 0-23
    uint8_t minute; // Minute, 0-59
    uint8_t second; // Second, 0-60
    uint8_t weekday; // Weekday, 0 means Sunday
} xz_app_time_t;

typedef struct {
    int16_t x1, y1, x2, y2; // Coordinates relative to the drawing area; rectangle is inclusive at both ends
    uint8_t kind; // 0 line, 1 rectangle, 2 ellipse
    uint8_t width; // Line width, 1-8
    uint8_t filled; // Non-zero fills black; only valid for rectangle and ellipse
    uint8_t reserved; // Must be zero
} xz_app_draw_t;

typedef struct {
    int32_t x, y, z; // Acceleration in sensor coordinates, unit mg
} xz_app_acceleration_t;

typedef enum {
    XZ_APP_AUDIO_ASSET = 1, // Audio region in the app resource section
    XZ_APP_AUDIO_SD = 2 // Relative file path under the product SD root
} xz_app_audio_source_t;

typedef enum {
    XZ_APP_AUDIO_OGG_OPUS = 1, // Ogg container, mono Opus
    XZ_APP_AUDIO_WAV_PCM = 2 // RIFF/WAVE, 16kHz mono 16-bit PCM
} xz_app_audio_format_t;

typedef enum {
    XZ_APP_AUDIO_STOPPED = 0, // Not playing or stop requested
    XZ_APP_AUDIO_LOADING, // Preparing file and audio hardware in the background
    XZ_APP_AUDIO_PLAYING, // Outputting audio
    XZ_APP_AUDIO_PAUSED, // App paused or page not in the foreground
    XZ_APP_AUDIO_ENDED, // Non-looping playback finished
    XZ_APP_AUDIO_ERROR // Playback failed; see result for the reason
} xz_app_audio_state_t;

typedef struct {
    uint32_t struct_size; // Set to the size of this struct
    uint32_t source; // xz_app_audio_source_t
    uint32_t format; // xz_app_audio_format_t
    uint32_t loop; // Non-zero loops playback
    const char* path; // SD relative path, copied on submit; null pointer for resource source
    uint32_t offset; // Start byte of audio in the resource section; must be zero for SD source
    uint32_t length; // Resource region length; zero means from offset to end of resource section
} xz_app_audio_config_t;

typedef struct {
    uint32_t struct_size; // Set capacity before the call; returns host struct size
    uint32_t formats; // Bitmask of supported xz_app_audio_format_t
    uint32_t sources; // Bitmask of supported xz_app_audio_source_t
    uint32_t sample_rate; // Current output sample rate in Hz
    uint32_t channels; // Current output channel count
} xz_app_audio_caps_t;

typedef struct {
    uint32_t struct_size; // Set capacity before the call; returns host struct size
    uint32_t state; // xz_app_audio_state_t
    int32_t result; // Most recent playback result code
    uint32_t volume; // Current system volume, 0-100
    uint64_t position_ms; // Playback position committed to hardware within the current loop
    uint64_t duration_ms; // Total duration; zero if not yet parsed
    uint32_t loops; // Number of completed loops
} xz_app_audio_status_t;

typedef enum {
    XZ_APP_RECORD_IDLE = 0, // No recording yet
    XZ_APP_RECORD_PREPARING, // Preparing hardware and temporary file
    XZ_APP_RECORD_RECORDING, // Recording
    XZ_APP_RECORD_PAUSED, // Writing paused, microphone still held
    XZ_APP_RECORD_SAVING, // Finalizing file and replacing the previous one
    XZ_APP_RECORD_SAVED, // Saved, ready to play
    XZ_APP_RECORD_ERROR // Failed; the previously saved recording is kept
} xz_app_record_state_t;

typedef struct {
    uint32_t struct_size; // Set capacity before the call; returns host struct size
    uint32_t state; // xz_app_record_state_t
    int32_t result; // Result code of the most recent operation
    uint32_t duration_ms; // Actual recorded duration this session, excluding paused time
    uint32_t saved_duration_ms; // Saved recording duration; zero if not saved
    uint32_t bytes; // PCM bytes this session, excluding the WAV header
    char path[256]; // Saved file path relative to the product SD root; can be passed to audio_play
} xz_app_record_status_t;

typedef struct {
    uint32_t abi_version; // Host interface version
    uint32_t struct_size; // Host interface struct size
    void* root; // Host-managed app content container
    int width; // Content area width
    int height; // Content area height
    const char* language; // Current UI language code
    void* (*label)(void* parent, int x, int y, int width, int height, const char* text); // Create text
    void* (*button)(void* parent, int x, int y, int width, int height, const char* text,
                    xz_app_click_t click, void* context); // Create a button and register the callback; system click vibration bound automatically
    void (*set_text)(void* label, const char* text); // Copy and update label, button or text area text
    void* asset_context; // Resource read context; valid only while the app is alive
    uint32_t asset_size; // Length of the non-loaded resource section in the ELF
    uint32_t (*read_asset)(void* context, uint32_t offset, void* buffer, uint32_t length); // Synchronously read the given resource range; returns zero on failure
    void (*set_style)(void* widget, const xz_app_style_t* style); // Optional widget style; check struct_size before use
    void (*set_enabled)(void* widget, int enabled); // Optional widget enabled state; check struct_size before use
    int (*get_local_date)(int* year, int* month, int* day); // Optional device local date; returns zero if the clock is not ready
    uint32_t capabilities; // Optional capability bits; do not indicate the hardware is currently ready
    void* host_context; // Shared context for managed interfaces; valid only for this run
    int (*get_local_time)(xz_app_time_t* result); // Returns a result code; NOT_READY if time is not ready
    uint64_t (*monotonic_ms)(void); // Monotonic milliseconds since this boot; not guaranteed continuous across reboots
    uint32_t (*timer_start)(void* host, uint32_t interval_ms, int repeat, xz_app_click_t callback, void* context); // 200ms-24h, at most 8; zero on failure
    int (*timer_cancel)(void* host, uint32_t id); // Cancel a managed timer
    int (*storage_read)(void* host, const char* key, void* buffer, uint32_t capacity); // Returns byte count or negative error code; null buffer queries the size
    int (*storage_write)(void* host, const char* key, const void* data, uint32_t length); // At most 16KiB per key, 32 keys per app
    int (*storage_remove)(void* host, const char* key); // Delete a private data key
    void* (*container)(void* parent, int x, int y, int width, int height, int scroll_y); // Non-zero scroll_y allows vertical scrolling
    void* (*input)(void* parent, int x, int y, int width, int height, const char* text, uint32_t max_chars, xz_app_click_t submit, void* context); // At most 256 characters; confirm callback may be null
    int (*get_text)(void* widget, char* buffer, uint32_t capacity); // Returns UTF-8 byte count or negative error code; capacity includes the terminator
    void* (*keyboard)(void* host, void* parent, void* input); // Bind the system keyboard; at most one per app
    int (*keyboard_close)(void* host); // Delete the keyboard and cancel pending confirmation
    void* (*progress)(void* parent, int x, int y, int width, int height); // Create a 0-100 progress bar
    void (*set_progress)(void* widget, uint32_t percent); // Update progress without animation
    int (*set_on_exit)(void* host, xz_app_click_t callback, void* context); // Replace or clear the single exit callback
    void (*notify)(void* host, const char* text); // System top toast; text copied on call
    int (*set_keep_awake)(void* host, int enabled); // Prevent auto-standby; does not keep network; released automatically on leaving the page
    void (*clear_children)(void* parent); // Delete child widgets, not parent; must not be called within a draw event
    void* (*drawing)(void* parent, int x, int y, int width, int height); // Black-and-white drawing area, max 1024x1600
    int (*draw)(void* widget, const xz_app_draw_t* commands, uint32_t count); // Copied to the host, at most 1024 items; zero items clears
    int (*set_acceleration)(void* host, int enabled); // Foreground sampling subscription; stops automatically on leaving the page and in standby
    int (*get_acceleration)(void* host, xz_app_acceleration_t* result); // Samples from the last 500ms; NOT_READY if not ready
    uint64_t (*foreground_ms)(void* host); // Accumulated foreground milliseconds; not counted in standby or off-page
    int (*set_on_back)(void* host, xz_app_back_t callback, void* context); // Back key goes to the app first; zero uses the host default back
    int (*request_screen_change)(void* host); // The next physical commit flushes white first, then shows the target screen; does not block the UI
    int (*vibrate)(void* host, uint32_t duration_ms); // Request a single 1-15000ms vibration, honoring the system vibration switch; not stacked while one is running
    int (*audio_get_caps)(void* host, xz_app_audio_caps_t* result); // Query the actually supported audio capabilities
    int (*audio_play)(void* host, const xz_app_audio_config_t* config); // Chunked playback in the background; success means the request was accepted
    int (*audio_pause)(void* host, int paused); // Non-zero pauses, zero resumes; does not restart the current audio
    int (*audio_stop)(void* host); // Request stop and return audio and file resources in the background
    int (*audio_set_volume)(void* host, uint32_t volume); // Asynchronously set system volume, 0-100, shared with the system volume keys
    int (*audio_get_status)(void* host, xz_app_audio_status_t* result); // Query playback state, result, progress and system volume
    int (*record_get_caps)(void* host, xz_app_audio_caps_t* result); // Query recording format, sample rate and channels
    int (*record_start)(void* host); // Single recording slot; a successful save replaces the previous recording
    int (*record_pause)(void* host, int paused); // Non-zero pauses writing, zero resumes; microphone stays held
    int (*record_stop)(void* host); // Asynchronously stop and save; the host also stops and saves in standby or on leaving the page
    int (*record_get_status)(void* host, xz_app_record_status_t* result); // Query state, duration and playback path
} xz_app_api_t;

/**
 * @brief Create the app UI
 * @note The host passes xz_app_api_t via argv[0]; all interfaces and callbacks are used only on the UI thread and must not block, hold references after exit, or start background tasks.
 */
int app_main(int argc, char** argv);
