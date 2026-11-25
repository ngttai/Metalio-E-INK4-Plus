#pragma once

#include <functional>
#include <string>
#include <vector>

#include "reader_types.h"

namespace reader {

using HtmlAnchorSink = std::function<void(const std::string&, uint32_t, uint32_t)>; // Anchor name, body block index and in-block byte offset

/** @brief Bounded HTML stream parser that keeps tag, entity and paragraph state across read chunks. */
class HtmlBlockParser {
public:
    /** @brief Create a stream parser, optionally observing the body block positions of anchors. */
    HtmlBlockParser(const std::string& base, const ContentBlockSink& sink, const HtmlAnchorSink& anchors = {})
        : base_(base), anchors_(anchors), sink_(sink) {}
    /** @brief Append an HTML data chunk and emit body text synchronously; returns false on failure or when the consumer stops. */
    bool Feed(const uint8_t* data, size_t size);
    /** @brief End input and emit the remaining body text; returns whether processing succeeded. */
    bool Finish();
private:
    bool Emit(bool more);
    bool Append(char c);
    bool Text(char c);
    bool Tag();
    void Anchor(const char* begin, const char* end);
    std::string base_; // Base for image relative paths
    HtmlAnchorSink anchors_; // Optional anchor observer; does not change body chunking
    uint32_t source_block_ = 0, source_offset_ = 0; // Position consistent with the emitted body blocks
    ContentBlockSink sink_; // Synchronous content consumer
    std::string text_, tag_, entity_; // Bounded paragraph fragment, tag and entity buffers
    bool in_tag_ = false, in_head_ = false, in_script_ = false, in_style_ = false, comment_ = false; // Parser state
    bool in_heading_ = false; // Standalone h1 to h6 paragraphs reuse the reader heading style
    bool continuation_ = false; // Whether the current paragraph has already emitted a previous fragment
    bool last_space_ = true; // Keep whitespace-collapsing state across emitted fragments
    char quote_ = 0; // Tag attribute quote
};

/** @brief Decode common HTML entities and Unicode numeric references. */
std::string DecodeHtmlEntities(const std::string& in);

/** @brief Decode percent-encoding in EPUB links; returns an empty string if the format is invalid. */
std::string DecodeUrlComponent(const std::string& in);

/** @brief Resolve relative paths, root paths and percent-encoding inside the ZIP, rejecting external links and paths escaping the root. */
std::string NormalizeZipPath(const std::string& base_dir, const std::string& href);

}  // namespace reader
