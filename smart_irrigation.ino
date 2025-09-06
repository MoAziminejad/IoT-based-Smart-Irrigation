#define BLYNK_TEMPLATE_ID "TMPL625x5DD5k"
#define BLYNK_TEMPLATE_NAME "irrigation iot"
#define BLYNK_AUTH_TOKEN "2mPswWyo1w4BmPE8NE4qKZOZsBgwzHIK"

#include <BlynkSimpleEsp8266.h>
#include <BH1750.h>
#include <Wire.h>

char auth[] = "2mPswWyo1w4BmPE8NE4qKZOZsBgwzHIK";
char ssid[] = "Mmd amin";
char pass[] = "amin009800";

// --- تعریف پین‌های مجازی ---
#define VIRTUAL_PIN_SOIL_MOISTURE V0
#define VIRTUAL_PIN_LIGHT V2
#define VIRTUAL_PIN_RAIN V3
#define VIRTUAL_PIN_MOISTURE_THRESHOLD V4
#define VIRTUAL_PIN_WATER_LEVEL V5
#define VIRTUAL_PIN_IRRIGATION_SWITCH V6
#define VIRTUAL_PIN_AUTO_SWITCH V7
#define VIRTUAL_PIN_VALVE2_SWITCH V8
#define VIRTUAL_PIN_VALVE3_SWITCH V9
#define VIRTUAL_PIN_DISTANCE V10

// --- تعریف پین‌های سخت‌افزاری ---
#define ANALOG_PIN A0
#define RAIN_SENSOR_PIN 2
#define PUMP_RELAY_PIN 14
#define VALVE_1_RELAY_PIN 12
#define VALVE_2_RELAY_PIN 13
#define VALVE_3_RELAY_PIN 15
#define ULTRASONIC_TRIG_PIN 1
#define ULTRASONIC_ECHO_PIN 3

const int TANK_HEIGHT_CM = 15;

BH1750 lightMeter;

// --- متغیرهای سراسری ---
bool isIrrigating = false;
unsigned long irrigationStartTime = 0;
const long irrigationDuration = 7000;
int soilMoistureThreshold = 30;
int waterLevelThreshold = 20;
unsigned long lastAutoCheckTime = 0;
const long autoCheckInterval = 15000;
bool isAutoIrrigationEnabled = false;
int currentWaterPercentage = 0;

// <<-- جدید: متغیر برای زمان‌بندی تأخیر پمپ ---
unsigned long valveOpenTime = 0;
const long pumpStartDelay = 2000; // تأخیر ۲ ثانیه‌ای برای روشن شدن پمپ

BLYNK_CONNECTED() {
  Blynk.syncVirtual(VIRTUAL_PIN_AUTO_SWITCH);
  Blynk.syncVirtual(VIRTUAL_PIN_VALVE2_SWITCH);
  Blynk.syncVirtual(VIRTUAL_PIN_VALVE3_SWITCH);
  Blynk.syncVirtual(VIRTUAL_PIN_WATER_LEVEL);
}

void setup() {
  Serial.begin(115200);
  Blynk.begin(auth, ssid, pass);
  
  Wire.begin();
  int retries = 5;
  while (retries > 0) {
    if (lightMeter.begin(BH1750::CONTINUOUS_HIGH_RES_MODE)) { break; }
    retries--;
    delay(500);
  }

  pinMode(PUMP_RELAY_PIN, OUTPUT);
  pinMode(VALVE_1_RELAY_PIN, OUTPUT);
  pinMode(VALVE_2_RELAY_PIN, OUTPUT);
  pinMode(VALVE_3_RELAY_PIN, OUTPUT);
  controlRelay(PUMP_RELAY_PIN, false);
  controlRelay(VALVE_1_RELAY_PIN, false);
  controlRelay(VALVE_2_RELAY_PIN, false);
  controlRelay(VALVE_3_RELAY_PIN, false);
  
  pinMode(RAIN_SENSOR_PIN, INPUT);
  pinMode(ULTRASONIC_TRIG_PIN, OUTPUT);
  pinMode(ULTRASONIC_ECHO_PIN, INPUT);
}

void controlRelay(int pin, bool state) { if (state) { digitalWrite(pin, LOW); } else { digitalWrite(pin, HIGH); } }

