# OliwciaSerce 💖

LED animation controller for a 16-pixel WS2812B LED ring, running on an **ESP32-C3**. Built with PlatformIO + Arduino + FastLED.

## Hardware

| Part | Detail |
|---|---|
| MCU | ESP32-C3-DevKitM-1 |
| LEDs | WS2812B ring, 16 pixels |
| LED data pin | GPIO 1 |
| Upload port | COM19 |

Wiring (see `diagram.json` for Wokwi simulation):
- `GPIO 1` → ring DIN
- `GND` → ring GND
- `5V` → ring VCC

## Features

- **Effect system** – 11 switchable LED effects (see below)
- **Render pipeline** – 16-bit colour internally, gamma correction, colour correction, black cutoff
- **2D mapping** – virtual polar coordinate map for 2D-aware effects on a ring
- **Serial console** – interactive UART console (921 600 baud) with keyboard bindings, variables and commands
- **Task manager** – FreeRTOS tasks for animation, LED driver, console, and task-list display
- **NVS config storage** – variables persist across reboots via ESP32 NVS

## Effects

| Key | Effect | Notes |
|---|---|---|
| `R` | Rainbow | Full-ring sweep |
| `E` | Rainbow (mirrored, reverse) | |
| `W` | Rainbow (slow, narrow) | |
| `C` | Cylon | Single bouncing dot |
| `V` | Cylon (mirrored) | |
| `F` | FillRect2D | 2D-mapped fill |
| `T` | Rainbow2D | Radial 2D rainbow |
| `S` | Solid | Fixed RGB colour |
| `A` | SolidHSV | Fixed HSV colour |
| `D` | SolidPulsing | Pulsing solid colour |
| `I` | SolidWhite | White, adjustable warmth |
| `H` | BPM | Beat-synced colour cycle |

Switch effects with keyboard shortcuts or the `play <name>` console command.

## Console Commands

```
play <name>         Switch effect
pause               Toggle animation on/off
fade <bright> [ms]  Smooth brightness fade (default 600 ms)
preview             Print current LED colours to terminal
tasks               Show FreeRTOS task stats
led.gamma <v>       Set gamma correction (e.g. 2.8)
led.cutoff <v>      Set black-level cutoff (0–65535)
nvs.dump            Dump saved config
restart             Reboot device
```

### Key bindings

| Key | Action |
|---|---|
| `Space` | Pause / resume |
| `[` / `]` | Brightness −10 / +10 |
| `,` / `.` | Brightness −1 / +1 |
| `-` / `=` | FPS −5 / +5 |
| `/` | LED preview |
| `\` | Task list |

## Building

```sh
# Build & upload
pio run -t upload

# Open serial monitor
pio device monitor
```

The `SwatLibs` library collection is bundled directly in the `lib/SwatLibs` folder.

## Project Structure

```
src/
  main.cpp              Entry point
  app/
    AppOliwka.cpp/.h    Main application class
    2dmapping.hpp       Polar → LED index mapping
    fx/                 Effect implementations
    tasks/              FreeRTOS task functions
include/
  Config_App.h          Feature flags & compile-time config
  Config_All.h          Includes aggregator
```
