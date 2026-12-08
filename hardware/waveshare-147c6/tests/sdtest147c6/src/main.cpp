// Waveshare ESP32-C6-LCD-1.47: TF card only (no display code). SCK 7, MOSI 6, MISO 5, CS 4.
// The LCD chip select (GPIO14) is held high so the screen ignores the shared clock and data lines.
#include <Arduino.h>
#include <SPI.h>
#include <SD.h>
static SPIClass bus(FSPI);
static uint8_t cmd(uint8_t c,uint32_t arg,uint8_t crc){
  uint8_t r=0xFF;bus.transfer(0xFF);bus.transfer(0x40|c);
  for(int s=24;s>=0;s-=8)bus.transfer(uint8_t(arg>>s));bus.transfer(crc);
  for(int i=0;i<16&&(r=bus.transfer(0xFF))==0xFF;++i);return r;
}
static void raw(){
  Serial.println("--- raw CMD0 (expect 0x01 when a card answers; 0xFF = nothing on MISO; 0x00 = stuck low)");
  bus.beginTransaction(SPISettings(400000,MSBFIRST,SPI_MODE0));
  digitalWrite(4,HIGH);for(int i=0;i<10;++i)bus.transfer(0xFF);
  digitalWrite(4,LOW);uint8_t r=cmd(0,0,0x95);digitalWrite(4,HIGH);bus.transfer(0xFF);
  bus.endTransaction();Serial.printf("CMD0 reply = 0x%02X\n",r);
}
void setup(){
  Serial.begin(115200);delay(2500);
  pinMode(14,OUTPUT);digitalWrite(14,HIGH);   // LCD CS off
  pinMode(4,OUTPUT);digitalWrite(4,HIGH);
  Serial.println("SDTEST147C6 begin");
  bus.begin(7,5,6,-1);gpio_pullup_en(GPIO_NUM_5); // not pinMode(): that would detach MISO from the SPI peripheral
  raw();
  const uint32_t speeds[]={400000,4000000,10000000};
  for(uint32_t hz:speeds){
    SD.end();
    bool ok=SD.begin(4,bus,hz,"/sdcard",5,false);
    Serial.printf("SD.begin at %lu Hz: %s\n",(unsigned long)hz,ok?"OK":"FAILED");
    if(ok){Serial.printf("type=%d size=%llu MB\n",SD.cardType(),SD.cardSize()/1048576);
      File f=SD.open("/sdtest.txt",FILE_WRITE);if(f){f.println("hello from C6");f.close();Serial.println("write OK");}else Serial.println("write FAILED");
      break;}
  }
  Serial.println("SDTEST147C6 done");
}
void loop(){delay(1000);}
