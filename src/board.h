#pragma once
#include <cstdint>

#include "gesture.h"

// 2.8" ESP32-32E CYD-style board (LCDWiki E32R28T, USB-C) pins and app constants. The TFT pins live in platformio.ini (TFT_eSPI flags).

// Touch: XPT2046 on its own VSPI bus.
constexpr int PIN_TOUCH_CLK = 25;  // also DAC channel 1 - never enable that DAC channel
constexpr int PIN_TOUCH_MOSI = 32;
constexpr int PIN_TOUCH_MISO = 39;
constexpr int PIN_TOUCH_CS = 33;
constexpr int PIN_TOUCH_IRQ = 36;

constexpr int PIN_BL = 21;       // TFT backlight (LEDC PWM)
constexpr int PIN_SPEAKER = 26;  // DAC channel 2, through the board's amp to the speaker connector
constexpr int PIN_AMP_EN = 4;    // speaker amp enable: LOW = on, HIGH = off (ESP32-32E board)
constexpr int PIN_LED_R = 22;    // rear RGB LED, active LOW (GPIO 4 on the older ESP32-2432S028R)
constexpr int PIN_LED_G = 16;
constexpr int PIN_LED_B = 17;
constexpr int PIN_LDR = 34;      // battery ADC on this board, not a light sensor (unused)

// microSD slot: standard VSPI pins. Touch uses the VSPI bus too, so the SD card only gets it during
// an export (src/sd_export.cpp).
constexpr int PIN_SD_SCK = 18;
constexpr int PIN_SD_MISO = 19;
constexpr int PIN_SD_MOSI = 23;
constexpr int PIN_SD_CS = 5;
constexpr uint32_t SD_FREQ = 4000000;  // 4 MHz: safe for any card
constexpr uint32_t EXPORT_MSG_MS = 2500;  // how long the export result message stays up

constexpr uint32_t SAMPLE_RATE = 22050;  // audio engine rate (fallback 16000)

// Splash, idle and backlight.
constexpr uint32_t SPLASH_MS = 2000;       // logo splash at boot
constexpr uint32_t IDLE_MS = 120000;       // stopped with no touch this long -> idle screen
constexpr uint32_t IDLE_FRAME_MS = 33;     // bouncing logo frame time (~30 fps)
constexpr uint8_t BACKLIGHT_FULL = 255;
constexpr uint8_t BACKLIGHT_DIM = 40;      // idle brightness

// Raw XPT2046 range measured on the board, library default rotation.
constexpr TouchCal TOUCH_CAL = {139, 3744, 291, 3891, false, false, false};
