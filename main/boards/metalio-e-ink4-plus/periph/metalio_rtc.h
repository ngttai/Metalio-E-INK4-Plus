/**
 * @brief S31 RTC: PCF8563 + TCA P16 (RTC_INT, active low)
 */
#pragma once

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialize PCF8563 (I2C1); RTC_INT goes to TCA P16
 * @note 1.4: INT active low goes directly to P16 (no longer via MOSFET→ESP GPIO)
 */
void MetalioRtc_Init(void);

/** @brief Whether PCF8563 is ready */
bool MetalioRtc_Ok(void);

/**
 * @brief Whether there is an unconsumed RTC INT (sampled on P16 low→high edge)
 */
bool MetalioRtc_IrqPending(void);

/**
 * @brief Consume the edge flag and try to clear chip AF/TF
 * @return Whether it was pending before the call
 */
bool MetalioRtc_ConsumeIrq(void);

/** @brief 1=P16 low (possibly uncleared INT); 0=idle */
int MetalioRtc_GpioLevel(void);

#ifdef __cplusplus
}
#endif
