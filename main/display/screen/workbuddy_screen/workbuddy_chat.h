#pragma once

#include "lvgl.h"
#include "workbuddy_chat_memory.h"

#include <cstdint>
#include <string>
#include <vector>

namespace workbuddy { struct LocalMessage; }

/** @brief Manage bounded conversation, bubble layout and message positions; LVGL thread only. */
class WorkBuddyChat {
public:
    /** @brief Create the message area and read-only page number; the parent object owns widget lifetime. */
    void Create(lv_obj_t* parent);
    /** @brief Clear messages of the current account. */
    void Clear();
    /** @brief Show a centered hint; an empty string restores the conversation or the empty-message hint. */
    void ShowIntro(const std::string& text);
    /** @brief Update a bubble by turn and sender; follow scrolls to the latest user message. */
    void SetMessage(uint32_t id, bool mine, const std::string& text, bool follow);
    /** @brief Replace the history snapshot with the sync result, keeping roles; returns false on layout failure. */
    bool ReplaceMessages(const std::vector<workbuddy::LocalMessage>& messages);
    /** @brief Page by actual content pages; returns true if the page actually changed, false for hint pages or at a boundary. */
    bool TurnPage(int delta);

private:
    struct Line {
        uint16_t begin = 0; // First byte of a complete UTF-8 line of body text
        uint16_t end = 0; // Line end byte, excluding the newline
        int16_t width = 0; // Actual body text width of this line
    };
    struct Message {
        uint32_t id; // Turn unique within the page; 0 is reserved for the sync summary
        bool mine; // Whether this is a user message
        workbuddy_history::String text; // Plain text in PSRAM; short strings stored with the message container
        workbuddy_history::Vector<Line> lines; // Physical line index in PSRAM
        int32_t layout_width = 0; // Width the cached line layout corresponds to
    };
    struct Fragment {
        size_t message; // Owning message index
        size_t begin; // Start physical line of this fragment
        size_t end; // End physical line of this fragment
        size_t text_begin; // Body text byte that keeps the reading position across reflow
        size_t page; // Owning content page
        int32_t y; // Bubble row start Y coordinate
        int32_t height; // Bubble height, including body padding
    };
    void Layout(Message& message, int32_t width);
    bool StoreMessage(uint32_t id, bool mine, const std::string& text);
    bool DropOldest();
    bool ReflowWithTrim(bool follow);
    void Reflow(bool follow);
    void Paint();
    lv_obj_t* body_ = nullptr; // Bubble container of the current page
    lv_obj_t* pager_ = nullptr; // Fixed bottom page number
    workbuddy_history::Vector<Message> messages_; // PSRAM conversation container; capacity counts toward the history budget
    workbuddy_history::Vector<Fragment> fragments_; // PSRAM page index; does not copy message bodies
    size_t page_ = 0; // Current content page
    size_t page_count_ = 1; // Total pages
    uint32_t anchor_id_ = 0; // Record the message being read before reclaiming the page cache
    size_t anchor_byte_ = 0; // Body offset of the current reading position
    bool anchor_mine_ = false; // Role owning the reading anchor
    bool anchor_valid_ = false; // Keep the anchor during layout retries
    std::string intro_; // Authorization or connection hint; show messages when empty
    uint8_t welcome_index_ = 0; // Greeting chosen for this entry; stays the same on refresh
};
