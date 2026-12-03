#if defined(BOARD_K10)
#include "k10_hal.h"
#include <Wire.h>
#include <time.h>
#include <esp_sleep.h>
#include "esp32-hal-rmt.h"
#include <driver/i2s.h>

K10Device M5;

// ---- I/O expander (TCA9555 register set) ----------------------------------
static const uint8_t IOX_ADDR = 0x20;
static const uint8_t IOX_IN0 = 0x00, IOX_OUT0 = 0x02, IOX_OUT1 = 0x03, IOX_CFG0 = 0x06, IOX_CFG1 = 0x07;
static const uint8_t IOX_BLK  = 0x01;   // P0.0 backlight
static const uint8_t IOX_KEYB = 0x04;   // P0.2 button B
static const uint8_t IOX_KEYA = 0x10;   // P1.4 button A
static const uint8_t IOX_AMP  = 0x80;   // P1.7 amp gain (DFRobot holds it low)
static uint8_t _out0 = 0;

static void ioxWrite(uint8_t reg, uint8_t v) {
  Wire.beginTransmission(IOX_ADDR);
  Wire.write(reg); Wire.write(v);
  Wire.endTransmission();
}
static bool ioxRead(uint8_t reg, uint8_t* buf, uint8_t n) {
  Wire.beginTransmission(IOX_ADDR);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(IOX_ADDR, n) != n) return false;
  for (uint8_t i = 0; i < n; i++) buf[i] = Wire.read();
  return true;
}

static void backlight(bool on) {
  uint8_t v = on ? (_out0 | IOX_BLK) : (_out0 & ~IOX_BLK);
  if (v == _out0) return;
  _out0 = v;
  ioxWrite(IOX_OUT0, _out0);
}

static void ioxInit() {
  uint8_t b[2];
  // Preserve whatever the other output bits (camera reset etc.) hold;
  // only claim the backlight as output and the two keys as inputs.
  if (ioxRead(IOX_OUT0, b, 1)) _out0 = b[0];
  _out0 &= ~IOX_BLK;                       // dark until the first frame
  ioxWrite(IOX_OUT0, _out0);
  if (ioxRead(IOX_OUT1, b, 1)) ioxWrite(IOX_OUT1, b[0] & ~IOX_AMP);
  if (ioxRead(IOX_CFG0, b, 2)) {
    ioxWrite(IOX_CFG0, (b[0] & ~IOX_BLK) | IOX_KEYB);
    ioxWrite(IOX_CFG1, (b[1] & ~IOX_AMP) | IOX_KEYA);
  }
}

// ---- Buttons ----------------------------------------------------------------
void K10Button::setState(bool pressed) {
  _prev = _now;
  _now = pressed;
  if (_now && !_prev) _since = millis();
}

// ---- Accelerometer (SC7A20H) ------------------------------------------------
static const uint8_t IMU_ADDR = 0x19;

static void imuWrite(uint8_t reg, uint8_t v) {
  Wire.beginTransmission(IMU_ADDR);
  Wire.write(reg); Wire.write(v);
  Wire.endTransmission();
}

void K10Imu::Init() {
  imuWrite(0x20, 0x57);   // CTRL1: 100 Hz, normal mode, X/Y/Z enabled
  imuWrite(0x23, 0x88);   // CTRL4: block data update, high-res, ±2 g
}

void K10Imu::getAccelData(float* ax, float* ay, float* az) {
  static float lx = 0, ly = 0, lz = 1;
  uint8_t b[6];
  Wire.beginTransmission(IMU_ADDR);
  Wire.write(0x28 | 0x80);   // OUT_X_L, auto-increment
  if (Wire.endTransmission(false) == 0 && Wire.requestFrom(IMU_ADDR, (uint8_t)6) == 6) {
    for (int i = 0; i < 6; i++) b[i] = Wire.read();
    // 12-bit left-justified, 1 mg/LSB at ±2 g high-res
    float x = ((int16_t)(b[1] << 8 | b[0]) >> 4) / 1000.0f;
    float y = ((int16_t)(b[3] << 8 | b[2]) >> 4) / 1000.0f;
    // Chip Z points into the board; flip so screen-up reads +1 g.
    float z = -((int16_t)(b[5] << 8 | b[4]) >> 4) / 1000.0f;
    lx = x; ly = y; lz = z;
  }
  *ax = lx; *ay = ly; *az = lz;
}

