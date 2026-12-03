#pragma once
// DFRobot UniHiker K10 (ESP32-S3) hardware layer.
//
// Exposes an `M5` object with the subset of the M5StickC API the firmware
// uses, so main.cpp and friends run unchanged. Hardware map:
//   LCD    ILI9341 240×320 SPI (MOSI 21, SCK 12, CS 14, DC 13) — TFT_eSPI,
//          pins set via build_flags in platformio.ini
//   I2C    SDA 47, SCL 48
//   IOX    TCA9555-compatible expander @0x20:
//            P0.0 LCD backlight (out, active-high)
//            P0.2 button B      (in, active-low)
//            P1.4 button A      (in, active-low)
//   IMU    SC7A20H accelerometer @0x19 (LIS2DH12 register-compatible)
//   RGB    3× WS2812 on GPIO46
// No battery gauge, no hardware RTC, no power button: those are stubbed
// (time is kept in software from the bridge's time sync).
#include <Arduino.h>
#include <TFT_eSPI.h>

// UI sprite is 120×160, shown at 2× to fill the 240×320 panel.
#define HAL_UI_W 120

// M5StickC color names used by the UI.
#define BLACK 0x0000
#define WHITE 0xFFFF
#define RED   0xF800
#define GREEN 0x07E0
#define BLUE  0x001F

typedef struct { uint8_t Hours, Minutes, Seconds; } RTC_TimeTypeDef;
typedef struct { uint8_t WeekDay, Month, Date; uint16_t Year; } RTC_DateTypeDef;

class K10Button {
 public:
  bool isPressed() const { return _now; }
  bool wasPressed() const { return _now && !_prev; }
  bool wasReleased() const { return !_now && _prev; }
  bool pressedFor(uint32_t ms) const { return _now && millis() - _since >= ms; }
  void setState(bool pressed);
 private:
  bool _now = false, _prev = false;
  uint32_t _since = 0;
};

class K10Imu {
 public:
  void Init();
  // Acceleration in g, axes matched to the M5StickC convention:
  // screen-up flat on a desk reads az ≈ +1.
  void getAccelData(float* ax, float* ay, float* az);
};

// AXP192 stand-in. The backlight is a plain on/off line on the expander,
// so brightness levels collapse to on/off.
class K10Power {
 public:
  void ScreenBreath(uint8_t level);
  void SetLDO2(bool on);
  float GetBatVoltage() { return 0; }
  float GetBatCurrent() { return 0; }
  float GetVBusVoltage() { return 5.0f; }   // K10 lives on USB power
  float GetTempInAXP192() { return temperatureRead(); }
  uint8_t GetBtnPress() { return 0; }
  void PowerOff();
};

// Software RTC, seeded by the bridge's {"time":[...]} sync.
class K10Rtc {
 public:
  void SetTime(const RTC_TimeTypeDef* t);
  void SetData(const RTC_DateTypeDef* d);
  void GetTime(RTC_TimeTypeDef* t);
  void GetData(RTC_DateTypeDef* d);
};

class K10Device {
 public:
  void begin();
  void update();   // polls the buttons; call once per loop
  TFT_eSPI  Lcd;
  K10Imu    Imu;
  K10Power  Axp;
  K10Rtc    Rtc;
  K10Button BtnA, BtnB;
};

extern K10Device M5;

// Push the UI sprite to the 240×320 panel at 2× scale, centered,
// filling any side margins with marginColor.
void halPushSprite(TFT_eSprite& s, uint16_t marginColor);

// Short sine tone on the onboard speaker (NS4168 I2S amp). Blocks only
// while the tone doesn't fit in the DMA buffers (~130 ms).
void halBeep(uint16_t freq, uint16_t durMs);

// Status LED: the three onboard RGB pixels, red when on.
void halLedInit();
void halLed(bool on);
