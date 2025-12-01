#define BLYNK_TEMPLATE_ID "TMPLrrrDj2cs"
#define BLYNK_TEMPLATE_NAME "RivBot HydroEnvi Monitoring"
//#define BLYNK_AUTH_TOKEN "dWThHc1s4u4X6YNWclwYL_Dckb2J1TFw"
#define BLYNK_FIRMWARE_VERSION        "0.9.10"
#define BLYNK_PRINT Serial
//#define BLYNK_DEBUG
#define APP_DEBUG
#include "BlynkEdgent.h"

const char sourcePath[] = "C:\\Users\\PC\\OneDrive\\Nviotech\\NVT-PROJECT\\2025\\Hydromet2025\\NVT";
const char FWversion[] = BLYNK_FIRMWARE_VERSION;
const char buildTime[] = __DATE__ " " __TIME__;  // เวลา compile

//ModbusDefine
#include <ModbusMaster.h>
ModbusMaster node1,node2,node3,node4,node5,node6;
#define TXpin 19
#define RXpin 18
#define DE_PIN 32  
void preTransmission() {
  digitalWrite(DE_PIN, HIGH); // เปิดโหมดส่ง
}
void postTransmission() {
  digitalWrite(DE_PIN, LOW);  // กลับเป็นโหมดรับ
}

float depth,temp,humid,pressure,pressure_mBar,GuageHeight;
bool BME280_status,Depth_status;

#include <Preferences.h>
Preferences prefs;

// Module connection pins (Digital Pins)
#include <Arduino.h>
#include <TM1637Display.h>
#define CLK 16
#define DIO 17
TM1637Display display(CLK, DIO);
unsigned long previousMillis2,currentMillis2;
int currentDisplay = 0;
#define led_PIN 15  

#include <time.h>
const char* ntpServer = "pool.ntp.org";
const long  gmtOffset_sec = 7 * 3600;
const int   daylightOffset_sec = 0;
struct tm timeinfo;
int minute;
int hour;
int day;
int month;

//Rain
const int RAIN_PIN = 33;
const float PULSE_MM = 0.2;           // 1 pulse = 0.2 mm rain
const unsigned long DEBOUNCE_MS = 200;    // ป้องกัน flicker
const unsigned long SAVE_INTERVAL_MS = 60000; // Save flash ทุก 1 นาที
 
float rain1min = 0.0;
float rain10min = 0.0;
float rainHourly = 0.0;
float rainDaily = 0.0;

float lastRain1min = 0.0;
float lastRain10min = 0.0;
float lastRainHourly = 0.0;
float lastRainDaily = 0.0;

unsigned long lastPulseTime = 0;
unsigned long lastSaveTime = 0;

int last1min = -1;
int last10min = -1;
int lastHour = -1;
int lastDay = -1;

// ======== อ่านเวลาจาก NTP และจัดการการรีเซ็ต ========
void rainTimer() {
  if (timeinfo.tm_year == 0) return; // หากยังไม่ได้เวลาจาก NTP ให้ข้ามไป
  
  minute = timeinfo.tm_min;
  hour   = timeinfo.tm_hour;
  day    = timeinfo.tm_mday;
  month  = timeinfo.tm_mon;

  // --- ตรวจจับช่วงเวลาใหม่ (แต่ต้อง skip ครั้งแรก) ---
  if (last1min >= 0 && minute != last1min) {
    lastRain1min=rain1min;
    rain1min = 0;
    Blynk.virtualWrite(V10,lastRain1min);
    Serial.printf("[Data]Rain:L1min=%.2f ",lastRain1min," is sent to cloud");
    Serial.println("---- Update/Reset 1-min rain ----");
    
  }
  if (last10min >= 0 && minute / 10 != last10min) {
    lastRain10min=rain10min;
    rain10min = 0;
    Blynk.virtualWrite(V6,lastRain10min);
    Serial.printf("[Data]Rain:L10min=%.2f ",lastRain10min," is sent to cloud");
    Serial.println("---- Update/Reset 10-min rain ----");
    
  }
  if (lastHour >= 0 && hour != lastHour) {
    lastRainHourly=rainHourly;
    rainHourly = 0;
    Blynk.virtualWrite(V7,lastRainHourly);
    Serial.printf("[Data]Rain:LHour=%.2f ",lastRainHourly," is sent to cloud");
    Serial.println("---- Update/Reset hourly rain ----");
  }
  if (lastDay >= 0 && day != lastDay) {
    lastRainDaily=rainDaily;
    rainDaily = 0;
    Blynk.virtualWrite(V8,lastRainDaily);
    Serial.printf("[Data]Rain:LDay=%.2f ",lastRainDaily," is sent to cloud");
    Serial.println("---- Update/Reset daily rain ----");
  }

  // --- อัปเดตเวลาไว้ใช้รอบต่อไป ---
  last1min = minute;
  last10min = minute / 10;
  lastHour = hour;
  lastDay = day;
}

