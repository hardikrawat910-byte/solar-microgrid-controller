// =========================================================
// Microgrid / Solar Load Controller (Arduino Uno + MCP23008)
// =========================================================

// Analog & Digital Pin Map
const int DEMAND_PIN = A0;
const int BATT_PIN   = A1;
const int LIGHT_PIN  = A2;
const int TEMP_PIN   = A3;

const int MED_PIN    = 3;
const int COMM_PIN   = 2;
const int LIGHTS_PIN = 4;
const int CHG_PIN    = 5;
const int BUZZER     = 6;

// Bit-banged I2C on A4 (SDA) and A5 (SCL) for MCP23008 LCD at 0x20
const int SDA_PIN    = A4;
const int SCL_PIN    = A5;
const byte LCD_WRITE = 0x40;
const byte MCP_IODIR = 0x00;
const byte MCP_GPIO  = 0x09;

// Priority Loads (0 = highest priority, 3 = lowest)
const int NUM_LOADS = 4;
const char* LOAD_NAME[NUM_LOADS] = {
  "Medical",
  "Communication",
  "Lighting",
  "Device charging"
};
const int LOAD_W[NUM_LOADS] = {20, 15, 25, 30};
int LOAD_PIN[NUM_LOADS];
const int CHARGING_IDX = 3;

// Power & Thermal Parameters
const float PANEL_MAX_W = 100.0;
const float BATT_MAX_W  = 90.0;
const float TEMP_COEFF  = 0.004;
const float COOLING_W   = 10.0;

// LDR thresholds matched to Tinkercad photoresistor (dark dot left -> sun right)
// Low rawLight = dark (NIGHT), High rawLight = bright (SUNNY)
const int LDR_NIGHT_MAX = 780;
const int LDR_MORN_MAX  = 915;
const int LDR_EVEN_MAX  = 952;

// System State Flags
bool stormMode = false;
bool autoDemo  = false;
bool isNight   = false;

// =========================================================
// Low-Level Bit-Banged I2C Helpers
// =========================================================
void i2cHigh(int pin) {
  pinMode(pin, INPUT_PULLUP);
}

void i2cLow(int pin) {
  digitalWrite(pin, LOW);
  pinMode(pin, OUTPUT);
}

void i2cStart() {
  i2cHigh(SDA_PIN);
  i2cHigh(SCL_PIN);
  i2cLow(SDA_PIN);
  i2cLow(SCL_PIN);
}

void i2cStop() {
  i2cLow(SDA_PIN);
  i2cHigh(SCL_PIN);
  i2cHigh(SDA_PIN);
}

void i2cWriteByte(byte data) {
  for (int bit = 7; bit >= 0; bit--) {
    if (bitRead(data, bit)) {
      i2cHigh(SDA_PIN);
    } else {
      i2cLow(SDA_PIN);
    }
    i2cHigh(SCL_PIN);
    i2cLow(SCL_PIN);
  }
  // ACK clock pulse
  i2cHigh(SDA_PIN);
  i2cHigh(SCL_PIN);
  i2cLow(SCL_PIN);
}

void mcpWriteReg(byte reg, byte val) {
  i2cStart();
  i2cWriteByte(LCD_WRITE);
  i2cWriteByte(reg);
  i2cWriteByte(val);
  i2cStop();
}

// =========================================================
// 16x2 LCD Driver (MCP23008)
// =========================================================
void lcdSendNibble(byte nibble, bool isData) {
  byte out = (byte)((nibble & 0x0F) << 3) | 0x80; // Backlight ON
  if (isData) {
    out |= 0x02; // RS = 1 for data
  }
  mcpWriteReg(MCP_GPIO, out | 0x04); // Enable pulse high
  mcpWriteReg(MCP_GPIO, out);        // Enable pulse low
}

void lcdSendByte(byte val, bool isData) {
  lcdSendNibble((byte)(val >> 4), isData);
  lcdSendNibble((byte)(val & 0x0F), isData);
}

void lcdCmd(byte cmd) {
  lcdSendByte(cmd, false);
  if (cmd == 0x01) {
    delay(5);
  }
}

