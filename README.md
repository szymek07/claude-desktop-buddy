# claude-desktop-buddy

Claude for macOS and Windows can connect Claude Cowork and Claude Code to
maker devices over BLE, so developers and makers can build hardware that
displays permission prompts, recent messages, and other interactions. We've
been impressed by the creativity of the maker community around Claude -
providing a lightweight, opt-in API is our way of making it easier to build
fun little hardware devices that integrate with Claude.

> **Building your own device?** You don't need any of the code here. See
> **[REFERENCE.md](REFERENCE.md)** for the wire protocol: Nordic UART
> Service UUIDs, JSON schemas, and the folder push transport.

As an example, we built a desk pet on ESP32 that lives off permission
approvals and interaction with Claude. It sleeps when nothing's happening,
wakes when sessions start, gets visibly impatient when an approval prompt is
waiting, and lets you approve or deny right from the device.

<p align="center">
  <img src="docs/device.jpg" alt="M5StickC running the buddy firmware" width="500">
</p>

> **This fork ports the firmware to the original M5StickC (non-Plus) and
> to the DFRobot UniHiker K10.** See [M5StickC port](#m5stickc-port) and
> [UniHiker K10 port](#unihiker-k10-port) below for what changed.

## Hardware

The firmware in this fork builds for two boards, each with its own
PlatformIO environment:

| Board | Environment | Notes |
|---|---|---|
| **M5StickC** (original, non-Plus) | `m5stickc` | `m5stack/M5StickC` library, 80×160 px |
| **DFRobot UniHiker K10** | `unihiker-k10` | ESP32-S3, 240×320 px, see [below](#unihiker-k10-port) |

The upstream project targets the M5StickC Plus (135×240 px). If you have
the Plus, use the
[original repo](https://github.com/anthropics/claude-desktop-buddy) instead.

## Flashing

Install
[PlatformIO Core](https://docs.platformio.org/en/latest/core/installation/)
(on macOS: `brew install platformio`). Always pass `-e` with your board's
environment — without it PlatformIO builds and uploads **every**
environment in `platformio.ini`.

### M5StickC

```bash
pio run -e m5stickc -t upload
```

If you're starting from a previously-flashed device, wipe it first:

```bash
pio run -e m5stickc -t erase && pio run -e m5stickc -t upload
```

### UniHiker K10

1. Clone this repo and check out the K10 branch:

   ```bash
   git clone https://github.com/szymek07/claude-desktop-buddy.git
   cd claude-desktop-buddy
   git switch unihiker-k10
   ```

2. Connect the K10 with a USB-C **data** cable. It shows up as a
   USB serial port: `/dev/cu.usbmodem*` on macOS, `/dev/ttyACM*` on Linux,
   a `COM` port on Windows. Check with `pio device list`.

3. First time only — wipe the factory firmware:

   ```bash
   pio run -e unihiker-k10 -t erase
   ```

4. Build and upload (the first build downloads the ESP32-S3 toolchain and
   takes a few minutes):

   ```bash
   pio run -e unihiker-k10 -t upload
   ```

   With several serial devices connected, name the port explicitly:
   `--upload-port /dev/cu.usbmodem1101`.

5. The board reboots, shows **Hello!** and then an ASCII pet. Continue
   with [Pairing](#pairing).

If the upload fails with `Failed to connect to ESP32-S3: No serial data
received` (e.g. the running firmware is crash-looping), put the board in
download mode: unplug USB-C, **hold the BOOT button**,
plug the cable back in, release BOOT, and upload again. Afterwards press
**RST** (without BOOT) to start the new firmware.

To watch the serial log: `pio device monitor -e unihiker-k10`. Note that
opening the port resets the K10; the desktop app reconnects on its own.

Once running, you can also wipe everything from the device itself: **hold A
→ settings → reset → factory reset → tap twice**.

## Pairing

To pair your device with Claude, first enable developer mode (**Help →
Troubleshooting → Enable Developer Mode**). Then, open the Hardware Buddy
window in **Developer → Open Hardware Buddy…**, click **Connect**, and pick
your device from the list. macOS will prompt for Bluetooth permission on
first connect; grant it.

<p align="center">
  <img src="docs/menu.png" alt="Developer → Open Hardware Buddy… menu item" width="420">
  <img src="docs/hardware-buddy-window.png" alt="Hardware Buddy window with Connect button and folder drop target" width="420">
</p>

Once paired, the bridge auto-reconnects whenever both sides are awake.

If discovery isn't finding the stick:

- Make sure it's awake (any button press)
- Check the stick's settings menu → bluetooth is on

## Controls

On the K10, **A** is the upper and **B** the lower button on the right
edge (USB-C up); there is no power button.

|                         | Normal               | Pet         | Info        | Approval    |
| ----------------------- | -------------------- | ----------- | ----------- | ----------- |
| **A** (front)           | next screen          | next screen | next screen | **approve** |
| **B** (right)           | scroll transcript    | next page   | next page   | **deny**    |
| **Hold A**              | menu                 | menu        | menu        | menu        |
| **Power** (left, short) | toggle screen off    |             |             |             |
| **Power** (left, ~6s)   | hard power off       |             |             |             |
| **Shake**               | dizzy                |             |             | —           |
| **Face-down**           | nap (energy refills) |             |             |             |

The screen auto-powers-off after 30s of no interaction (kept on while an
approval prompt is up). Any button press wakes it.

## ASCII pets

Eighteen pets, each with seven animations (sleep, idle, busy, attention,
celebrate, dizzy, heart). Menu → "next pet" cycles them with a counter.
Choice persists to NVS.

## M5StickC port

This fork adapts the original M5StickC **Plus** firmware to run on the
original **M5StickC** (80×160 px screen, `m5stack/M5StickC` library).

### What changed

| Area | Original (Plus) | This fork (M5StickC) |
|---|---|---|
| Library | `m5stack/M5StickCPlus` | `m5stack/M5StickC` |
| Screen | 135 × 240 px | 80 × 160 px |
| ASCII pet center | x = 67 | x = 40 |
| GIF home area | 140 px tall | 90 px tall |
| GIF peek top | y = 70 | y = 46 |
| Menus | 118 px wide, 14 px rows | 72 px wide, 10 px rows |
| Approval panel | 78 px tall | 52 px tall |
| HUD wrap width | 21 chars | 11 chars |
| Clock portrait | HH:MM at size 4 | HH:MM at size 2 |
| Clock landscape | 240 × 135 | 160 × 80 |
| Buzzer | `M5.Beep` (built-in) | No buzzer — silent |
| RTC date API | `GetDate` / `SetDate` | `GetData` / `SetData` |

### Hardware differences to be aware of

- **No buzzer**: The M5StickC has no built-in speaker. All `beep()` calls
  are no-ops. The sound setting is retained in NVS but has no effect.
- **Smaller screen**: The 80 px width is tight. Info and pet pages are
  legible but some long status strings may be clipped at the right edge.
- **GIF characters**: GIFs designed for the Plus (96 px wide, up to ~140 px
  tall) will be scaled and cropped to fit the 80×160 display. Consider
  making narrower art (≤ 60 px wide) for best results on this screen.

## UniHiker K10 port

The `unihiker-k10` environment runs the same firmware on the
[DFRobot UniHiker K10](https://www.dfrobot.com/product-2904.html)
(ESP32-S3, 16 MB flash, 8 MB PSRAM, 2.8" 240×320 ILI9341).

`src/hw.h` picks the board. On the K10 it includes `src/k10_hal.h`, which
provides an `M5` object with the subset of the M5StickC API the firmware
uses, so `main.cpp` runs largely unchanged:

| M5StickC | K10 |
|---|---|
| `M5.Lcd` (80×160) | ILI9341 via `bodmer/TFT_eSPI`; the UI is a 120×160 sprite pushed at 2× to fill 240×320 |
| `M5.BtnA` / `M5.BtnB` | buttons on the TCA9555-compatible I/O expander @0x20 (P1.4 / P0.2) |
| `M5.Axp.ScreenBreath` / `SetLDO2` | backlight on expander P0.0 — on/off only, no dimming |
| `M5.Imu` (MPU6886) | SC7A20H accelerometer @0x19 |
| `M5.Rtc` | software clock, set by the desktop's time sync |
| red LED (GPIO10) | the three WS2812 RGB LEDs (GPIO46) |
| no buzzer | NS4168 I2S speaker — beeps on prompts and button presses (settings → sound) |
| battery / power button | none: the K10 is treated as always on USB power |

Other differences:

- **Landscape clock** is disabled; the clock is portrait only.
- **Flash layout**: `partitions_k10.csv` gives the app 4 MB and LittleFS
  ~12 MB for GIF characters. LittleFS is formatted on first boot.
- **Build quirks** (already set in `platformio.ini`): both environments
  are pinned to `espressif32@6.10.0` (newer platform releases ship Arduino
  core 3.x/4.x, which this code doesn't build against), and TFT_eSPI needs
  `-DUSE_FSPI_PORT` on the ESP32-S3 or it crashes on the first SPI write.

## GIF pets

If you want a custom GIF character instead of an ASCII buddy, drag a
character pack folder onto the drop target in the Hardware Buddy window. The
app streams it over BLE and the stick switches to GIF mode live. **Settings
→ delete char** reverts to ASCII mode.

A character pack is a folder with `manifest.json` and 96px-wide GIFs:

```json
{
  "name": "bufo",
  "colors": {
    "body": "#6B8E23",
    "bg": "#000000",
    "text": "#FFFFFF",
    "textDim": "#808080",
    "ink": "#000000"
  },
  "states": {
    "sleep": "sleep.gif",
    "idle": ["idle_0.gif", "idle_1.gif", "idle_2.gif"],
    "busy": "busy.gif",
    "attention": "attention.gif",
    "celebrate": "celebrate.gif",
    "dizzy": "dizzy.gif",
    "heart": "heart.gif"
  }
}
```

State values can be a single filename or an array. Arrays rotate: each
loop-end advances to the next GIF, useful for an idle activity carousel so
the home screen doesn't loop one clip forever.

GIFs are 96 px wide for the original Plus firmware. On this M5StickC fork
the display is only 80 px wide, so **60 px wide GIFs** are recommended to
avoid horizontal clipping; height up to ~90 px fits the portrait screen
without cropping. Crop tight to the character — transparent margins waste
screen space. `tools/prep_character.py` handles the resize: feed it source
GIFs at any sizes and it produces a target-width set where the character is
the same scale in every state.

The whole folder must fit under 1.8MB —
`gifsicle --lossy=80 -O3 --colors 64` typically cuts 40–60%.

See `characters/bufo/` for a working example.

If you're iterating on a character and would rather skip the BLE round-trip,
`tools/flash_character.py characters/bufo` stages it into `data/` and runs
`pio run -t uploadfs` directly over USB.

## The seven states

| State       | Trigger                     | Feel                        |
| ----------- | --------------------------- | --------------------------- |
| `sleep`     | bridge not connected        | eyes closed, slow breathing |
| `idle`      | connected, nothing urgent   | blinking, looking around    |
| `busy`      | sessions actively running   | sweating, working           |
| `attention` | approval pending            | alert, **LED blinks**       |
| `celebrate` | level up (every 50K tokens) | confetti, bouncing          |
| `dizzy`     | you shook the stick         | spiral eyes, wobbling       |
| `heart`     | approved in under 5s        | floating hearts             |

## Project layout

```
src/
  main.cpp       — loop, state machine, UI screens
  buddy.cpp      — ASCII species dispatch + render helpers
  buddies/       — one file per species, seven anim functions each
  ble_bridge.cpp — Nordic UART service, line-buffered TX/RX
  character.cpp  — GIF decode + render
  data.h         — wire protocol, JSON parse
  xfer.h         — folder push receiver
  stats.h        — NVS-backed stats, settings, owner, species choice
characters/      — example GIF character packs
tools/           — generators and converters
```

## Availability

The BLE API is only available when the desktop apps are in developer mode
(**Help → Troubleshooting → Enable Developer Mode**). It's intended for
makers and developers and isn't an officially supported product feature.
