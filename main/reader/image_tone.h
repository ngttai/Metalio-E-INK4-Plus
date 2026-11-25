#pragma once

#include <cstddef>
#include <cstdint>

namespace reader {

/** @brief Darken L8 image grayscale with a fixed 5-level curve (gamma 2.0), keeping black and white endpoints */
inline uint8_t DarkenImagePixel(uint8_t value) {
    return static_cast<uint8_t>((unsigned(value) * value + 127) / 255);
}

/** @brief Apply the fixed 5-level darkening (gamma 2.0) to the display copy, keeping black and white endpoints */
void ApplyImageDarkening(uint8_t* pixels, size_t size);

} // namespace reader
