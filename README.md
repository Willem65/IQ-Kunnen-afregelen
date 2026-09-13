# DigiWuffum ESP32 RF Controller & FPGA Tuner

> **Geavanceerde ESP32 Besturing voor ADF4351 Wideband RF Synthesizer & FPGA I/Q Modulator**

![ESP32 Hardware Pinout](esp32_pinout.svg)

---

## 📋 Overzicht

Het **DigiWuffum RF Controller** project is een krachtige firmware-oplossing voor de **ESP32** microcontroller, ontworpen voor het realtime aansturen van een **ADF4351 RF Synthesizer** (35 MHz tot 4,4 GHz) en een gekoppelde **FPGA I/Q Modulator / Demodulator**.

Het systeem biedt zowel een **interactieve Web GUI (via WebSockets)** als een **Seriële CLI interface (115200 baud)** voor het nauwkeurig afregelen van de frequentie, kristal-offset correctie, uitgangsvermogen en FPGA-parameters (I, Q, Fase, Test, Balans). Alle instellingen worden automatisch na 10 seconden opgeslagen in het non-volatile EEPROM-geheugen van de ESP32.

---

## 🛠 Features

- **ADF4351 Synthesizer Besturing**:
  - Frequentbereik: **35.0 MHz tot 4400.0 MHz**.
  - Output Power Level selectie: **-4 dBm, -1 dBm, +2 dBm, +5 dBm** (index `0`..`3`).
  - Sub-Hz **Kristal Correctie Offset** (instelbaar in MHz, bijv. `-0.0011 MHz`).
  - Geautomatiseerde berekening van VCO verdelers (R4) en N/FRAC/MOD registers (R0, R1, R2, R3, R5).

- **FPGA Bitbang Interface**:
  - 13-bits serieel protocol via toegewijde pinnen (`FPGA_CLK`, `FPGA_LE`, `FPGA_DATA`).
  - Ondersteuning voor 5 onafhankelijke afregelkanalen:
    1. **I Channel**: `-511` t/m `+511`
    2. **Q Channel**: `-511` t/m `+511`
    3. **P Phase**: `0` t/m `1000`
    4. **T Test**: `0` (Uit) of `1` (Aan)
    5. **B Balance**: `-511` t/m `+511`

- **Wi-Fi & Web GUI**:
  - Dynamic Captive Portal via **WiFiManager** (Access Point: `DigiWuffum_tuning`).
  - Fysieke **Wi-Fi Reset Knop** (`GPIO 4` ingedrukt houden bij opstarten om netwerkinstellingen te wissen).
  - Realtime **AsyncWebServer & WebSockets** interface (`/ws`) op poort 80 met instant slider feedback en visuele statusindicatoren.

- **Non-Volatile Geheugen (EEPROM)**:
  - Automatische persistente opslag van Frequentie, Kristal Offset, ADF Power en FPGA I/Q/P/T/B waarden.
  - Slimme 10-seconden opslagtimer voorkomt overbodige Flash-schrijfacties.
  - Automatische fallback & corruptie-detectie bij de eerste opstart.

---

## 🔌 Hardware Pinout Diagram & Aansluitschema

### Grafische Pinout (SVG & PDF)
Het project bevat zowel een interactief SVG vector-bestand als een PDF document:
- **SVG Afbeelding**: [`esp32_pinout.svg`](esp32_pinout.svg)
- **PDF Document**: [`esp32_pinout.pdf`](esp32_pinout.pdf)

### ASCII Hardware Schema (uit `main.cpp`)

```text
                              +-------------------+
                              |       ANTENNE      |
                              +-------------------+
                          |X|                       |X|
                          ---                       ---
                    EN --- [15]                     [1]  --- D23 (GPIO 23 / VSPI MOSI / DATA -> ADF4351 DATA)
            VP (GPIO 36) - [14]       ESP32         [2]  --- D22 (GPIO 22 / I2C SCL)
            VN (GPIO 39) - [13]                     [3]  --- TX0 (GPIO 1 / UART TX)
           D34 (GPIO 34) - [12]                     [4]  --- RX0 (GPIO 3 / UART RX)
           D35 (GPIO 35) - [11]                     [5]  --- D21 (GPIO 21 / I2C SDA)
           D32 (GPIO 32) - [10]                     [6]  --- D19 (GPIO 19 / VSPI MISO)
           D33 (GPIO 33) - [9]                      [7]  --- D18 (GPIO 18 / VSPI CLK -> ADF4351 CLK)
FPGA_CLK   D25 (GPIO 25) - [8]                      [8]  --- D5  (GPIO 5  / VSPI CS / LE -> ADF4351 LE)
FPGA_LE    D26 (GPIO 26) - [7]                      [9]  --- D17 (GPIO 17 / TX2)
FPGA_DATA  D27 (GPIO 27) - [6]                      [10] --- D16 (GPIO 16 / RX2)
           D14 (GPIO 14) - [5]                      [11] --- D4  (GPIO 4 / Wi-Fi Reset Knop naar GND)
           D12 (GPIO 12) - [4]                      [12] --- D2  (GPIO 2 / Ingebouwde Blue LED)
           D13 (GPIO 13) - [3]                      [13] --- D15 (GPIO 15)
                     GND - [2]                      [14] --- GND
                VIN (5V)  - [1]                     [15] --- 3V3 (3.3V Uitgang)
                           +---------------------------+
                           |         [USB-C]           |
                           +---------------------------+
```

### Pin Assignment Tabel

