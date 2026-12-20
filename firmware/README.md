# Firmware

PlatformIO project for the clock: ESP8266 (`esp8266mod`) or ESP32 (`upesy_wroom`). Open this folder in VS Code with the PlatformIO IDE extension, or run the commands below in it.

| Folder | Content |
|---|---|
| `src/` | Hardware and the application (Arduino): `main.cpp`, display SPI, clock timer, sensors, Wi-Fi, web pages, settings storage |
| `lib/` | Logic without Arduino: tested on the PC |
| `test/` | GoogleTest unit tests for `lib/` |

| Command | Does |
|---|---|
| `pio test -e native` | Unit tests on the PC (needs `g++` or `clang++`) |
| `pio test -e coverage` | The same with coverage data; report: main README, section 10 |
| `pio run -e esp8266mod` | Build (ESP32: `-e upesy_wroom`) |
| `pio run -e esp8266mod -t upload` | Build and flash |
| `pio device monitor -e esp8266mod` | Serial log (74880 baud) |

From the repository root the same is `make firmware-test`, `make coverage`, `make build`, `make upload`, `make monitor` (`make help`).

Setup on a new machine: main README, *Quick start*. Wiring, first start and Wi-Fi setup: sections 6 and 7.
