#include "firmware_memory.h"
#include "metalio_sys_mon.h"

#include "bq27220_gauge.h"
#include "display/epd_flash_guard.h"

#include <esp_heap_caps.h>
#include <esp_log.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

void MetalioPeriph_StartSystemMonitor() {
    xTaskCreate(
        [](void*) {
            constexpr int kCoreCount = portNUM_PROCESSORS;
            configRUN_TIME_COUNTER_TYPE prev_idle[kCoreCount] = {};
            for (int c = 0; c < kCoreCount; ++c) {
                prev_idle[c] = ulTaskGetIdleRunTimeCounterForCore(c);
            }
            uint64_t prev_us = static_cast<uint64_t>(esp_timer_get_time());
            uint64_t last_loop_end_us = 0;

            while (true) {
                vTaskDelay(pdMS_TO_TICKS(1000));
                auto& gauge = Bq27220Gauge::GetInstance();
                int battery_level = 0;
                bool charging = false, discharging = false;
                const bool battery_valid = gauge.GetBatteryLevel(battery_level, charging, discharging);

                const uint64_t now_us = static_cast<uint64_t>(esp_timer_get_time());
                if (now_us - prev_us < 3000000) continue;
                if (last_loop_end_us != 0) {
                    const uint64_t gap_us = now_us - last_loop_end_us;
                    // Expected ~3000ms; significantly larger means sys_mon(pri=1) is starved of CPU for long periods
                    if (gap_us > 7500000) {
                        ESP_LOGW("SysMon",
                                 "@@@Sched | sys_mon actual interval %lu ms (expected ~3000ms)",
                                 static_cast<unsigned long>(gap_us / 1000));
                    }
                }
                const uint64_t dt_us = now_us - prev_us;
                int usage[kCoreCount] = {};
                int total_usage = 0;
                if (dt_us > 0) {
                    for (int c = 0; c < kCoreCount; ++c) {
                        const configRUN_TIME_COUNTER_TYPE now_idle =
                            ulTaskGetIdleRunTimeCounterForCore(c);
                        const configRUN_TIME_COUNTER_TYPE didle = now_idle - prev_idle[c];
                        uint64_t idle_pct = static_cast<uint64_t>(didle) * 100ULL / dt_us;
                        if (idle_pct > 100) {
                            idle_pct = 100;
                        }
                        usage[c] = 100 - static_cast<int>(idle_pct);
                        total_usage += usage[c];
                        prev_idle[c] = now_idle;
                    }
                }
                prev_us = now_us;
                const int avg_usage = (kCoreCount > 0) ? (total_usage / kCoreCount) : 0;
                const int core1_usage = (kCoreCount > 1) ? usage[1] : 0;

                constexpr const char* kMonitorTag = "SysMon";
                ESP_LOGI(kMonitorTag, "@@@CPU   | Core0: %3d%% | Core1: %3d%% | Avg: %3d%%",
                         usage[0], core1_usage, avg_usage);

                const unsigned free_kb =
                    static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) / 1024);
                const unsigned min_free_kb = static_cast<unsigned>(
                    heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) / 1024);
                const unsigned psram_free_kb =
                    static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024);
                const unsigned psram_min_kb = static_cast<unsigned>(
                    heap_caps_get_minimum_free_size(MALLOC_CAP_SPIRAM) / 1024);
                ESP_LOGI(kMonitorTag, "@@@PSRAM | Free: %6u KB | Min ever: %6u KB",
                         psram_free_kb, psram_min_kb);

                unsigned largest_kb = 0;
                unsigned dma_free_kb = 0;
                unsigned dma_min_kb = 0;
                unsigned dma_largest_kb = 0;
                {
                    // largest-free-block walks the heap under its critical
                    // section. Serialize that walk with the LCD waveform so
                    // monitoring cannot delay bounce-buffer refill interrupts.
                    EpdFlashGuard display_guard;
                    constexpr uint32_t internal_caps = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
                    constexpr uint32_t dma_caps = internal_caps | MALLOC_CAP_DMA;
                    largest_kb = heap_caps_get_largest_free_block(internal_caps) / 1024;
                    dma_free_kb = heap_caps_get_free_size(dma_caps) / 1024;
                    dma_min_kb = heap_caps_get_minimum_free_size(dma_caps) / 1024;
                    dma_largest_kb = heap_caps_get_largest_free_block(dma_caps) / 1024;
                }
                ESP_LOGI(kMonitorTag,
                         "@@@RAM   | Free: %6u KB | Min ever: %6u KB | Largest block: %6u KB | Safety margin: %u KB | Margin history: %s",
                         free_kb, min_free_kb, largest_kb,
                         static_cast<unsigned>(kFirmwareInternalFloorBytes / 1024),
                         min_free_kb >= kFirmwareInternalFloorBytes / 1024 ? "OK" : "was below threshold");
                ESP_LOGI(kMonitorTag,
                         "@@@DMA   | Free: %6u KB | Min ever: %6u KB | Largest block: %6u KB",
                         dma_free_kb, dma_min_kb, dma_largest_kb);

                if (battery_valid) {
                    uint16_t mv = 0;
                    if (gauge.GetVoltageMv(mv)) {
                        ESP_LOGI(kMonitorTag,
                                 "@@@Batt  | Level: %3d%% | Voltage: %5u mV | "
                                 "Charging: %s | Discharging: %s",
                                 battery_level, mv, charging ? "yes" : "no",
                                 discharging ? "yes" : "no");
                    } else {
                        ESP_LOGI(kMonitorTag,
                                 "@@@Batt  | Level: %3d%% | Voltage: read failed | "
                                 "Charging: %s | Discharging: %s",
                                 battery_level, charging ? "yes" : "no",
                                 discharging ? "yes" : "no");
                    }
                }

                last_loop_end_us = static_cast<uint64_t>(esp_timer_get_time());
            }
        },
        "sys_mon", 4096, nullptr, 1, nullptr);
}
