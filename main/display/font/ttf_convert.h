#pragma once

#include <cstddef>
#include <cstdint>

/** On-device TTF/OTF -> .ef conversion (background task, UI polls atomic state). */
namespace ttf_convert {

/**
 * @brief Start conversion: render each size in sizes_px at 2bpp for the charset,
 * output {family}_{px}_2.ef to out_dir. family is the TTF file name stem.
 * When template_ef_path is a null pointer or empty string the built-in reading charset is used, otherwise that .ef's charset is read.
 * size_count is usually 1 (UI default 40px, optional 20-80); at most 3.
 * Repeated calls while running return false. Get the failure reason via Error().
 */
bool Start(const char* ttf_path, const char* template_ef_path, const char* out_dir,
           const uint16_t* sizes_px, int size_count);

/** @brief Query conversion state: 0 idle / 1 converting / 2 done / 3 failed */
int State();

/** @brief Query conversion progress, 0-100 (rendered code points / total code points x size count) */
int Percent();

/** @brief Get the error message on failure (static buffer, <=64B) */
const char* Error();

/** @brief Query whether the background conversion task is still running or finishing. */
bool Busy();

/** @brief Request conversion cancel; the background task releases resources and exits. */
void Cancel();

/** @brief Get the original source file name with the last extension removed, keeping CJK characters, spaces and punctuation. */
void FamilyFromPath(const char* ttf_path, char* out, size_t out_len);

/**
 * @brief Write the list of output file names into buf, one per line (e.g. fam_25_2.ef).
 * When sizes is empty or size_count<=0 defaults to a single 25px size.
 */
void FormatOutputFileList(const char* ttf_path, const uint16_t* sizes_px, int size_count,
                          char* buf, size_t buf_len);

}  // namespace ttf_convert
