# Solar Microgrid & Load Controller

An **Arduino Uno R3** solar microgrid controller with priority-based load shedding, thermal derating and battery cold-weather protection, storm mode override, a custom bit-banged **MCP23008 I2C 16×2 LCD** driver, and multi-level piezo alarm signaling.

![Circuit Overview](images/circuit_overview.png)

---

## Key Features

- **Priority-Based Load Allocation (Solar-First, Battery-Second):** Dynamically serves 4 tiered DC loads (`Medical` 20 W, `Communication` 15 W, `Lighting` 25 W, `Device charging` 30 W) by drawing from solar generation (`100 W` max) before tapping the battery (`90 W` max), enforcing battery State-of-Charge (SOC) tier limits.
- **6 Thermal Operating Bands (`-40°C` to `124°C`):** Reads a TMP36 analog temperature sensor to apply solar panel thermal derating (`0.4%/°C` above `25°C`), halve battery discharge capacity in cold conditions (`< 0°C`), allocate active cooling loads (`10 W`–`15 W`) in heat events (`>= 40°C`), and shed non-essential device charging during overheating.
- **4-Stage LDR Solar Mapping:** Classifies ambient light from a photoresistor voltage divider into `NIGHT` (0%), `MORN` (30%), `EVEN` (50%), and `SUNNY` (100%) generation tiers.
- **Custom Bit-Banged MCP23008 I2C LCD Driver:** Implements low-level open-drain I2C signaling on `A4`/`A5` without external LCD libraries to drive a `0x20` MCP23008-backed 16×2 character display in 4-bit mode.
- **Multi-Level Piezo Buzzer Alerts:** Differentiates normal operation, advisory shedding/thermal warnings (`600 Hz`), storm warnings (`800 Hz`), and critical essential-load or extreme-temperature faults (`1000 Hz`).
- **Interactive Serial Control & Built-In Self-Test:** Runs a startup LED/buzzer self-test and accepts live `9600` baud commands (`S` for Storm Mode, `N` for Normal Mode, `A` to toggle the 6-phase Auto Demo).

---

## Repository Structure

```text
solar-microgrid-controller/
├── .gitignore
├── README.md
├── firmware/
│   └── Microgrid_and_Solar_Load_Controller.ino
├── hardware/
│   ├── bom.csv
│   ├── solar_microgrid.brd
│   └── solar_microgrid_schematic.pdf
└── images/
    ├── circuit_overview.png
    ├── circuit_tinkercad_export.png
    ├── circuit_wiring_legend.png
    ├── led_priority_closeup.png
    └── states/
        ├── state_crit_cold_even.png
        ├── state_crit_cold_night.png
        ├── state_crit_cold_sunny.png
        ├── state_crit_heat_even.png
        ├── state_crit_heat_night.png
        ├── state_crit_heat_sunny.png
        ├── state_normal_even.png
        ├── state_normal_night.png
        └── state_normal_sunny.png
```

---

## Hardware & Pin Mapping

Verified directly against [`firmware/Microgrid_and_Solar_Load_Controller.ino`](firmware/Microgrid_and_Solar_Load_Controller.ino):

| Component / Signal | Firmware Constant | Arduino Pin | Function / Rating |
| :--- | :--- | :--- | :--- |
| Load Demand Potentiometer (`Rpot1`/`Rpot2`) | `DEMAND_PIN` | `A0` | Maps `0–1023` to `20–90 W` load demand |
| Battery SOC Potentiometer (`Rpot1`/`Rpot2`) | `BATT_PIN` | `A1` | Maps `0–1023` to `0–100%` battery SOC |
| Photoresistor / LDR (`R6` + `RLDR`) | `LIGHT_PIN` | `A2` | Solar irradiance sensing (`NIGHT` / `MORN` / `EVEN` / `SUNNY`) |
| Temperature Sensor (`U3` TMP36) | `TEMP_PIN` | `A3` | Ambient temperature (`-40°C` to `124°C`) |
| I2C Data (`U2` MCP23008 LCD `0x20`) | `SDA_PIN` | `A4` | Bit-banged I2C SDA |
| I2C Clock (`U2` MCP23008 LCD `0x20`) | `SCL_PIN` | `A5` | Bit-banged I2C SCL |
| Communication Load LED (Priority 1, `15 W`) | `COMM_PIN` | `D2` | Essential communication indicator (Green LED, `DMEDICAL` in BOM) |
| Medical Load LED (Priority 0, `20 W`) | `MED_PIN` | `D3` | Highest-priority essential medical indicator (Yellow LED, `D3` in BOM) |
| Lighting Load LED (Priority 2, `25 W`) | `LIGHTS_PIN` | `D4` | General lighting indicator (Blue LED, `D2` in BOM) |
| Device Charging Load LED (Priority 3, `30 W`) | `CHG_PIN` | `D5` | Lowest-priority charging indicator (Red LED, `D1` in BOM) |
| Piezo Buzzer (`PIEZO1`) | `BUZZER` | `D6` | Multi-level audible status/fault alarm |

