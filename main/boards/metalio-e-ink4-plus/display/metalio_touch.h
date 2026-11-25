#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    int x;     // Logical portrait X
    int y;     // Logical portrait Y
    int raw_x; // Raw chip X
    int raw_y; // Raw chip Y
    int start_x; // Logical portrait X of this press's starting point
    int start_y; // Logical portrait Y of this press's starting point
} metalio_touch_point_t;

typedef struct {
    bool ok;
    uint32_t samples, read_errors, irqs;
    int last_error, raw_x, raw_y, irq_level, pause_depth;
} metalio_touch_stats_t;
metalio_touch_stats_t metalio_touch_stats(void);

/**
 * @brief Sample callback: count=0 released; >0 pressed (raw/logical valid)
 * @note Called in the touch_feed task, may handle cover keys; do not hold I2C/LVGL for long
 */
typedef void (*metalio_touch_sample_cb_t)(uint8_t count, int raw_x, int raw_y, int lx, int ly);

/**
 * @brief Reset and probe FT6336U; GPIO5 falling-edge interrupt + dedicated feed task
 * @return true if the chip responds
 */
bool metalio_touch_init(void);

/**
 * @brief Register the sample callback (may be NULL); cover keys / early vibration etc. hook here
 */
void metalio_touch_set_sample_cb(metalio_touch_sample_cb_t cb);

/**
 * @brief Read on-screen touch point (no I2C; updated by feed)
 * @return true if PRESSED should be reported (including replay of short presses missed during refresh)
 * @note Both press and release return this press's starting point and latest coordinates; if a short press was missed entirely by polling, replay PRESSED first, then RELEASED
 */
bool metalio_touch_read(metalio_touch_point_t* out);

/**
 * @brief Whether there is an undelivered down/up (including a pending RELEASED from short-press replay)
 */
bool metalio_touch_has_pending_edges(void);

/**
 * @brief For indev: mark cover key in use, on-screen points are not fed to LVGL
 */
void metalio_touch_set_ui_suppress(bool suppress);

/**
 * @brief Pause/resume touch_feed (standby Park/GC16 and before light sleep; aligned with 397 PauseStandbyBackgroundWork)
 * @note Keep already sampled press/release; continue delivery after resume so refresh does not swallow taps
 */
void metalio_touch_set_feed_paused(bool paused);

/**
 * @brief Whether the touch chip has been probed successfully
 */
bool metalio_touch_ok(void);

#ifdef __cplusplus
}
#endif
