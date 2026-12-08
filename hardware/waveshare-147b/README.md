# Waveshare ESP32-S3-LCD-1.47B (personal port)

A port of the Dragon Detector Lite profile to the Waveshare ESP32-S3-LCD-1.47B
(ST7789 172 x 320 portrait, ESP32-S3R8, 16 MB flash, native USB, microSD, one BOOT button, no touch).
PlatformIO environment: `waveshare_147b`. Adapter: `firmware/src/board_waveshare_147b.cpp`.
Maintained on the fork `babular-24365/Dragon-Detector-147b`, branch `waveshare-147b`.

## What works (checked on hardware)

- Display, BLE and Wi-Fi detection, the Lite pages (radar, clock, stopwatch, signals, diagnostics, settings, modes).
- Personal theme (`.ddtheme`) installed over USB.
- microSD: 4-bit SDMMC, event logging to `/dragon/session-xxxxxxxx/events-N.csv`. Logging starts on.
- Clock set over USB.
- Badge Mode: a Badge page, last in the BOOT-button page cycle, showing a 240 x 320 `.ddb` file.

## Not done

- The web flasher, Theme Creator and Badge Studio do not list this board; use the tools below.
- A layout designed for 172 x 320. The UI is the Lite 240 x 240 radar square on top of an
  80 row info strip; the glass shows the middle 172 columns, so the radar edges are cut off.
  An oblong radar was tried and dropped: it replaced every theme's own radar artwork.
- Audio, touch, battery gauge and the IMU are not used. The BOOT button is GPIO 0.

## Pins

| Function | GPIO |
| --- | --- |
| LCD MOSI / SCLK / CS / DC / RST | 45 / 40 / 42 / 41 / 39 |
| Backlight | 46 |
| SD CLK / CMD | 14 / 15 |
| SD D0 / D1 / D2 / D3 | 16 / 18 / 17 / 21 |

`tests/hello147b` (screen) and `tests/sdtest147b` (SD card) are small stand-alone PlatformIO
projects that were used to confirm these pins. Run one with `pio run -t upload` from its folder.

## Build and flash

```
~/.platformio/penv/bin/pio run -e waveshare_147b -t upload
```

The first time on a board, also format the storage partition (themes and badges live there):

```
~/.platformio/penv/bin/pio run -e waveshare_147b -t uploadfs
```

## Tools (USB serial; close the serial monitor first, and check the port with `ls /dev/ttyACM*`)

```
python tools/set_clock_serial.py /dev/ttyACM1                    # clock, from this computer's time
python tools/upload_theme_serial.py /dev/ttyACM1 My.ddtheme      # personal theme
python tools/make_badge_147b.py picture.png badge.ddb            # picture -> badge file (needs Pillow)
python tools/upload_badge_serial.py /dev/ttyACM1 badge.ddb       # install the badge
```

Use PlatformIO's Python (`~/.platformio/penv/bin/python`) if `python` is not installed.
The clock is lost when the board loses all power; run the clock tool again.

## USB commands

`badge boot off` starts on the radar instead of the badge. `log on`, `log off`, `log status` control SD logging.
`ls /` lists the card. In `pio device monitor`, add `--filter send_on_enter --echo` to type commands.

## Troubleshooting

- A tool says `no reply matching BADGE_INFO`: Linux ModemManager can leave junk on a new USB serial port.
  Run the tool again; it already retries. `sudo systemctl stop ModemManager` removes the cause.
- `THEME_ERROR storage unavailable or full`: run the `uploadfs` step above.
- Picture shifted with junk on one side: see `LCD_147B_OFFSET_X` in `firmware/include/board_pins.h`.

## Rectangular layout (default)

`waveshare_147b` now draws the clock faces and the radar field as rectangles that fill the 172 x 320 glass,
following the Waveshare 2.06 design (theme colors kept). GhostStrats, 0ct0's Pig, MITM and Law Lock Tools keep
their round radar art. Use `-e waveshare_147b_round` for the original round-art radar. The clock faces are rectangular
in both builds; the ESP32-C6 build uses the same rectangular clocks.
