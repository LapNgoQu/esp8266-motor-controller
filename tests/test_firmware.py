#!/usr/bin/env python3
"""Test real sketch's timing/state logic on host with mocked GPIO and clock.
Requires Python 3 and g++; node is optional for embedded JS syntax check.
Does NOT compile against ESP8266 SDK or exercise networking/hardware.
"""
from pathlib import Path
import subprocess
import shutil
import tempfile

root = Path(__file__).resolve().parents[1]
sketch = (root / 'firmware/ESP8266_Vibration/ESP8266_Vibration.ino').read_text(encoding='utf-8')
assert 'server.collectHeaders("X-Motor-Control");' in sketch
assert 'collectHeaders(headers,1)' not in sketch
assert 'analogWriteFreq(500)' in sketch
core = sketch[sketch.index('constexpr uint8_t PWM_A'):sketch.index('const char PAGE[]')]
core = core.replace('ESP8266WebServer server(80);', '').replace('String apName;', '')
mock = r'''
#include <cstdint>
#include <cstring>
#include <cstddef>
#include <cassert>
#include <iostream>
#include <vector>
#include <cstdlib>
#define HIGH 1
#define LOW 0
uint32_t clockMs=0;
int pwmA=0, pwmB=0, button=HIGH;
uint32_t millis(){return clockMs;}
void analogWrite(int pin,int p){
  assert(pin==5||pin==4);assert(p>=0&&p<=1023);
  if(pin==5)pwmA=p;else pwmB=p;
  assert(!(pwmA&&pwmB)); // never energize both
}
int digitalRead(int){return button;}
long random(long a,long b){return a+std::rand()%(b-a);}
struct {
  unsigned char data[256];
  void begin(int){std::memset(data,0xff,sizeof(data));}
  template<class T>void get(int i,T& x){std::memcpy(&x,data+i,sizeof(x));}
  template<class T>void put(int i,T& x){std::memcpy(data+i,&x,sizeof(x));}
  bool commit(){return true;}
} EEPROM;
'''
tests = r'''
void tick(uint32_t t){clockMs+=t;updateButton(clockMs);updatePattern(clockMs);}
int main(){
 loadConfig();assert(cfg.mode==1&&cfg.power==80&&cfg.beat==500);
 assert(saveConfig());assert(cfg.checksum==checksum(cfg));
 Config roundtrip{};EEPROM.get(0,roundtrip);
 assert(roundtrip.checksum==checksum(roundtrip)&&roundtrip.mode==1);
 for(int mode=1;mode<=10;++mode){
  stopRun();cfg.mode=mode;cfg.power=80;cfg.beat=500;startRun();
  std::vector<int> pulses;std::vector<uint32_t> times;
  for(int i=0;i<cycleLength()*2;++i){
   assert(activeMotor==0&&phaseDuration>=30);tick(phaseDuration-1);assert(activeMotor==0);tick(1);
   assert(activeMotor==1||activeMotor==2);pulses.push_back(activeMotor);times.push_back(phaseDuration);
   assert(pwmA==818||pwmB==818);
   assert(phaseDuration>=60);
   tick(phaseDuration);assert(activeMotor==0&&!pwmA&&!pwmB);
  }
  for(int i=0;i<cycleLength();++i){
   int expected=mode==4?(i<2?1:2):mode==5?(i<3?1:2):i%2+1;
   assert(pulses[i]==expected&&pulses[i+cycleLength()]==expected);
  }
  if(mode==1) assert(times[0]==500&&times[1]==500);
  if(mode==2) assert(times[0]==250&&times[1]==250);
  if(mode==3) assert(times[0]==1000&&times[1]==1000);
  if(mode==4||mode==5) assert(times[0]==300);
  if(mode==6) assert(times[0]==250&&times[1]==750);
  if(mode==7) assert(times[0]==750&&times[1]==250);
  if(mode==8) assert(times[0]>times[2]&&times[2]>times[4]&&times[4]>times[6]&&times[6]>times[8]);
  if(mode==9) assert(times[0]<times[2]&&times[2]<times[4]&&times[4]<times[6]&&times[6]<times[8]);
  if(mode==10)for(auto t:times)assert(t>=250&&t<=1000);
  stopRun();assert(!pwmA&&!pwmB);std::cout<<"Mode "<<mode<<" PASS\n";
 }
 cfg.mode=1;cfg.power=0;startRun();tick(30);assert(!pwmA&&!pwmB);stopRun();
 cfg.power=100;startRun();tick(30);assert(pwmA==1023);setMode(2);assert(!pwmA&&!pwmB);tick(30);assert(pwmA==1023);stopRun();
 cfg.power=80;clockMs=0xfffffff0;startRun();tick(30);assert(activeMotor==1);stopRun();
 cfg.mode=10;button=LOW;tick(1);tick(35);button=HIGH;tick(50);tick(35);assert(cfg.mode==1&&!running);
 button=LOW;tick(1);tick(35);tick(1000);assert(running);button=HIGH;tick(1);tick(35);assert(cfg.mode==1&&running);
 button=LOW;tick(1);tick(35);tick(1000);assert(!running&&!pwmA&&!pwmB);tick(2000);assert(!running);
 std::cout<<"EEPROM checksum, PWM edges, mode change, rollover and MODE button PASS\n";
}
'''
with tempfile.TemporaryDirectory() as temp:
    temp = Path(temp)
    src = temp / 'mock.cpp'
    exe = temp / 'motor_test'
    src.write_text(mock + core + tests)
    subprocess.run(['g++','-std=c++11','-Wall','-Wextra',str(src),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
    js = temp / 'ui.js'
    js.write_text(sketch.split('<script>',1)[1].split('</script>',1)[0],encoding='utf-8')
    if shutil.which('node'):
        subprocess.run(['node','--check',str(js)],check=True)
        print('Embedded JavaScript syntax PASS')
    else:
        print('Embedded JavaScript syntax SKIPPED (node unavailable)')