// ======== Task อ่าน Rain Gauge ========
void RainTask(void *pvParameters) {
  pinMode(RAIN_PIN, INPUT_PULLUP);
  Serial.println("[RainTask] Running on Core 0...");
  Serial.printf("[RainTask] Start with prefs: 10min=%.2f | hourly=%.2f | daily=%.2f\n",
                rain10min, rainHourly, rainDaily);

  while (true) {
    int state = digitalRead(RAIN_PIN);
    if (state == LOW) {  // pulse active LOW
      
      unsigned long now = millis();
      if (now - lastPulseTime > DEBOUNCE_MS) {
        rain10min = rain10min+PULSE_MM;
        rainHourly += PULSE_MM;
        rainDaily += PULSE_MM;
        lastPulseTime = now;
        show1digit(rain10min);
        Serial.printf("[RainTask] +%.2f mm → 10min=%.2f | hourly=%.2f | daily=%.2f\n",
                      PULSE_MM, rain10min, rainHourly, rainDaily);
      }
      // รอจนกลับ HIGH
      while (digitalRead(RAIN_PIN) == LOW) {
        vTaskDelay(5 / portTICK_PERIOD_MS);
      }
    }

    // อัปเดตช่วงเวลา (NTP)
    rainTimer();

    // Auto Save ทุก 1 นาที
    unsigned long now = millis();
    if (now - lastSaveTime > SAVE_INTERVAL_MS) {
      Serial.printf("[AutoSave] Rain: 10min=%.2f | hourly=%.2f | daily=%.2f",rain10min, rainHourly, rainDaily);
      prefs.putFloat("rain10min", rain10min);
      prefs.putFloat("rainHourly", rainHourly);
      prefs.putFloat("rainDaily", rainDaily);
      lastSaveTime = now;
      Serial.println();
    }

    vTaskDelay(50 / portTICK_PERIOD_MS);
  }
}

BLYNK_CONNECTED() {
  Blynk.syncAll();
}
BLYNK_WRITE(V4)
{ 
  GuageHeight=param.asFloat();
  } 