void lcdInit() {
  i2cHigh(SDA_PIN);
  i2cHigh(SCL_PIN);
  delay(50);

  mcpWriteReg(MCP_IODIR, 0x00); // All pins output
  mcpWriteReg(MCP_GPIO, 0x80);

  lcdSendNibble(0x03, false);
  delay(5);
  lcdSendNibble(0x03, false);
  delay(5);
  lcdSendNibble(0x03, false);
  delay(1);
  lcdSendNibble(0x02, false); // 4-bit mode
  delay(1);

  lcdCmd(0x28); // 2 lines, 5x8 font
  lcdCmd(0x0C); // Display ON, cursor OFF
  lcdCmd(0x06); // Entry mode: increment cursor
  lcdCmd(0x01); // Clear display
}

void lcdWriteRow(int row, const char* msg) {
  byte addr = (row == 1) ? 0xC0 : 0x80;
  lcdCmd(addr);
  for (int i = 0; i < 16; i++) {
    if (msg[i] == '\0') {
      break;
    }
    lcdSendByte((byte)msg[i], true);
  }
}

void lcdShowTwoLines(const char* topLine, const char* bottomLine) {
  char r0[17];
  char r1[17];
  snprintf(r0, sizeof(r0), "%-16.16s", topLine);
  snprintf(r1, sizeof(r1), "%-16.16s", bottomLine);
  lcdWriteRow(0, r0);
  lcdWriteRow(1, r1);
}

// =========================================================
// Setup
// =========================================================
void setup() {
  Serial.begin(9600);
  lcdInit();

  LOAD_PIN[0] = MED_PIN;
  LOAD_PIN[1] = COMM_PIN;
  LOAD_PIN[2] = LIGHTS_PIN;
  LOAD_PIN[3] = CHG_PIN;

  for (int i = 0; i < NUM_LOADS; i++) {
    pinMode(LOAD_PIN[i], OUTPUT);
    digitalWrite(LOAD_PIN[i], LOW);
  }
  pinMode(BUZZER, OUTPUT);

  char buf[17];
  lcdShowTwoLines("SELF TEST", "Starting...");
  Serial.println("SELF TEST START");

  for (int i = 0; i < NUM_LOADS; i++) {
    snprintf(buf, sizeof(buf), "LED: %-11s", LOAD_NAME[i]);
    lcdShowTwoLines("SELF TEST", buf);
    Serial.print("LED on: ");
    Serial.println(LOAD_NAME[i]);
    digitalWrite(LOAD_PIN[i], HIGH);
    delay(600);
    digitalWrite(LOAD_PIN[i], LOW);
  }

  lcdShowTwoLines("SELF TEST", "Buzzer");
  Serial.println("Buzzer beep");
  tone(BUZZER, 1000, 300);
  delay(450);

  Serial.println("SELF TEST DONE");
  Serial.println("Commands: S=storm  N=normal  A=auto demo");
}

