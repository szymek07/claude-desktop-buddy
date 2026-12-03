#pragma once

// Board selection. The firmware is written against the M5StickC API
// (M5.Lcd / M5.Imu / M5.Axp / M5.Rtc / M5.BtnA / M5.BtnB). Other boards
// provide a compatible `M5` object from their own HAL.
#if defined(BOARD_K10)
#include "k10_hal.h"
#else
#include <M5StickC.h>

// UI sprite width; height is 160 on every board.
#define HAL_UI_W 80

// Push the 80×160 UI sprite to the panel. 1:1 on the M5StickC.
inline void halPushSprite(TFT_eSprite& s, uint16_t /*marginColor*/) { s.pushSprite(0, 0); }

// Red status LED on GPIO10, active-low.
inline void halLedInit() { pinMode(10, OUTPUT); digitalWrite(10, HIGH); }
inline void halLed(bool on) { digitalWrite(10, on ? LOW : HIGH); }
#endif