| Microcontroller Pin | Functionele Functie | Periferie Component | Beschrijving |
| :--- | :--- | :--- | :--- |
| **GPIO 23** | VSPI MOSI | **ADF4351** (Pin 3 DATA) | SPI Data lijn naar ADF4351 RF Synthesizer |
| **GPIO 18** | VSPI SCK | **ADF4351** (Pin 2 CLK) | SPI Clock lijn naar ADF4351 RF Synthesizer |
| **GPIO 5** | VSPI CS / SS | **ADF4351** (Pin 1 LE) | SPI Latch Enable (LE) |
| **GPIO 25** | Bitbang Clock | **FPGA** | `FPGA_CLK` Kloksignaal voor FPGA register |
| **GPIO 26** | Bitbang Latch | **FPGA** | `FPGA_LE` Latch Enable impuls voor FPGA |
| **GPIO 27** | Bitbang Data | **FPGA** | `FPGA_DATA` Seriële data bitstream |
| **GPIO 4** | Input Pull-up | **Wi-Fi Reset Knop** | Naar GND trekken (3s) om Wi-Fi te resetten |
| **GPIO 2** | Output | **Status LED** | Ingebouwde blauwe indicator LED |
| **GPIO 21 / 22** | I2C SDA / SCL | **I2C Bus** | Reserve I2C communicatiebus |
| **GPIO 1 / 3** | UART0 TX / RX | **Serial Console** | Seriële Monitor communicatie (115200 baud) |

---

## 💻 Seriële Commando's (Serial CLI @ 115200 Baud)

Via de Seriële Monitor kunnen direct commando's verzonden worden naar de ESP32:

| Commando | Voorbeeld | Beschrijving |
| :--- | :--- | :--- |
| `f<MHz>` | `f1279.35` | Stel de RF frequentie in op 1279.35 MHz |
| `k<offset>` | `k-0.0011` | Stel de Kristal frequentie-offset in (-0.0011 MHz) |
| `d<index>` | `d3` | Stel het ADF4351 vermogen in (`0`=-4dBm, `1`=-1dBm, `2`=+2dBm, `3`=+5dBm) |
| `i` / `I` | `i` | Selecteer FPGA Kanaal 0 (I-Offset) |
| `q` / `Q` | `q` | Selecteer FPGA Kanaal 1 (Q-Offset) |
| `p` / `P` | `p` | Selecteer FPGA Kanaal 2 (Phase Offset) |
| `t` / `T` | `t` | Selecteer FPGA Kanaal 3 (Test Mode) |
| `b` / `B` | `b` | Selecteer FPGA Kanaal 4 (Balance Offset) |
| `c` / `C` | `c` | Schakel door naar het volgende FPGA kanaal (0 → 1 → 2 → 3 → 4 → 0) |
| `+` | `+` | Verhoog de waarde van het actieve kanaal met 1 |
| `-` | `-` | Verlaag de waarde van het actieve kanaal met 1 |
| `0` | `0` | Reset actieve kanaal naar 0 (voor Fase wordt het 250) |

---

## 🌐 Web Interface (WebSockets GUI)

Zodra de ESP32 verbonden is met het Wi-Fi netwerk, kun je via een browser surfen naar het IP-adres van de ESP32 (bijv. `http://192.168.1.150`).

De HTML/JavaScript Web GUI biedt:
1. **Frequentie Invoer**: Veld met stapgrootte van 50 kHz (`0.05 MHz`).
2. **Kristal Correctie Offset**: Veld voor micro-afstemming van het kristal oscillator signaal.
3. **Test Mode Knop**: Dynamische toggle knop (Groen = UIT, Rood = AAN).
4. **FPGA Tuning Sliders & Knoppen**:
   - `I Channel` (-511 t/m +511) met `+` en `-` fijnafstelling.
   - `Q Channel` (-511 t/m +511) met `+` en `-` fijnafstelling.
   - `P Phase` (0 t/m 1000) met `+` en `-` fijnafstelling.
   - `B Balance` (-511 t/m +511) met `+` en `-` fijnafstelling.
   - `D ADF Power` (0 t/m 3) met `+` en `-` fijnafstelling.

---

## 🚀 Compileren en Uploaden (PlatformIO / Arduino IDE)

### PlatformIO `platformio.ini` Configuratiefile

```ini
[env:esp32dev]
platform = espressif32
board = esp32dev
framework = arduino
monitor_speed = 115200

lib_deps =
    https://github.com/me-no-dev/ESPAsyncWebServer.git
    https://github.com/me-no-dev/AsyncTCP.git
    https://github.com/tzapu/WiFiManager.git
```

### Bouwinstructies
1. Open het project in **VS Code** met de **PlatformIO** extensie.
2. Sluit de ESP32 via USB-C aan op je computer.
3. Klik op **Build** (vinkje icoon) om de code te compileren.
4. Klik op **Upload** (pijl icoon) om de firmware naar de ESP32 te flashen.
5. Open de **Serial Monitor** op `115200` baudrate om de statusberichten te volgen.

---

## 📁 Project Structuur

```text
├── include/
│   ├── adf4351.h        # Definities & prototypes voor ADF4351
│   ├── my_wifi.h        # Webserver, WebSockets & WiFiManager header
│   └── toFPGA.h         # FPGA Bitbang protocol definities
├── src/
│   ├── main.cpp         # Main setup, loop, EEPROM & Serial CLI logic
│   ├── adf4351.cpp      # Register berekeningen & Hardware SPI communicatie
│   ├── my_wifi.cpp      # AsyncWebServer & WebSocket handlers
│   └── toFPGA.cpp       # Bitbang 13-bit SPI protocol implementatie
├── esp32_pinout.svg     # SVG Grafische Hardware Pinout Afbeelding
├── esp32_pinout.pdf     # PDF Grafische Hardware Pinout Afbeelding
└── README.md            # GitHub Project Documentatie
```

---

## 📄 Licentie
Dit project is vrij te gebruiken en aan te passen onder de MIT-licentie.
