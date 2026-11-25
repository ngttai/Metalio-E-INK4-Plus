#pragma once

#include "screen_common.h"
#include "vk_key_handler.h"

/** @brief Request opening Baiwen from the library page */
void RequestOpenAssistantFromBook();
/** @brief Request opening Baiwen from the body */
void RequestOpenAssistantFromReader();
/** @brief Request returning to the reader app home page */
void RequestBackHome();
/** @brief Key descriptor for vk_home long press entering Baiwen on the library page */
VkKeyScreenDesc BookAiLongPressDesc(ScreenFactory factory);
/** @brief Cover long press: continuous page turn by one step */
bool BookPageRepeatStep(int page_delta);
