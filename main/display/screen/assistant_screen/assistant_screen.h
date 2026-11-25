#pragma once

#include "lvgl.h"
#include <string>

// Baiwen AI page: manages session content, PPT state and key semantics.
class AssistantScreen {
public:
    /** @brief Create the Baiwen page */
    static lv_obj_t* Create();

    /** @brief Name of the currently served app; the home screen uses the compact English abbreviation */
    static const char* DisplayName(bool compact = false);

    /** @brief Whether the current page is in the foreground; background messages are ignored */
    static bool IsActive();

    /** @brief Pause or resume foreground network keep-alive and the voice connection on the LVGL thread; wake does not start recording automatically */
    static void SetStandby(bool standby);

    /** @brief Whether PTT is still held; used for unified listen and release decisions */
    static bool IsPttHeld();

    /** @brief Whether the status bar shows the recording waveform */
    static bool IsPttWaveVisible();

    /** @brief Sync the current PTT/listen state to the status bar */
    static void SyncPttOverlay();
    /** @brief Pin the pending photo for this recording round on the LVGL task */
    static bool BeginPhotoListening(uint32_t turn);
    /** @brief After release, upload this round's photo, then notify the voice task to end recording */
    static bool EndPhotoListening(uint32_t turn);
    /** @brief Hand the single-image question connection result to the page upload flow */
    static bool UploadPhotoQuestion(uint32_t turn, bool ready);
    /** @brief Show the image question error and restore the current photo for retry */
    static void PhotoQuestionError(const std::string& image_id, bool reupload, bool disabled);
    /** @brief Free the original image kept for retry after the image answer ends */
    static void FinishPhotoQuestion();

    /** @brief Open the page asynchronously; ignored if already in the foreground */
    static void RequestOpen();

    /** @brief Append a message to the session flow; must be called while holding the LVGL lock */
    static void AddMessage(const char* role, const char* content);
    static void FinishYunxinSpeech();
    static void AddYunxinSpeech(const char* text);
    static void FlushYunxinSpeech();

    /** @brief Set the emotion expression (may currently be a no-op) */
    static void SetEmotion(const char* emotion);
};