void handleIrrigation() {
  if (isIrrigating) {
    int currentMoisture = map(analogRead(ANALOG_PIN), 0, 1023, 100, 0);
    int rainState = digitalRead(RAIN_SENSOR_PIN);
    bool stopConditionMet = false;

    if (currentWaterPercentage < waterLevelThreshold) {
      stopConditionMet = true;
    } else if (currentMoisture >= (soilMoistureThreshold + 5)) {
      stopConditionMet = true;
    } else if (rainState == LOW) {
      stopConditionMet = true;
    } else if (millis() - irrigationStartTime >= irrigationDuration) {
      stopConditionMet = true;
    }
    
    if (stopConditionMet) {
      isIrrigating = false;
    }
  }
  
  // <<-- اصلاح شده: منطق کنترل پمپ و شیر برقی ---
  if (isIrrigating) {
    // شیر برقی همیشه در طول آبیاری باز است
    controlRelay(VALVE_1_RELAY_PIN, true);
    
    // پمپ فقط پس از گذشت زمان تأخیر روشن می‌شود
    if (millis() - valveOpenTime >= pumpStartDelay) {
      controlRelay(PUMP_RELAY_PIN, true);
    }
  } else {
    // وقتی آبیاری متوقف است، هر دو خاموش می‌شوند
    controlRelay(PUMP_RELAY_PIN, false);
    controlRelay(VALVE_1_RELAY_PIN, false);
  }
}

// <<-- جدید: تابعی برای شروع فرآیند آبیاری ---
void startIrrigationProcess() {
  if (!isIrrigating && currentWaterPercentage >= waterLevelThreshold) {
    isIrrigating = true;
    irrigationStartTime = millis(); // تایمر کل مدت آبیاری
    valveOpenTime = millis();       // تایمر تأخیر پمپ
  }
}

void loop() {
  Blynk.run();
  
  if (isAutoIrrigationEnabled) {
    if (millis() - lastAutoCheckTime >= autoCheckInterval) {
      lastAutoCheckTime = millis();
      int currentMoisture = map(analogRead(ANALOG_PIN), 0, 1023, 100, 0);
      int rainState = digitalRead(RAIN_SENSOR_PIN);
      if (currentMoisture < soilMoistureThreshold && rainState == HIGH) {
        startIrrigationProcess();
      }
    }
  }

  handleIrrigation();

  static unsigned long lastBlynkSendTime = 0;
  if (millis() - lastBlynkSendTime >= 2000) {
    lastBlynkSendTime = millis();
    Blynk.virtualWrite(VIRTUAL_PIN_SOIL_MOISTURE, map(analogRead(ANALOG_PIN), 0, 1023, 100, 0));
    
    float lux = lightMeter.readLightLevel();
    if (lux >= 0) {
      Blynk.virtualWrite(VIRTUAL_PIN_LIGHT, lux);
    }
    
    if (digitalRead(RAIN_SENSOR_PIN) == LOW) {
      Blynk.virtualWrite(VIRTUAL_PIN_RAIN, "باران می بارد 🌧️");
    } else {
      Blynk.virtualWrite(VIRTUAL_PIN_RAIN, "آفتابی ☀️");
    }

    digitalWrite(ULTRASONIC_TRIG_PIN, LOW);
    delayMicroseconds(2);
    digitalWrite(ULTRASONIC_TRIG_PIN, HIGH);
    delayMicroseconds(10);
    digitalWrite(ULTRASONIC_TRIG_PIN, LOW);
    long duration = pulseIn(ULTRASONIC_ECHO_PIN, HIGH, 25000);
    int distance_cm = duration * 0.034 / 2;
    int water_level_cm = TANK_HEIGHT_CM - distance_cm;
    int water_percentage = map(water_level_cm, 0, TANK_HEIGHT_CM, 0, 100);
    currentWaterPercentage = constrain(water_percentage, 0, 100);
    Blynk.virtualWrite(VIRTUAL_PIN_DISTANCE, currentWaterPercentage);
  }
}

BLYNK_WRITE(V4) { soilMoistureThreshold = param.asInt(); }
BLYNK_WRITE(V5) { waterLevelThreshold = param.asInt(); }
BLYNK_WRITE(V6) { 
  if (param.asInt() == 1) {
    startIrrigationProcess();
  } else {
    isIrrigating = false;
  }
}
BLYNK_WRITE(V7) { isAutoIrrigationEnabled = (param.asInt() == 1); }
BLYNK_WRITE(V8) { controlRelay(VALVE_2_RELAY_PIN, param.asInt() == 1); }
BLYNK_WRITE(V9) { controlRelay(VALVE_3_RELAY_PIN, param.asInt() == 1); }