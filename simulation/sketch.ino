// =========================================================
// Microgrid / Solar Load Controller (Final Wokwi Build)
// Arduino Uno + I2C 16x2 LCD (0x27) + DS18B20 + Wokwi LDR
// =========================================================

#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <math.h>

// I2C 16x2 LCD at address 0x27 (A4=SDA, A5=SCL)
LiquidCrystal_I2C lcd(0x27, 16, 2);

// Pin Map (Matched to diagram.json)
const byte DEMAND_PIN = A0;  // Left slide potentiometer
const byte BATT_PIN   = A1;  // Right slide potentiometer
const byte LIGHT_PIN  = A2;  // Wokwi LDR module AO pin
const byte TEMP_PIN   = A3;  // DS18B20 DQ (with 4.7k pull-up to 5V)

const byte MED_PIN    = 6;   // LED 1 (leftmost)
const byte COMM_PIN   = 5;   // LED 2
const byte LIGHTS_PIN = 4;   // LED 3
const byte CHG_PIN    = 3;   // LED 4 (rightmost)
const byte BUZZER     = 8;   // Buzzer +

// DS18B20 Sensor
OneWire oneWire(TEMP_PIN);
DallasTemperature tempSensor(&oneWire);

// Priority Loads (0 = highest priority, 3 = lowest)
const byte NUM_LOADS    = 4;
const byte CHARGING_IDX = 3;
const char* LOAD_NAME[NUM_LOADS] = {
  "Medical",
  "Communication",
  "Lighting",
  "Device charging"
};
const int  LOAD_W[NUM_LOADS]   = { 20, 15, 25, 30 };
const byte LOAD_PIN[NUM_LOADS] = { MED_PIN, COMM_PIN, LIGHTS_PIN, CHG_PIN };

// Power & Thermal Parameters
const float PANEL_MAX_W = 100.0;
const float BATT_MAX_W  = 90.0;
const float TEMP_COEFF  = 0.004;
const float COOLING_W   = 10.0;

// Wokwi Photoresistor Module Constants (RL10 = 50 kOhm, Gamma = 0.7)
const float LDR_GAMMA     = 0.7;
const float LDR_RL10      = 50.0;
const float LUX_NIGHT_MAX = 50.0;
const float LUX_MORN_MAX  = 500.0;
const float LUX_EVEN_MAX  = 5000.0;

// Timing Intervals (ms)
const unsigned long CTRL_INTERVAL_MS   = 250;
const unsigned long SERIAL_INTERVAL_MS = 1000;

unsigned long lastCtrlMs   = 0;
unsigned long lastSerialMs = 0;
unsigned long lastBeepMs   = 0;

// System State Flags
bool stormMode = false;
bool autoDemo  = false;
bool isNight   = false;

// LCD Diff Cache (prevents flicker)
char lastRow0[17] = "";
char lastRow1[17] = "";

// =========================================================
// Convert Wokwi LDR Module AO Value to Lux
// =========================================================
float readLdrLux(int rawLight) {
  if (rawLight <= 2)    return 100000.0;
  if (rawLight >= 1020) return 0.0;
  float voltage = (rawLight / 1024.0) * 5.0;
  float denom   = 1.0 - (voltage / 5.0);
  if (denom <= 0.001)   return 0.0;
  float resistance = 2000.0 * voltage / denom;
  float lux = pow(LDR_RL10 * 1e3 * pow(10.0, LDR_GAMMA) / resistance, (1.0 / LDR_GAMMA));
  if (isnan(lux) || isinf(lux)) return 0.0;
  return constrain(lux, 0.0, 100000.0);
}

// =========================================================
// Flicker-Free 16x2 LCD Writer
// =========================================================
void lcdShowTwoLines(const char* topLine, const char* bottomLine, bool force = false) {
  char r0[17];
  char r1[17];
  snprintf(r0, sizeof(r0), "%-16.16s", topLine);
  snprintf(r1, sizeof(r1), "%-16.16s", bottomLine);

  if (force || strcmp(r0, lastRow0) != 0) {
    lcd.setCursor(0, 0);
    lcd.print(r0);
    strcpy(lastRow0, r0);
  }
  if (force || strcmp(r1, lastRow1) != 0) {
    lcd.setCursor(0, 1);
    lcd.print(r1);
    strcpy(lastRow1, r1);
  }
}

