// image_to_jpeg.h - efficient encoding interface for image-to-JPEG conversion
// JPEG encoder implementation saving about 8KB SRAM
#pragma once
#include "sdkconfig.h"
#ifndef CONFIG_IDF_TARGET_ESP32

#include <stdint.h>
#include <stddef.h>
#include <linux/videodev2.h>

typedef uint32_t v4l2_pix_fmt_t; // see linux/videodev2.h for details

#ifdef __cplusplus
extern "C" {
#endif

// JPEG output callback function type
// arg: user-defined parameter, index: current data index, data: JPEG data chunk, len: chunk length
// Returns: number of bytes actually processed
typedef size_t (*jpg_out_cb)(void *arg, size_t index, const void *data, size_t len);

/**
 * @brief Efficiently convert an image format to JPEG
 * 
 * This function encodes with an optimized JPEG encoder; main features:
 * - Saves about 8KB of SRAM (static variables changed to heap allocation)
 * - Supports multiple input image formats
 * - High-quality JPEG output
 * 
 * @param src       source image data
 * @param src_len   source image data length
 * @param width     image width
 * @param height    image height  
 * @param format    image format (PIXFORMAT_RGB565, PIXFORMAT_RGB888, etc.)
 * @param quality   JPEG quality (1-100)
 * @param out       output JPEG data pointer (must be freed by the caller)
 * @param out_len   output JPEG data length
 * 
 * @return true on success, false on failure
 */
bool image_to_jpeg(uint8_t *src, size_t src_len, uint16_t width, uint16_t height, 
                   v4l2_pix_fmt_t format, uint8_t quality, uint8_t **out, size_t *out_len);

/**
 * @brief Convert an image format to JPEG (callback version)
 * 
 * Uses a callback to handle JPEG output data, suitable for streaming or chunked processing:
 * - Saves about 8KB of SRAM (static variables changed to heap allocation)
 * - Supports streaming output, no large pre-allocated buffer needed
 * - Processes JPEG data chunk by chunk via the callback
 * 
 * @param src       source image data
 * @param src_len   source image data length
 * @param width     image width
 * @param height    image height
 * @param format    image format
 * @param quality   JPEG quality (1-100)
 * @param cb        output callback function
 * @param arg       user parameter passed to the callback
 * 
 * @return true on success, false on failure
 */
bool image_to_jpeg_cb(uint8_t *src, size_t src_len, uint16_t width, uint16_t height, 
                      v4l2_pix_fmt_t format, uint8_t quality, jpg_out_cb cb, void *arg);

#ifdef __cplusplus
}
#endif

#endif // ndef CONFIG_IDF_TARGET_ESP32
