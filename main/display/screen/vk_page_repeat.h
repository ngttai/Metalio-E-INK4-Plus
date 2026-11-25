#pragma once

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Continuous paging step callback: page_delta is +-N pages; returning false means an edge was hit and it should stop
 */
typedef bool (*VkPageRepeatStepFn)(int page_delta);

/** @brief Stop the current continuous paging state */
void VkPageRepeatStop(void);

/** @brief If key is vk_prev / vk_next start continuous paging; stops automatically at an edge */
bool VkPageRepeatTryStart(const char* key, VkPageRepeatStepFn step);

/** @brief Stop continuous paging on release; returns true if consumed */
bool VkPageRepeatOnPressUp(const char* key);

/** @brief Whether continuous paging is in progress */
bool VkPageRepeatIsActive(void);

#ifdef __cplusplus
}
#endif
