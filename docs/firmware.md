# Firmware

## Build

Open `car-inclinometer.ino` in Arduino IDE with an appropriate ESP32-S3 board selected, or compile from the project root using Arduino CLI:

```sh
arduino-cli compile --fqbn esp32:esp32:esp32s3 .
```

The generic ESP32-S3 target is a build check, not a guarantee of the correct settings for every board. Select the actual board, flash and USB options before uploading. The sketch folder must be named `car-inclinometer` for Arduino's sketch naming convention.

The following installed versions have been used for a successful generic ESP32-S3 compile:

| Dependency | Version |
| --- | --- |
| Espressif ESP32 Arduino core (`esp32:esp32`) | 4.0.0 |
| LVGL | 8.3.11 |
| LovyanGFX | 1.3.0 |
| Adafruit MPU6050 | 2.2.9 |
| Adafruit Unified Sensor | 1.1.15 |
| Adafruit BusIO | 1.17.4 |

Arduino's `Wire` and ESP32's `Preferences` are supplied by the board core. The generated UI targets LVGL 8.3.11; LVGL 9 is not a drop-in replacement. Ensure the build uses the project's `lv_conf.h`: the UI requires 16-bit color and `LV_COLOR_16_SWAP` set to 0.

## Using and setting zero

Keep the sensor still at startup for about one second while gyro bias is measured. If no valid saved zero is present, the startup position is also saved as zero. Otherwise the saved zero is loaded from ESP32 nonvolatile Preferences storage.

To set a new zero:

1. Place the vehicle or unit in the desired level position.
2. Press and release the button connected between GPIO7 and GND.
3. Keep the unit still while **ZEROING / KEEP STILL** is displayed, approximately two seconds.
4. **ZERO SAVED** confirms the new reference was stored. **ZERO SET / SAVE FAILED** means the new zero is active for this run but was not saved for future boots.

The button is debounced for 30 ms; further presses during calibration do not restart it. **SENSOR ERROR** means the MPU6050 was not initialized. Diagnostic messages are available over serial at 115200 baud. If no message appears after a press, check the button wiring and sensor initialization.

## How it works

The sketch transforms sensor axes to vehicle axes, then uses a complementary filter to combine accelerometer angles and gyro rates. Sensor updates are targeted at approximately 100 Hz and UI values at 50 Hz. Gyro bias is recalibrated each boot; only the roll and pitch zero offsets are persisted.

The roll label shows magnitude, and the pitch label is signed. Labels show the measured values, while pointer and car-icon movement is limited to +/-40 degrees. The registered touch input is a stub; the display UI has no active touch controls.
