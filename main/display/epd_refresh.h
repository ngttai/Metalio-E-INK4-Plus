#pragma once
#include <cstdint>

enum class EpdRefreshProfile : int { Clear = 0, Balanced = 1, Fast = 2 };
EpdRefreshProfile EpdGetRefreshProfile();
bool EpdSetRefreshProfile(EpdRefreshProfile profile);

enum class EpdBlackDepth : int { Default = 0, Medium = 1, Strong = 2 };
/** @brief Get the black depth level used when there is no valid calibration record */
EpdBlackDepth EpdGetBlackDepth();
/** @brief Set and enable the fallback black depth level; rejected when a valid calibration value exists */
bool EpdSetBlackDepth(EpdBlackDepth depth);

/** @brief Post a validated negative millivolt calibration value to the display thread */
bool EpdSetVcomMv(int vcom_mv);
/** @brief Get the negative millivolt value currently used by the display thread */
int EpdGetVcomMv();

enum class EpdEffect : int {
    None, // No extra animation
    Page, // Stepwise page turn
    Ripple, // Ripple
    Wipe, // Push-white along page-turn direction
};
enum class EpdPattern : int { White, Black, Checker, Gray, Lines, Text, Dither };
struct EpdRefreshStats {
    uint32_t submitted, completed, coalesced, updates, errors, last_ms;
    int last_error, mode, partials;
    bool busy, test_active;
    uint32_t tests_submitted, tests_completed, test_ms, test_frames;
    int test_mode;
};
bool EpdRefreshInit();
uint8_t* EpdRenderBuffer(); // UI task owns this buffer; driver never reads it directly.
uint32_t EpdSubmit(bool full, bool stream = false, bool restore_light = false);
bool EpdWait(uint32_t sequence, uint32_t timeout_ms = 10000);
EpdRefreshStats EpdGetStats();
/** @brief Try to enter the UI build/draw section; nesting allowed for the same task, on failure the request is kept for retry later. */
bool EpdTryBeginUiRender();
/** @brief End one build/draw level of this task; physical refresh can be awaited only after all levels exit. */
void EpdEndUiRender();
void EpdSetEffect(EpdEffect effect);
void EpdSetReaderEffect(EpdEffect effect);
void EpdRequestPageTurn(int direction);
void EpdCancelPageTurn();
/**
 * @brief Request a screen switch; push-white is performed at the next submit.
 * @param full_gc first clear to white with a full GC16 refresh, then push-white to show the target screen.
 */
void EpdRequestScreenChange(bool full_gc = false);
/** @brief Request the push-black drive unifying full-page pure black pixels at next submit, without a full-page white wipe. */
void EpdRequestBlackEqualization();
/** @brief Called once after the next EpdSubmit is posted. Used to start decoding after the page-enter frame is submitted. */
void EpdAfterNextSubmit(void (*fn)());
void EpdSetTestActive(bool active);
bool EpdTestRequest(EpdPattern pattern, int mode, bool clean = false, int repeats = 1);
void EpdTestStop();

// UI scroll frames use DU; request GL16 settling on the next committed frame.
void EpdSetUiScrolling(bool scrolling);
void EpdRequestUiScrollSettle();
