// Waveshare ESP32-C6-LCD-1.47: ST7789 172x320 portrait, no touch, BOOT button on GPIO 9.
// Pins and settings were verified with the hello147c6 screen test (LovyanGFX).
// The firmware draws a 240 x 320 screen exactly like the 1.47B: the Lite 240x240 radar UI on top,
// an info strip below, and only the middle 172 columns reach the glass.
#ifdef BOARD_WAVESHARE_147C6
#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include "app.h"
#include <lvgl.h>
#include <esp_heap_caps.h>
#include <string.h>
#include <SPI.h>
#include <SD.h>
#include "lite_button.h"
class C6Panel : public lgfx::LGFX_Device {
  lgfx::Panel_ST7789 panel;
  lgfx::Bus_SPI bus;
public:
  C6Panel(){
    {auto c=bus.config();c.spi_host=SPI2_HOST;c.spi_mode=0;c.freq_write=40000000;c.freq_read=16000000;c.spi_3wire=false;c.use_lock=true;
     c.dma_channel=SPI_DMA_CH_AUTO;c.pin_sclk=7;c.pin_mosi=6;c.pin_miso=C6_SD_MISO;c.pin_dc=15;bus.config(c);panel.setBus(&bus);}
    {auto c=panel.config();c.pin_cs=14;c.pin_rst=21;c.pin_busy=-1;c.panel_width=LCD_147B_PANEL_W;c.panel_height=LCD_147B_PANEL_H;
     c.offset_x=34;c.offset_y=0;c.invert=true;c.rgb_order=false;c.readable=false;c.bus_shared=true;panel.config(c);}
    setPanel(&panel);
  }
};
static C6Panel lcd;
static lv_disp_draw_buf_t drawBuffer;
static lv_disp_drv_t displayDriver;
static dragon::LiteButton themeButton;
static uint16_t* cropBuffer=nullptr;
extern void liteButtonEvent(dragon::LitePress);
// Arduino SPI on the same host and pins as the display; the display re-programs the bus before every write.
static SPIClass cardSpi(FSPI);
static bool cardMountedEarly=false;
static bool mountCardNow(){
  pinMode(C6_SD_CS,OUTPUT);digitalWrite(C6_SD_CS,HIGH);
  pinMode(14,OUTPUT);digitalWrite(14,HIGH); // display chip select off while the card is set up
  cardSpi.begin(7,C6_SD_MISO,6,-1);gpio_pullup_en(GPIO_NUM_5);
  return SD.begin(C6_SD_CS,cardSpi,4000000,"/sdcard",12,false);
}
// The card is mounted before the display claims the bus, the same order as the stand-alone card test.
bool boardMountCard(){return cardMountedEarly||mountCardNow();}
void boardBegin(){pinMode(BTN_PIN,INPUT_PULLUP);cardMountedEarly=mountCardNow();Serial.printf("SD early mount: %s\n",cardMountedEarly?"ok":"failed");}
void boardLoop(){auto event=themeButton.update(digitalRead(BTN_PIN)==LOW,millis());if(event!=dragon::LitePress::None)liteButtonEvent(event);}
void set_brightness(uint8_t){digitalWrite(LITE_BACKLIGHT,HIGH);}
void scr_lvgl_init(){
  Serial.println("LCD147C6_DISPLAY begin");Serial.flush();
  pinMode(LITE_BACKLIGHT,OUTPUT);digitalWrite(LITE_BACKLIGHT,LOW);
  lcd.init();lcd.setRotation(0);lcd.fillScreen(0);
  Serial.println("LCD147C6_DISPLAY cleared");Serial.flush();
  lv_init();
  // Same 240 x 24 internal-RAM tile as the Lite board, plus a second buffer for the cropped copy.
  auto* pixels=(lv_color_t*)heap_caps_malloc(SCREEN_RES*24*sizeof(lv_color_t),MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
  cropBuffer=(uint16_t*)heap_caps_malloc(SCREEN_RES*24*sizeof(uint16_t),MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
  if(!pixels||!cropBuffer){Serial.println("FATAL 1.47C6 display allocation");abort();}
  lv_disp_draw_buf_init(&drawBuffer,pixels,nullptr,SCREEN_RES*24);
  lv_disp_drv_init(&displayDriver);displayDriver.hor_res=SCREEN_WIDTH;displayDriver.ver_res=SCREEN_HEIGHT;displayDriver.draw_buf=&drawBuffer;
  displayDriver.flush_cb=[](lv_disp_drv_t* driver,const lv_area_t* area,lv_color_t* pixels){
    const int left=LCD_147B_CROP_X,right=LCD_147B_CROP_X+LCD_147B_PANEL_W-1;
    const int x1=area->x1>left?area->x1:left,x2=area->x2<right?area->x2:right;
    if(x1<=x2){
      const int w=x2-x1+1,h=area->y2-area->y1+1,stride=area->x2-area->x1+1;
      const uint16_t* source=reinterpret_cast<const uint16_t*>(pixels);
      for(int row=0;row<h;++row)memcpy(cropBuffer+size_t(row)*w,source+size_t(row)*stride+(x1-area->x1),size_t(w)*sizeof(uint16_t));
      // LVGL is built with LV_COLOR_16_SWAP, so the pixels are already big-endian RGB565.
      // The TF card shares SCK and MOSI with the glass: hold the card mutex while the display owns the bus.
      const bool locked=sdMutex&&xSemaphoreTake(sdMutex,portMAX_DELAY)==pdTRUE;
      lcd.startWrite();lcd.pushImage(x1-LCD_147B_CROP_X,area->y1+LCD_147B_TOP,w,h,reinterpret_cast<const lgfx::swap565_t*>(cropBuffer));lcd.endWrite();
      if(locked)xSemaphoreGive(sdMutex);
    }
    lv_disp_flush_ready(driver);
  };
  lv_disp_drv_register(&displayDriver);set_brightness(100);
  Serial.printf("BOARD LCD147C6 ST7789=172x320 UI=240x320-cropped-to-172x320 PSRAM=none touch=0 audio=0 heap=%u\n",(unsigned)ESP.getFreeHeap());
}
// No calibrated fuel gauge. Never present USB/ADC voltage as battery percent.
int batteryPercent(){return -1;}
bool batteryCharging(){return false;}
#endif
