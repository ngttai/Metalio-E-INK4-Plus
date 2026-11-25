#pragma once

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "reader_types.h"

namespace reader {

// `.ebook` v1 (see tools/ebook/SPEC.md): chunked zlib, chapters seekable with fseek.
class EbookDocument {
public:
    EbookDocument() = default;
    ~EbookDocument() { Close(); }

    EbookDocument(const EbookDocument&) = delete;
    EbookDocument& operator=(const EbookDocument&) = delete;

    bool Open(const char* path);
    void Close();
    /** @brief Metadata is already in memory (handle may be temporarily released) */
    bool IsOpen() const { return !path_.empty() && !chapters_.empty(); }

    void DetachSd();
    bool ReattachSd();

    const std::string& Path() const { return path_; }
    const std::string& Title() const { return title_; }
    const std::string& Author() const { return author_; }
    // book_id from Metadata.extra JSON; empty string for old books or when missing (not treated as open failure)
    const std::string& BookId() const { return book_id_; }
    uint16_t ChunkMaxUncomp() const { return chunk_max_; }
    uint16_t DefaultFontPx() const { return font_px_; }

    int ChapterCount() const { return static_cast<int>(chapters_.size()); }
    const std::string& ChapterTitle(int index) const;
    // Chapter index uncompressed_total (text + image metadata); returns 0 when out of range
    uint32_t ChapterUncompressedTotal(int index) const;

    // Header.flags bit3: native TOC flag written at conversion (PDF Outline / EPUB nav, NCX)
    bool HasToc() const { return (flags_ & 0x0008) != 0; }

    // Header.flags bit4: whole-page picture book; reader fills the display area full screen
    bool HasPageImages() const { return (flags_ & 0x0010) != 0; }

    // Read only Header flags (peek before open, for the reader page to drop margins / set a full-width viewport)
    static bool PeekPageImages(const char* path);

    // Lightweight read of Metadata.extra.book_id (Header + Meta, no chapter index); missing/not .ebook -> false and out empty
    static bool PeekBookId(const char* path, std::string& out);

    /**
     * @brief Read body text synchronously block by block, freeing after consumption without accumulating the whole chapter
     * @param image_refs_only Only enumerate image references without decompressing content, used for prefetch positioning
     */
    bool StreamChapterBlocks(int chapter_index, const ContentBlockSink& sink, bool image_refs_only = false);
    /** @brief Get the reason for the most recent read failure. */
    BookReadError Error() const { return fp_ && std::ferror(fp_) ? BookReadError::kFileIo : error_; }

    // Lightweight check whether a chapter has content (reads index flags/uncompressed_total, no block decompression).
    bool ChapterLikelyHasContent(int chapter_index) const;

    // Cover ImagePayload -> bytes that DecodeImageToL8 / A2I1 can decode (whole JPEG/PNG/A2I1 file, or gray wrapper).
    bool LoadCoverBytes(std::vector<uint8_t>& out);

    // Lightweight cover read: only the 64B Header + cover area, no chapter index (for sidecar .a2i1 extraction).
    static bool PeekCoverImageBytes(const char* path, std::vector<uint8_t>& out);

    // Extract raw image bytes from a block offset in the data area (for LoadPageImage).
    bool LoadImageBlockBytes(uint32_t block_file_offset, std::vector<uint8_t>& out);

    // Parse "ebook:blk:12345" -> offset; returns false on failure.
    static bool ParseImageHref(const std::string& href, uint32_t& out_offset);

private:
    struct ChapterRec {
        uint32_t data_offset = 0;
        uint32_t data_length = 0;
        uint32_t uncompressed_total = 0;
        uint16_t block_count = 0;
        uint32_t flags = 0;
        std::string title;
    };

    bool ReadHeader();
    bool ReadMetadata();
    bool ReadChapterIndex();
    bool ValidateFileLayout();
    static bool RegionWithinFile(uint32_t offset, uint32_t size, uint64_t file_size);
    bool InflateBlock(const uint8_t* comp, size_t comp_len, uint8_t* raw, size_t raw_len);
    bool ReadOneBlockAt(uint32_t offset, uint8_t& type, std::vector<uint8_t>& raw_out,
                        uint32_t* next_offset, bool read_payload = true);
    static bool ImagePayloadToBytes(const uint8_t* raw, size_t raw_len, std::vector<uint8_t>& out);

    BookReadError error_ = BookReadError::kInvalidData; // Most recent read failure reason
    FILE* fp_ = nullptr;
    std::string path_;
    std::string title_;
    std::string author_;
    std::string book_id_;
    uint16_t version_ = 0;
    uint16_t flags_ = 0;
    uint16_t font_px_ = 25;
    uint16_t chunk_max_ = 4096;
    uint32_t meta_offset_ = 0;
    uint32_t meta_size_ = 0;
    uint32_t index_offset_ = 0;
    uint32_t index_size_ = 0;
    uint32_t title_blob_offset_ = 0;
    uint32_t title_blob_size_ = 0;
    uint32_t data_offset_ = 0;
    uint32_t data_size_ = 0;
    uint32_t cover_offset_ = 0;
    uint32_t cover_size_ = 0;
    uint64_t file_size_ = 0;
    std::vector<ChapterRec> chapters_;
    std::vector<uint8_t> comp_buf_;
    std::vector<uint8_t> raw_buf_;
};

}  // namespace reader