| LED Priority Close-Up | Circuit Wiring Color Guide |
| :---: | :---: |
| ![LED Priority Close-Up](images/led_priority_closeup.png) | ![Circuit Wiring Legend](images/circuit_wiring_legend.png) |

**Wiring Legend:**
- **Black:** Ground (`GND`)
- **Red:** Power (`5V`)
- **Green:** Digital LED load outputs (`D2`–`D5`) & potentiometer wipers (`A0`–`A1`)
- **Turquoise:** Sensor & display lines (I2C LCD `A4`–`A5`, LDR `A2`, TMP36 `A3`)

---

## Bill of Materials (BOM)

Generated from [`hardware/bom.csv`](hardware/bom.csv):

| Designator(s) | Qty | Component |
| :--- | :---: | :--- |
| `2` | 1 | Breadboard |
| `R1, R2, R3, R4` | 4 | 220 Ω Resistor |
| `RLDR` | 1 | 10 kΩ Resistor |
| `D1` | 1 | Red LED |
| `D2` | 1 | Blue LED |
| `D3` | 1 | Yellow LED |
| `DMEDICAL` | 1 | Green LED |
| `PIEZO1` | 1 | Piezo |
| `U1` | 1 | Arduino Uno R3 |
| `U2` | 1 | MCP23008-based, 32 (`0x20`) LCD 16 × 2 (I2C) |
| `R6` | 1 | Photoresistor |
| `U3` | 1 | Temperature Sensor [TMP36] |
| `Rpot1, Rpot2` | 2 | 250 kΩ Potentiometer |

**Hardware Design Exports:**
- Schematic PDF: [`hardware/solar_microgrid_schematic.pdf`](hardware/solar_microgrid_schematic.pdf)
- EAGLE Board Layout: [`hardware/solar_microgrid.brd`](hardware/solar_microgrid.brd)
- Tinkercad Circuit Export: [`images/circuit_tinkercad_export.png`](images/circuit_tinkercad_export.png)

---

## Thermal & Solar Control Logic

### 1. LDR Solar Irradiance Tiers (`PANEL_MAX_W = 100.0 W`)

| Raw ADC (`LIGHT_PIN`) | Sky Tag | Solar Output | Nominal Power |
| :--- | :--- | :---: | :---: |
| `< 780` (`LDR_NIGHT_MAX`) | `NIGHT` | `0%` | `0 W` |
| `780 – 914` (`< LDR_MORN_MAX`) | `MORN` | `30%` | `30 W` |
| `915 – 951` (`< LDR_EVEN_MAX`) | `EVEN` | `50%` | `50 W` |
| `>= 952` | `SUNNY` | `100%` | `100 W` |

> **Derating & Storm Overrides:**
> - Above `25.0°C`, solar power derates linearly by `0.4%` per °C (`TEMP_COEFF = 0.004`).
> - In **Storm Mode** (`stormMode`), solar output drops to `30%` (`solarW *= 0.3`), battery capacity is capped at 2 load tiers, and the LCD sky tag displays `STORM`.

### 2. Thermal Operating Bands (`-40°C` to `124°C`)

| Temperature Range | LCD Tag | Solar / Battery Effect | Load / Cooling Rule | Alarm Level |
| :--- | :--- | :--- | :--- | :--- |
| `>= 80.0°C` | `CRIT HEAT` | Solar derated (`TEMP_COEFF`) | `15.0 W` cooling (`COOLING_W * 1.5`); `Device charging` blocked | Critical (`Level 2`) |
| `40.0°C – 79.9°C` | `HOT HEAT` | Solar derated (`TEMP_COEFF`) | `10.0 W` cooling (`COOLING_W`); `Device charging` blocked | Advisory (`Level 1`) |
| `20.0°C – 39.9°C` | `MID HEAT` | Solar derated above `25.0°C` | Normal load allocation | None (`Level 0`) |
| `0.0°C – 19.9°C` | `NORMAL` | Nominal `100 W` solar / `90 W` batt | Normal load allocation | None (`Level 0`) |
| `-20.0°C – -0.1°C` | `MID COLD` | Battery capacity halved (`45.0 W`) | Normal priority shedding if power insufficient | Advisory (`Level 1`) |
| `< -20.0°C` | `CRIT COLD` | Battery capacity halved (`45.0 W`) | Normal priority shedding if power insufficient | Critical (`Level 2`) |

