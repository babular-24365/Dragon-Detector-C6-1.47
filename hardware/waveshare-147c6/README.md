# Waveshare ESP32-C6-LCD-1.47 (waveshare_147c6)

Dragon Detector Lite build for the ESP32-C6-LCD-1.47: 172 x 320 ST7789 glass, 4 MB flash, no PSRAM, one RISC-V core.
Same Lite feature set as the ESP32-S3-LCD-1.47B port (`../waveshare-147b`): radar, rectangular clock faces, stopwatch,
signals, diagnostics, SD logging, personal theme and Badge Mode.

## Pins

| Function | GPIO |
|---|---|
| LCD SCLK / MOSI | 7 / 6 (shared with the TF card) |
| LCD CS / DC / RST / backlight | 14 / 15 / 21 / 22 |
| TF card MISO / CS | 5 / 4 |
| BOOT button (page / select) | 9 |
| RGB LED | 8 |

The UI runs at 240 x 320 and the adapter crops the middle 172 columns onto the glass. Display driver: LovyanGFX
(`board_waveshare_147c6.cpp`). The TF card shares the display's SPI bus: the card is mounted before the display starts and
card access takes `sdMutex`, which the display flush also holds.

## Build and flash

    ~/.platformio/penv/bin/pio run -e waveshare_147c6 -t uploadfs   # first time only: formats the storage partition
    ~/.platformio/penv/bin/pio run -e waveshare_147c6 -t upload
    ~/.platformio/penv/bin/pio device monitor -e waveshare_147c6

If the upload times out, unplug the board, hold BOOT while plugging it back in, then upload again.
The port is usually `/dev/ttyACM0` or `/dev/ttyACM1`; close the monitor before using any tool below.

## Set the clock, theme and badge (USB)

    ~/.platformio/penv/bin/python tools/set_clock_serial.py /dev/ttyACM1
    ~/.platformio/penv/bin/python tools/upload_theme_serial.py /dev/ttyACM1 YOUR.ddtheme
    ~/.platformio/penv/bin/python tools/upload_badge_serial.py /dev/ttyACM1 YOUR.ddb

The clock has no battery: set it again after a full power loss. Build the badge picture with `tools/make_badge_147b.py`
(240 x 320, DDB1). Serial commands: `log on|off|status`, `ls /dragon`, `badge show`, `theme info`, `clock status`.

## Memory notes (no PSRAM)

- Theme: the 102 KB `.ddtheme` is checked in 512-byte pieces and the two logos are read row by row from LittleFS.
- Badge: the 153 KB picture is never loaded; an LVGL decoder reads each row from the saved file while drawing.
- Radar logo watermark: decoded once (a few KB) and drawn 2x-3x one strip at a time; the personal theme uses its larger
  clock logo at native size.
- Contacts are capped at 32 and the radio queue at 16. Free heap sits around 140 KB with the card mounted.

## Bring-up lessons

- A heap assertion at boot (`remove_free_block`) came from registering the logo decoder before `lv_init`.
- The card needs the display bus declared with the real MISO pin (GPIO 5) and not in 3-wire mode, and `pinMode()` on a pin
  that the SPI peripheral owns detaches it.
- Format the card as FAT32.