// =========================================================
// Non-Blocking Buzzer Alarm Driver
// =========================================================
void updateBuzzer(int alarmLevel, unsigned long nowMs) {
  unsigned long period = 0;
  int freq = 0;
  int dur  = 0;

  if (alarmLevel == 1) {        // Advisory
    period = 4000;
    freq   = 600;
    dur    = 100;
  } else if (alarmLevel == 3) { // Storm warning
    period = 2500;
    freq   = 800;
    dur    = 120;
  } else if (alarmLevel == 2) { // Critical alarm
    period = 600;
    freq   = 1000;
    dur    = 150;
  } else {
    noTone(BUZZER);
    return;
  }

  if (nowMs - lastBeepMs >= period) {
    lastBeepMs = nowMs;
    tone(BUZZER, freq, dur);
  }
}

// =========================================================
// Handle Serial Monitor Commands
// =========================================================
void checkSerialCommands() {
  while (Serial.available() > 0) {
    char c = (char)Serial.read();
    if (c == 'S' || c == 's') {
      stormMode = true;
      autoDemo  = false;
      Serial.println(F(">> MODE: STORM WARNING"));
    } else if (c == 'N' || c == 'n') {
      stormMode = false;
      autoDemo  = false;
      Serial.println(F(">> MODE: NORMAL"));
    } else if (c == 'A' || c == 'a') {
      autoDemo  = !autoDemo;
      stormMode = false;
      Serial.println(autoDemo ? F(">> MODE: AUTO DEMO ON") : F(">> MODE: AUTO DEMO OFF"));
    }
  }
}

// =========================================================
// Setup
// =========================================================
void setup() {
  Serial.begin(9600);
  Wire.begin();

  lcd.init();
  lcd.backlight();
  lcd.clear();

  tempSensor.begin();
  tempSensor.setResolution(9); // ~94 ms conversion

  for (byte i = 0; i < NUM_LOADS; i++) {
    pinMode(LOAD_PIN[i], OUTPUT);
    digitalWrite(LOAD_PIN[i], LOW);
  }
  pinMode(BUZZER, OUTPUT);

  char buf[17];
  lcdShowTwoLines("SELF TEST", "Starting...", true);
  Serial.println(F("SELF TEST START"));

  for (byte i = 0; i < NUM_LOADS; i++) {
    snprintf(buf, sizeof(buf), "LED: %-11.11s", LOAD_NAME[i]);
    lcdShowTwoLines("SELF TEST", buf);
    Serial.print(F("LED on: "));
    Serial.println(LOAD_NAME[i]);
    digitalWrite(LOAD_PIN[i], HIGH);
    delay(450);
    digitalWrite(LOAD_PIN[i], LOW);
  }

  lcdShowTwoLines("SELF TEST", "Buzzer");
  Serial.println(F("Buzzer beep"));
  tone(BUZZER, 1000, 300);
  delay(450);

  Serial.println(F("SELF TEST DONE"));
  Serial.println(F("Commands: S=storm  N=normal  A=auto demo"));
  Serial.println(F("--------------------"));
}

