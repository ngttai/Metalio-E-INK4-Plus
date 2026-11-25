#ifndef _BOARD_CONFIG_H_
#define _BOARD_CONFIG_H_

#include <driver/gpio.h>

/* ED047TC2_1216: native 1216x684; logical portrait 684x1216 */
#define DISPLAY_WIDTH  684
#define DISPLAY_HEIGHT 1216
/* Normal UI is inset; wallpaper, standby and shutdown screens use the full panel area. */
#define DISPLAY_CONTENT_LEFT_INSET  2
#define DISPLAY_CONTENT_RIGHT_INSET  2
#define DISPLAY_CONTENT_TOP_INSET    2
#define DISPLAY_CONTENT_BOTTOM_INSET 2
#define DISPLAY_WHITE_BORDER_PIXELS  0
#define DISPLAY_CONTENT_W \
    (DISPLAY_WIDTH - DISPLAY_CONTENT_LEFT_INSET - DISPLAY_CONTENT_RIGHT_INSET)
#define DISPLAY_CONTENT_H \
    (DISPLAY_HEIGHT - DISPLAY_CONTENT_TOP_INSET - DISPLAY_CONTENT_BOTTOM_INSET)
/* Logical touch point fine-tune (applied after inset); negative Y = move up. Finger-pad touch points often land about one knuckle below the visual center */
#define DISPLAY_TOUCH_OFFSET_X  0
#define DISPLAY_TOUCH_OFFSET_Y  0
#define EPD_VCOM_MV    1200
#define EPD_VCOM_MIN_MV 1000 // Lower bound of absolute panel calibration voltage, mV
#define EPD_VCOM_MAX_MV 3000 // Upper bound of absolute panel calibration voltage, mV

/* Parallel data / control (schematic V1.2) */
// #define EPD_PIN_D0     GPIO_NUM_8
// #define EPD_PIN_D1     GPIO_NUM_9
// #define EPD_PIN_D2     GPIO_NUM_10
// #define EPD_PIN_D3     GPIO_NUM_11
// #define EPD_PIN_D4     GPIO_NUM_12
// #define EPD_PIN_D5     GPIO_NUM_13
// #define EPD_PIN_D6     GPIO_NUM_14
// #define EPD_PIN_D7     GPIO_NUM_15
// #define EPD_PIN_XCL    GPIO_NUM_16
// #define EPD_PIN_XLE    GPIO_NUM_17
// #define EPD_PIN_XOE    GPIO_NUM_18
// #define EPD_PIN_XSTL   GPIO_NUM_19
// #define EPD_PIN_SPV    GPIO_NUM_35
// #define EPD_PIN_MODE   GPIO_NUM_36
// #define EPD_PIN_BORDER GPIO_NUM_37
// #define EPD_PIN_CKV    GPIO_NUM_40



/* Parallel data / control (schematic V1.2) */
#define EPD_PIN_D0     GPIO_NUM_8
#define EPD_PIN_D1     GPIO_NUM_9
#define EPD_PIN_D2     GPIO_NUM_10
#define EPD_PIN_D3     GPIO_NUM_11
#define EPD_PIN_D4     GPIO_NUM_12
#define EPD_PIN_D5     GPIO_NUM_13
#define EPD_PIN_D6     GPIO_NUM_14
#define EPD_PIN_D7     GPIO_NUM_15
#define EPD_PIN_XCL    GPIO_NUM_16
#define EPD_PIN_XLE    GPIO_NUM_17
#define EPD_PIN_XOE    GPIO_NUM_18
// #define EPD_PIN_XSTL   GPIO_NUM_19
#define EPD_PIN_XSTL   GPIO_NUM_4 //1.3/1.4 hardware revision
// #define EPD_PIN_MODE   GPIO_NUM_36 // 1.2 hardware revision
#define EPD_PIN_MODE   GPIO_NUM_19 //1.4 hardware revision
#define EPD_PIN_CKV    GPIO_NUM_40
#define EPD_PIN_SPV    GPIO_NUM_35
#define EPD_PIN_BORDER GPIO_NUM_37

/* TPS65185 <-> TCA9555: numbering = datasheet P0x/P1x (P10=P1 bit0 -> code pin number 8) */
#define EPD_TPS_IO_VCOM_CTRL 0  // P00
#define EPD_TPS_IO_PWRUP     1  // P01
#define EPD_TPS_IO_WAKEUP    2  // P02
#define EPD_TPS_IO_PWR_GOOD  7  // P07
#define EPD_TPS_IO_INT       15 // Port1 only; P17 is now the power key input
#define EPD_IO_MOTOR         3  // P03 vibration motor, active high
#define EPD_IO_PA_EN         4  // P04 PA enable (NS4150 CTRL), active high
#define EPD_IO_CAM_SCR_EN    5  // P05 camera/display power, active high
#define CAM_SCCB_ADDR       0x3C
#define CAM_PIN_D0          GPIO_NUM_46
#define CAM_PIN_PCLK        GPIO_NUM_54
#define CAM_PIN_MCLK        GPIO_NUM_55
#define CAM_PIN_VSYNC       GPIO_NUM_56
#define CAM_PIN_HREF        GPIO_NUM_57
#define CAM_MCLK_HZ         20000000
#define VIBRATION_MOTOR_PULSE_MS 50 // Short vibration pulse width ms
#define POWER_DISCHARGE_MOTOR_PULSE_MS 3000 // Discharge time ms the motor stays high after shared power is cut
#define POWER_RAIL_SETTLE_MS 80 // Settle wait ms after peripheral power-up, before restoring the next rail or the display bus

