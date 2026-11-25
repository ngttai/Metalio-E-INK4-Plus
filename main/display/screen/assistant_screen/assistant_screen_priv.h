#pragma once

#include "assistant_screen.h"
#include "ui_scale.h"

#include "boot_key_handler.h"
#include "power_policy.h" // kBootLongPressMs (touch PTT uses the same threshold as BOOT)
#include "reader_types.h"
#include "yunxin_text_format.h"
#include "screen_common.h"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

#include <cJSON.h>
#include <esp_heap_caps.h>
#include <esp_log.h>
#include <esp_timer.h>
#include <lvgl.h>

constexpr const char* TAG = "AssistantScreen";

constexpr uint32_t kTouchPttLongPressMs = ::kBootLongPressMs;  // Touch PTT arm threshold: shares kBootLongPressMs with BOOT, do not define separately.
constexpr uint16_t kUiFontSize = 30;
constexpr uint16_t kUiFontBpp = 2;
constexpr uint16_t kUiFontBoldBpp = 4;

// Source values match 397 assistant_screen; scaled proportionally to 470 via UiSx/UiSy
constexpr lv_coord_t kContentPadX = UiSx(8);
constexpr lv_coord_t kContentPadY = UiSy(8);
constexpr lv_coord_t kFooterH = UiSy(64);
constexpr lv_coord_t kPageIndicatorH = UiSy(28);
constexpr lv_coord_t kFooterInset = UiSx(12);
constexpr lv_coord_t kFooterActionW = UiSx(64);
constexpr lv_coord_t kBlockGap = UiSy(8); // Matches the a2ui Column default pad_row so pagination height estimates are accurate
constexpr lv_coord_t kDefaultImgW = UiSx(440);
constexpr lv_coord_t kDefaultImgH = UiSy(280);
constexpr lv_coord_t kDefaultSpacerH = UiSy(16);
constexpr lv_coord_t kDefaultImgMinH = UiSy(40);
constexpr lv_coord_t kCardPad = UiSy(12);
constexpr lv_coord_t kButtonH = UiSy(56);
constexpr lv_coord_t kBadgeExtra = UiSy(8);
constexpr lv_coord_t kProgressExtra = UiSy(6);
constexpr lv_coord_t kHeaderExtra = UiSy(10);
constexpr lv_coord_t kHeaderSubGap = UiSy(2);
constexpr lv_coord_t kListItemExtra = UiSy(20);
constexpr lv_coord_t kDividerH = UiSy(2);
constexpr lv_coord_t kBootColGap = UiSy(10);
constexpr lv_coord_t kBootColPadding = UiSx(8);
constexpr lv_coord_t kPttWaveMinBarH = UiSy(12);
constexpr int kMaxPages = 1500;  // Max pages kept in the UI session; excess is trimmed from the head of the flow and everything is repaginated
constexpr uint64_t kStreamCoalesceUs = 400000;  // Streaming packet merge window: the main loop no longer re-lays out per packet, leaving gaps for page turns
constexpr int64_t kStreamPaintMinUs = 500000;  // Minimum interval for streaming follow refresh (affects pages only); page turns themselves are not throttled

constexpr int kPttWaveBars = 27; // About 2.5x the horizontal span of the original 11 bars
constexpr int kPttWaveFrames = 16;
constexpr lv_coord_t kPttWaveBarW = UiSx(2);
constexpr lv_coord_t kPttWaveBarGap = UiSx(2);
constexpr uint32_t kPttWaveFrameMs = 55;
// Single-cycle height curve (relative to 0..44), scaled proportionally by ptt_wave_max_h; middle bars move first and spread outward.
constexpr uint8_t kPttWaveCurve[kPttWaveFrames] = {
    12, 16, 22, 30, 38, 44, 42, 36, 28, 20, 14, 10, 12, 18, 26, 34,
};

// Session flow/pages and their strings all live in SPIRAM to relieve internal DRAM.
template <typename T>
struct Assistant_SpirAlloc {
    using value_type = T;
    /** @brief Default constructor */
    Assistant_SpirAlloc() noexcept = default;
    template <typename U>
    /** @brief Cross-type constructor (stateless allocator) */
    Assistant_SpirAlloc(const Assistant_SpirAlloc<U>&) noexcept {}
    /** @brief Allocate n elements (prefer SPIRAM) */
    T* allocate(std::size_t n) {
        const size_t bytes = n * sizeof(T);
        void* p = heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (p == nullptr) {
            p = heap_caps_malloc(bytes, MALLOC_CAP_8BIT);
        }
        if (p == nullptr) {
            ESP_LOGE(TAG, "Assistant_SpirAlloc OOM %u bytes", static_cast<unsigned>(bytes));
        }
        return static_cast<T*>(p);
    }
    /** @brief Free previously allocated memory */
    void deallocate(T* p, std::size_t) noexcept {
        heap_caps_free(p);
    }
};
/** @brief Stateless allocators always compare equal */
template <typename T, typename U>
constexpr bool operator==(const Assistant_SpirAlloc<T>&, const Assistant_SpirAlloc<U>&) {
    return true;
}
/** @brief Stateless allocator inequality comparison */
template <typename T, typename U>
constexpr bool operator!=(const Assistant_SpirAlloc<T>&, const Assistant_SpirAlloc<U>&) {
    return false;
}

