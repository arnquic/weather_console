# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project overview

Monorepo for a two-part Arduino weather system, connected through Arduino IoT Cloud:

- **`weather_station/`** — sensor node. Reads temperature/humidity/pressure/light (or illuminance/UV on the ENV Shield) and publishes them to IoT Cloud. Runs on an MKR board (IoT Carrier or ENV Shield).
- **`weather_console/`** — touchscreen display. Receives those readings from IoT Cloud and renders a touch-scrubbable history graph. Runs on an Arduino Giga with Giga Display (fqbn `arduino:mbed_giga:giga`).

**Each subfolder has its own `README.md` with its architecture, build commands, and app-specific rules. Read the README of the app you are changing before editing it.** Keep app-specific instructions in those READMEs, not in this file.

## Repo layout

Each subfolder is a self-contained Arduino sketch: the `.ino` file shares its folder's name, so compile a sketch by pointing `arduino-cli` at its subfolder. The repo root is not a sketch.

## Build / upload / verify

This is an Arduino CLI project (no npm/make build system). Use the `arduino-cli` skills already configured in this environment (arduino-build, arduino-upload, arduino-boards, arduino-libs) rather than invoking `arduino-cli` manually when possible. Run commands from the repo root and pass the sketch folder:

- Compile: `arduino-cli compile --fqbn <fqbn> <weather_console|weather_station>`
- Upload: `arduino-cli compile --fqbn <fqbn> --upload -p <port> <sketch folder>`
- List connected boards/ports: `arduino-cli board list`

There are no automated tests; verification is by compiling and by exercising the hardware.

## Cross-app contract

The IoT Cloud properties are the interface between the two apps. The station declares them in `weather_station/cloud_properties.h`; the console declares matching ones in `weather_console/thingProperties.h`. Today they are `temp`, `humidity`, `pressure`, and `light_alpha`. If you rename, add, remove, or change the type or units of a property, update both sides and the Arduino IoT Cloud "Thing".

## Secrets

Never commit credentials. `.gitignore` excludes every `secrets.h`; do not read, print, or copy the contents of those files, and do not remove that ignore rule.

## Docs

Design specs and implementation plans for the console live in `weather_console/docs/superpowers/`.
