// Waveshare ESP32-S3-LCD-1.47B screen test: ST7789, 172x320.
// Pins from Waveshare's docs: MOSI45 SCLK40 CS42 DC41 RST39 BL46.
// UNTESTED. If the picture looks wrong, change ONLY the three tweak values below.
#define LGFX_USE_V1
#include <Arduino.h>
#include <LovyanGFX.hpp>

// ---- tweak values -------------------------------------------------------
static constexpr int  OFFSET_X   = 34;    // try 0 or 35 if edges look wrong/noisy
static constexpr bool INVERT     = true;  // flip if colors look like a negative
static constexpr bool RGB_ORDER  = false; // flip if red and blue are swapped
// -------------------------------------------------------------------------

class LGFX : public lgfx::LGFX_Device {
  lgfx::Panel_ST7789 panel;
  lgfx::Bus_SPI bus;
public:
  LGFX() {
    {
      auto c = bus.config();
      c.spi_host = SPI2_HOST;
      c.spi_mode = 0;
      c.freq_write = 40000000;
      c.freq_read = 16000000;
      c.spi_3wire = true;
      c.use_lock = true;
      c.dma_channel = SPI_DMA_CH_AUTO;
      c.pin_sclk = 40;
      c.pin_mosi = 45;
      c.pin_miso = -1;
      c.pin_dc = 41;
      bus.config(c);
      panel.setBus(&bus);
    }
    {
      auto c = panel.config();
      c.pin_cs = 42;
      c.pin_rst = 39;
      c.pin_busy = -1;
      c.panel_width = 172;
      c.panel_height = 320;
      c.offset_x = OFFSET_X;
      c.offset_y = 0;
      c.invert = INVERT;
      c.rgb_order = RGB_ORDER;
      c.readable = false;
      c.bus_shared = false;
      panel.config(c);
    }
    setPanel(&panel);
  }
};

static LGFX lcd;
static const uint16_t colors[] = {TFT_RED, TFT_GREEN, TFT_BLUE, TFT_WHITE, TFT_BLACK};
static const char* names[] = {"RED", "GREEN", "BLUE", "WHITE", "BLACK"};
static int step = 0;

void setup() {
  Serial.begin(115200);
  delay(1500);
  Serial.println("HELLO147B start");
  pinMode(46, OUTPUT);
  digitalWrite(46, HIGH);  // backlight on
  lcd.init();
  lcd.setRotation(0);      // portrait, 172 wide x 320 tall
  Serial.printf("HELLO147B display %dx%d\n", (int)lcd.width(), (int)lcd.height());
}

void loop() {
  uint16_t c = colors[step];
  lcd.fillScreen(c);
  // 1px border at the very edge: if any side is missing or noisy, the offset is wrong.
  lcd.drawRect(0, 0, lcd.width(), lcd.height(), c == TFT_WHITE ? TFT_BLACK : TFT_WHITE);
  lcd.setTextColor(c == TFT_WHITE ? TFT_BLACK : TFT_WHITE, c);
  lcd.setTextSize(2);
  lcd.setCursor(10, 20);
  lcd.print(names[step]);
  lcd.setCursor(10, 50);
  lcd.printf("%dx%d", (int)lcd.width(), (int)lcd.height());
  Serial.printf("HELLO147B color %s\n", names[step]);
  step = (step + 1) % 5;
  delay(2000);
}