using SpirString = std::basic_string<char, std::char_traits<char>, Assistant_SpirAlloc<char>>;
template <typename T>
using SpirVec = std::vector<T, Assistant_SpirAlloc<T>>;

struct SpanRun {
    SpirString text;
    bool bold = false;
};

enum class FlowKind : uint8_t {
    Text,
    RichText,
    Math,
    Header,
    ListItem,
    Badge,
    Button,
    Status,
    Progress,
    Image,
    Divider,
    Spacer,
    CardBegin,
    CardEnd,
    MsgGap,  // Spacing between rounds (no widget rendered)
};

struct FlowItem {
    FlowKind kind = FlowKind::Text;
    SpirString text; // Text content; Image uses this field to store the same-row sender label.
    SpirString text2;
    SpirString variant = "body";
    SpirString image_url;
    SpirString action_name;
    SpirVec<SpanRun> spans;
    bool bold = false;
    bool done = false;
    bool wrap = true;
    bool center = false;     // Image/Math: parent Column/Row or itself has align=center
    bool img_border = true;  // Image: matches the a2ui default; must also be carried on rebuild when false
    int img_w = kDefaultImgW;
    int img_h = kDefaultImgH;
    int spacer_h = kDefaultSpacerH;
    int pct = 0;
    bool math_display = false;
};

using FlowList = SpirVec<FlowItem>;
using PageList = SpirVec<FlowList>;

enum class IngestResult { kNone, kAppended, kClear };

struct AssistantUiState {
    std::atomic<bool> active{false};  // Baiwen page is in the foreground (read by non-LVGL threads such as the main loop; lv_obj_is_valid is forbidden on those threads)

    struct Ptt {
        std::atomic<bool> touch_ptt_held{false};  // On-screen hit layer long press armed and not yet released
        lv_obj_t* ptt_wave = nullptr;           // Centered recording waveform in the status bar (vertical bars drawn in code)
        lv_obj_t* touch_ptt_hit = nullptr;      // Bottom bar recording hot zone; cover VK does not go through this layer
        lv_obj_t* touch_ptt_label = nullptr;    // Recording button text
        lv_timer_t* ptt_wave_timer = nullptr;
        lv_timer_t* touch_ptt_arm_timer = nullptr;  // Touch one-shot arm; must be deleted on leaving the page/release
        bool touch_ptt_finger_down = false;         // hit layer PRESSED not yet released (within the LVGL task)
        bool ptt_wave_visible = false;
        bool ptt_connecting_hint_shown = false; // Prompt already shown during the current hold-while-connecting
        lv_coord_t ptt_wave_max_h = 20;  // Max bar height (written at Create as about half the status bar height)
        lv_obj_t* ptt_wave_bars[kPttWaveBars] = {};
        uint8_t ptt_wave_frame = 0;
    } ptt;

    struct Chrome {
        lv_obj_t* scr = nullptr;
        lv_obj_t* content = nullptr;  // a2ui host: renders only the current page
        lv_obj_t* page_label = nullptr;
        lv_obj_t* photo_action = nullptr; // Bottom bar cat paw or send button.
        lv_obj_t* photo_action_label = nullptr; // Send text shown when there is a photo.
        lv_obj_t* idle_hint = nullptr;  // LVGL welcome page when there is no session
        lv_obj_t* status_label = nullptr;       // Centered clock/text in the status bar
        lv_obj_t* notification_label = nullptr;
    } chrome;

    struct Layout {
        bool a2ui_ready = false;
        bool has_a2ui_content = false;
        bool replaying_history = false;
        const lv_font_t* ui_font = nullptr;
        const lv_font_t* ui_font_bold = nullptr;
        lv_coord_t viewport_w = 0;
        lv_coord_t viewport_h = 0;
        FlowList flow;
        PageList pages;
        SpirVec<int> flow_first_page;  // Same length as flow: page number where each item first lands; -1 not placed (e.g. MsgGap)
        SpirVec<size_t> page_flow_begin;  // Same length as pages: flow index when that page started filling
        size_t building_flow_fi = 0;  // flow index currently being laid out
        size_t open_page_flow_begin = static_cast<size_t>(-1);
        int page_index = 0;
        int pin_flow_idx = -1;  // Start of this round's user ASR in the flow; -1 = none
    } layout;