// ---- Power / backlight ------------------------------------------------------
void K10Power::ScreenBreath(uint8_t level) { backlight(level > 10); }
void K10Power::SetLDO2(bool on) { backlight(on); }
void K10Power::PowerOff() {
  backlight(false);
  halLed(false);
  esp_deep_sleep_start();   // RST button wakes it
}

// ---- Software RTC -----------------------------------------------------------
// Local wall-clock seconds at the moment of the last sync, plus millis().
static struct tm _rtcTm = {};
static time_t    _rtcBase = 0;
static uint32_t  _rtcSetMs = 0;

static void rtcCommit() {
  struct tm t = _rtcTm;
  _rtcBase = mktime(&t);   // TZ is UTC on the device, so this is timegm()
  _rtcSetMs = millis();
}
static void rtcNow(struct tm* out) {
  time_t now = _rtcBase + (millis() - _rtcSetMs) / 1000;
  gmtime_r(&now, out);
}

void K10Rtc::SetTime(const RTC_TimeTypeDef* t) {
  rtcNow(&_rtcTm);
  _rtcTm.tm_hour = t->Hours; _rtcTm.tm_min = t->Minutes; _rtcTm.tm_sec = t->Seconds;
  rtcCommit();
}
void K10Rtc::SetData(const RTC_DateTypeDef* d) {
  rtcNow(&_rtcTm);
  _rtcTm.tm_year = d->Year - 1900; _rtcTm.tm_mon = d->Month - 1; _rtcTm.tm_mday = d->Date;
  rtcCommit();
}
void K10Rtc::GetTime(RTC_TimeTypeDef* t) {
  struct tm n; rtcNow(&n);
  t->Hours = n.tm_hour; t->Minutes = n.tm_min; t->Seconds = n.tm_sec;
}
void K10Rtc::GetData(RTC_DateTypeDef* d) {
  struct tm n; rtcNow(&n);
  d->WeekDay = n.tm_wday; d->Month = n.tm_mon + 1; d->Date = n.tm_mday; d->Year = n.tm_year + 1900;
}

// ---- Device -----------------------------------------------------------------
void K10Device::begin() {
  Serial.begin(115200);
  // Speaker: the NS4168 amp hisses when its I2S lines float, so park
  // BCLK / LRCK / DOUT low until halBeep() hands them to the I2S driver.
  for (int pin : { 0, 38, 45 }) { pinMode(pin, OUTPUT); digitalWrite(pin, LOW); }
  Wire.begin(47, 48, 400000);
  ioxInit();
  Lcd.init();
  Lcd.setRotation(2);   // portrait, USB-C up, A over B on the right
  Lcd.fillScreen(BLACK);
  backlight(true);
}

void K10Device::update() {
  uint8_t in[2];
  if (!ioxRead(IOX_IN0, in, 2)) return;
  BtnA.setState(!(in[1] & IOX_KEYA));
  BtnB.setState(!(in[0] & IOX_KEYB));
}

// ---- Display ----------------------------------------------------------------
static const int SCALE = 2;

void halPushSprite(TFT_eSprite& s, uint16_t marginColor) {
  const int sw = s.width(), sh = s.height();
  const int dw = sw * SCALE, dh = sh * SCALE;
  const int x0 = (M5.Lcd.width() - dw) / 2;
  const int y0 = (M5.Lcd.height() - dh) / 2;

  static int32_t lastMargin = -1;
  if (lastMargin != marginColor) {
    lastMargin = marginColor;
    M5.Lcd.fillRect(0, 0, x0, M5.Lcd.height(), marginColor);
    M5.Lcd.fillRect(x0 + dw, 0, M5.Lcd.width() - x0 - dw, M5.Lcd.height(), marginColor);
  }

  // Sprite pixels are stored in wire byte order, so they can be pushed
  // as-is (same as pushSprite does with swapBytes off).
  const uint16_t* src = (const uint16_t*)s.getPointer();
  static uint16_t line[HAL_UI_W * SCALE];
  bool swap = M5.Lcd.getSwapBytes();
  M5.Lcd.setSwapBytes(false);
  M5.Lcd.startWrite();
  M5.Lcd.setAddrWindow(x0, y0, dw, dh);
  for (int y = 0; y < sh; y++) {
    const uint16_t* row = src + y * sw;
    for (int x = 0; x < sw; x++) line[x * 2] = line[x * 2 + 1] = row[x];
    for (int r = 0; r < SCALE; r++) M5.Lcd.pushPixels(line, dw);
  }
  M5.Lcd.endWrite();
  M5.Lcd.setSwapBytes(swap);
}