void setup()
{ pinMode(DE_PIN, OUTPUT);
  pinMode(led_PIN, OUTPUT);
  pinMode(RAIN_PIN, INPUT_PULLUP);
  digitalWrite(led_PIN, HIGH);
  Serial.begin(115200);
  delay(100);
  Serial.println();
  Serial.println(F("=== System Boot ==="));
  Serial.print(F("Source Path: ")); Serial.println(sourcePath);
  Serial.print(F("Version    : ")); Serial.println(FWversion);
  Serial.print(F("Build Time : ")); Serial.println(buildTime);
  digitalWrite(led_PIN, LOW);  
  
  BlynkEdgent.begin();

  // Preferences
  prefs.begin("rain", false);
  rain10min  = prefs.getFloat("rain10min", 0.0);
  rainHourly = prefs.getFloat("rainHourly", 0.0);
  rainDaily  = prefs.getFloat("rainDaily", 0.0);

  Serial.printf("[Prefs] Loaded → 10min=%.2f | hourly=%.2f | daily=%.2f\n",
                rain10min, rainHourly, rainDaily);

  delay(500); // รอ prefs เสร็จแน่นอน
  
// ตั้งค่า NTP และรอ sync
  configTime(gmtOffset_sec, daylightOffset_sec, ntpServer);
  //struct tm timeinfo;
  getLocalTime(&timeinfo);
  Serial.print("Initialized NTC: ");
  Serial.print(hour);Serial.print(":");
  Serial.print(minute); 
  Serial.println();

  xTaskCreatePinnedToCore(
    RainTask,
    "RainTask",
    4096,
    NULL,
    1,
    NULL,
    0
  );
// **NEW: สร้าง Task สำหรับ Modbus/Sensor Read**
  xTaskCreatePinnedToCore(
    SensorReadTask, // ฟังก์ชันใหม่
    "SensorReadTask",
    8192, // เพิ่มขนาด Stack เป็น 8KB (เผื่อ Modbus)
    NULL,
    1,
    NULL,
    0 // รันบน Core 0
  );    
  //Modbus
  Serial1.begin(9600, SERIAL_8N1, RXpin, TXpin); // Rx, Tx
  node1.begin(1, Serial1); 
  node1.preTransmission(preTransmission);
  node1.postTransmission(postTransmission);
  node2.begin(2, Serial1); 
  node2.preTransmission(preTransmission);
  node2.postTransmission(postTransmission);
  node3.begin(3, Serial1); 
  node3.preTransmission(preTransmission);
  node3.postTransmission(postTransmission);
   
  display.setBrightness(0x0f); // ความสว่างสูงสุด
  
}

void loop() {
  
  BlynkEdgent.run();
  //TimerRead(5000);
    //readBME280_485_id1();
    //readDepth_485_id2();
  TimerPush(60000);


  currentMillis2 = millis();
  if (currentMillis2 - previousMillis2 >= 2000) {
    previousMillis2 = currentMillis2;
    
    // เลือกค่าที่จะแสดง
    switch(currentDisplay) {
      case 0:
        show2digit(depth);
        //Serial.print("Depth ");Serial.println(depth);
        break;
      case 1:
        show1digit(temp);
        //Serial.print("Temp ");Serial.println(temp);
        break;
      case 2:
        show1digit(humid);
        //Serial.print("Humid ");Serial.println(humid);
        break;
      case 3:
        show0digit(pressure);
        //Serial.print("Pressure ");Serial.println(pressure);
        break;
    }

    currentDisplay++;      // สลับค่า
    if(currentDisplay > 3) currentDisplay = 0;
  }
}
// ฟังก์ชัน Task ใหม่ สำหรับการอ่านเซนเซอร์และ Modbus
void SensorReadTask(void *pvParameters) {
    Serial.println("[SensorReadTask] Running on Core 0...");
    const TickType_t xDelay = 5000 / portTICK_PERIOD_MS; // 5000ms delay

    while (true) {
        Serial.println("[SensorReadTask] Start reading sensors...");
        
        // Modbus485 (ฟังก์ชันเดิม) 
        readBME280_485_id1();
        readDepth_485_id2();
        
        // **ปรับปรุง:** ย้าย getLocalTime มาที่นี่และปรับความถี่
        // ดึงเวลาทุกๆ 5 วินาที (หากต้องการ sync บ่อย) 
        // หรือพิจารณาย้ายไป TimerPush(60000) แทน
        getLocalTime(&timeinfo);

        // **สำคัญ:** ใช้ vTaskDelay แทนการ delay() ใน loop()
        vTaskDelay(xDelay); 
    }
}
unsigned long previousMillis,currentMillis;
void Timer(const unsigned long interval)
  { 
    currentMillis = millis();
    if (currentMillis - previousMillis >= interval) {
        previousMillis = currentMillis;
        
  //d...

   
    }  
    
  }

unsigned long previousMillis1,currentMillis1;
void TimerPush(const unsigned long interval)
  { 
    currentMillis1 = millis();
    if (currentMillis1 - previousMillis1 >= interval) {
        previousMillis1 = currentMillis1;
      
      Blynk.virtualWrite(V1,temp);
      Blynk.virtualWrite(V2,humid);
      Blynk.virtualWrite(V3,pressure_mBar);
      Blynk.virtualWrite(V5,depth);
      //Blynk.virtualWrite(V6,lastRain10min);
      //Blynk.virtualWrite(V7,lastRainHourly);
      //Blynk.virtualWrite(V8,lastRainDaily); 
      
      Serial.println("[Data] is sent to cloud");    

    }   
  }

