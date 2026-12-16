# Project guidance

## Overview

Arduino firmware for an ESP32-S3, MPU6050 and GC9A01 round display. See [hardware](docs/hardware.md) for wiring and sensor orientation and [firmware](docs/firmware.md) for the build and calibration workflow.

## Code layout

- `car-inclinometer.ino`: setup, sensor fusion, calibration, button and UI updates.
- `LGFX_GC9A01.hpp`: LovyanGFX display and SPI pin configuration.
- `ui.c`, `ui_Screen1.c`, headers, helpers, images and font: SquareLine Studio-generated LVGL 8.3.11 UI. Avoid unnecessary edits to generated assets; regeneration may overwrite changes.
- `lv_conf.h`: LVGL configuration; the generated UI requires 16-bit color and `LV_COLOR_16_SWAP` set to 0.

## Working on the firmware

- Preserve the current mounting transform and apply any axis remapping consistently to accelerometer and gyro readings, including gyro-bias calibration.
- Preserve saved zero calibration across reboots. If changing its representation or coordinate frame, handle existing stored values explicitly and document any need to recalibrate.
- Keep the active-low GPIO7 button and its calibration status feedback working unless a change explicitly requires otherwise.
- Keep hardware pin assignments and documentation in sync.
- Compile with `arduino-cli compile --fqbn esp32:esp32:esp32s3 .` when the required ESP32 core and libraries are available. The actual board may require a different target or options. No automated test suite is included; report hardware checks separately from compile results.