    struct Stream {
        ChatString yunxin_text;
        YunxinTextFormatter yunxin_formatter;
        bool yunxin_dirty = false;
        bool yunxin_rendered = false;
        ChatString rendered_page_json;
        const lv_font_t* rendered_page_font = nullptr;
        lv_coord_t rendered_page_width = 0, rendered_page_height = 0;
        std::mutex session_mu;  // Protects flow / pages / page numbers; re-layout does not hold the LVGL lock
        FlowList coalesce_buf;
        bool coalesce_pending = false;
        esp_timer_handle_t coalesce_timer = nullptr;
        int64_t last_stream_paint_us = 0;
        ScreenPaintCoalesce page_paint{};  // Cover key page turns with coalesced drawing
    } stream;
};


/** @brief Singleton UI state; defined only in assistant_screen.cc. */
AssistantUiState& Assistant_State();

/** @brief Cross-submodule hooks */
const lv_font_t* Assistant_UiFont();
/** @brief UI bold font (fontpack) */
const lv_font_t* Assistant_UiFontBold();
/** @brief Disable the object's scrollbar and scrolling */
void Assistant_DisableScroll(lv_obj_t* obj);
/** @brief Get the font line height (including estimated line spacing) */
lv_coord_t Assistant_FontLineHeight(const lv_font_t* font);
/** @brief Glyph width of a single code point */
lv_coord_t Assistant_GlyphWidth(const lv_font_t* font, uint32_t cp);
/** @brief Return letter spacing by variant name */
lv_coord_t Assistant_VariantLetterSpace(const char* variant);
/** @brief Select the UI font by bold flag */
const lv_font_t* Assistant_FontFor(bool bold);
/** @brief Ensure the a2ui host is attached to the screen */
void Assistant_EnsureA2ui(lv_obj_t* scr);
/** @brief Hide the empty-state welcome page */
void Assistant_HideIdleHint();
/** @brief Show the empty-state welcome page */
void Assistant_ShowIdleHint();
/** @brief Create the empty-state LVGL welcome page */
void Assistant_BuildIdleHint(lv_obj_t* host);
/** @brief Either the BOOT or touch source is still held */
bool Assistant_IsAnyPttHeld();
/** @brief Whether the PTT waveform should be shown (Listening and still held) */
bool Assistant_IsPttWaveWanted();
/** @brief Stop Listening if no PTT is held anymore */
void Assistant_StopListeningIfNoPttHeld(const char* why);
/** @brief Reset the touch PTT armed state */
void Assistant_ResetTouchPttState();
/** @brief Request syncing the status bar PTT/waveform */
void Assistant_RequestSyncPttOverlay();
/** @brief Show or hide the status bar waveform */
void Assistant_ApplyPttWave(bool show);
/** @brief Stop the status bar PTT waveform animation */
void Assistant_StopPttWaveAnim();
/** @brief Create the bottom bar touch PTT hit layer */
lv_obj_t* Assistant_CreateTouchPttHitLayer(lv_obj_t* parent);
/** @brief Check whether network and photo state allow recording, and show any necessary prompt */
bool Assistant_AllowListening();
/** @brief Update bottom bar actions based on the pending photo, without changing the body viewport */
void Assistant_UpdatePhotoAction();
/** @brief Create the status bar waveform host widget */
lv_obj_t* Assistant_CreatePttWaveHost(lv_obj_t* parent, lv_coord_t bar_h);
/** @brief Turn page; dir=-1 previous page, +1 next page */
bool Assistant_TurnPage(int dir);
/** @brief Fully repaginate by content area geometry */
void Assistant_RebuildPages();
/** @brief Repaginate only the tail (streaming follow) */
int Assistant_RebuildPagesTail();
/** @brief Trim old content from the head of the flow when total pages exceed the limit */
bool Assistant_TrimFlowToMaxPages();
/** @brief Clamp the current page index to the valid range */
void Assistant_ClampPageIndex();
/** @brief Refresh the page number indicator */
void Assistant_UpdatePageIndicator();
/** @brief Render the current page to a2ui immediately */
void Assistant_RenderCurrentPage();
/** @brief Request async redraw of the current page */
void Assistant_RequestRenderCurrentPage();
/** @brief Clear the current session flow/pages and related UI */
void Assistant_ClearSession();
/** @brief Streaming fragment: queue or show immediately */
void Assistant_QueueOrShowChunk(FlowList&& chunk, bool jump_to_new);
/** @brief Replay history from local session storage into the flow */
void Assistant_ReplayHistoryFromStore();
/** @brief Parse an A2UI message into a FlowItem list */
IngestResult Assistant_IngestA2uiMessage(cJSON* msg, FlowList& out);