#define I2C_SDA_PIN          GPIO_NUM_0
#define I2C_SCL_PIN          GPIO_NUM_1
#define IO_EXPANDER_INT_GPIO GPIO_NUM_2
/* Same I2C1: BQ27220@0x55, CX25601N@0x6B, PCF8563@0x51, SC7A20H@0x19/0x18 */
/* 1.4: PCF8563 INT -> TCA P16 (active low); no longer goes through a MOSFET into an ESP GPIO */
#define EPD_IO_RTC_INT 14 // P16 RTC interrupt input
#define RTC_INT_GPIO   GPIO_NUM_NC
#define PCF8563_I2C_ADDR 0x51
/* SC7A20H INT1 is wired-AND with TCA INT to GPIO2 via TLR2; driver configures it open-drain active-low */
#define SC7A20H_I2C_ADDR_DEFAULT 0x19
#define SC7A20H_I2C_ADDR_ALT     0x18

/* FT6336U: I2C on the same bus as TPS/TCA; INT=GPIO5; RST=IO_P12=P12 (do not use ESP GPIO12=EPD D4) */
#define TOUCH_I2C_ADDR 0x38
#define TOUCH_INT_PIN  GPIO_NUM_5
#define EPD_IO_TP_RST  10 // P12 touch/4G shared RST (must be high for 4G to work), active high (low = powered off)
// GC2145 DVP_RST is also on P12: at runtime only do a sensor software reset, never pull the shared pin low.
#define EPD_IO_CAM_RST EPD_IO_TP_RST
#define EPD_IO_BT_PA_PWR 12 // P14 4G+Bluetooth+PA shared power, active high
#define ANA_SW_GPIO      GPIO_NUM_36 // 1.4: analog switch (formerly TCA P16)

/* Cover virtual keys: FT reports Y≈1600 (off-screen); measured X home=100 / back·page up=200 / page down=300 */
#define TOUCH_VK_Y       1600
#define TOUCH_VK_TOL     30 // Hit tolerance
#define TOUCH_VK_HOME_X  100
#define TOUCH_VK_PREV_X  200 // Back / page up
#define TOUCH_VK_NEXT_X  300 // Page down
#define TOUCH_VK_LONG_MS 500 // Long-press threshold (same as 397 BOOT long press)

/* Keys: polarity determined by idle sampling; IO_P1x = datasheet P1x */
#define BOOT_BUTTON_GPIO  GPIO_NUM_61
#define EPD_IO_POWER      15 // P17 power key
#define EPD_IO_VOL_UP     8  // P10 volume+
#define EPD_IO_VOL_DOWN   9  // P11 volume-
#define EPD_IO_PWR_PULSE  11 // P13 power-off pulse, default low
#define POWER_LONG_PRESS_MS     3000 // Power key long press triggers the power-off pulse
#define PWR_PULSE_INTERVAL_MS   100  // Duration of each high and low phase
#define PWR_PULSE_COUNT         15   // Number of high/low pulses

/* Front light YX6016N EN/PWM: GPIO6=cold, GPIO7=warm */
#define FL_COOL_PIN GPIO_NUM_6
#define FL_WARM_PIN GPIO_NUM_7

/*
 * SDMMC Slot0 IOMUX = schematic U5 dedicated SDIO (package pin != GPIO number):
 *   SDIO_CLK  pin32 -> GPIO24
 *   SDIO_CMD  pin33 -> GPIO25
 *   SDIO_DATA0 pin27 -> GPIO20
 *   SDIO_DATA1 pin28 -> GPIO21
 *   SDIO_DATA2 pin29 -> GPIO22
 *   SDIO_DATA3 pin31 -> GPIO23
 */
#define SDMMC_CLK_PIN GPIO_NUM_24
#define SDMMC_CMD_PIN GPIO_NUM_25
#define SDMMC_D0_PIN  GPIO_NUM_20
#define SDMMC_D1_PIN  GPIO_NUM_21
#define SDMMC_D2_PIN  GPIO_NUM_22
#define SDMMC_D3_PIN  GPIO_NUM_23

/*
 * Bluetooth audio chip, type G (schematic V1.2)
 * I2S: ESP Slave <- external chip clock; UART: AT control mode
 * PA_EN: TCA IO_P4, 1=on 0=off (NS4150B CTRL)
 */
#define AUDIO_INPUT_SAMPLE_RATE  16000
#define AUDIO_OUTPUT_SAMPLE_RATE 16000
#define AUDIO_I2S_BCLK GPIO_NUM_42 // I2S_BCK
#define AUDIO_I2S_WS   GPIO_NUM_43 // I2S_WS
#define AUDIO_I2S_DOUT GPIO_NUM_44 // I2S_DO (MCU -> speaker)
#define AUDIO_I2S_DIN  GPIO_NUM_45 // I2S_DI (mic -> MCU)
/* 38/39 connect to the Bluetooth chip UART; swap if there is no BT RX echo (current: 39=TX, 38=RX) */
#define BT_AUDIO_TX_PIN GPIO_NUM_39 // MCU TX -> Bluetooth chip
#define BT_AUDIO_RX_PIN GPIO_NUM_38 // MCU RX <- Bluetooth chip


#define NT26_TX_PIN GPIO_NUM_58
#define NT26_RX_PIN GPIO_NUM_59
#define NT26_MRDY_PIN GPIO_NUM_60
#define NT26_SRDY_PIN GPIO_NUM_3

#endif /* _BOARD_CONFIG_H_ */
