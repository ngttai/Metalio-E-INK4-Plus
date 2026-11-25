#pragma once

#include <cstdint>
#include <string>

/**
 * @brief Baiwen AI: request capturing a photo to send
 * @return true if the double click was consumed
 */
bool AssistantBootPhoto_OnDoubleClick();

struct _lv_obj_t;
/** @brief Create the pending photo area, hosted by the Baiwen page */
void AssistantPhoto_Create(_lv_obj_t* screen);
/** @brief Clean up the photo and widget references on leaving the page, invalidating async tasks */
void AssistantPhoto_Reset();
/** @brief On standby, invalidate async tasks and close the large image, keeping the pending photo */
void AssistantPhoto_Suspend();
/** @brief Close the large image; returns whether the back action was consumed */
bool AssistantPhoto_ClosePreview();
/** @brief Check whether local photo operations allow recording to start, and show any necessary prompt */
bool AssistantPhoto_AllowListening();
/** @brief Query whether there is a pending photo; call only on the LVGL thread */
bool AssistantPhoto_HasPending();
/** @brief Upload and submit the current photo question in the background; clear the pending photo on success */
void AssistantPhoto_Send();

/** @brief Pin the attachment for this recording round; a photo being uploaded is not attached to the new recording */
void AssistantPhoto_BeginListening(uint32_t turn);
/** @brief After recording release, upload the attachment and submit the end message for that round */
void AssistantPhoto_EndListening(uint32_t turn);
/** @brief Receive the WebSocket ready result for a single-image question */
void AssistantPhoto_UploadQuestion(uint32_t turn, bool ready);

/** @brief Restore the current photo rejected by the server, re-uploading if needed */
void AssistantPhoto_QuestionError(const std::string& image_id, bool reupload, bool disabled);

/** @brief Free the original image used for server error retries after the answer ends */
void AssistantPhoto_FinishQuestion();
