// ESP32-C3 SW2 cycles bench fault modes 0..3.
#include <Arduino.h>
HardwareSerial SupervisorLink(1);
const int SW2=4;uint8_t mode=0;bool previous=HIGH;uint32_t lastEdge=0;
void setup(){pinMode(SW2,INPUT_PULLUP);Serial.begin(115200);SupervisorLink.begin(9600,SERIAL_8N1,20,21);delay(250);SupervisorLink.write('0');}
void loop(){bool v=digitalRead(SW2);uint32_t now=millis();if(previous==HIGH&&v==LOW&&now-lastEdge>180){lastEdge=now;mode=(mode+1)&3;SupervisorLink.write('0'+mode);Serial.printf("Fault mode %u\n",mode);}previous=v;delay(5);}
