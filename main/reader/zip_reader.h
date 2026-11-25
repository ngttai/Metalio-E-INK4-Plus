#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include <zlib.h>
#include "book_read_error.h"

namespace reader {

// Lightweight ZIP reader (store / deflate) for EPUB.
// Does not preload the whole archive; looks up central directory entries on demand and inflates / streams.
class ZipReader {
public:
    ZipReader() = default;
    ~ZipReader() { Close(); }

    ZipReader(const ZipReader&) = delete;
    ZipReader& operator=(const ZipReader&) = delete;

    bool Open(const char* path);
    /** @brief Most recent source-file or decompression read error. */
    BookReadError Error() const { return fp_ && std::ferror(fp_) ? BookReadError::kFileIo : error_; }
    void Close();
    /** @brief Central directory already parsed (handle may be temporarily detached, see DetachFile) */
    bool IsOpen() const { return cd_loaded_ && !path_.empty(); }

    /** @brief Close FILE* before unmounting SD for light sleep, keeping the entry table */
    void DetachFile();
    /** @brief fopen again from path_ after SD is remounted */
    bool ReattachFile();

    // Decompress whole entry (small files such as HTML/OPF); use OpenEntryStream for images.
    bool ReadEntry(const char* name, std::vector<uint8_t>& out, size_t max_bytes = 8 * 1024 * 1024);

    bool EntryExists(const char* name);
    bool GetUncompressedSize(const char* name, size_t* size);

    void ListEntries(std::vector<std::string>& names);

    /**
     * @brief Open an entry for streaming read (decompressed byte stream); only one stream at a time.
     * @note Workspace is in PSRAM; the whole entry is not loaded into memory.
     */
    bool OpenEntryStream(const char* name);
    /** @brief Read decompressed data; returns bytes read, 0 means EOF or error (check StreamEof/StreamError) */
    size_t EntryStreamRead(uint8_t* dst, size_t n);
    bool EntryStreamEof() const { return stream_eof_; }
    bool EntryStreamError() const { return stream_error_; }
    uint32_t EntryStreamUncompSize() const { return stream_uncomp_size_; }
    void CloseEntryStream();

private:
    struct Entry {
        uint16_t flags = 0; // ZIP flags such as encryption
        uint16_t method = 0;
        uint32_t crc = 0; // Checksum of the decompressed data
        uint32_t comp_size = 0;
        uint32_t uncomp_size = 0;
        uint32_t local_header_off = 0;
    };

    bool LoadCentralDirectory();
    bool FindEntry(const char* name, Entry* out);
    bool InflateEntry(const Entry& e, std::vector<uint8_t>& out, size_t max_bytes);
    bool SeekEntryPayload(const Entry& e, uint32_t* comp_remain);
    void ReleaseStreamLock();
    size_t ValidateStreamChunk(const uint8_t* bytes, size_t size);

    BookReadError error_ = BookReadError::kInvalidData; // Category of the most recent error
    FILE* fp_ = nullptr;
    std::string path_;
    std::unordered_map<std::string, Entry> entries_;
    bool cd_loaded_ = false;

    // Whole-entry read and streaming are mutually exclusive (streaming holds the lock until CloseEntryStream)
    std::mutex io_mutex_;
    bool stream_holding_mutex_ = false;

    // Streaming state
    bool stream_open_ = false;
    bool stream_eof_ = false;
    bool stream_error_ = false;
    bool stream_store_ = false;
    uint32_t stream_comp_remain_ = 0;
    uint32_t stream_uncomp_size_ = 0;
    uint32_t stream_expected_crc_ = 0; // Expected checksum of the entry
    uint32_t stream_crc_ = 0; // Checksum of data read so far
    uint64_t stream_total_ = 0; // Decompressed bytes read so far
    z_stream stream_z_{};
    bool stream_z_init_ = false;
    uint8_t* stream_inbuf_ = nullptr;
    size_t stream_inbuf_cap_ = 0;
    size_t stream_inbuf_len_ = 0;
    size_t stream_inbuf_pos_ = 0;
};

}  // namespace reader
