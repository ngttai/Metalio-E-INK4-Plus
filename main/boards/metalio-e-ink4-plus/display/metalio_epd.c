/**
 * @file metalio_epd.c
 * @brief Metalio-E-Ink4-Plus parallel e-paper facade (EPDiy)
 */

#include "metalio_epd.h"

#include "config.h"
#include "epd_board_metalio_eink4_plus.h"
#include "epdiy.h"
#include "my_waveform.h"

#include <esp_heap_caps.h>
#include <esp_log.h>

#define TAG "MetalioEpd"

static EpdiyHighlevelState s_hl;
static bool s_ready = false;

bool MetalioEpd_Init(void) {
#if !EPD_VERBOSE_LOG
    // Refresh path is silent by default; set EPD_VERBOSE_LOG=1 in config.h to enable
    esp_log_level_set("epdiy", ESP_LOG_WARN);
    esp_log_level_set("epd_path", ESP_LOG_WARN);
    esp_log_level_set("epd_lcd", ESP_LOG_WARN);
    esp_log_level_set("epd_eink4p", ESP_LOG_WARN);
    esp_log_level_set("epd", ESP_LOG_WARN);
    esp_log_level_set("epd_font24", ESP_LOG_WARN);
#endif
    ESP_LOGI(TAG, "EPDiy init E0470A14-AF 34Pin VCOM=%d mV", EPD_VCOM_MV);

    const size_t free_int_before = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
    const size_t free_dma_before =
        heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA);

    epd_init(&epd_board_metalio_eink4_plus, &E0470A14_AF, EPD_LUT_1K);
    epd_set_vcom(EPD_VCOM_MV);
    // Same as ebook: native landscape + app-side logical_to_physical, do not use INVERTED_PORTRAIT
    epd_set_rotation(EPD_ROT_LANDSCAPE);
    // Default is balanced full GC/GL; Settings → Screen can switch to fast trimmed waveforms, DU stays full.
    my_waveform_init();
    s_hl = epd_hl_init(&MY_WAVEFORM);

    const size_t free_int_after = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
    const size_t free_dma_after =
        heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA);
    const size_t used_int =
        free_int_before > free_int_after ? free_int_before - free_int_after : 0;
    const size_t used_dma =
        free_dma_before > free_dma_after ? free_dma_before - free_dma_after : 0;
    ESP_LOGI(TAG,
             "EPDiy DRAM base: INTERNAL used=%u B (%u KB) DMA-cap used=%u B (%u KB) | "
             "free INTERNAL %u→%u KB",
             (unsigned)used_int, (unsigned)(used_int / 1024), (unsigned)used_dma,
             (unsigned)(used_dma / 1024), (unsigned)(free_int_before / 1024),
             (unsigned)(free_int_after / 1024));

    ESP_LOGI(TAG,
             "path: rotation=LANDSCAPE waveform=MY_WAVEFORM modes=%d hl.front=%p VE_pack=REV",
             MY_WAVEFORM.num_modes, (void*)s_hl.front_fb);
    // TPS ready flag is set in the poweron sequence; do not read tps_ok before power-up
    epd_poweron();
    s_ready = epd_board_metalio_eink4_plus_tps_ok();
    if (!s_ready) {
        ESP_LOGE(TAG, "TPS not ready");
        return false;
    }
    epd_poweroff();
    ESP_LOGI(TAG, "ready native=%dx%d (UI logical 684x1216)", epd_width(), epd_height());
    return true;
}

EpdiyHighlevelState* MetalioEpd_Hl(void) {
    return &s_hl;
}

bool MetalioEpd_Ready(void) {
    return s_ready;
}