void TM1637display(const long interval){
  
  currentMillis2 = millis();
  if (currentMillis - previousMillis >= interval) {
    previousMillis = currentMillis;
    
    switch(currentDisplay) {
      case 0:
        show2digit(depth);
        break;
      case 1:
        show1digit(temp);
        break;
      case 2:
        show1digit(humid);
        break;
      case 3:
        show0digit(pressure);
        break;
    }

    currentDisplay++;
    if(currentDisplay > 3) currentDisplay = 0;
  }
}
void readBME280_485_id1(){
  uint8_t result1;
  float BME280value1,BME280value2,BME280value3;
  result1 = node1.readHoldingRegisters(0, 4); // Adjust the starting address as needed
    if (result1 == node1.ku8MBSuccess) {
    BME280_status=1;
    BME280value1 = node1.getResponseBuffer(0); 
    BME280value2 = node1.getResponseBuffer(1);
    BME280value3 = node1.getResponseBuffer(2);
    temp= BME280value2/10.0;
    humid= BME280value1/10.0;
    pressure=BME280value3/1.0;
    pressure_mBar=pressure/1000.0;
    Serial.print("id1 BME280 Received data: T ");
    Serial.print(temp);
    Serial.print(" ,H ");
    Serial.print(humid);
    Serial.print(" ,P ");
    Serial.println(pressure);
  } else {
    BME280_status=0;
    Serial.print("Error id1,BME280 Modbus: ");
    Serial.println(result1);
   }
   vTaskDelay(pdMS_TO_TICKS(1));
 }
void readDepth_485_id2(){
  uint8_t result2;
  float Depthvalue1,Depthvalue2,Depthvalue3,Depthvalue4;
  result2 = node2.readHoldingRegisters(0, 4); // Adjust the starting address as needed
    if (result2 == node2.ku8MBSuccess) {
    Depth_status=1;
    Depthvalue1 = node2.getResponseBuffer(0); 
    Depthvalue2 = node2.getResponseBuffer(1); 
    Depthvalue3 = node2.getResponseBuffer(2); 
    Depthvalue4 = node2.getResponseBuffer(3);
    float data_mA=Depthvalue4/10.0;
    float distance_m=((data_mA*60.985)-218.6)/100.0;
    if(distance_m<0){
      distance_m=0;
      }
    if(distance_m>10.0){
      distance_m=10.0;
      }
    //depth=GuageHeight-distance_m;
    depth=distance_m;
    
    Serial.print("id2, Depth Received data: ");
    Serial.println(depth,3);

  } else {
    Depth_status=0;
    Serial.print("Error id2 Modbus: ");
    Serial.println(result2);
   }
   vTaskDelay(pdMS_TO_TICKS(1));
 }
void show2digit(float value) {
  uint8_t data[4] = {0,0,0,0};

  // คูณ 100 แล้วปัดเป็น int เช่น 6.12 → 612
  int scaled = (int)round(value * 100);

  int d1 = (scaled / 1000) % 10;  // หลักพัน
  int d2 = (scaled / 100) % 10;   // หลักร้อย
  int d3 = (scaled / 10) % 10;    // หลักสิบ
  int d4 = scaled % 10;           // หลักหน่วย

  if(scaled >= 1000) {
    // xx.xx (มีหลักสิบขึ้นไป เช่น 12.34 → "12.34")
    data[0] = display.encodeDigit(d1);
    data[1] = display.encodeDigit(d2) | 0x80; // จุดทศนิยม
    data[2] = display.encodeDigit(d3);
    data[3] = display.encodeDigit(d4);
  } else {
    // x.xx (เช่น 6.12 → "6.12")
    data[0] = 0; // เว้นว่าง
    data[1] = display.encodeDigit(d2) | 0x80; // จุดทศนิยม หลังหลักเต็ม
    data[2] = display.encodeDigit(d3);
    data[3] = display.encodeDigit(d4);
  }

  display.setSegments(data);
}

