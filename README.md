# Solar Microgrid & Load Controller

![Wokwi](https://img.shields.io/badge/simulator-Wokwi-6b5ce7) ![KiCad](https://img.shields.io/badge/KiCad-9.0%20(WIP)-314cb0) ![EAGLE](https://img.shields.io/badge/EAGLE-9.7%20(legacy)-e05d44) ![Status](https://img.shields.io/badge/status-Wokwi%20simulated%20%7C%20PCB%20WIP%20(no%20Gerbers)-yellow)

An **Arduino Uno R3** solar microgrid controller simulated in **Wokwi** with priority-based load shedding, thermal derating and battery cold-weather protection, storm mode override, a standard **I2C 16×2 LCD (`0x27`)**, a **DS18B20** 1-Wire digital temperature sensor, lux-calibrated LDR irradiance sensing, and non-blocking piezo alarm signaling.

> [!NOTE]
> **Status: Wokwi simulation & firmware verified; KiCad 9 PCB layout & Gerber/drill export pending.** Early KiCad 9 project files (`SOLAR_MICRO.kicad_*`) exist in [`hardware/`](hardware/) as work-in-progress (unrouted, no `Edge.Cuts` outline yet), and `hardware/gerber/` has not been generated yet.

![Wokwi Circuit Overview](images/wokwi-circuit-overview.png)

---

## Key Features

- **Priority-Based Load Allocation (Solar-First, Battery-Second):** Dynamically serves 4 tiered DC loads (`Medical` 20 W, `Communication` 15 W, `Lighting` 25 W, `Device charging` 30 W) by drawing from solar generation (`100 W` max) before tapping the battery (`90 W` max), enforcing battery State-of-Charge (SOC) tier limits.
- **6 Thermal Operating Bands (`-40°C` to `124°C`) with DS18B20:** Reads a digital 1-Wire `DS18B20` sensor on `A3` (`4.7 kΩ` pull-up) to apply solar panel thermal derating (`0.4%/°C` above `25°C`), halve battery discharge capacity in cold conditions (`< 0°C`), allocate active cooling overhead (`10 W`–`15 W`) in heat events (`>= 40°C`), shed non-essential device charging during overheating, and report `TEMP ERR` safely if the sensor disconnects.
- **Lux-Calibrated Wokwi LDR Solar Mapping:** Converts the Wokwi LDR photoresistor module analog output (`A2`) to lux and classifies irradiance into `NIGHT` (`< 50` lx, `0%`), `MORN` (`< 500` lx, `30%`), `EVEN` (`< 5000` lx, `50%`), and `SUNNY` (`>= 5000` lx, `100%`) generation tiers.
- **Flicker-Free I2C 16×2 LCD (`0x27`):** Uses `LiquidCrystal_I2C` over hardware I2C (`A4` SDA, `A5` SCL) with row diff caching (`lastRow0`, `lastRow1`) so only changed characters/lines are rewritten.
- **Non-Blocking `millis()` Architecture & Multi-Level Piezo Alerts:** Runs a `250 ms` control loop, `1000 ms` serial diagnostics, and non-blocking buzzer tones for advisory shedding/thermal warnings (`600 Hz`), storm warnings (`800 Hz`), and critical essential-load or extreme-temperature faults (`1000 Hz`).
- **Interactive Serial Control & Built-In Self-Test:** Runs a startup LED/buzzer self-test and accepts live `9600` baud commands (`S` for Storm Mode, `N` for Normal Mode, `A` to toggle the 6-phase Auto Demo).

---

## Repository Structure

```text
solar-microgrid-controller/
├── .gitignore
├── README.md
├── simulation/
│   ├── sketch.ino
│   ├── diagram.json
│   ├── libraries.txt
│   └── wokwi-project.txt
├── hardware/
│   ├── bom.csv
│   ├── SOLAR_MICRO.kicad_pro          # KiCad 9 project (WIP)
│   ├── SOLAR_MICRO.kicad_sch          # KiCad 9 schematic (WIP, 3 ERC errors)
│   ├── SOLAR_MICRO.kicad_pcb          # KiCad 9 board (WIP, unrouted, no Edge.Cuts)
│   ├── solar_microgrid.brd            # Legacy EAGLE 9.7 board layout
│   └── solar_microgrid_schematic.pdf  # Legacy EAGLE schematic export
└── images/
    ├── wokwi-circuit-overview.png
    └── states/
        ├── sim-crit-cold-evening.png
        ├── sim-crit-cold-morning.png
        ├── sim-crit-cold-night.png
        ├── sim-crit-cold-sunny.png
        ├── sim-crit-heat-evening.png
        ├── sim-crit-heat-night.png
        ├── sim-crit-heat-sunny.png
        ├── sim-normal-evening.png
        ├── sim-normal-morning.png
        ├── sim-normal-night.png
        └── sim-normal-sunny.png
```

---

## Hardware & Pin Mapping

Verified directly against [`simulation/sketch.ino`](simulation/sketch.ino) and [`simulation/diagram.json`](simulation/diagram.json):

| Component / Signal | Firmware Constant | Arduino Pin | Function / Rating |
| :--- | :--- | :--- | :--- |
| Load Demand Slide Potentiometer (`pot1`) | `DEMAND_PIN` | `A0` | Maps `0–1023` to `20–90 W` load demand |
| Battery SOC Slide Potentiometer (`pot2`) | `BATT_PIN` | `A1` | Maps `0–1023` to `0–100%` battery SOC |
| Wokwi LDR Photoresistor Module (`ldr1:AO`) | `LIGHT_PIN` | `A2` | Lux-based irradiance sensing (`NIGHT` / `MORN` / `EVEN` / `SUNNY`) |
| Digital Temperature Sensor (`temp1` DS18B20) | `TEMP_PIN` | `A3` | 1-Wire `DQ` with `4.7 kΩ` pull-up (`r5`) to `5V` (`-40°C` to `124°C`) |
| I2C Data (`lcd1` 16×2 LCD `0x27`) | — | `A4` | Hardware I2C `SDA` (`Wire` / `LiquidCrystal_I2C`) |
| I2C Clock (`lcd1` 16×2 LCD `0x27`) | — | `A5` | Hardware I2C `SCL` (`Wire` / `LiquidCrystal_I2C`) |
| Medical Load LED (Priority 0, `20 W`) | `MED_PIN` | `D6` | Highest-priority essential medical indicator (`led1`, Red LED + `220 Ω`) |
| Communication Load LED (Priority 1, `15 W`) | `COMM_PIN` | `D5` | Essential communication indicator (`led2`, Red LED + `220 Ω`) |
| Lighting Load LED (Priority 2, `25 W`) | `LIGHTS_PIN` | `D4` | General lighting indicator (`led3`, Red LED + `220 Ω`) |
| Device Charging Load LED (Priority 3, `30 W`) | `CHG_PIN` | `D3` | Lowest-priority charging indicator (`led4`, Red LED + `220 Ω`) |
| Piezo Buzzer (`bz1`) | `BUZZER` | `D8` | Non-blocking multi-level audible status/fault alarm |

**Wokwi Wiring Color Legend (`diagram.json`):**
- **Red:** `+5V` supply rails, module `VCC`, DS18B20 `4.7 kΩ` pull-up feed, and buzzer signal (`D8`)
- **Black:** Ground (`GND`) rails and returns
- **Green:** LED load outputs (`D6`–`D3`), slide potentiometer wipers (`A0`–`A1`), LDR `AO` (`A2`), DS18B20 `A3` bus jumper, and I2C `SDA` (`A4`)
- **Blue:** I2C `SCL` (`A5`)
- **Violet:** DS18B20 `DQ` 1-Wire data line to the `4.7 kΩ` pull-up junction (`A3`)

---

## Bill of Materials (BOM)

Generated from [`hardware/bom.csv`](hardware/bom.csv) and [`simulation/diagram.json`](simulation/diagram.json):

| Designator(s) | Qty | Component | Notes |
| :--- | :---: | :--- | :--- |
| `uno` | 1 | Arduino Uno R3 | Main controller |
| `bb1` | 1 | Breadboard | Full-size solderless breadboard |
| `lcd1` | 1 | 16×2 I2C LCD (`0x27`) | `SDA` → `A4`, `SCL` → `A5` (`LiquidCrystal_I2C`) |
| `temp1` | 1 | DS18B20 Temperature Sensor | 1-Wire `DQ` → `A3` (9-bit resolution) |
| `r5` | 1 | 4.7 kΩ Resistor | Pull-up resistor from `DS18B20 DQ` to `5V` |
| `ldr1` | 1 | Photoresistor (LDR) Sensor Module | `AO` → `A2` |
| `pot1, pot2` | 2 | Slide Potentiometer (`30 mm`) | `A0` = Demand (`20–90 W`), `A1` = Battery SOC (`0–100%`) |
| `led1, led2, led3, led4` | 4 | Red LED | `D6` Medical, `D5` Communication, `D4` Lighting, `D3` Charging |
| `r1, r2, r3, r4` | 4 | 220 Ω Resistor | Current-limiting resistors for LEDs |
| `bz1` | 1 | Piezo Buzzer | `D8` audible status/fault alarm |

**Hardware & Legacy Design Files:**
- KiCad 9 Project (WIP, unrouted — Gerbers not yet exported): [`hardware/SOLAR_MICRO.kicad_pro`](hardware/SOLAR_MICRO.kicad_pro), [`hardware/SOLAR_MICRO.kicad_sch`](hardware/SOLAR_MICRO.kicad_sch), [`hardware/SOLAR_MICRO.kicad_pcb`](hardware/SOLAR_MICRO.kicad_pcb)
- Legacy Schematic PDF: [`hardware/solar_microgrid_schematic.pdf`](hardware/solar_microgrid_schematic.pdf)
- Legacy EAGLE Board Layout: [`hardware/solar_microgrid.brd`](hardware/solar_microgrid.brd)

> **Note:** The `.brd` and schematic PDF in `hardware/` are preserved from the original EAGLE export (earlier pinout with TMP36 / MCP23008), while `SOLAR_MICRO.kicad_*` is an early KiCad 9 migration still missing full routing, board outline, DRC pass, and `hardware/gerber/` fabrication outputs; `simulation/` and `hardware/bom.csv` reflect the current Wokwi build.

---

## Thermal & Solar Control Logic

### 1. LDR Lux Solar Irradiance Tiers (`PANEL_MAX_W = 100.0 W`)

`readLdrLux()` converts the Wokwi LDR module's analog voltage on `A2` (`LDR_RL10 = 50.0 kΩ`, `LDR_GAMMA = 0.7`, `2000 Ω` series divider) into estimated lux:

| Estimated Lux (`LIGHT_PIN`) | Sky Tag | Solar Output | Nominal Power |
| :--- | :--- | :---: | :---: |
| `< 50.0` (`LUX_NIGHT_MAX`) | `NIGHT` | `0%` | `0 W` |
| `50.0 – 499.9` (`< LUX_MORN_MAX`) | `MORN` | `30%` | `30 W` |
| `500.0 – 4999.9` (`< LUX_EVEN_MAX`) | `EVEN` | `50%` | `50 W` |
| `>= 5000.0` | `SUNNY` | `100%` | `100 W` |

> **Derating & Storm Overrides:**
> - Above `25.0°C`, solar power derates linearly by `0.4%` per °C (`TEMP_COEFF = 0.004`). For example, at `124°C`, `100 W` sunny output derates to `~60 W` (`S60`).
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
| Sensor disconnected | `TEMP ERR` | Fallback `25.0°C` used | Displays `T-- ` on LCD & prints `A3` pull-up warning to Serial | — |

### 3. Load Priority & Battery SOC Tier Gates (`BATT_MAX_W = 90.0 W`)

| Priority | Load | Power | Cumulative Demand Threshold | Min Battery SOC (when battery needed) |
| :---: | :--- | :---: | :---: | :---: |
| `0` | Medical (`MED_PIN = D6`) | `20 W` | `>= 20 W` | `5%` |
| `1` | Communication (`COMM_PIN = D5`) | `15 W` | `>= 35 W` | `15%` |
| `2` | Lighting (`LIGHTS_PIN = D4`) | `25 W` | `>= 60 W` | `25%` |
| `3` | Device charging (`CHG_PIN = D3`) | `30 W` | `>= 90 W` | `40%` (disabled in `stormMode` & `hot`) |

### 4. Non-Blocking Piezo Alarm Levels (`BUZZER = D8`)

| Level | Trigger Condition | Tone Pattern |
| :---: | :--- | :--- |
| `0` (None) | All requested loads served, temperature in `NORMAL` or `MID HEAT` | Silent (`noTone`) |
| `1` (Advisory) | Any load shed, `MID COLD`, or `HOT HEAT` | `600 Hz` for `100 ms` every `4000 ms` |
| `3` (Storm) | `stormMode` active (when no `Level 2` condition exists) | `800 Hz` for `120 ms` every `2500 ms` |
| `2` (Critical) | Essential load (`Medical` or `Communication`) interrupted, `CRIT COLD`, or `CRIT HEAT` | `1000 Hz` for `150 ms` every `600 ms` |

---

## Simulation Output Gallery

### Normal Thermal State (`17°C`, `D90 B100`, All 4 Loads ON)

| Night (`0%` Solar) | Morning (`30%` Solar) | Evening (`50%` Solar) | Sunny (`100%` Solar) |
| :---: | :---: | :---: | :---: |
| ![Normal Night](images/states/sim-normal-night.png) | ![Normal Morning](images/states/sim-normal-morning.png) | ![Normal Evening](images/states/sim-normal-evening.png) | ![Normal Sunny](images/states/sim-normal-sunny.png) |

<details>
<summary>View All 11 Simulation States (Normal, Critical Cold `-40°C`, & Critical Heat `124°C`)</summary>

| Scenario | Night (`0%` Solar) | Morning (`30%` Solar) | Evening (`50%` Solar) | Sunny (`100%` Solar) |
| :--- | :---: | :---: | :---: | :---: |
| **Normal (`17°C`)** | ![Normal Night](images/states/sim-normal-night.png) | ![Normal Morning](images/states/sim-normal-morning.png) | ![Normal Evening](images/states/sim-normal-evening.png) | ![Normal Sunny](images/states/sim-normal-sunny.png) |
| **Critical Cold (`-40°C`)** | ![Crit Cold Night](images/states/sim-crit-cold-night.png) | ![Crit Cold Morning](images/states/sim-crit-cold-morning.png) | ![Crit Cold Evening](images/states/sim-crit-cold-evening.png) | ![Crit Cold Sunny](images/states/sim-crit-cold-sunny.png) |
| **Critical Heat (`124°C`)** | ![Crit Heat Night](images/states/sim-crit-heat-night.png) | *—* | ![Crit Heat Evening](images/states/sim-crit-heat-evening.png) | ![Crit Heat Sunny](images/states/sim-crit-heat-sunny.png) |

- **Critical Cold (`-40°C`):** Battery discharge halves to `45 W`, so at `NIGHT` (`S0`) only `Medical` (`20 W`) + `Communication` (`15 W`) stay powered (`Lighting` & `Device charging` shed); at `MORN` (`S30`) `Lighting` turns on and `Device charging` sheds; at `EVEN` (`S50`) and `SUNNY` (`S100`) all 4 loads are served.
- **Critical Heat (`124°C`):** Solar output derates (`S60` at `SUNNY`, `S30` at `EVEN`), `15 W` cooling overhead is deducted, and `Device charging` is blocked across all irradiance bands (first 3 LEDs ON, 4th LED OFF).

</details>

---

## How to Run & Serial Monitor Commands

1. **Wokwi Web Simulator:**
   - Open the project directly on Wokwi: [wokwi.com/projects/483016405974745089](https://wokwi.com/projects/483016405974745089) (recorded in [`simulation/wokwi-project.txt`](simulation/wokwi-project.txt)).
   - Click **Start Simulation**, adjust the two slide potentiometers (`A0` Demand, `A1` Battery SOC), click the LDR module to vary lux, and click the `DS18B20` sensor to vary temperature (`-40°C` to `124°C`).
2. **VS Code + Wokwi Simulator (Local):**
   - Open the `simulation/` directory containing [`sketch.ino`](simulation/sketch.ino), [`diagram.json`](simulation/diagram.json), and [`libraries.txt`](simulation/libraries.txt) in VS Code with the Wokwi extension and start the simulator.
3. **Arduino IDE / Physical Hardware:**
   - Open [`simulation/sketch.ino`](simulation/sketch.ino) in the Arduino IDE and install the libraries listed in [`simulation/libraries.txt`](simulation/libraries.txt):
     - `LiquidCrystal I2C`
     - `OneWire`
     - `DallasTemperature`
   - Select **Board:** `Arduino Uno` and the corresponding COM port, upload, and open the **Serial Monitor** at **`9600` baud**.

### Serial Monitor Commands (`9600` baud)

| Command | Action |
| :---: | :--- |
| `S` / `s` | Enable **Storm Mode** (caps solar to `30%`, limits battery to 2 load tiers, exits Auto Demo) |
| `N` / `n` | Return to **Normal Mode** (clears Storm Mode and Auto Demo) |
| `A` / `a` | Toggle **Auto Demo** (cycles through 6 scenarios every `8 s`: *Morning*, *Sunny peak*, *Evening*, *Night cold*, *Hot day*, *Crit heat*) |

---

## Project Status & Checklist

- [x] Wokwi circuit & non-blocking Arduino firmware verified (`DS18B20` + `0x27` I2C LCD + LDR lux model)
- [x] 11 thermal/irradiance simulation state screenshots captured (`images/states/`)
- [x] Wokwi BOM (`hardware/bom.csv`) and legacy EAGLE layout/schematic archived in `hardware/`
- [ ] Complete KiCad 9 schematic (fix 3 ERC errors) and route 2-layer PCB with `Edge.Cuts` board outline
- [ ] Pass KiCad DRC (0 errors, 0 unconnected items)
- [ ] Export Gerber & Excellon drill files into `hardware/gerber/` for fabrication
