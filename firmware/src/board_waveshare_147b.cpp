// Waveshare ESP32-S3-LCD-1.47B: ST7789 172x320 portrait, no touch, BOOT button on GPIO 0.
// Pins and the 34 px column offset were verified with the hello147b screen test.
// The firmware draws a 240 x 320 screen (SCREEN_WIDTH x SCREEN_HEIGHT): the Lite 240x240 radar UI
// at the top and a native info strip in the bottom 80 rows. Only the middle 172 columns reach the
// 172 x 320 glass, so everything that must be seen sits in columns 34..205.
#ifdef BOARD_WAVESHARE_147B
#include "app.h"
#include <TFT_eSPI.h>
#include <lvgl.h>
#include <esp_heap_caps.h>
#include <string.h>
#include "lite_button.h"
static TFT_eSPI lcd;
static lv_disp_draw_buf_t drawBuffer;
static lv_disp_drv_t displayDriver;
static dragon::LiteButton themeButton;
static uint16_t* cropBuffer=nullptr;
extern void liteButtonEvent(dragon::LitePress);
void boardBegin(){pinMode(BTN_PIN,INPUT_PULLUP);}
void boardLoop(){auto event=themeButton.update(digitalRead(BTN_PIN)==LOW,millis());if(event!=dragon::LitePress::None)liteButtonEvent(event);}
void set_brightness(uint8_t){digitalWrite(LITE_BACKLIGHT,HIGH);}
void scr_lvgl_init(){
  Serial.println("LCD147B_DISPLAY begin");Serial.flush();
  pinMode(LITE_BACKLIGHT,OUTPUT);digitalWrite(LITE_BACKLIGHT,LOW);
  lcd.begin();
  lcd.setRotation(0);
  // The panel's memory is 240 x 320 and this 172 wide glass shows only part of it, so blank
  // all of the memory: any strip that is not drawn over then shows black instead of noise.
  lcd.startWrite();lcd.setAddrWindow(0,0,240,LCD_147B_PANEL_H);
  lcd.pushBlock(TFT_BLACK,uint32_t(240)*LCD_147B_PANEL_H);lcd.endWrite();
  Serial.println("LCD147B_DISPLAY cleared");Serial.flush();
  lv_init();
  // Same 240 x 24 internal-RAM tile as the Lite board, plus a second buffer for the cropped copy.
  auto* pixels=(lv_color_t*)heap_caps_malloc(SCREEN_RES*24*sizeof(lv_color_t),MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
  cropBuffer=(uint16_t*)heap_caps_malloc(SCREEN_RES*24*sizeof(uint16_t),MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
  if(!pixels||!cropBuffer){Serial.println("FATAL 1.47B display allocation");abort();}
  lv_disp_draw_buf_init(&drawBuffer,pixels,nullptr,SCREEN_RES*24);
  lv_disp_drv_init(&displayDriver);displayDriver.hor_res=SCREEN_WIDTH;displayDriver.ver_res=SCREEN_HEIGHT;displayDriver.draw_buf=&drawBuffer;
  displayDriver.flush_cb=[](lv_disp_drv_t* driver,const lv_area_t* area,lv_color_t* pixels){
    const int left=LCD_147B_CROP_X,right=LCD_147B_CROP_X+LCD_147B_PANEL_W-1;
    const int x1=area->x1>left?area->x1:left,x2=area->x2<right?area->x2:right;
    if(x1<=x2){
      const int w=x2-x1+1,h=area->y2-area->y1+1,stride=area->x2-area->x1+1;
      const uint16_t* source=reinterpret_cast<const uint16_t*>(pixels);
      for(int row=0;row<h;++row)memcpy(cropBuffer+size_t(row)*w,source+size_t(row)*stride+(x1-area->x1),size_t(w)*sizeof(uint16_t));
      lcd.startWrite();lcd.setAddrWindow(x1-LCD_147B_CROP_X+LCD_147B_OFFSET_X,area->y1+LCD_147B_TOP,w,h);
      lcd.pushColors(cropBuffer,size_t(w)*h,false);
      lcd.endWrite();
    }
    lv_disp_flush_ready(driver);
  };
  lv_disp_drv_register(&displayDriver);set_brightness(100);
  Serial.println("BOARD LCD147B ST7789=172x320 UI=240x320-cropped-to-172x320 PSRAM=OPI8MB touch=0 audio=0 brightness=100");
}
// No calibrated fuel gauge. Never present USB/ADC voltage as battery percent.
int batteryPercent(){return -1;}
bool batteryCharging(){return false;}
#endif
