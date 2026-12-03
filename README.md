# DuploTrain32

[![PlatformIO CI](https://github.com/crathje/DuploTrain32/actions/workflows/test-build-pio.yml/badge.svg)](https://github.com/crathje/DuploTrain32/actions/workflows/test-build-pio.yml)

An ESP32-based BLE controller for a LEGO DUPLO train. A potentiometer controls speed and direction, while buttons trigger train sounds and change its light color. A Wi-Fi control page and OTA update page are also included.

![Train and controller overview](misc/train-with-controls-overview.jpg)

## Features

- Scans for and connects to nearby BLE trains whose device name starts with `Train`.
- Controls forward and reverse speed, with a neutral zone around the potentiometer's center.
- Plays brake, honk, water, steam-whistle, and crossing-whistle sounds.
- Cycles the train light color.
- Provides a Wi-Fi web page for sound and color controls, plus firmware updates at `/update`.

## Hardware

The firmware has default pin mappings for ESP32 DevKit V1 and ESP32-C3 DevKitM-1 boards:

| Control | ESP32 DevKit V1 | ESP32-C3 DevKitM-1 |
| --- | ---: | ---: |
| Speed/direction potentiometer | GPIO 35 | GPIO 0 |
| Brake | GPIO 32 | GPIO 1 |
| Honk | GPIO 33 | GPIO 2 |
| Water | GPIO 25 | GPIO 3 |
| Steam whistle | GPIO 26 | GPIO 4 |
| Crossing whistle | GPIO 27 | GPIO 5 |
| Light/color | GPIO 14 | GPIO 6 |

Button inputs use internal pull-ups and are active-low. The default pin values can be overridden with the corresponding `DEFAULT_PIN_*` build definitions.

The train's hub identification is shown here:

![Train hub model number](misc/train-model-number.jpg)

## Build

Install [PlatformIO Core](https://platformio.org/install/cli), then build both supported boards from the project directory:

```sh
pio run -e esp32-c3-devkitm-1 -e esp32doit-devkit-v1
```

To build or upload one board individually:

```sh
pio run -e esp32-c3-devkitm-1
pio run -e esp32-c3-devkitm-1 -t upload
```

Change the environment to `esp32doit-devkit-v1` to target the ESP32 DevKit V1. Firmware binaries are written to `.pio/build/<environment>/firmware.bin`.

## CI builds and artifacts

The [PlatformIO CI workflow](https://github.com/crathje/DuploTrain32/actions/workflows/test-build-pio.yml) builds both board environments on pushes and pull requests. After a successful run, download its `build-<UTC commit timestamp>` artifact from the run's **Artifacts** section. It contains a firmware binary for each board.

## Wi-Fi controls

The device starts a Wi-Fi setup portal named `DuploTrain32` if it does not have saved network credentials. Once connected, its serial output reports the device IP address. Open that address in a browser for sound and color controls; firmware updates are available at `/update`.