// =========================================================
// Main Loop
// =========================================================
void loop() {
  // Handle serial commands
  while (Serial.available() > 0) {
    char c = (char)Serial.read();
    if (c == 'S' || c == 's') {
      stormMode = true;
      autoDemo = false;
      Serial.println("STORM WARNING");
    } else if (c == 'N' || c == 'n') {
      stormMode = false;
      autoDemo = false;
      Serial.println("NORMAL");
    } else if (c == 'A' || c == 'a') {
      autoDemo = !autoDemo;
      stormMode = false;
      Serial.println(autoDemo ? "AUTO DEMO ON" : "AUTO DEMO OFF");
    }
  }

  // Read sensors
  int rawLight  = analogRead(LIGHT_PIN);
  int rawDemand = analogRead(DEMAND_PIN);
  int rawBatt   = analogRead(BATT_PIN);
  int rawTemp   = analogRead(TEMP_PIN);

  int demandW = map(rawDemand, 0, 1023, 20, 90);
  int battSoc = map(rawBatt, 0, 1023, 0, 100);
  float tempC = constrain((rawTemp * 5.0 / 1024.0 - 0.5) * 100.0, -40.0, 124.0);

  // 4-part slider: Dark dot (left) -> Sun icon (right)
  const char* dayTag = "NIGHT";
  int solarPct = 0;
  if (rawLight < LDR_NIGHT_MAX) {
    dayTag = "NIGHT";
    solarPct = 0;
  } else if (rawLight < LDR_MORN_MAX) {
    dayTag = "MORN";
    solarPct = 30;
  } else if (rawLight < LDR_EVEN_MAX) {
    dayTag = "EVEN";
    solarPct = 50;
  } else {
    dayTag = "SUNNY";
    solarPct = 100;
  }

  const char* demoPhaseName = "";
  if (autoDemo) {
    int phase = (millis() / 8000) % 6;
    const char* names[6] = {"Morning", "Sunny peak", "Evening", "Night cold", "Hot day", "Crit heat"};
    const char* tags[6]  = {"MORN",    "SUNNY",      "EVEN",    "NIGHT",      "SUNNY",   "SUNNY"};
    const int pcts[6]    = {30,        100,          50,        0,            100,       100};
    const int socs[6]    = {80,        85,           65,        45,           70,        60};
    const float temps[6] = {12.0,      30.0,         22.0,      -25.0,        60.0,      95.0};

    demoPhaseName = names[phase];
    dayTag   = tags[phase];
    solarPct = pcts[phase];
    battSoc  = socs[phase];
    tempC    = temps[phase];
    demandW  = 90;
    stormMode = false;
  }

  isNight = (strcmp(dayTag, "NIGHT") == 0);

  // Temperature bands (-40 C to 124 C)
  const char* tempTag = "NORMAL";
  bool critCold = false;
  bool midCold  = false;
  bool hot      = false;
  bool critHot  = false;

  if (tempC >= 80.0) {
    tempTag = "CRIT HEAT";
    critHot = true;
    hot = true;
  } else if (tempC >= 40.0) {
    tempTag = "HOT HEAT";
    hot = true;
  } else if (tempC >= 20.0) {
    tempTag = "MID HEAT";
  } else if (tempC >= 0.0) {
    tempTag = "NORMAL";
  } else if (tempC >= -20.0) {
    tempTag = "MID COLD";
    midCold = true;
  } else {
    tempTag = "CRIT COLD";
    critCold = true;
  }

  bool anyCold = critCold || midCold;

  // Solar power calculation (W)
  float solarW = (solarPct * PANEL_MAX_W) / 100.0;
  if (stormMode) {
    solarW *= 0.3;
  }
  if (tempC > 25.0) {
    solarW *= (1.0 - TEMP_COEFF * (tempC - 25.0));
  }
  if (solarW < 0.0) {
    solarW = 0.0;
  }

  // Battery power calculation (W)
  float battStartW = (battSoc >= 5) ? BATT_MAX_W : 0.0;
  if (anyCold) {
    battStartW *= 0.5;
  }

  float solarLeftW = solarW;
  float battLeftW  = battStartW;

  // Cooling power during hot / critical heat (solar first, then battery)
  float coolUsedW = 0.0;
  if (hot) {
    coolUsedW = critHot ? (COOLING_W * 1.5) : COOLING_W;
    float fromSolarCool = (solarLeftW < coolUsedW) ? solarLeftW : coolUsedW;
    solarLeftW -= fromSolarCool;
    battLeftW  -= (coolUsedW - fromSolarCool);
    if (battLeftW < 0.0) {
      battLeftW = 0.0;
    }
  }

  // Requested load tiers: 20, 35, 60, 90 W
  bool req[NUM_LOADS];
  int cumTierW = 0;
  for (int i = 0; i < NUM_LOADS; i++) {
    cumTierW += LOAD_W[i];
    req[i] = (demandW >= cumTierW);
  }

  // Battery allowed load tiers by SOC
  int battAllowed = 0;
  if (battSoc >= 5)  battAllowed = 1;
  if (battSoc >= 15) battAllowed = 2;
  if (battSoc >= 25) battAllowed = 3;
  if (battSoc >= 40) battAllowed = 4;
  if (stormMode && battAllowed > 2) {
    battAllowed = 2;
  }

  // Allocate loads by priority (solar first, then battery)
  bool loadOn[NUM_LOADS];
  for (int i = 0; i < NUM_LOADS; i++) {
    loadOn[i] = false;
    bool blocked = (!req[i]) || (hot && i == CHARGING_IDX);
    if (!blocked) {
      float needW = (float)LOAD_W[i];
      float fromSolar = (solarLeftW < needW) ? solarLeftW : needW;
      float fromBatt  = needW - fromSolar;
      float battCapW  = (i < battAllowed) ? battLeftW : 0.0;

      if (fromBatt <= battCapW + 0.01) {
        loadOn[i] = true;
        solarLeftW -= fromSolar;
        battLeftW  -= fromBatt;
      }
    }
    digitalWrite(LOAD_PIN[i], loadOn[i] ? HIGH : LOW);
  }

  // Check if all requested loads or essential loads (0 and 1) were missed
  bool allServed = true;
  bool essentialsFail = false;
  for (int i = 0; i < NUM_LOADS; i++) {
    if (req[i] && !loadOn[i]) {
      allServed = false;
      if (i < 2) {
        essentialsFail = true;
      }
    }
  }

  // Alarm level: 0=none, 1=advisory, 2=critical, 3=storm
  int alarmLevel = 0;
  if (!allServed || midCold || hot) {
    alarmLevel = 1;
  }
  if (stormMode) {
    alarmLevel = 3;
  }
  if (essentialsFail || critCold || critHot) {
    alarmLevel = 2;
  }

  // Buzzer pattern
  unsigned long secNow = millis() / 1000;
  int freq = 0;
  int dur  = 0;
  if (alarmLevel == 1 && (secNow % 4) == 0) {
    freq = 600;
    dur = 100;
  }
  if (alarmLevel == 3 && (secNow % 3) == 0) {
    freq = 800;
    dur = 120;
  }
  if (alarmLevel == 2) {
    freq = 1000;
    dur = 150;
  }

  if (freq > 0) {
    tone(BUZZER, freq, dur);
  } else {
    noTone(BUZZER);
  }

  // LCD output (strictly <= 16 chars per line)
  const char* skyCol = stormMode ? "STORM" : dayTag;
  char lineTop[17];
  char lineBot[17];
  snprintf(lineTop, sizeof(lineTop), "%-10s%-6s", tempTag, skyCol);
  snprintf(lineBot, sizeof(lineBot), "S%-3dD%-3dB%-3dT%-3d",
           (int)solarW, demandW, battSoc, (int)tempC);
  lcdShowTwoLines(lineTop, lineBot);

  // Serial Monitor diagnostics
  int servedW = 0;
  for (int i = 0; i < NUM_LOADS; i++) {
    if (loadOn[i]) {
      servedW += LOAD_W[i];
    }
  }
  float solarUsedW = solarW - solarLeftW;
  float battUsedW  = battStartW - battLeftW;

  if (autoDemo) {
    Serial.print("AUTO DEMO: ");
    Serial.println(demoPhaseName);
  }
  Serial.println(lineTop);
  Serial.println(lineBot);
  Serial.print("Light raw: ");
  Serial.println(rawLight);
  Serial.print("Day part: ");
  Serial.println(dayTag);
  Serial.print("Temp band: ");
  Serial.println(tempTag);
  Serial.print("Solar output W: ");
  Serial.println(solarW);
  Serial.print("Battery SOC percent: ");
  Serial.println(battSoc);
  Serial.print("Temperature C: ");
  Serial.println(tempC);
  Serial.print("Demand W: ");
  Serial.println(demandW);
  Serial.print("Loads supplied W: ");
  Serial.println(servedW);
  Serial.print("From solar W: ");
  Serial.println(solarUsedW);
  Serial.print("From battery W: ");
  Serial.println(battUsedW);
  if (hot) {
    Serial.print("Cooling: ");
    Serial.print(coolUsedW);
    Serial.println(" W");
  }
  for (int i = 0; i < NUM_LOADS; i++) {
    Serial.print(LOAD_NAME[i]);
    Serial.print(": ");
    if (!req[i]) {
      Serial.println("OFF");
    } else if (loadOn[i]) {
      Serial.println("SUPPLIED");
    } else if (i < 2) {
      Serial.println("INTERRUPTED");
    } else {
      Serial.println("SHED");
    }
  }
  Serial.println("--------------------");

  delay(1000);
}