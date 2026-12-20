# weather_station

Arduino sketch that reads environmental sensors and publishes them to Arduino IoT Cloud, where [`../weather_console`](../weather_console) picks them up. It supports two boards, selected at compile time.

## Choosing a board

`board_config.h` defines exactly one of `BOARD_MKR_IOT_CARRIER` or `BOARD_MKR_ENV_SHIELD` (a compile-time `#error` fires if zero or both are defined). Edit it, then recompile and upload to that device.

| Board | Sensors | Local output |
| --- | --- | --- |
| `BOARD_MKR_IOT_CARRIER` | temp, humidity, pressure, light (`light_alpha`) | Carrier display; touch buttons 0–3 show temp / humidity / light / pressure |
| `BOARD_MKR_ENV_SHIELD` | temp, humidity, pressure, illuminance, UV index | Serial report every 5 s |

Temperature is read in °F on both boards.

## Layout

- `weather_station.ino` — `setup()` connects to IoT Cloud (blocking until connected), then calls `initSensors()`/`initOutput()`; `loop()` runs `ArduinoCloud.update()`, `updateSensors()`, `updateOutput()`.
- `cloud_properties.h` — declares the cloud properties (global variables) and `init_cloud_properties()`. All properties are read-only and published on change. The console expects `temp`, `humidity`, `pressure`, and `light_alpha`, so renaming these breaks it.
- `sensors.h` / `output.h` — the board-independent interface; implemented per board by `sensors_carrier.cpp` / `sensors_env.cpp` and `output_carrier.cpp` / `output_env.cpp`. Each `.cpp` is wrapped in `#if defined(BOARD_...)`, so only the selected board's code is compiled.
- `carrier_hardware.h` — Carrier hardware include/instance shared by the Carrier sources.

## Secrets

`secrets.h` holds the Wi-Fi credentials and is **git-ignored**. Create it locally; do not commit it.

## Build

Run from the repo root, using the fqbn for your MKR board (see `arduino-cli board list`):

```
arduino-cli compile --fqbn <fqbn> weather_station
```