// แสดง Temp (float 1 ตำแหน่งทศนิยม) ชิดขวา
void show1digit(float value) {
  uint8_t data[4] = {0,0,0,0};

  // คูณ 10 แล้วปัดเป็น int เช่น 32.1 → 321
  int scaled = (int)round(value * 10);

  int d1 = (scaled / 1000) % 10;  // หลักพัน
  int d2 = (scaled / 100) % 10;   // หลักร้อย
  int d3 = (scaled / 10) % 10;    // หลักสิบ
  int d4 = scaled % 10;           // หลักหน่วย

  if(scaled >= 1000) {
    // xxx.x
    data[0] = display.encodeDigit(d1);
    data[1] = display.encodeDigit(d2);
    data[2] = display.encodeDigit(d3) | 0x80; // จุดทศนิยม
    data[3] = display.encodeDigit(d4);
  } else if(scaled >= 100) {
    // xx.x
    data[0] = 0; // เว้นว่าง
    data[1] = display.encodeDigit(d2);
    data[2] = display.encodeDigit(d3) | 0x80;
    data[3] = display.encodeDigit(d4);
  } else {
    // x.x
    data[0] = 0;
    data[1] = 0;
    data[2] = display.encodeDigit(d3) | 0x80;
    data[3] = display.encodeDigit(d4);
  }

  display.setSegments(data);
}

// แสดง Humid (int) ชิดขวา
void show0digit(int value) {
  uint8_t data[4] = {0,0,0,0};

  if (value >= 1000) {
    data[0] = display.encodeDigit((value / 1000) % 10);
    data[1] = display.encodeDigit((value / 100) % 10);
    data[2] = display.encodeDigit((value / 10) % 10);
    data[3] = display.encodeDigit(value % 10);
  } else if (value >= 100) {
    data[0] = 0;
    data[1] = display.encodeDigit((value / 100) % 10);
    data[2] = display.encodeDigit((value / 10) % 10);
    data[3] = display.encodeDigit(value % 10);
  } else if (value >= 10) {
    data[0] = 0;
    data[1] = 0;
    data[2] = display.encodeDigit((value / 10) % 10);
    data[3] = display.encodeDigit(value % 10);
  } else { // value < 10
    data[0] = 0;
    data[1] = 0;
    data[2] = 0;
    data[3] = display.encodeDigit(value);
  }

  display.setSegments(data);
}
void showFloatAuto(float value) {
  uint8_t data[4] = {0,0,0,0};

  if (value < 10) {          // x.xxx
    int scaled = (int)round(value * 1000);
    data[0] = display.encodeDigit((scaled/1000)%10) | 0x80;
    data[1] = display.encodeDigit((scaled/100)%10);
    data[2] = display.encodeDigit((scaled/10)%10);
    data[3] = display.encodeDigit(scaled%10);
  } else if (value < 100) {  // xx.xx
    int scaled = (int)round(value * 100);
    data[0] = display.encodeDigit((scaled/1000)%10);
    data[1] = display.encodeDigit((scaled/100)%10) | 0x80;
    data[2] = display.encodeDigit((scaled/10)%10);
    data[3] = display.encodeDigit(scaled%10);
  } else if (value < 1000) { // xxx.x
    int scaled = (int)round(value * 10);
    data[0] = display.encodeDigit((scaled/1000)%10);
    data[1] = display.encodeDigit((scaled/100)%10);
    data[2] = display.encodeDigit((scaled/10)%10) | 0x80;
    data[3] = display.encodeDigit(scaled%10);
  } else {                   // ≥1000
    int intPart = (int)round(value);
    data[0] = display.encodeDigit((intPart/1000)%10);
    data[1] = display.encodeDigit((intPart/100)%10);
    data[2] = display.encodeDigit((intPart/10)%10);
    data[3] = display.encodeDigit(intPart%10);
  }

  display.setSegments(data);
}
