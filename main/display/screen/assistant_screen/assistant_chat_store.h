#pragma once

/**
 * @file assistant_chat_store.h
 * @brief Optional per-boot SD A2UI JSON session log
 *
 * Architecture
 * ----
 * - Responsibility: storage only (directory / clear on boot / sequence files / FIFO). Parsing and LVGL stay in
 *   assistant_screen.cc; this module does not touch the UI.
 * - Path: `SD_PATH_CHAT_LOG` (`/sdcard/metalio/e-ink/temp/bwchat/messages`).
 *   No SD -> disabled (RAM-only session, same as the previous behavior).
 *   With SD -> clear on boot, then append each accepted downlink JSON.
 * - Layout: one file per round `mNNNNN.json` (raw UTF-8 A2UI object). Sequence number is the replay order.
 *   Not persisted across boots.
 * - Budget (everyday chat, not an unlimited archive):
 *     per file <= 24KB, <= 40 files, total <= 192KB.
 *   When over the limit, delete the oldest first and then write (no partial retention).
 * - Failure policy: never break boot or the chat UI.
 *
 * Threading: mutex protected. Typical callers: Application::Start (init),
 * AssistantScreen::AddMessage / Create (already on the LVGL task; payloads are small).
 */

#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"
#include "sd_paths.h"

#ifdef __cplusplus
extern "C" {
#endif

#define ASSISTANT_CHAT_STORE_BASE_PATH SD_PATH_CHAT_LOG

/**
 * @brief If SD is mounted: ensure the directory, clear leftovers from the previous boot and mark ready
 * @note Returns ESP_ERR_NOT_FOUND without SD; the cache stays disabled. Idempotent; non-fatal.
 */
esp_err_t assistant_chat_store_init(void);

/**
 * @brief Whether storage is ready (SD present and init succeeded)
 */
bool assistant_chat_store_is_ready(void);

/**
 * @brief Best-effort append of one A2UI JSON object (NUL-terminated or explicit length)
 * @note Oversized records are skipped. Budget overflow -> delete the oldest then write.
 */
esp_err_t assistant_chat_store_append(const char *json, size_t len);

/**
 * @brief Delete all records (deleteSurface / explicit clear). No-op if not ready.
 */
esp_err_t assistant_chat_store_wipe(void);

/**
 * @brief Iterate records in sequence order. The callback must not re-enter this module.
 * @note json is NUL-terminated and valid only during the callback.
 *       Returns ESP_OK even with zero records; returns ESP_ERR_INVALID_STATE if not enabled.
 */
typedef bool (*assistant_chat_store_visit_fn)(const char *json, size_t len, void *ctx);

/** @brief Iterate today's session records in order */
esp_err_t assistant_chat_store_for_each(assistant_chat_store_visit_fn fn, void *ctx);

#ifdef __cplusplus
}
#endif