// =========================================================
// Main Loop
// =========================================================
void loop() {
  checkSerialCommands();

  unsigned long nowMs = millis();
  if (nowMs - lastCtrlMs < CTRL_INTERVAL_MS) {
    return;
  }
  lastCtrlMs = nowMs;

  // 1. Read Sliders & LDR
  int rawDemand = analogRead(DEMAND_PIN);
  int rawBatt   = analogRead(BATT_PIN);
  int rawLight  = analogRead(LIGHT_PIN);

  int demandW = map(rawDemand, 0, 1023, 20, 90);
  int battSoc = map(rawBatt, 0, 1023, 0, 100);
  float lux   = readLdrLux(rawLight);

  // 2. Read DS18B20 Temperature
  tempSensor.requestTemperatures();
  float rawTempC = tempSensor.getTempCByIndex(0);
  bool tempErr   = (rawTempC == DEVICE_DISCONNECTED_C || rawTempC < -100.0);
  float tempC    = tempErr ? 25.0 : constrain(rawTempC, -40.0, 124.0);

  // 3. Daylight Band Classification
  const char* dayTag = "NIGHT";
  int solarPct = 0;
  if (lux < LUX_NIGHT_MAX) {
    dayTag   = "NIGHT";
    solarPct = 0;
  } else if (lux < LUX_MORN_MAX) {
    dayTag   = "MORN";
    solarPct = 30;
  } else if (lux < LUX_EVEN_MAX) {
    dayTag   = "EVEN";
    solarPct = 50;
  } else {
    dayTag   = "SUNNY";
    solarPct = 100;
  }

  // 4. Optional Auto-Demo Override
  const char* demoPhaseName = "";
  if (autoDemo) {
    int phase = (nowMs / 8000) % 6;
    const char* names[6] = { "Morning", "Sunny peak", "Evening", "Night cold", "Hot day", "Crit heat" };
    const char* tags[6]  = { "MORN",    "SUNNY",      "EVEN",    "NIGHT",      "SUNNY",   "SUNNY" };
    const int   pcts[6]  = { 30,        100,          50,        0,            100,       100 };
    const int   socs[6]  = { 80,        85,           65,        45,           70,        60 };
    const float temps[6] = { 12.0,      30.0,         22.0,      -25.0,        60.0,      95.0 };

    demoPhaseName = names[phase];
    dayTag        = tags[phase];
    solarPct      = pcts[phase];
    battSoc       = socs[phase];
    tempC         = temps[phase];
    tempErr       = false;
    demandW       = 90;
    stormMode     = false;
  }

  isNight = (strcmp(dayTag, "NIGHT") == 0);

  // 5. Temperature Band Classification (-40 C to 124 C)
  const char* tempTag = "NORMAL";
  bool critCold = false;
  bool midCold  = false;
  bool hot      = false;
  bool critHot  = false;

  if (tempC >= 80.0) {
    tempTag = "CRIT HEAT";
    critHot = true;
    hot     = true;
  } else if (tempC >= 40.0) {
    tempTag = "HOT HEAT";
    hot     = true;
  } else if (tempC >= 20.0) {
    tempTag = "MID HEAT";
  } else if (tempC >= 0.0) {
    tempTag = "NORMAL";
  } else if (tempC >= -20.0) {
    tempTag = "MID COLD";
    midCold = true;
  } else {
    tempTag  = "CRIT COLD";
    critCold = true;
  }

  bool anyCold = critCold || midCold;

  // 6. Available Solar & Battery Power (W)
  float solarW = (solarPct * PANEL_MAX_W) / 100.0;
  if (stormMode)    solarW *= 0.3;
  if (tempC > 25.0) solarW *= (1.0 - TEMP_COEFF * (tempC - 25.0));
  if (solarW < 0.0) solarW = 0.0;

  float battStartW = (battSoc >= 5) ? BATT_MAX_W : 0.0;
  if (anyCold) battStartW *= 0.5;

  float solarLeftW = solarW;
  float battLeftW  = battStartW;

  // 7. Cooling Overhead During Hot / Critical Heat
  float coolUsedW = 0.0;
  if (hot) {
    coolUsedW = critHot ? (COOLING_W * 1.5) : COOLING_W;
    float fromSolarCool = (solarLeftW < coolUsedW) ? solarLeftW : coolUsedW;
    solarLeftW -= fromSolarCool;
    battLeftW  -= (coolUsedW - fromSolarCool);
    if (battLeftW < 0.0) battLeftW = 0.0;
  }

  // 8. Requested Load Tiers (20, 35, 60, 90 W)
  bool req[NUM_LOADS];
  int cumTierW = 0;
  for (byte i = 0; i < NUM_LOADS; i++) {
    cumTierW += LOAD_W[i];
    req[i]    = (demandW >= cumTierW);
  }

  // 9. Battery Tier Allowance by SOC
  int battAllowed = 0;
  if (battSoc >= 5)  battAllowed = 1;
  if (battSoc >= 15) battAllowed = 2;
  if (battSoc >= 25) battAllowed = 3;
  if (battSoc >= 40) battAllowed = 4;
  if (stormMode && battAllowed > 2) battAllowed = 2;

  // 10. Priority Load Allocation (Solar First, Then Battery)
  bool loadOn[NUM_LOADS];
  int servedW = 0;
  for (byte i = 0; i < NUM_LOADS; i++) {
    loadOn[i] = false;
    bool blocked = (!req[i]) || (hot && i == CHARGING_IDX);
    if (!blocked) {
      float needW     = (float)LOAD_W[i];
      float fromSolar = (solarLeftW < needW) ? solarLeftW : needW;
      float fromBatt  = needW - fromSolar;
      float battCapW  = (i < battAllowed) ? battLeftW : 0.0;

      if (fromBatt <= battCapW + 0.01) {
        loadOn[i]   = true;
        solarLeftW -= fromSolar;
        battLeftW  -= fromBatt;
        servedW    += LOAD_W[i];
      }
    }
    digitalWrite(LOAD_PIN[i], loadOn[i] ? HIGH : LOW);
  }

  // 11. Alarm Evaluation & Buzzer Control
  bool allServed      = true;
  bool essentialsFail = false;
  for (byte i = 0; i < NUM_LOADS; i++) {
    if (req[i] && !loadOn[i]) {
      allServed = false;
      if (i < 2) essentialsFail = true;
    }
  }

  int alarmLevel = 0;
  if (!allServed || midCold || hot)          alarmLevel = 1;
  if (stormMode)                             alarmLevel = 3;
  if (essentialsFail || critCold || critHot) alarmLevel = 2;

  updateBuzzer(alarmLevel, nowMs);

  // 12. Update 16x2 LCD
  const char* skyCol = stormMode ? "STORM" : dayTag;
  char lineTop[17];
  char lineBot[17];
  snprintf(lineTop, sizeof(lineTop), "%-10.10s%-6.6s", tempErr ? "TEMP ERR" : tempTag, skyCol);
  if (tempErr) {
    snprintf(lineBot, sizeof(lineBot), "S%-3dD%-3dB%-3dT-- ",
             (int)round(solarW), demandW, battSoc);
  } else {
    snprintf(lineBot, sizeof(lineBot), "S%-3dD%-3dB%-3dT%-3d",
             (int)round(solarW), demandW, battSoc, (int)round(tempC));
  }
  lcdShowTwoLines(lineTop, lineBot);

  // 13. Serial Monitor Diagnostics (Once per Second)
  if (nowMs - lastSerialMs >= SERIAL_INTERVAL_MS) {
    lastSerialMs = nowMs;
    float solarUsedW = solarW - solarLeftW;
    float battUsedW  = battStartW - battLeftW;

    if (autoDemo) {
      Serial.print(F("AUTO DEMO: "));
      Serial.println(demoPhaseName);
    }
    if (tempErr) {
      Serial.println(F("WARNING: DS18B20 not detected! Check A3 pull-up."));
    }
    Serial.println(lineTop);
    Serial.println(lineBot);
    Serial.print(F("Light raw/lux: "));
    Serial.print(rawLight);
    Serial.print(F(" / "));
    Serial.println(lux, 1);
    Serial.print(F("Solar W: "));
    Serial.print(solarW, 1);
    Serial.print(F(" | Demand W: "));
    Serial.print(demandW);
    Serial.print(F(" | Batt SOC: "));
    Serial.print(battSoc);
    Serial.println(F("%"));
    Serial.print(F("Supplied W: "));
    Serial.print(servedW);
    Serial.print(F(" (Solar "));
    Serial.print(solarUsedW, 1);
    Serial.print(F("W, Batt "));
    Serial.print(battUsedW, 1);
    Serial.println(F("W)"));

    if (hot) {
      Serial.print(F("Cooling: "));
      Serial.print(coolUsedW, 1);
      Serial.println(F(" W"));
    }
    for (byte i = 0; i < NUM_LOADS; i++) {
      Serial.print(LOAD_NAME[i]);
      Serial.print(F(": "));
      if (!req[i])        Serial.println(F("OFF"));
      else if (loadOn[i]) Serial.println(F("SUPPLIED"));
      else if (i < 2)     Serial.println(F("INTERRUPTED"));
      else                Serial.println(F("SHED"));
    }
    Serial.println(F("--------------------"));
  }
}