// ---- Speaker (NS4168 on I2S0: BCLK 0, LRCK 38, DOUT 45) ---------------------
static const int SPK_RATE = 16000;
static const int16_t SPK_AMP = 4000;   // of 32767; the 2 W speaker is loud
static bool _i2sReady = false;

static bool spkInit() {
  i2s_config_t cfg = {};
  cfg.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX);
  cfg.sample_rate = SPK_RATE;
  cfg.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
  cfg.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
  cfg.communication_format = I2S_COMM_FORMAT_STAND_I2S;
  cfg.dma_buf_count = 8;
  cfg.dma_buf_len = 256;
  cfg.tx_desc_auto_clear = true;   // idle = zeros = silence, no hiss
  if (i2s_driver_install(I2S_NUM_0, &cfg, 0, nullptr) != ESP_OK) return false;
  i2s_pin_config_t pins = {};
  pins.mck_io_num = I2S_PIN_NO_CHANGE;
  pins.bck_io_num = 0;
  pins.ws_io_num = 38;
  pins.data_out_num = 45;
  pins.data_in_num = I2S_PIN_NO_CHANGE;
  if (i2s_set_pin(I2S_NUM_0, &pins) != ESP_OK) { i2s_driver_uninstall(I2S_NUM_0); return false; }
  return true;
}

void halBeep(uint16_t freq, uint16_t durMs) {
  if (!_i2sReady && !(_i2sReady = spkInit())) return;
  const int total = SPK_RATE * durMs / 1000;
  const int ramp = SPK_RATE / 500;   // 2 ms fade in/out, avoids clicks
  const float step = 2.0f * PI * freq / SPK_RATE;
  static int16_t buf[128 * 2];
  for (int i = 0; i < total; ) {
    int n = min(128, total - i);
    for (int k = 0; k < n; k++, i++) {
      float env = min(1.0f, min(i, total - i) / (float)ramp);
      int16_t v = (int16_t)(SPK_AMP * env * sinf(step * i));
      buf[k * 2] = buf[k * 2 + 1] = v;
    }
    size_t written;
    i2s_write(I2S_NUM_0, buf, n * 4, &written, portMAX_DELAY);
  }
}

// ---- RGB LEDs (3× WS2812 on GPIO46) ----------------------------------------
static const int RGB_PIN = 46, RGB_N = 3;
static rmt_obj_t* _rmt = nullptr;
static int8_t _ledState = -1;

static void rgbShow(uint8_t r, uint8_t g, uint8_t b) {
  if (!_rmt) return;
  static rmt_data_t d[RGB_N * 24];
  const uint8_t grb[3] = { g, r, b };
  int i = 0;
  for (int px = 0; px < RGB_N; px++)
    for (int c = 0; c < 3; c++)
      for (int bit = 7; bit >= 0; bit--, i++) {
        bool one = grb[c] & (1 << bit);
        d[i].level0 = 1; d[i].duration0 = one ? 8 : 4;   // 100 ns ticks
        d[i].level1 = 0; d[i].duration1 = one ? 4 : 8;
      }
  rmtWriteBlocking(_rmt, d, RGB_N * 24);
}

void halLedInit() {
  _rmt = rmtInit(RGB_PIN, RMT_TX_MODE, RMT_MEM_64);
  if (_rmt) rmtSetTick(_rmt, 100);
  _ledState = -1;
  halLed(false);
}

void halLed(bool on) {
  if (_ledState == (int8_t)on) return;   // RMT write only on change
  _ledState = on;
  rgbShow(on ? 40 : 0, 0, 0);
}
#endif
