// Bench-only HIL supervisor. No physical actuator output.
// Sequential UART 'S' writes are best-effort, NOT deterministic synchronization.
#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <SoftwareSerial.h>

#define OLED_ADDR 0x3C
#define LED_NORMAL 23
#define LED_FAULT 32
#define SOF 0xAA
#define EOF_BYTE 0x55
#define ID_A 0x10
#define ID_B 0x20
#define TIMEOUT_MS 150
#define TOLERANCE_DEG 3
#define MISMATCH_LIMIT 5

HardwareSerial LaneA(1), LaneB(2);
SoftwareSerial C3Link(16, 17); // RX, TX
Adafruit_SSD1306 oled(128, 64, &Wire, -1);
SemaphoreHandle_t lockState;

struct Lane { uint8_t cmd=0, alive=0, flags=0; uint32_t last=0, good=0, reject=0; bool valid=false; };
struct Shared {
  Lane a,b; uint8_t injector=0, mismatch=0, voted=0;
  bool latched=false; String mode="STARTUP", dtc="NONE";
} s;

uint8_t crc8(const uint8_t *p, size_t n) {
  uint8_t c=0;
  while(n--) { c^=*p++; for(uint8_t i=0;i<8;i++) c=(c&0x80)?(c<<1)^0x07:c<<1; }
  return c;
}
class Parser {
  uint8_t b[8], pos=0;
public:
  void read(HardwareSerial &u, Lane &l, uint8_t id, uint32_t now) {
    while(u.available()) {
      uint8_t x=u.read();
      if(!pos && x!=SOF) continue;
      b[pos++]=x;
      if(pos==8) {
        bool shape=b[0]==SOF && b[1]==id && b[5]==0 && b[7]==EOF_BYTE;
        bool good=shape && crc8(&b[1],5)==b[6] && b[2]<=90 && b[3]<=15;
        if(good) {
          l.cmd=b[2]; l.alive=b[3]; l.flags=b[4]; l.last=now; l.good++; l.valid=true;
          pos=0;
        } else {
          l.reject++;
          // Slide to the next SOF already buffered so one dropped/inserted
          // byte cannot leave this parser misaligned for all later frames.
          uint8_t next=1;
          while(next<8 && b[next]!=SOF) next++;
          if(next<8) {
            uint8_t remain=8-next;
            memmove(b,b+next,remain);
            pos=remain;
          } else pos=0;
        }
      }
    }
  }
} pa,pb;

void syncLanes() { LaneA.write('S'); LaneB.write('S'); } // not simultaneous
void voterTask(void*) {
  TickType_t t=xTaskGetTickCount(); uint32_t diag=0;
  for(;;) {
    uint32_t now=millis();
    xSemaphoreTake(lockState,portMAX_DELAY);
    pa.read(LaneA,s.a,ID_A,now); pb.read(LaneB,s.b,ID_B,now);
    while(C3Link.available()) {
      char c=C3Link.read();
      if(c>='0' && c<='3') {
        uint8_t m=c-'0'; bool recover=(m==0 && s.injector!=0); s.injector=m;
        LaneA.write(c); if(recover) syncLanes();
      }
    }
    s.a.valid=s.a.good && now-s.a.last<=TIMEOUT_MS;
    s.b.valid=s.b.good && now-s.b.last<=TIMEOUT_MS;
    if(s.a.valid && s.b.valid) {
      int d=abs((int)s.a.cmd-(int)s.b.cmd);
      if(d>TOLERANCE_DEG) { if(s.mismatch<MISMATCH_LIMIT) s.mismatch++; }
      else { s.mismatch=0; s.latched=false; }
      if(s.mismatch>=MISMATCH_LIMIT) s.latched=true;
      if(s.latched) { s.mode="FAILOVER_B"; s.dtc="P0606_MISCOMPARE"; s.voted=s.b.cmd; }
      else { s.mode="NORMAL"; s.dtc="NONE"; s.voted=s.a.cmd; }
    } else if(s.b.valid) { s.mode="FAILOVER_B"; s.dtc="U0100_LANE_A_ISO"; s.voted=s.b.cmd; }
    else if(s.a.valid) { s.mode="FAILOVER_A"; s.dtc="U0101_LANE_B_ISO"; s.voted=s.a.cmd; }
    else { s.mode="LIMP_HOME"; s.dtc="P2106_LIMP_HOME"; s.voted=0; }
    bool normal=s.mode=="NORMAL";
    digitalWrite(LED_NORMAL,normal); digitalWrite(LED_FAULT,!normal);
    if(now-diag>=1000) {
      diag=now;
      Serial.printf("[DIAG] A=%u B=%u A_OK=%u B_OK=%u A_REJ=%lu B_REJ=%lu MODE=%s DTC=%s\n",
       s.a.cmd,s.b.cmd,s.a.valid,s.b.valid,(unsigned long)s.a.reject,(unsigned long)s.b.reject,s.mode.c_str(),s.dtc.c_str());
    }
    xSemaphoreGive(lockState);
    vTaskDelayUntil(&t,pdMS_TO_TICKS(10)); // 100 Hz
  }
}
void hmiTask(void*) {
  TickType_t t=xTaskGetTickCount();
  for(;;) {
    xSemaphoreTake(lockState,portMAX_DELAY);
    oled.clearDisplay(); oled.setTextSize(1); oled.setTextColor(SSD1306_WHITE); oled.setCursor(0,0);
    oled.println("4-NODE HIL SUPERVISOR");
    oled.printf("A: %s %02u deg\n",s.a.valid?"OK":"ISO",s.a.cmd);
    oled.printf("B: %s %02u deg\n",s.b.valid?"OK":"ISO",s.b.cmd);
    oled.printf("MODE: %s\nDTC: %s\n",s.mode.c_str(),s.dtc.c_str());
    oled.printf("INJECTOR: %u\nSIM OUTPUT ONLY",s.injector); oled.display();
    xSemaphoreGive(lockState); vTaskDelayUntil(&t,pdMS_TO_TICKS(100)); // 10 Hz
  }
}
void setup() {
  Serial.begin(115200); pinMode(LED_NORMAL,OUTPUT); pinMode(LED_FAULT,OUTPUT);
  LaneA.begin(115200,SERIAL_8N1,25,26); LaneB.begin(115200,SERIAL_8N1,33,19);
  C3Link.begin(9600); Wire.begin(21,22); oled.begin(SSD1306_SWITCHCAPVCC,OLED_ADDR);
  lockState=xSemaphoreCreateMutex();
  if(!lockState) while(true) delay(1000);
  delay(2500); syncLanes();
  xTaskCreatePinnedToCore(voterTask,"Voter100Hz",6144,nullptr,3,nullptr,1);
  xTaskCreatePinnedToCore(hmiTask,"HMI10Hz",4096,nullptr,1,nullptr,0);
}
void loop(){ vTaskDelay(pdMS_TO_TICKS(1000)); }