### 3. Load Priority & Battery SOC Tier Gates (`BATT_MAX_W = 90.0 W`)

| Priority | Load | Power | Cumulative Demand Threshold | Min Battery SOC (when battery needed) |
| :---: | :--- | :---: | :---: | :---: |
| `0` | Medical (`MED_PIN = 3`) | `20 W` | `>= 20 W` | `5%` |
| `1` | Communication (`COMM_PIN = 2`) | `15 W` | `>= 35 W` | `15%` |
| `2` | Lighting (`LIGHTS_PIN = 4`) | `25 W` | `>= 60 W` | `25%` |
| `3` | Device charging (`CHG_PIN = 5`) | `30 W` | `>= 90 W` | `40%` (disabled in `stormMode` & `hot`) |

### 4. Piezo Alarm Levels (`BUZZER = 6`)

| Level | Trigger Condition | Tone Pattern |
| :---: | :--- | :--- |
| `0` (None) | All requested loads served, temperature in `NORMAL` or `MID HEAT` | Silent (`noTone`) |
| `1` (Advisory) | Any load shed, `MID COLD`, or `HOT HEAT` | `600 Hz` for `100 ms` every `4 s` |
| `3` (Storm) | `stormMode` active (when no `Level 2` condition exists) | `800 Hz` for `120 ms` every `3 s` |
| `2` (Critical) | Essential load (`Medical` or `Communication`) interrupted, `CRIT COLD`, or `CRIT HEAT` | `1000 Hz` for `150 ms` every loop |

---

## Simulation Output Gallery

### Normal Thermal State (`12°C`)

| Night (`0%` Solar) | Evening (`50%` Solar) | Sunny (`100%` Solar) |
| :---: | :---: | :---: |
| ![Normal Night](images/states/state_normal_night.png) | ![Normal Evening](images/states/state_normal_even.png) | ![Normal Sunny](images/states/state_normal_sunny.png) |

<details>
<summary>View All 9 Simulation States (Including Critical Cold & Critical Heat)</summary>

| Scenario | Night (`0%` Solar) | Evening (`50%` Solar) | Sunny (`100%` Solar) |
| :--- | :---: | :---: | :---: |
| **Normal (`12°C`)** | ![Normal Night](images/states/state_normal_night.png) | ![Normal Evening](images/states/state_normal_even.png) | ![Normal Sunny](images/states/state_normal_sunny.png) |
| **Critical Cold (`-40°C`)** | ![Crit Cold Night](images/states/state_crit_cold_night.png) | ![Crit Cold Evening](images/states/state_crit_cold_even.png) | ![Crit Cold Sunny](images/states/state_crit_cold_sunny.png) |
| **Critical Heat (`124°C`)** | ![Crit Heat Night](images/states/state_crit_heat_night.png) | ![Crit Heat Evening](images/states/state_crit_heat_even.png) | ![Crit Heat Sunny](images/states/state_crit_heat_sunny.png) |

</details>

---

## How to Run & Serial Monitor Commands

1. **Arduino IDE / Hardware:**
   - Open [`firmware/Microgrid_and_Solar_Load_Controller.ino`](firmware/Microgrid_and_Solar_Load_Controller.ino) in the Arduino IDE.
   - Select **Board:** `Arduino Uno` and the corresponding COM port, then click **Upload**.
   - Open the **Serial Monitor** at **`9600` baud**.
2. **Tinkercad Circuits:**
   - Wire the circuit according to [`images/circuit_overview.png`](images/circuit_overview.png) and [`hardware/bom.csv`](hardware/bom.csv).
   - Paste the contents of [`firmware/Microgrid_and_Solar_Load_Controller.ino`](firmware/Microgrid_and_Solar_Load_Controller.ino) into the Tinkercad **Code** editor (Text mode) and start the simulation.

### Serial Monitor Commands (`9600` baud)

| Command | Action |
| :---: | :--- |
| `S` / `s` | Enable **Storm Mode** (caps solar to `30%`, limits battery to 2 load tiers, exits Auto Demo) |
| `N` / `n` | Return to **Normal Mode** (clears Storm Mode and Auto Demo) |
| `A` / `a` | Toggle **Auto Demo** (cycles through 6 scenarios every `8 s`: *Morning*, *Sunny peak*, *Evening*, *Night cold*, *Hot day*, *Crit heat*) |
