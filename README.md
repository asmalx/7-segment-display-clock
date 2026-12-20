# 7-Segment Dot Display

[![CI](https://github.com/asmalx/7-segment-display-clock/actions/workflows/ci.yml/badge.svg)](https://github.com/asmalx/7-segment-display-clock/actions/workflows/ci.yml)

A large dot-matrix display made from ordinary 7-segment LED digits.

The firmware treats each segment as one "dot". Big fonts are drawn across many digits at the same time.
The result is a clock that shows time, temperature, humidity and pressure. It looks like a dot-matrix screen, but it uses only cheap 7-segment parts.

<p align="center">
  <img src="docs/images/sim-views.gif" width="90%" alt="Display: clock and sensor views">
</p>
<p align="center"><sub>Simulation of the current firmware: the same fonts and the same pixel-to-segment mapping as on the real display.</sub></p>

---

## Contents

- [Quick start: set up a clean machine](#quick-start-set-up-a-clean-machine)

1. [Key numbers](#1-key-numbers)
2. [How it works](#2-how-it-works)
3. [Gallery](#3-gallery)
4. [Hardware](#4-hardware)
5. [Assembly](#5-assembly)
6. [Controller wiring](#6-controller-wiring)
7. [Firmware](#7-firmware)
8. [Fonts and the font generator](#8-fonts-and-the-font-generator)
9. [Proposal: load fonts without a firmware rebuild](#9-proposal-load-fonts-without-a-firmware-rebuild)
10. [Tests](#10-tests)
11. [Repository layout](#11-repository-layout)
12. [Known issues and roadmap](#12-known-issues-and-roadmap)
13. [Licenses](#13-licenses)

### Terms used in this document

| Term | Meaning |
|---|---|
| **Board** | One PCB: 3 × MAX7219 and 6 × 4-digit LED modules (24 digits). |
| **Digit** | One 7-segment character position. |
| **Segment** | One LED bar of a digit: `a` … `g`, plus the decimal point `dp`. |
| **Virtual pixel** | One cell of the 128 × 36 bitmap that the firmware draws into. |
| **Live pixel** | A virtual pixel that maps to a real segment. 8 of every 24 virtual pixels are live. |
| **Chain** | All 24 MAX7219 chips connected in series on one SPI bus. |

---

## Quick start: set up a clean machine

The repository has two modules. Each one runs on a PC without the clock hardware:

| Module | Folder | What runs locally |
|---|---|---|
| Firmware | [`firmware/`](firmware/) | Unit tests (on the PC), coverage, the build for both boards, upload, the serial log. |
| Font generator | [`font-generator/`](font-generator/) | Window and command line, tests, coverage. |

**1. Install the base tools** (once):

| System | Command |
|---|---|
| Ubuntu / Debian | `sudo apt install git python3 python3-venv python3-tk build-essential make` |
| macOS | `xcode-select --install` (git, make, C++ compiler); Python 3.10+ from python.org or `brew install python python-tk` |
| Windows | [Git](https://git-scm.com/), [Python 3.10+](https://www.python.org/) (with Tkinter); for the unit tests a C++ compiler (MinGW-w64), or use WSL with the Ubuntu line |

The compiler (`g++` or `clang++`) is only for the unit tests: they run on the PC. The boards' compilers are downloaded by PlatformIO.

**2. Get the code and the Python tools** (PlatformIO, gcovr, coverage, numpy, Pillow: versions in [`requirements-dev.txt`](requirements-dev.txt), the same as in CI):

```bash
git clone https://github.com/asmalx/7-segment-display-clock.git
cd 7-segment-display-clock
make setup                 # makes .venv/ and installs requirements-dev.txt
```

Without `make`: `python3 -m venv .venv`, then `.venv/bin/pip install -r requirements-dev.txt` (Windows: `.venv\Scripts\pip`).

**3. Check that everything works:**

```bash
make test                  # firmware tests on the PC + the font generator tests
make build                 # firmware for ESP8266 and ESP32 (the first build downloads the toolchains)
```

**4. Flash the clock** (USB-serial adapter, see [7.5](#75-build-and-flash)):

```bash
make upload                # ESP8266; ESP32: make upload ENV=upesy_wroom
make monitor               # serial log, 74880 baud
```

On Linux, add yourself to the serial port group once: `sudo usermod -aG dialout $USER` (log in again).

**All commands:**

| `make …` | Plain command (in the folder) | Does |
|---|---|---|
| `setup` | `python3 -m venv .venv && .venv/bin/pip install -r requirements-dev.txt` | Python tools |
| `test` | `pio test -e native` (`firmware/`); `python -m unittest discover -s tests -t .` (`font-generator/`) | All unit tests |
| `coverage` | `pio test -e coverage` + `gcovr …` ([10](#10-tests)); `coverage run -m unittest discover -s tests -t .` + `coverage report` | Tests with coverage and the CI thresholds; HTML in `firmware/coverage/` and `font-generator/htmlcov/` |
| `build` | `pio run -e esp8266mod -e upesy_wroom` (`firmware/`) | Both firmware images |
| `upload ENV=…` | `pio run -e esp8266mod -t upload` (`firmware/`) | Build and flash |
| `monitor ENV=…` | `pio device monitor -e esp8266mod` (`firmware/`) | Serial log |
| `font FONT=… ARGS="…"` | `python main.py ../fonts/MyFont.ttf --name 3` (`font-generator/`) | Font generator, command line ([8.3](#83-font-generator-font-generator)) |
| `font-window` | `python main.py` (`font-generator/`) | Font generator, window |
| `check` | `coverage` + `build` | What CI checks |
| `clean` | | Removes build and coverage output |

**VS Code:** install the *PlatformIO IDE* extension and open the `firmware/` folder (not the repository root): Build, Upload, Monitor and Test are then in the PlatformIO toolbar. `make` can use the PlatformIO of the extension: `make PIO=~/.platformio/penv/bin/pio test`.

---

## 1. Key numbers

| Parameter | Value |
|---|---|
| Boards | 8 (4 wide × 2 high) |
| Digits | 192 (32 columns × 6 rows) |
| Segments ("dots") | 1536 (192 × 8) |
| Virtual bitmap | 128 × 36 pixels (4 × 6 virtual pixels per digit) |
| Driver chips | 24 × MAX7219, one daisy chain |
| LED modules | 48 × FJ3461AH (0.36", 4 digits, common cathode) |
| Board size | 60.3 × 43.1 mm |
| Display size (8 boards) | approx. 241 × 86 mm |
| Supply | 5 V |
| Controller | ESP8266 (ESP-12E) or ESP32 (uPesy WROOM) |
| Sensors | AHT20 (temperature, humidity), BMP280 (pressure) |
| Network | Wi-Fi, NTP time, small web UI |

---

## 2. How it works

### 2.1 One digit is a 4 × 6 pixel cell

The firmware puts a 4 × 6 grid of virtual pixels over each digit.
Only 8 cells of this grid have a segment under them. The other 16 cells are ignored.

![One digit: pixel grid to segments](docs/images/digit-cell.png)

| Segment | Grid cell (row, col) | MAX7219 bit | Value |
|---|---|---|---|
| `dp` | (4, 2) | D7 | `0x80` |
| `a` | (0, 1) | D6 | `0x40` |
| `b` | (1, 2) | D5 | `0x20` |
| `c` | (3, 2) | D4 | `0x10` |
| `d` | (4, 1) | D3 | `0x08` |
| `e` | (3, 0) | D2 | `0x04` |
| `f` | (1, 0) | D1 | `0x02` |
| `g` | (2, 1) | D0 | `0x01` |

> Source: `valueForPixelLookup` in [`firmware/lib/display/segment-display.h`](firmware/lib/display/segment-display.h).

### 2.2 From text to light

![Pipeline: bitmap, sampling, segments](docs/images/concept-pipeline.png)

1. The firmware draws text and shapes into a 128 × 36 bitmap.
2. For each digit, the firmware reads the 8 live pixels (green = on, red = off, grey = ignored).
3. Each live pixel that is on sets one bit in the digit byte.
4. The firmware sends the 192 digit bytes to the 24 MAX7219 chips.

Text must be large to read well, because only one third of the pixels are live.
The firmware fonts are 33 pixels high, which is almost the full display height (36).

```mermaid
flowchart LR
    A["putText() / setPixel()"] --> B["bitmapBuffer<br/>128 × 36 bytes"]
    B -- "flush() (in update())" --> C["rawBuffer<br/>192 bytes"]
    C -- "update()" --> D["SPI<br/>8 × 24 × 16 bit"]
    D --> E["24 × MAX7219"]
    E --> F["192 digits<br/>1536 segments"]
```

---

## 3. Gallery

The images were made by a display simulator with the real fonts and the same pixel-to-segment mapping as the firmware. For your own font, `cd font-generator && python main.py ../fonts/MyFont.ttf --dry-run --preview preview.png` makes the same kind of image (see [8.3](#83-font-generator-font-generator)).

**Clock view (firmware, second 42):**

![clock](docs/images/sim-clock.png)

**Bouncing ball:**

![ball](docs/images/sim-ball.gif)

**Scrolling text with font 1:**

![scroll](docs/images/sim-scroll.gif)

---

## 4. Hardware

### 4.1 Board overview

One board holds 24 digits in 3 rows of 8.
The LED modules are on the bottom side. The bottom side is the front of the display.
The chips, passives and headers are on the top side. The top side is the back of the display.

| Back side (top layer) | Back side, angled view |
|---|---|
| ![PCB 3D back](docs/images/pcb-3d-back.png) | ![PCB 3D angle](docs/images/pcb-3d-angle.png) |

| Item | Value |
|---|---|
| Outline | 60.34 × 43.15 mm |
| Layers | 2 |
| Digits per board | 24 (3 rows × 8) |
| Chips per board | 3 × MAX7219 (U1, U2, U3) |
| Chip chain inside the board | `DIN → U1 → U2 → U3 → DOUT` |
| Source files | [`hardware/`](hardware/) |

### 4.2 Schematic

![Schematic](docs/images/schematic.png)

Full size: [`hardware/schematic.pdf`](hardware/schematic.pdf)

| Block | Parts | Function |
|---|---|---|
| Driver U1 | U1, R1, C1 | Drives LED1 (DIG0–3) and LED2 (DIG4–7). |
| Driver U2 | U2, R2, C4 | Drives LED3 (DIG0–3) and LED4 (DIG4–7). |
| Driver U3 | U3, R3, C5 | Drives LED5 (DIG0–3) and LED6 (DIG4–7). |
| Segment current | R1, R2, R3 = 10 kΩ on ISET | Sets the peak segment current (approx. 40 mA). |
| Bulk decoupling | C2 = 100 nF, C3 = 10 µF | Near the headers. |
| Power LED | LED7, R4 = 10 kΩ | Shows that the board has 5 V. |
| Connectors | H1 (input), H2 (output) | Data, clock, load and power. |

All three chips share `CLK`, `CS` (LOAD), `VCC` and `GND`.
Data goes through the chips in series: `DOUT` of one chip goes to `DIN` of the next.

### 4.3 Bill of materials (one board)

| Qty | Ref | Part | Package | LCSC |
|---|---|---|---|---|
| 3 | U1–U3 | MAX7219 LED driver | SOP-24 | [C492110](https://www.lcsc.com/product-detail/C492110.html) |
| 6 | LED1–LED6 | FJ3461AH, 4-digit 0.36" 7-segment, common cathode | THT, 12 pin | [C10708](https://www.lcsc.com/product-detail/C10708.html) |
| 4 | C1, C2, C4, C5 | 100 nF MLCC | 0805 | [C126469](https://www.lcsc.com/product-detail/C126469.html) |
| 1 | C3 | 10 µF MLCC | 1206 | [C913644](https://www.lcsc.com/product-detail/C913644.html) |
| 4 | R1–R4 | 10 kΩ 1 % | 0805 | [C6992360](https://www.lcsc.com/product-detail/C6992360.html) |
| 1 | LED7 | Green LED | 0805 | [C25170728](https://www.lcsc.com/product-detail/C25170728.html) |
| 2 | H1, H2 | 1 × 10 pin header, 2.54 mm | THT | [C5156617](https://www.lcsc.com/product-detail/C5156617.html) |

Full BOM: [`hardware/bom.csv`](hardware/bom.csv).

**For the full display (8 boards):** 24 × MAX7219, 48 × FJ3461AH, 32 × 100 nF, 8 × 10 µF, 32 × 10 kΩ, 8 × LED, 16 × header.

> The BOM part C10708 is red. The prototype uses green modules with the same footprint and pinout.
> You can use any 0.36" 4-digit **common cathode** module with this pinout. The MAX7219 does not work with common anode modules.

### 4.4 Connectors H1 and H2

The pin numbers on H1 and H2 match. Connect pin N of H2 to pin N of the next board's H1 (1:1).

| Pin | H1 (input) | H2 (output) |
|---|---|---|
| 1 | VCC (5 V) | VCC (5 V) |
| 2 | VCC (5 V) | VCC (5 V) |
| 3 | VCC (5 V) | VCC (5 V) |
| 4 | **DIN** (data in) | **DOUT** (data out) |
| 5 | not connected | not connected |
| 6 | CS / LOAD | CS / LOAD |
| 7 | CLK | CLK |
| 8 | GND | GND |
| 9 | GND | GND |
| 10 | GND | GND |

> Source: net list in `FlyingProbeTesting.json` inside [`hardware/gerber.zip`](hardware/gerber.zip).

### 4.5 Digit map of one board

The digit order inside a board is not linear.
Each chip drives two 4-digit modules, and these modules are in different rows.

![Board digit map](docs/images/board-digit-map.png)

| Row (front view) | Left module | Right module |
|---|---|---|
| Top | LED1: U1 DIG0–DIG3 | LED6: U3 DIG4–DIG7 |
| Middle | LED2: U1 DIG4–DIG7 | LED5: U3 DIG0–DIG3 |
| Bottom | LED3: U2 DIG0–DIG3 | LED4: U2 DIG4–DIG7 |

The firmware stores this map in `digitPositionLookup` ([`firmware/lib/display/segment-display.h`](firmware/lib/display/segment-display.h)):

```text
index = digitX + digitY * 8        (digitX, digitY counted from the bottom-right corner)

digitY = 0 (bottom row):  15 14 13 12 11 10  9  8
digitY = 1 (middle row):   3  2  1  0 23 22 21 20
digitY = 2 (top row):      7  6  5  4 19 18 17 16

value = chip_in_board * 8 + DIG,   chip_in_board: 0 = U3, 1 = U2, 2 = U1
```

### 4.6 Full display: chain order and addressing

The firmware expects this chain order (front view):

```mermaid
flowchart LR
    MCU(["MCU<br/>SPI"]) --> B1
    subgraph TOP ["Top row"]
        direction LR
        B1["Board 1"] --> B2["Board 2"] --> B3["Board 3"] --> B4["Board 4"]
    end
    subgraph BOTTOM ["Bottom row"]
        direction LR
        B5["Board 5"] --> B6["Board 6"] --> B7["Board 7"] --> B8["Board 8"]
    end
    B4 -- "wire from H2 to H1" --> B5
```

| Item | Rule |
|---|---|
| Chip index in `rawBuffer` | `0` = **last** chip in the chain (U3 of board 8), `23` = first chip (U1 of board 1). |
| Byte address | `rawBuffer[chip * 8 + DIG]` |
| Block index | `blockX' + blockY' * 4`, counted from the bottom-right board. Board 8 = 0, board 1 = 7. |
| Digit index | `digitPositionLookup[...] + blockIndex * 24` |

> If your chain order is different, change `encodeDigitPos()` in [`firmware/lib/display/segment-display.cpp`](firmware/lib/display/segment-display.cpp). For a different number of boards, change [`firmware/lib/display/display-geometry.h`](firmware/lib/display/display-geometry.h).

### 4.7 SPI protocol (MAX7219)

Each write to one chip is 16 bits: address byte, then data byte, MSB first.
All 24 chips are written in one burst. `CS` goes high at the end and all chips latch together.

| Register | Address | Value used | Meaning |
|---|---|---|---|
| Digit 0–7 | `0x01`–`0x08` | segment byte | Segments of one digit. |
| Decode mode | `0x09` | `0x00` | No BCD decode. Raw segments. |
| Intensity | `0x0A` | `0x00` | Brightness 1/32 (minimum). Range `0x00`–`0x0F`. |
| Scan limit | `0x0B` | `0x07` | Scan all 8 digits. |
| Shutdown | `0x0C` | `0x01` | Normal operation. |
| Display test | `0x0F` | `0x00` | Test mode off. |

| Transfer | Size | Time at 500 kHz |
|---|---|---|
| One register, all chips | 24 × 16 bit = 48 bytes | approx. 0.8 ms |
| Full frame (8 digit registers) | 384 bytes | approx. 6 ms |
| Configuration (5 registers) | 240 bytes | approx. 4 ms |

### 4.8 Power budget (estimate)

These numbers are estimates from the MAX7219 datasheet (typ. 330 mA per chip with all segments on at full brightness, RSET ≈ 10 kΩ).
Measure your own build.

| Brightness (`0x0A`) | All segments on | Typical clock text (≈ 20 % on) |
|---|---|---|
| `0x00` (1/32, firmware default) | approx. 0.4 A | approx. 0.2 A |
| `0x07` (15/32) | approx. 4 A | approx. 1 A |
| `0x0F` (31/32) | approx. 8 A | approx. 2 A |

**Recommendations:**

- Use a 5 V supply with at least 2–3 A. Use more if you increase the brightness.
- Do not feed the full current through the header chain. Connect 5 V and GND wires to each board (see the drawing in [Assembly](#5-assembly)).
- Keep C3 (10 µF) on each board.

### 4.9 Logic levels

> **Caution:** the MAX7219 runs on 5 V. Its minimum input-high voltage is 3.5 V. The ESP8266 and ESP32 output 3.3 V.

The display can work at 3.3 V, but it is not reliable, mostly on a long chain.
Typical symptoms are random segments, a dark display or wrong brightness.

- Recommended: add a 5 V level shifter (for example 74AHCT125 or 74HCT245) on `DIN`, `CLK` and `CS`.
- Keep the SPI wires short. Twist each signal wire with a GND wire.

**Signal quality on the chain.** `CLK` and `CS` go to all 24 chips on one long line. `DIN` is regenerated by each chip, but `CLK` and `CS` are not.
Ringing on a `CLK` edge can count as two clock pulses. Then all data after that point is shifted by one bit, and the chips show random segments or wrong settings.

| Measure | Effect |
|---|---|
| Series resistor 33–100 Ω at the controller output on `CLK`, `CS`, `DIN` | Slows the edges, reduces ringing. |
| Buffer (74AHCT125) per row of boards for `CLK` and `CS` | Regenerates the signals, solves the 3.3 V level problem too. |
| GND wire next to each signal wire, short cable between the rows | Smaller loop area, less noise pick-up. |
| 5 V / GND wires to each board, C3 in place | Less supply drop and ground bounce when many segments change. |

The firmware sends all control registers with every frame, so a corrupted register is repaired after max. 250 ms (see [7.3](#73-display-driver-api)).

### 4.10 Ordering the PCB

1. Upload [`hardware/gerber.zip`](hardware/gerber.zip) to a PCB manufacturer.
2. Select 2 layers and 1.6 mm thickness.
3. Order 8 boards for the full display (or more for spares).
4. Optional: use SMT assembly for the top side (U1–U3, C, R, LED7). Use the BOM CSV and the supplier part numbers.
5. Solder the LED modules and headers yourself (through-hole parts).

---

## 5. Assembly

![Assembly, back view](docs/images/assembly.png)
<sub>Back view of the full display: 8 boards in chain order, board-to-board links, the cable between the rows, 5 V / GND wires to each board, controller and sensor board.</sub>

### 5.1 Steps

| Step | Action | Check |
|---|---|---|
| 1 | Solder U1–U3, all capacitors, R1–R4 and LED7 on the top side. | Pin 1 of each chip is at the dot mark. |
| 2 | Put the 6 LED modules into the **bottom** side. Decimal points must be at the bottom. | All modules are flat and at the same height. |
| 3 | Solder the LED modules from the top side. Cut the long pins. | No pin touches a chip. |
| 4 | Solder H1 and H2 on the top side. | Pins point to the back. |
| 5 | Test each board alone (see 5.2). | All 24 digits light. |
| 6 | Put the boards in a 4 × 2 grid, LED side down, on a flat surface. | No gap between modules. |
| 7 | Connect H2 → H1 for each pair of boards in a row (pin 1:1). | Chain order as in [4.6](#46-full-display-chain-order-and-addressing). |
| 8 | Connect H2 of board 4 to H1 of board 5 with a short cable. | Keep the cable short. |
| 9 | Add 5 V / GND wires to each board (see the drawing above). | Wire size 0.5 mm² or more for the main feed. |
| 10 | Fix the boards to each other (frame, hot glue or brackets). | Boards do not bend. |
| 11 | Connect the controller to H1 of board 1 (see [6](#6-controller-wiring)). | Common GND between controller and display. |
| 12 | Connect the sensor board with I²C wires. | Twisted wires help against noise. |

### 5.2 Single-board test

You do not need to change the firmware to test one board.
The firmware sends data for 24 chips. A single board keeps the data of the last 3 chips in the burst. This is the data for board 1 (top-left).

1. Connect 5 V and GND to H1. LED7 comes on.
2. Connect `DIN`, `CLK` and `CS` from the controller to H1.
3. Flash the normal firmware.
4. The board shows the top-left 8 × 3 digits of the image (the left part of the clock).

> Tip: register `0x0F` = `0x01` (display test) turns on all segments of all chips. Use it to find bad solder joints.

### 5.3 Fault finding

| Symptom | Possible cause | Action |
|---|---|---|
| Nothing lights | No 5 V, `CS` not connected, chip in shutdown | Check LED7. Check `CS`. Send the configuration again. |
| One board dark, boards after it work wrong | Broken `DOUT → DIN` link | Check H2 pin 4 → H1 pin 4. |
| One module dark | Bad solder joint on the module | Reflow the 12 module pins. |
| Image shifted by one board | Chain order differs from the firmware | Change the order of the boards or `encodeDigitPos()`. |
| Random segments, flicker | 3.3 V logic, long wires, noise | Add a level shifter. Shorten wires. Add GND wires. |
| One block brighter, darker, off or fully on | A corrupted control register (scan limit, intensity, shutdown, test) in one chip | The firmware repairs it with the next frame (max. 250 ms). If it happens often, improve the signals (see [4.9](#49-logic-levels)). |
| Brightness drops on far boards | Voltage drop on the power chain | Add power wires to each board. |

---

## 6. Controller wiring

All pins are set in [`firmware/src/config/board-config.h`](firmware/src/config/board-config.h).

### 6.1 ESP8266 (ESP-12E / NodeMCU) — `env:esp8266mod`

| Signal | Display / sensor | GPIO | NodeMCU pin |
|---|---|---|---|
| SPI clock | H1 pin 7 `CLK` | GPIO14 | D5 |
| SPI data | H1 pin 4 `DIN` | GPIO13 | D7 |
| Chip select | H1 pin 6 `CS` | GPIO16 | D0 |
| I²C data | Sensor `SDA` | GPIO4 | D2 |
| I²C clock | Sensor `SCL` | GPIO5 | D1 |
| Ground | H1 pins 8–10, sensor `GND` | GND | G |

> The ESP8266 has one SPI bus with fixed pins (SCK GPIO14, MOSI GPIO13). Only `PIN_DISPLAY_CS` in [`board-config.h`](firmware/src/config/board-config.h) can be changed.

### 6.2 ESP32 (uPesy WROOM) — `env:upesy_wroom`

| Signal | Display / sensor | GPIO |
|---|---|---|
| SPI clock | H1 pin 7 `CLK` | GPIO14 |
| SPI data | H1 pin 4 `DIN` | GPIO23 |
| Chip select | H1 pin 6 `CS` | GPIO16 |
| SPI MISO | not used | GPIO19 |
| I²C data | Sensor `SDA` | GPIO4 |
| I²C clock | Sensor `SCL` | GPIO5 |

### 6.3 Sensor board

| Sensor | Values | I²C address |
|---|---|---|
| AHT20 | Temperature, humidity | `0x38` |
| BMP280 | Pressure (and temperature, not used) | `0x76` or `0x77` (found automatically) |

The firmware also accepts a BME280 on boards sold as "BMP280" (same pressure registers).
A sensor that is not found at startup is searched again every 30 s.
Nothing waits for a sensor: the AHT20 measurement starts in one second and is read in the next, with a CRC check. A sensor that stops answering cannot block the display or the web server.

### 6.4 Sensor value validation

Each value goes through a filter (`SensorFilter`, [`firmware/lib/sensing/sensor-filter.h`](firmware/lib/sensing/sensor-filter.h)) before it is shown:

| Step | Temperature | Humidity | Pressure |
|---|---|---|---|
| Valid range (datasheet) | −40 … 85 °C | 0 … 100 % | 300 … 1100 hPa |
| Max. change per sample (1 s) | 2 °C | 10 % | 5 hPa |
| Output | Median of the last 9 accepted samples | same | same |

| Situation | Result |
|---|---|
| NaN, negative or out-of-range reading | Rejected |
| Single spike inside the range | Rejected (too far from the median) |
| Real step change | Accepted after 5 samples in a row that agree with each other |
| 10 failed reads in a row | Value unknown: the display shows `--` |

The BMP280 also uses its hardware oversampling (×16) and IIR filter (×16).

---

## 7. Firmware

### 7.1 Features

| Feature | Details |
|---|---|
| Clock | Large `HH:MM` with font 1, centered. Wide times (such as `00:00`) use less spacing. Seconds bar on the bottom row. `--:--` while the time is unknown. |
| Sensor views | Temperature, humidity and pressure with font 2. |
| Transitions | An animated change when the view changes and when the clock's minute changes: one of 7 effects at random ([below](#transitions)). |
| Time sync | NTP (`pool.ntp.org`) in the background, with daylight saving time. A timer keeps the time between syncs and without Wi-Fi. The time survives software resets. |
| Wi-Fi | Up to 4 stored networks, the strongest one found is used. Access point with a web form on first start. |
| Web UI | Start page with live values and 24 h charts, JSON API, log page. Settings page: time zone, brightness, night dimming, view durations. |
| Storage | Wi-Fi and settings in EEPROM (flash). |
| Platforms | ESP8266 and ESP32 from one code base. |

### 7.2 Architecture

```mermaid
flowchart TB
    main["main.cpp<br/>setup() / loop()"]
    subgraph Display
        sdd["SegmentDisplayDriver<br/>segment-display.*"]
        font["Font : IFont<br/>bitmap-font.* / fonts/"]
        max["Max7219Driver : IMax7219Driver<br/>max7219driver.*"]
    end
    subgraph Services
        clk["HardwareClock<br/>clock.*"]
        env["EnvSensorAHT20BMP280<br/>env-sensor.*"]
        net["WifiLink<br/>wifi-link.*"]
        web["WebUi<br/>web-ui.*"]
        cfg["ApplicationConfig<br/>application-config.*"]
        log["Logger<br/>logger.h"]
    end
    main --> sdd
    main --> clk
    main --> env
    main --> net
    main --> web
    sdd --> font
    sdd --> max
    max --> spi[("SPI bus")]
    env --> i2c[("I²C bus")]
    net --> cfg
    net --> log
    web --> cfg
    web --> log
    cfg --> eeprom[("EEPROM")]
```

| Module | Files | Responsibility |
|---|---|---|
| `Max7219Driver` | `max7219driver.*`, `imax7219driver.h` | Raw SPI: `beginData()`, `sendData(addr, value)`, `endData()`. |
| `SegmentDisplayDriver` | `segment-display.*`, `display-geometry.h` | Bitmap buffer, pixel → segment encoding, chip configuration, frame output. |
| `Font` | `bitmap-font.*`, `font.h`, `firmware/lib/fonts/` | Reads glyphs from flash and draws them into the bitmap. |
| `HardwareClock` | `clock.*` | Keeps UTC time with a 250 ms timer tick, gives local time. |
| `TimeKeeper` | `time-keeper.*` | Sets the clock only from a valid NTP time or snapshot. No Arduino dependency. |
| `NtpTimeSource` | `ntp-time-source.*` | Background SNTP, reports each completed sync. |
| RTC store | `rtc-store.*` | Keeps a time snapshot in RTC memory. Restored only after a software, watchdog or crash reset. |
| `EnvSensorAHT20BMP280` | `env-sensor.*` | Reads sensors, finds and re-initializes them, 24 h history (64 points, oldest first, `ring-history.h`). |
| `SensorFilter` | `sensor-filter.*` | Range check, median, spike rejection, stale detection. No Arduino dependency. |
| `WifiLink` | `network/wifi-link.*`, `wifi-schedule.h` | Station mode, or the setup access point while the stored networks are retried. The timing rules (when to try which network) are in `lib/network/wifi-schedule.h`, tested on the PC. |
| `WebUi` | `web/web-ui.*`, `web/dashboard-page.h` | HTTP server and pages, mDNS. |
| `ApplicationConfig` | `application-config.*`, `config-record.*` | Stores Wi-Fi and display settings in EEPROM with checksum. Validates input. |
| `Logger` | `logger.h` | Serial log, keeps the last 5 KB of whole lines for the web UI (fixed buffer, `log-history.h`). |

### 7.3 Display driver API

The constructor does not touch the hardware. Call `begin()` from `setup()`.
Drawing methods change only memory. Only `begin()`, `configure()`, `setBrightness()` and `update()` send data on the SPI bus.

| Method | Effect |
|---|---|
| `begin()` | Starts the SPI bus, configures all chips and sends an empty frame. |
| `configure()` | Sends the 5 control registers to all chips. |
| `setBrightness(0..15)` | Sets register `0x0A` on all chips. The value is kept for all later frames. Values above 15 become 15. |
| `getBrightness()` | Returns the current brightness. |
| `clear()` | Clears the bitmap (no SPI transfer). |
| `putText(str, font, x, y, spacing)` | Draws text at pixel (x, y). Spacing in pixels between glyphs. Text that goes past the right edge is cut. |
| `setPixel(x, y, on)` | Sets one virtual pixel (0–127, 0–35). Pixels outside the display are ignored. |
| `update()` | Sends one frame: the 5 control registers, then the 8 digit registers. |
| `displayPixelsWidth()` | Returns 128. |

> **Self-repair:** each `update()` sends all control registers again. If noise on the chain corrupts a register (for example scan limit, intensity or shutdown), the next frame repairs it. This takes approx. 4 ms per frame.

**Example:**

```cpp
displayDriver.clear();
displayDriver.putText("12:34", &font1, 3, 0, 4);          // big clock text
displayDriver.setPixel(0, 34, true);                      // one dot on the bottom row
displayDriver.update();                                   // send to the display
```

### 7.4 Main loop

The main loop runs every 50 ms.

| Period | Action |
|---|---|
| Every loop (50 ms) | Handle HTTP requests. Read the clock. |
| Every 250 ms (timer tick) | Draw the current view, send the frame (control registers + digits). On a new view or a new minute, start a transition. |
| Every 40 ms, during a transition | The next transition frame (25 frames per second). The views wait until it ends. |
| Every second | Read the sensors. Count view time. Set the day or night brightness. Save a time snapshot to RTC memory. |
| End of view time | Go to the next view. |
| Every loop | Check for a completed NTP sync. Set the clock only if the time is valid. |

| View | Content | Font | Default duration |
|---|---|---|---|
| 0 | `HH:MM` and seconds bar | font 1 | 60 s |
| 1 | `t` + temperature (°C), `t--` if unknown | font 2 | 10 s |
| 2 | `h` + humidity (%), `h--%` if unknown | font 2 | 10 s |
| 3 | `p` + pressure (hPa), `p--` if unknown | font 2 | 5 s |

Change the durations on the settings page (`/configure`). A view with 0 seconds is not shown.

#### Transitions

When the view changes, and on the clock view when the minute changes, the display plays one of 7 effects, chosen at random (the same one can come again; the hardware random number generator seeds the choice at start-up). The effects only switch whole segments on and off: the chips can only dim the whole display.

| Effect | | Length |
|---|---|---|
| Dissolve: segments switch in random order | ![dissolve](docs/images/transition-dissolve.gif) | 0.6 s |
| Glitch: noise, one flash and a dark frame, then the noise fades | ![glitch](docs/images/transition-glitch.gif) | 0.5 s |
| Roll: each digit column rolls up, left to right | ![roll](docs/images/transition-roll.gif) | 0.8 s |
| Scanner: a lit bar sweeps across | ![scanner](docs/images/transition-scanner.gif) | 0.6 s |
| Rain: the old pixels fall out, the new ones fall in | ![rain](docs/images/transition-rain.gif) | 1.3 s |
| Iris: a ring opens from the centre | ![iris](docs/images/transition-iris.gif) | 0.6 s |
| Scramble: digits show random segments, then settle | ![scramble](docs/images/transition-scramble.gif) | 0.9 s |

The images were made by the firmware's own transition code ([`lib/display/transition.cpp`](firmware/lib/display/transition.cpp)), compiled for the PC.

| Cost | Value |
|---|---|
| RAM | 1.75 KB: the old view, the new view and the frame, 1 bit per pixel (576 B each) |
| Flash | About 3.5 KB |
| Time per frame | The pixels (integer maths, a hash for the random patterns) plus the usual frame send (about 12 ms at 500 kHz SPI); the main loop keeps serving the web pages between frames |

### 7.5 Build and flash

Requirements: [PlatformIO](https://platformio.org/) (CLI or VS Code extension); setup on a new machine: [Quick start](#quick-start-set-up-a-clean-machine). The PlatformIO project is the `firmware/` folder: open that folder in VS Code, or run the commands in it (or `make upload` / `make monitor` in the repository root).

| Environment | Board | Command |
|---|---|---|
| `esp8266mod` | ESP-12E, 4 MB flash | `pio run -e esp8266mod -t upload` |
| `upesy_wroom` | ESP32 uPesy WROOM | `pio run -e upesy_wroom -t upload` |
| `native` | PC (unit tests) | `pio test -e native` |

```bash
git clone https://github.com/asmalx/7-segment-display-clock.git
cd 7-segment-display-clock/firmware  # the PlatformIO project
pio run -e esp8266mod -t upload      # build and flash
pio device monitor -e esp8266mod     # serial log (74880 baud)
```

Library (installed by PlatformIO, version pinned): `adafruit/Adafruit BMP280 Library @ 2.6.8`. The AHT20 is read directly over I²C (`aht20-protocol.*`).

### 7.6 First start: Wi-Fi setup

```mermaid
sequenceDiagram
    participant C as Clock
    participant P as Phone / PC
    participant R as Home router
    C->>C: Read the stored networks (up to 4) from EEPROM
    C->>C: Scan, try the stored networks found,<br/>strongest first, then the others (10 s each)
    alt No network stored, found or connected
        C->>C: Start access point "ClockSetup"<br/>(retry the stored networks in turn: 15 s every 2 min,<br/>not while a phone is connected)
        P->>C: Connect to "ClockSetup" (password 11111111)
        P->>C: Open http://192.168.4.1/
        P->>C: Send SSID and password
        C->>C: Save to EEPROM, restart
    end
    C->>R: Connect as station
    C->>C: Start HTTP server and mDNS "clock.local"
    P->>C: Open http://clock.local/
```

**Steps:**

1. Power on the clock. The display shows `WiFi`.
2. If no network is stored, the clock starts the access point `ClockSetup`.
3. Connect your phone to `ClockSetup`. The password is `11111111`.
4. The phone opens the setup page by itself (captive portal). If it does not, open `http://192.168.4.1/` (any other address also leads there).
5. Enter the SSID and password of your network. Push **Save**.
6. The clock restarts and connects to your network.
7. Open `http://clock.local/` (or the IP address from the serial log).

While the setup access point runs, the display shows `Setup` for 5 s of every 30 s.

**Add a network when no known network is in range:** nothing to do: the clock starts `ClockSetup` by itself. Add the network there.

**Add a network while a known network is in range** (two ways):
- Open `http://clock.local/wifi` on the known network.
- Or power the clock off and on **3 times** in a row, each time within 10 s of switching it on (or before it shows the time, while it is still connecting). The display shows `Setup` and the clock starts `ClockSetup` without connecting. The stored networks are tried again after 10 min, or after a restart.
  The count is a small file in the flash file system (LittleFS), not in the settings: cutting the power while it is written cannot damage the settings.

**More networks:** the clock stores up to 4 networks, for example home, office and a phone hotspot. Add or remove them on `http://clock.local/wifi`, or on the setup page of `ClockSetup`.

| Situation | What the clock does |
|---|---|
| Startup | Scans, then tries the stored networks it found, strongest signal first, then the others (a hidden network is not in a scan). 10 s each. |
| None found or connected | Starts `ClockSetup` and tries the stored networks in turn (hidden ones too), 15 s each after a 2 min pause. When one connects, it restarts in station mode. |
| Connection lost for 1 min | Tries the next stored network every 20 s until one connects. With one stored network, the system reconnects by itself. |

The time continues in all cases: see [7.9](#79-time-keeping).

### 7.7 Web endpoints

| Mode | Path | Method | Function |
|---|---|---|---|
| AP | `/` | GET, POST | Stored networks and a form (any other path redirects here: captive portal; a DNS server answers every name with the clock's address). POST `s=<ssid>&p=<password>`: checks, saves and restarts. POST `remove=<ssid>`: removes a network. A change restarts the clock. |
| Station | `/` | GET | Start page: time, sensor values, time source, drift, Wi-Fi signal, uptime, 24 h charts. Refreshes every 5 s. |
| Station | `/api/status` | GET | The same data as JSON (unknown values are `null`; `history` has 64 samples, 22.5 min apart, oldest first). |
| Station | `/status` | GET | Log history (plain text). |
| Station | `/wifi` | GET, POST | Stored networks: the same as the AP page, but a change does not restart. |
| Station | `/configure` | GET, POST | Settings form: time zone, day and night brightness, night hours, view durations. POST checks all values and saves them; nothing is saved if one is invalid. |

### 7.8 Stored settings (EEPROM)

The settings are one record with a header and a checksum at its end:

| Offset | Size | Field | Since |
|---|---|---|---|
| 0 | 4 | Magic number `0xC10C5E77` | |
| 4 | 2 | Format version (5) | |
| 6 | 2 | Record size (472) | |
| 8 | 33 | Wi-Fi network 1: SSID (up to 32 bytes, UTF-8) | v2 |
| 41 | 64 | Wi-Fi network 1: password (empty = open) | v2 |
| 105 | 11 | (reserved: padding and an old, unused location) | v2 |
| 116 | 48 | Time zone (POSIX TZ rule) | v3 |
| 164 | 1 | Brightness, day (0–15) | v3 |
| 165 | 1 | Brightness, night (0–15) | v3 |
| 166 | 1 | Night from hour (0–23) | v3 |
| 167 | 1 | Night to hour (0–23) | v3 |
| 168 | 4 | Seconds per view: clock, temperature, humidity, pressure | v3 |
| 172 | 4 | Clock drift in ppm (`float`, measured, + = fast) | v4 |
| 176 | 3 × 97 | Wi-Fi networks 2–4: SSID (33) and password (64); an empty SSID is a free place | v5 |
| 467 | 1 | (padding) | |
| 468 | 4 | Checksum (FNV-1a over all bytes before it) | |
| — | 512 | Reserved EEPROM size | |

New fields are only added at the end. A record from version 2 on is read by its size: an older, shorter record keeps its fields, and the new fields get their defaults ([`firmware/lib/settings/settings-defaults.h`](firmware/lib/settings/settings-defaults.h)). Then it is rewritten once in the current format.

| EEPROM content at boot | Result |
|---|---|
| Valid record | Settings loaded. A field with an invalid value gets its default; a damaged network is removed and the ones after it move up. |
| Older, shorter record from version 2 on (for example 120, 176 or 180 bytes) | Settings kept, new fields get defaults, rewritten once in the new format |
| Blank (new chip), damaged or unknown | Defaults: no Wi-Fi, so the setup access point starts |

Input checks in the web UI:

| Value | Accepted |
|---|---|
| SSID | 1–32 bytes of UTF-8 (a Cyrillic letter is 2 bytes), no control characters |
| Password | Empty (open network) or 8–63 printable characters |
| Time zone | POSIX TZ rule, 3–47 characters: a zone name and an offset at least |
| Brightness | 0–15 |
| Night hours | 0–23; the same hour twice turns night brightness off |
| View seconds | 0–255 (0 = view not shown); at least one view above 0 |


### 7.9 Time keeping

The clock has no RTC chip. It keeps the time with a 250 ms timer, corrects it from NTP, and corrects its own rate error (drift) also without network.

```mermaid
stateDiagram-v2
    [*] --> Unknown: power on
    [*] --> Restored: software reset,<br/>valid snapshot in RTC memory
    Unknown --> Synced: valid NTP time
    Restored --> Synced: valid NTP time
    Synced --> Synced: valid NTP time (about every hour)
    note right of Unknown: display shows --:--
```

| Rule | Details |
|---|---|
| Only valid time changes the clock | NTP results must be between 2024-01-01 and 2099-12-31 (UTC). Other values are rejected and counted. |
| No Wi-Fi: no change | Without a completed NTP sync, the clock runs on. Nothing resets it; only the drift correction steps it. |
| Drift correction | Each NTP sync also measures how fast the clock runs, over a baseline of 12–72 h (network delay is then below 1 ppm). While the time is known, the clock is stepped by 1 s each time the error reaches 0.5 s: at 20 ppm, once every 14 h. A step keeps the fraction of the second. Result (simulation test, 30 days without network): the time stays within 1.5 s, and the shown second within 1.75 s (the display steps in 250 ms); without the correction a 20 ppm clock is 52 s off. The rate is stored in EEPROM when it changes by 2 ppm or more, and used after a restart until a new measurement exists. The start page shows it (`/api/status`: `driftPpm`, `driftHours`). |
| No blocking | SNTP runs in the background. The main loop never waits for the network. |
| Software resets | Each second, a snapshot (with checksum) goes to RTC memory. After a crash, watchdog reset or software restart, the time comes back from it. After power-on, the reset button or a firmware upload it is not used: the chip may have been stopped for any time. |
| Wi-Fi lost at boot | The setup access point starts. The stored networks are retried in turn, 15 s each after a 2 min pause, but not while a phone is connected to the setup access point (the retry scan would disconnect it). When one connects, the clock restarts in station mode (the time is kept) and syncs. |

**Time zone.** Set it on the settings page (`http://clock.local/configure`). Choose from the list or type a POSIX TZ rule. It applies at once. The rule includes daylight saving time:

| Region | Rule |
|---|---|
| Eastern Europe (default) | `EET-2EEST,M3.5.0/3,M10.5.0/4` |
| Central Europe | `CET-1CEST,M3.5.0,M10.5.0/3` |
| United Kingdom | `GMT0BST,M3.5.0/1,M10.5.0` |
| US Eastern | `EST5EDT,M3.2.0,M11.1.0` |

---

## 8. Fonts and the font generator

### 8.1 Firmware fonts

| Font | Use | Height | Characters | Size in flash |
|---|---|---|---|---|
| `font1` | Clock (`HH:MM`) | 33 px | `!` … `~` (94) | 8887 B + 190 B offsets |
| `font2` | Sensor values | 33 px | `!` … `~` (94) | 6548 B + 190 B offsets |

**Font 1:**

![font1](docs/images/font1-charset.png)

**Font 2:**

![font2](docs/images/font2-charset.png)

> The fonts have no glyph for the space character (`' '`). A space, and any character without a glyph, is drawn empty and H / 4 pixels wide.

### 8.2 Font data format

Each glyph is a bitmap stored column by column, top to bottom. The bits are packed LSB first.
A byte can hold the end of one column and the start of the next column.

```text
Glyph H = 33 rows, W columns          Byte stream
                                      byte 0: col 0, rows 0..7    (bit 0 = row 0)
   col: 0  1  2 ...                   byte 1: col 0, rows 8..15
row 0   b0 ...                        byte 2: col 0, rows 16..23
row 1   b1                            byte 3: col 0, rows 24..31
 ...                                  byte 4: col 0 row 32, col 1 rows 0..6
row 32  b32                           ...

pixel(i, j) = bit (i + j*H) % 8 of byte  start + (i + j*H) / 8
```

| Array | Type | Content |
|---|---|---|
| `fontBitmapN[]` | `uint8_t`, `PROGMEM` | All glyphs, one after the other. |
| `fontOffsetsN[]` | `uint16_t`, `PROGMEM`, 95 entries | Start index of each glyph. The last entry is the total size. |

- Glyph index: `c - '!'`.
- The last byte of a glyph is padded with zero bits: `bytes = ceil(H * W / 8)`.
- Glyph width: `(offset[k+1] - offset[k]) * 8 / H` (rounded down). This is exact for `H >= 8`.
- A glyph with 0 bytes is empty.
- The height `H` is a constructor parameter: `Font(fontBitmap1, fontOffsets1, 33)`.

### 8.3 Font generator (`font-generator/`)

The generator converts a TTF/OTF font into this format, and shows how the font looks on the display.

![font generator preview](docs/images/fontgen-preview.png)

**Install** (Python 3.10 or later): `make setup` in the repository root ([Quick start](#quick-start-set-up-a-clean-machine)), or only the generator:

```bash
cd font-generator
python3 -m venv .venv && . .venv/bin/activate
pip install -r requirements.txt
# the window needs Tkinter from the OS, for example: sudo apt install python3-tk
```

**Window:** `python main.py` (or `make font-window` in the repository root).

**Command line:** `python main.py FONT [options]` (the same as `python -m fontgen`; `make font FONT=… ARGS="…"` in the repository root):

```bash
python main.py ../fonts/MyFont.ttf --name 3 --preview preview.png
```

| Option | Default | Effect |
|---|---|---|
| `--name N` | `3` | Font number: writes `firmware/lib/fonts/fontN.cpp` with `fontBitmapN`, `fontOffsetsN`. |
| `--height H` | `33` | Glyph height in pixels (8–36). |
| `--size S` | `auto` | Font size. `auto`: the largest size at which no glyph is cut at the top or bottom. |
| `--threshold T` | `128` | Ink level (0–255) above which a pixel is on. Lower = bolder. |
| `--only CHARS` | all | Only these characters get pixels; the others stay empty (0 bytes). For a clock-only font: `--only '0123456789:-'` (approx. 1.5 KB instead of 6–9 KB). |
| `--preview FILE` | — | PNG of `--sample` (default `12:34`) on the 7-segment display, as the clock view draws it. |
| `--sheet FILE` | — | PNG of all glyphs. |
| `--spacing P` | `4` | Pixels between glyphs in the preview. Reduced down to 1 if the text is too wide, as the clock does. |
| `--out FILE` | — | Write to another file. |
| `--dry-run` | — | Check and preview only; write no C++ file. |

The generator reports the flash size, the widest glyph, cut glyphs, glyphs without pixels at this threshold, and a sample that is wider than the display.

The window has a live preview, size and threshold sliders, **Fit size** and an **Export C++** button.

**Vertical placement:**

| Characters | Placement |
|---|---|
| `.` `,` `_` | Bottom |
| `"` `'` `^` `` ` `` `:` `;` | Top |
| All others | Vertical center |

| Module | Function |
|---|---|
| `fontgen/glyphs.py` | Renders each character at a fixed height; finds the size at which nothing is cut. |
| `fontgen/encode.py` | Packs glyphs column by column, writes and reads `fontN.cpp`. |
| `fontgen/display.py` | Previews: text → 128 × 36 bitmap → segment bytes → 7-segment image, the same steps as the firmware. |
| `fontgen/cli.py`, `fontgen/gui.py` | Command line and window. |

### 8.4 Add a new font to the firmware

1. Put the font file into [`fonts/`](fonts/), then make the font and look at the preview:
   ```bash
   cd font-generator
   python main.py ../fonts/MyFont.ttf --name 3 --preview preview.png
   ```
2. A new number: the generator prints the lines for `firmware/lib/fonts/fonts.h` and `firmware/src/main.cpp`. Add them.
3. Use the font in `main.cpp`, for example in `drawClock()`: `&font3` in place of `&font1`.
4. Add the font to `firmware/test/test_font/test_font.cpp` (`checkFont`): the test checks that the offsets and the byte counts match.
5. Make sure the font fits in flash. A full 33 px font needs approx. 6–9 KB.

To replace font 1 or 2, use `--name 1` or `--name 2` with the same `--height` as in `fonts.h` (33; the generator refuses another height). Font 1 is the clock font: `RealFonts` in `test_font.cpp` checks its digit widths, so update the expected widths there.

### 8.5 Choosing a font

Font files are not included in this repository. Put your own TTF/OTF files into [`fonts/`](fonts/).

Only 1/3 of the virtual pixels are live, so thin strokes can disappear. Always check `--preview`.

| Font property | Result on the display |
|---|---|
| Bold, simple shapes | Best result. All strokes are visible. |
| Medium weight | Good for digits. Test letters before use. |
| Thin, script or decorative | Strokes break up. Use only at full height, and a lower `--threshold`. |
| Very wide | Fewer characters fit on 128 pixels. |

Test the digits `0`–`9` and `:` first: the clock uses these characters most (`--sample 08:58`).

---

## 9. Proposal: load fonts without a firmware rebuild

Today a font is C++ code: a new font needs the generator, a build and a USB upload. A possible next step (not implemented):

```mermaid
flowchart LR
    A["TTF / OTF"] -- "python -m fontgen --format bin" --> B["font3.f7s<br/>header + offsets + bitmap"]
    B -- "upload on http://clock.local/fonts" --> C["LittleFS<br/>(flash file system)"]
    C -- "load at start" --> D["Font (RAM)"]
    D --> E["settings page:<br/>font per view"]
```

| Part | Change |
|---|---|
| File format | The same data as `fontN.cpp`, as one binary file: magic, version, height, first and last character, `offsets[]`, `bitmap[]`. The generator writes it with a new `--format bin`. |
| Storage | LittleFS in the free flash (the ESP8266 module has 4 MB, the firmware uses less than 0.5 MB). |
| Upload | A web page `/fonts`: upload, list, delete. The file is checked (magic, sizes, offsets) before it is used. |
| Firmware | `Font` reads from a RAM copy (a full font is 6–9 KB, the ESP8266 has approx. 40 KB free) instead of `PROGMEM`. The built-in fonts stay as the fallback. |
| Settings | The font for the clock and for the values, on the settings page. |

This keeps the generator as the one tool for fonts, and a new font needs only the web browser on the clock side.

---

## 10. Tests

Unit tests use GoogleTest and run on the PC (`env:native`). No hardware and no Arduino framework are necessary.

The tested code depends only on interfaces. Test doubles replace the hardware:

| Interface | Real implementation | Test double |
|---|---|---|
| `IMax7219Driver` | `Max7219Driver` (SPI) | `RecordingMax7219`: records every SPI burst |
| `IFont` | `Font` (flash bitmaps) | `SolidFont`: solid rectangles |
| `IEpochClock` | `HardwareClock` (timer) | `FakeClock` |
| `ITimeSource` | `NtpTimeSource` (SNTP) | `FakeTimeSource`: queued sync results, empty = no network |

```bash
cd firmware
pio test -e native       # or in the repository root: make firmware-test
```

**Coverage:**

```bash
make coverage            # in the repository root: both modules, HTML in firmware/coverage/ and font-generator/htmlcov/
```

`env:coverage` runs the same tests with `--coverage`, then [gcovr](https://gcovr.com/) makes the report. The flags and the thresholds are in the [`Makefile`](Makefile) (`firmware-coverage`), and CI runs the same target. Only `lib/` is measured: `src/` needs the Arduino core and is not built for the PC. So keep logic in `lib/`, and keep `src/` to the hardware and the glue.

| Group | Checks |
|---|---|
| Configuration | Init registers and brightness go to all 24 chips, one burst per register. |
| Frame output | 8 bursts per frame, chip data in buffer order, `clear()` sends nothing. |
| Digit addressing | Every digit has its own buffer index. Board and chip order follow the schematic. |
| Pixel encoding | Each live pixel lights one segment. Other pixels are ignored. Text advances by width + spacing. |
| Time keeping | No network: the clock never changes. Invalid NTP results are rejected. Snapshot checksum and range. `millis()` overflow. The NTP fraction of the second goes to the clock; drift steps keep it. |
| Offline accuracy | A simulated oscillator at −35 to +120 ppm: with a stored or a measured (2 days of hourly syncs) drift, the time stays within 1.5 s for 30 days (plus up to 250 ms on the display, which steps in quarters of a second). |
| Sensor filter | NaN, negative and out-of-range values rejected. Spikes removed. Real changes accepted. Unknown after repeated failures. |
| Settings record | Blank and damaged EEPROM, any flipped bit, shorter records from older versions, UTF-8 SSID up to 32 bytes, password and settings checks. |
| Quick restarts | The third quick start forces setup; a normal start resets the count; a new chip counts from 1. |
| Wi-Fi networks | Add, update, full list, remove and move up, damaged place dropped, connect order by signal (best of duplicates, stored order for equal signals, networks not found last). |
| Wi-Fi timing | Setup AP: a 15 s try after each 2 min pause, 10 min first after forced setup, never while a phone is connected, a phone that joins stops a try, `millis()` overflow. Station: lost once, the next network after 1 min then every 20 s, never with one network. |
| Log history | Order, capacity, whole-line dropping, lines longer than the buffer. |
| AHT20 protocol | Value conversion, busy and missing sensor, CRC: every single-bit error. |
| Fonts | Pixel order, last row and column, cut at the edges, "fits" result, space and non-ASCII, real font tables, every clock time fits. |
| Sensor history | Oldest-first order at every fill level and after wrap. |
| View cycle | Each view lasts exactly its duration. |
| Transitions | Every effect starts with the old view and ends with the new one in its duration; random choice (all effects come, repeats too), a seed changes the sequence; dissolve, glitch flash and dark frame, roll order, scanner bar, rain, iris centre, scramble keeps empty digits dark; `millis()` overflow; bitmap copy to and from the driver. |

### Continuous integration

GitHub Actions runs [`.github/workflows/ci.yml`](.github/workflows/ci.yml) for each push to `main` and for each pull request:

| Job | Command |
|---|---|
| Unit tests and coverage | `make firmware-coverage`: `pio test -e coverage` (in `firmware/`), then a `gcovr` report of `firmware/lib/`. The job fails below 95 % of lines or 90 % of branches. The HTML report is kept as the artifact `coverage-report`; the summary is on the run page. |
| Font generator | `make fontgen-coverage`: glyph size and placement, auto size, encoding (bit order, round trip), C++ file, display preview, command line. Fails below 95 % of lines (`.coveragerc`). |
| Firmware build, ESP8266 | `pio run -e esp8266mod` in `firmware/` (the `firmware.bin` is kept as an artifact) |
| Firmware build, ESP32 | `pio run -e upesy_wroom` in `firmware/` (the `firmware.bin` is kept as an artifact) |

---

## 11. Repository layout

```text
.
├── firmware/                    PlatformIO project (open this folder in VS Code)
│   ├── platformio.ini           Build environments
│   ├── src/                     Hardware and the application (Arduino)
│   │   ├── main.cpp             setup() / loop(), views
│   │   ├── logger.h             Serial log with history
│   │   ├── config/              Pins, SPI clock, serial speed; NTP server, setup network, host name
│   │   ├── display/             SPI driver for the MAX7219 chain
│   │   ├── time/                250 ms timer clock, background SNTP, time snapshot in RTC memory
│   │   ├── sensors/             AHT20 + BMP280
│   │   ├── network/             Wi-Fi: station mode, setup access point
│   │   ├── web/                 Web server, pages, start page (HTML + script, in flash)
│   │   └── settings/            Settings in EEPROM
│   ├── lib/                     Hardware-independent code: no Arduino, tested on the PC
│   │   ├── display/             Bitmap → segments, chain order, display size, font drawing, transitions
│   │   ├── fonts/               The two built-in fonts (written by the font generator)
│   │   ├── timekeeping/         Time validation, sync rules, drift measurement
│   │   ├── sensing/             Sensor filter, AHT20 protocol, history buffer
│   │   ├── settings/            Settings record, defaults, checksum, migration, input checks
│   │   ├── network/             Wi-Fi timing: when to try which stored network
│   │   └── util/                Log buffer, view rotation
│   └── test/                    GoogleTest unit tests (env:native)
├── .github/workflows/ci.yml     CI: unit tests, coverage and firmware builds
├── Makefile                     All local commands (make help)
├── requirements-dev.txt         Python tools for local work and CI (pinned)
├── font-generator/              Font generator (Python): main.py, fontgen/ package, tests/
├── fonts/                       Put your TTF/OTF files here (not included)
├── hardware/                    Schematic PDF, Gerber files, BOM
└── docs/images/                 Images for this README
```

---

## 12. Known issues and roadmap

### 12.1 Known issues

| Area | Issue |
|---|---|
| Hardware | No level shifter on the board. 3.3 V logic is below the MAX7219 input-high minimum. See [4.9](#49-logic-levels). |
| Firmware | Pinned to the older ESP32 platform (Arduino-ESP32 2.x). The 3.x timer API is different. |
| Firmware | ESP32 with Arduino-ESP32 2.x has a 32-bit `time_t`: the clock works until 2038-01-19. |

### 12.2 Roadmap

- [ ] Port to Arduino-ESP32 3.x (new timer API).
- [x] 24 h sensor charts on the start page.
- [x] Brightness control on the web page, with night dimming.
- [x] Time zone setting in the web UI.
- [ ] Brightness from a light sensor.
- [ ] Level shifter and power input on the PCB.
- [x] Export button in the font generator window.
- [ ] Load fonts without a firmware rebuild (see [9](#9-proposal-load-fonts-without-a-firmware-rebuild)).

---

## 13. Licenses

| Part | License |
|---|---|
| Project (firmware, tools, hardware files, documentation) | See [`LICENSE`](LICENSE). |
| Adafruit BMP280 library | BSD (downloaded by PlatformIO, not included) |
| Arduino cores for ESP8266 / ESP32 | LGPL 2.1 (downloaded by PlatformIO, not included) |
| Font files | Not included. Each font has its own license. Check it before you use a font or publish data generated from it. |
