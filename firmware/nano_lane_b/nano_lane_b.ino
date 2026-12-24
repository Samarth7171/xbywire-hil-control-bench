// Lane B synthetic telemetry plus door switch and beacon; no actuator output.
#include <Arduino.h>
#define LANE_ID 0x20
const uint8_t SW1=2,BEACON=5;
uint32_t waveEpochMs=0,lastTxMs=0;uint8_t alive=0;bool synced=false,supervisorAlarm=false;
uint8_t crc8(const uint8_t*p,size_t n){uint8_t c=0;while(n--){c^=*p++;for(uint8_t i=0;i<8;i++)c=(c&0x80)?(c<<1)^7:c<<1;}return c;}
uint8_t commandAt(uint32_t now){uint32_t p=(now-waveEpochMs)%3600UL;return (p<=1800)?p/20:(3600-p)/20;}
void setup(){Serial.begin(115200);pinMode(SW1,INPUT_PULLUP);pinMode(BEACON,OUTPUT);waveEpochMs=millis();}
void loop(){
 while(Serial.available()){char c=Serial.read();if(c=='S'){waveEpochMs=millis();lastTxMs=waveEpochMs;alive=0;synced=true;}else if(c=='A')supervisorAlarm=true;else if(c=='N')supervisorAlarm=false;}
 bool doorOpen=digitalRead(SW1)==HIGH;digitalWrite(BEACON,(doorOpen||supervisorAlarm)?HIGH:LOW);
 uint32_t now=millis();if(synced && now-lastTxMs>=20){lastTxMs+=20;
 uint8_t f[8]={0xAA,LANE_ID,commandAt(now),(uint8_t)(alive&15),(uint8_t)(doorOpen?1:0),0,0,0x55};f[6]=crc8(&f[1],5);
 Serial.write(f,8);alive=(alive+1)&15;}
}
