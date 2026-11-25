#include "ttf_face.h"

#include <algorithm>
#include <climits>
#include <cstdio>
#include <cstring>
#include <memory>
#include <mutex>
#include <new>
#include <string>
#include <sys/stat.h>

#include <esp_heap_caps.h>

namespace {
constexpr size_t kReadBlock = 4096; // Bytes per font read window
constexpr size_t kReadBlocks = 512; // Up to 2 MiB raw file cache shared by the same source font
constexpr size_t kCacheWays = 4; // Each window set uses least-recently-used eviction
struct ReadBlock {
    size_t offset = SIZE_MAX; // File start offset; SIZE_MAX means invalid
    uint64_t used = 0; // Most recent access order
};
struct FontSource {
    FILE* file = nullptr; // SD file shared by different sizes of the same font
    std::string path; // Full source file path
    size_t size = 0; // File size in bytes
    time_t modified = 0; // Used to detect replacement of a source file with the same name
    uint8_t* bytes = nullptr; // Capacity-limited PSRAM read windows
    size_t block_count = 0; // Number of windows actually allocated
    size_t position = SIZE_MAX; // Known read position of the file handle
    uint64_t clock = 0; // Window access order
    ReadBlock blocks[kReadBlocks]{}; // 4-way set-associative index
    std::mutex mutex; // Serializes seeks and reads of multiple FreeType file streams

    ~FontSource() {
        if (file) std::fclose(file);
        heap_caps_free(bytes);
    }
};
struct FontStream {
    FT_StreamRec stream{}; // FreeType file stream; descriptor points back to this wrapper object
    std::shared_ptr<FontSource> source; // File and cache released when the last size closes
    std::atomic<bool>* io_failed = nullptr; // Read error flag of the current font instance
};
std::mutex source_mutex;
std::weak_ptr<FontSource> last_source;

size_t ReadFile(FontSource& source, size_t offset, uint8_t* buffer, size_t count) {
    if (source.position != offset) {
        if (std::fseek(source.file, static_cast<long>(offset), SEEK_SET) != 0) {
            source.position = SIZE_MAX;
            return 0;
        }
    }
    const size_t got = std::fread(buffer, 1, count, source.file);
    source.position = offset + got;
    return got;
}

unsigned long Read(FT_Stream stream, unsigned long offset, unsigned char* buffer,
                   unsigned long count) {
    auto* owner = static_cast<FontStream*>(stream->descriptor.pointer);
    if (offset > stream->size) {
        if (owner->io_failed) owner->io_failed->store(true, std::memory_order_release);
        return count == 0 ? 1 : 0;
    }
    if (count == 0) return 0;
    auto& source = *owner->source;
    std::lock_guard<std::mutex> lock(source.mutex);
    const size_t wanted = std::min<unsigned long>(count, stream->size - offset);
    size_t got = 0;
    if (!source.bytes) {
        got = ReadFile(source, offset, buffer, wanted);
    } else {
        while (got < wanted) {
            const size_t position = offset + got;
            const size_t base = position / kReadBlock * kReadBlock;
            const uint32_t hash = static_cast<uint32_t>(base / kReadBlock) * 2654435761u;
            const size_t first = ((static_cast<uint64_t>(hash) * (source.block_count / kCacheWays)) >> 32) * kCacheWays;
            size_t slot = first;
            bool cached = false;
            for (size_t i = first; i < first + kCacheWays; ++i) {
                if (source.blocks[i].offset == base) { slot = i; cached = true; break; }
                if (source.blocks[i].used < source.blocks[slot].used) slot = i;
            }
            if (!cached) {
                source.blocks[slot].offset = SIZE_MAX;
                source.blocks[slot].used = 0;
                const size_t size = std::min(kReadBlock, source.size - base);
                if (ReadFile(source, base, source.bytes + slot * kReadBlock, size) != size) {
                    std::clearerr(source.file);
                    got += ReadFile(source, position, buffer + got, wanted - got);
                    break;
                }
                source.blocks[slot].offset = base;
            }
            source.blocks[slot].used = ++source.clock;
            const size_t within = position - base;
            const size_t size = std::min(wanted - got, kReadBlock - within);
            std::memcpy(buffer + got, source.bytes + slot * kReadBlock + within, size);
            got += size;
        }
    }
    if (got < count && owner->io_failed) owner->io_failed->store(true, std::memory_order_release);
    return static_cast<unsigned long>(got);
}

void Close(FT_Stream stream) { delete static_cast<FontStream*>(stream->descriptor.pointer); }

std::shared_ptr<FontSource> OpenSource(const char* path, FT_Error* error) {
    struct stat info{};
    const bool have_stat = stat(path, &info) == 0 && S_ISREG(info.st_mode) &&
        info.st_size > 0 && info.st_size <= LONG_MAX;
    std::lock_guard<std::mutex> lock(source_mutex);
    if (auto source = last_source.lock(); have_stat && source && source->path == path &&
        source->size == static_cast<size_t>(info.st_size) && source->modified == info.st_mtime) return source;
    auto source = std::make_shared<FontSource>();
    source->path = path;
    source->file = std::fopen(path, "rb");
    if (!source->file) {
        if (error) *error = FT_Err_Cannot_Open_Resource;
        return {};
    }
    if (have_stat) {
        source->size = info.st_size;
        source->modified = info.st_mtime;
    } else if (std::fseek(source->file, 0, SEEK_END) == 0) {
        const long end = std::ftell(source->file);
        if (end > 0) source->size = end;
    }
    if (!source->size) {
        if (error) *error = FT_Err_Invalid_Stream_Read;
        return {};
    }
    constexpr size_t reserve = 2 * 1024 * 1024;
    const size_t free = heap_caps_get_free_size(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    constexpr size_t group = kReadBlock * kCacheWays;
    const size_t file_budget = std::min(kReadBlock * kReadBlocks, (source->size + group - 1) / group * group);
    const size_t budgets[] = {file_budget, std::min<size_t>(file_budget, 256 * 1024),
        std::min<size_t>(file_budget, 64 * 1024)};
    size_t previous = 0;
    for (size_t budget : budgets) {
        if (budget == previous) continue;
        previous = budget;
        if (free <= reserve + budget) continue;
        source->bytes = static_cast<uint8_t*>(heap_caps_malloc(budget, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
        if (source->bytes) { source->block_count = budget / kReadBlock; break; }
    }
    last_source = source;
    return source;
}
} // namespace

bool TtfOpenFace(FT_Library library, const char* path, FT_Face* face,
                 std::atomic<bool>* io_failed, FT_Error* error) {
    if (error) *error = FT_Err_Out_Of_Memory;
    try {
        auto file = OpenSource(path, error);
        if (!file) return false;
        auto* source = new(std::nothrow) FontStream;
        if (!source) return false;
        source->source = std::move(file);
        source->io_failed = io_failed;
        source->stream.size = source->source->size;
        source->stream.descriptor.pointer = source;
        source->stream.read = Read;
        source->stream.close = Close;
        FT_Open_Args args{};
        args.flags = FT_OPEN_STREAM;
        args.stream = &source->stream;
        // FreeType failure paths also close the passed-in file stream.
        const FT_Error result = FT_Open_Face(library, &args, 0, face);
        if (error) *error = result;
        return result == 0;
    } catch (const std::bad_alloc&) {
        return false;
    }
}
