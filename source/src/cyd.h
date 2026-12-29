// Cheap Yellow Displays: ESP32, 320 x 240, no PSRAM, 4 MB of storage. Gives them the same small set of
// calls that openOS uses from M5Unified. Pins: Freenove FNK0114A/B/F, Sunton 2432S028R, and finger-touch 2432S028C/S024C.
#pragma once
#include <Arduino.h>
#include <Wire.h>
#include <Preferences.h>
#include <LovyanGFX.hpp>
#include <lgfx/v1/touch/Touch_CSTxxx.hpp>
typedef lgfx::LGFX_Sprite M5Canvas;

struct CydScreen : lgfx::LGFX_Device {
  lgfx::Bus_SPI bus; lgfx::Panel_ILI9341 ili; lgfx::Panel_ST7789 st; lgfx::Light_PWM light, light2; lgfx::Touch_XPT2046 pen; lgfx::Touch_CST816S finger;
  bool isSt=false, cap=false; int look=0; uint16_t cal[8]={}; bool ready=false; Preferences p;
  // look: bit 0 inverts the colours, bit 1 swaps red and blue, bit 2 mirrors, bit 3 tries the other screen driver. Boards that look the same differ here, so the person picks once.
  bool useSt(){ return isSt!=bool(look&8); }
  void nextLook(){ int n=((look&3)|(look&8)>>1)+1; look=(look&4)|(n&3)|(n&4)<<1; }
  void applyLook(){ lgfx::Panel_Device*w=useSt()?(lgfx::Panel_Device*)&st:&ili; if(getPanel()!=w){ setPanel(w); init(); } lgfx::Panel_Device*q=w; auto c=q->config(); c.invert=look&1; c.rgb_order=look&2; c.offset_rotation=look&4?4:0; q->config(c); q->setInvert(false); q->setRotation(1); setRotation(1); }
  static bool findFinger(){ pinMode(25,OUTPUT); digitalWrite(25,LOW); delay(12); digitalWrite(25,HIGH); delay(60); Wire.begin(33,32,400000); Wire.setTimeOut(20); bool ok=false; for(int i=0;i<3&&!ok;i++){ Wire.beginTransmission(0x15); ok=Wire.endTransmission()==0; delay(5); } Wire.end(); return ok; }
  void wire(lgfx::Panel_Device&q){ auto c=q.config(); c.pin_cs=15; c.pin_rst=-1; c.pin_busy=-1; c.panel_width=240; c.panel_height=320; c.readable=true; c.bus_shared=false; q.config(c); q.setBus(&bus); q.setLight(&light); q.setTouch(cap?(lgfx::ITouch*)&finger:&pen); }
  bool start(){
    cap=findFinger();
    { auto c=bus.config(); c.spi_host=HSPI_HOST; c.spi_mode=0; c.freq_write=40000000; c.freq_read=16000000; c.pin_sclk=14; c.pin_mosi=13; c.pin_miso=12; c.pin_dc=2; c.dma_channel=SPI_DMA_CH_AUTO; bus.config(c); }
    { auto c=light.config(); c.pin_bl=cap?27:21; c.freq=5000; c.pwm_channel=7; light.config(c); }
    { auto c=pen.config(); c.x_min=300; c.x_max=3900; c.y_min=3700; c.y_max=200; c.pin_int=-1; c.bus_shared=false; c.spi_host=-1; c.pin_sclk=25; c.pin_mosi=32; c.pin_miso=39; c.pin_cs=33; pen.config(c); }
    { auto c=finger.config(); c.x_min=0; c.x_max=239; c.y_min=0; c.y_max=319; c.i2c_port=0; c.i2c_addr=0x15; c.pin_sda=33; c.pin_scl=32; c.pin_rst=25; c.pin_int=-1; c.freq=400000; finger.config(c); }
    wire(ili); wire(st); setPanel(&ili); init(); uint32_t id=ili.readCommand(0x04,0,4); isSt=(id&0xFF)==0x85||((id>>8)&0xFF)==0x85; if(isSt){ setPanel(&st); init(); }
    p.begin("cyd"); look=p.getInt("look",isSt?1:0); ready=p.getBytes("cal",cal,sizeof cal)==sizeof cal&&p.getBool("ok",false); applyLook(); if(ready)setTouchCalibrate(cal); return true; }
  void save(){ p.putInt("look",look); p.putBytes("cal",cal,sizeof cal); p.putBool("ok",true); ready=true; }
};
struct M5Shim {
  CydScreen Display;
  struct Detail{ int x=0,y=0; bool on=false; bool isPressed()const{ return on; } };
  struct { Detail d; Detail getDetail(){ return d; } int getCount(){ return d.on; } } Touch;
  struct { int vol=90; void setVolume(int v){ vol=v; } uint32_t off=0; void tone(float f,uint32_t ms){ digitalWrite(4,LOW); ::tone(26,(unsigned)f,ms); off=millis()+ms+60; } } Speaker; // pin 4 wakes the Freenove amplifier, and is the red light on Sunton boards
  struct { int getBatteryLevel(){ return -1; } } Power;
  struct Btn{ bool was=false,click=false; uint32_t at=0; bool wasClicked(){ bool c=click; click=false; return c; } } BtnA,BtnB;
  void begin(){ for(int i:{4,16,17,22}){ pinMode(i,OUTPUT); digitalWrite(i,HIGH); } pinMode(0,INPUT_PULLUP); Display.start(); } // lights off, amplifier off
  void update(){ static uint32_t last=0; static int miss=0; uint32_t n=millis(); if(Speaker.off&&(int32_t)(n-Speaker.off)>0){ digitalWrite(4,HIGH); Speaker.off=0; } if(n-last<8)return; last=n; uint16_t x,y; if(Display.getTouch(&x,&y)){ Touch.d.x=x; Touch.d.y=y; Touch.d.on=true; miss=0; } else if(++miss>2)Touch.d.on=false; // a stylus skips now and then
#ifdef QEMU
    bool b=false; // the emulated chip has no BOOT button
#else
    bool b=!digitalRead(0);
#endif
     if(b&&!BtnA.was)BtnA.at=n; if(!b&&BtnA.was&&n-BtnA.at>30&&n-BtnA.at<1500)BtnA.click=true; BtnA.was=b; if(b&&n-BtnA.at>3000){ Display.p.putBool("ok",false); ESP.restart(); } }
};
static M5Shim M5;
