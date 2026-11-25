#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace reader {

/** @brief Check whether a sample is valid UTF-8; the last character may be truncated by the sample boundary */
bool LooksLikeUtf8(const uint8_t* data, size_t len);

/** @brief Convert UTF-8 or GB18030 bytes to UTF-8, stripping the file BOM and carriage returns */
bool BytesToUtf8(const uint8_t* data, size_t len, bool as_gb18030, std::string& out);

/** @brief Get the next code point from UTF-8; an invalid sequence consumes one byte and outputs a question mark */
size_t Utf8Next(const uint8_t* s, size_t len, uint32_t* cp);

/**
 * @brief Get the next Unicode code point from GB18030 (compatible with GBK/GB2312)
 * @return Number of source bytes consumed (1-4); valid characters take 1, 2 or 4 bytes; incomplete characters consume their valid prefix and output a question mark
 * @note The caller must provide at least four bytes of lookahead, or all remaining bytes at end of file.
 */
size_t Gb18030Next(const uint8_t* s, size_t len, uint32_t* cp);

}  // namespace reader
