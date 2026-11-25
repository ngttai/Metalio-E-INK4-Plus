#pragma once

#include <string>
#include <unordered_map>
#include <vector>
#include <atomic>

#include "reader_types.h"
#include "html_content.h"
#include "zip_reader.h"

namespace reader {

struct EpubSpineItem {
    std::string href;       // Relative to EPUB root
    std::string media_type;
    std::string id;
};

struct EpubTocEntry {
    std::string title; // Native TOC title
    std::string fragment; // Decoded body anchor, without the hash sign
    int spine_index = -1; // Corresponding reading-order entry
    uint16_t depth = 0; // Native TOC level, top level is zero
};

// EPUB 2/3 metadata + spine + cover/chapter extraction (modeled on the CrossPoint flow, POSIX/ZIP implementation).
class EpubDocument {
public:
    EpubDocument() = default;

    /** @brief Open EPUB; chapter TOC parsing can be skipped when only extracting the cover */
    bool Open(const char* path, bool load_toc = true);
    void Close();

    bool IsOpen() const { return zip_.IsOpen(); }

    void DetachSd() { zip_.DetachFile(); }
    bool ReattachSd() { return zip_.ReattachFile(); }
    const std::string& Path() const { return path_; }
    const std::string& Title() const { return title_; }
    const std::string& Author() const { return author_; }
    /** @brief Get the book language declared in OPF; empty if missing */
    const std::string& Language() const { return language_; }
    const std::string& CoverHref() const { return cover_href_; }

    int SpineCount() const { return static_cast<int>(spine_.size()); }
    const EpubSpineItem* SpineItem(int index) const;

    /** @brief Get the native chapter TOC; TOC entries are independent of reading-order entries. */
    const std::vector<EpubTocEntry>& Toc() const { return toc_; }

    // Decompress the cover image into bytes (PNG/JPEG); for small resources/debugging. Use DecodeCoverImageToL8 for large images.
    bool LoadCoverBytes(std::vector<uint8_t>& out, size_t max_bytes = 8 * 1024 * 1024);

    /** @brief Stream-decompress chapter HTML and consume body text synchronously, not limited by whole-chapter memory size. */
    bool StreamChapterBlocks(int spine_index, const ContentBlockSink& sink,
                             const HtmlAnchorSink& anchors = {},
                             const std::atomic<bool>* cancelled = nullptr);
    /** @brief Bounded check whether all reading-order entries are single-image pages; returns false for body text or complex pages */
    bool DetectPageImages();
    /** @brief Get the reason for the most recent read failure. */
    BookReadError Error() const { return error_; }

    // Read any resource in the EPUB (small files like HTML/CSS); use DecodeItemImageToL8 for images.
    bool LoadItemBytes(const char* href, std::vector<uint8_t>& out, size_t max_bytes = 8 * 1024 * 1024);

    /** @brief Peek the decompressed size of an entry; returns false if it does not exist */
    bool GetItemUncompressedSize(const char* href, size_t* size);

    /**
     * @brief Stream-decode an entry image to L8 (JPEG/PNG; PSRAM workspace, not loaded whole)
     * @param abort Abort as soon as possible when non-null and true
     */
    bool DecodeItemImageToL8(const char* href, int max_w, int max_h, RasterImage& out,
                             const std::atomic<bool>* abort = nullptr);

    /** @brief Stream-decode the cover to L8 */
    bool DecodeCoverImageToL8(int max_w, int max_h, RasterImage& out,
                              const std::atomic<bool>* abort = nullptr);

private:
    bool ParseContainer(bool load_toc);
    bool ParseOpf(const std::string& opf_path, bool load_toc);
    bool ParseNavigation(const std::string& href, bool ncx);
    static std::string DirOf(const std::string& path);

    BookReadError error_ = BookReadError::kInvalidData; // Most recent chapter read error
    ZipReader zip_;
    std::string path_;
    std::string content_base_;  // Directory containing the OPF
    std::string title_;
    std::string author_;
    std::string language_; // Raw OPF dc:language value
    std::string cover_href_;
    std::vector<EpubSpineItem> spine_;
    std::vector<EpubTocEntry> toc_; // Only valid local TOC entries are kept
    // id -> href
    std::unordered_map<std::string, std::string> manifest_;
    std::unordered_map<std::string, std::string> manifest_props_;  // id -> properties
};

}  // namespace reader
