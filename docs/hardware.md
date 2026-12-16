# Hardware and wiring

## Components

- ESP32-S3 board.
- MPU6050 accelerometer and gyroscope module.
- 240 x 240 GC9A01 round SPI display.
- Momentary, normally open pushbutton for setting zero.

Use the GPIO numbers in the tables, not physical header pin numbers. Check the ESP32-S3 board's pinout and each module's voltage requirements before wiring. Connect all grounds together. The setup described here uses 3.3 V power and logic; do not assume every module has the same power or logic requirements.

## Display

| Display pin | ESP32-S3 |
| --- | --- |
| VCC | 3.3 V, if supported by the module |
| GND | GND |
| SCL / SCK | GPIO13 |
| SDA / MOSI | GPIO12 |
| DC | GPIO10 |
| RST / RES | GPIO11 |
| CS | GPIO9 |

Despite the labels, display SCL and SDA are **SPI** clock and data, not the MPU6050's I2C lines. The display is write-only in the current configuration; MISO is not connected.

The seven-pin display used for this project has no BLK pin. Its backlight is not controlled by the firmware; check the module documentation for how it is powered. The firmware does not use GPIO8 for backlight control.

## MPU6050 and zero button

| Connection | ESP32-S3 |
| --- | --- |
| MPU6050 VCC | 3.3 V, if supported by the module |
| MPU6050 GND | GND |
| MPU6050 SDA | GPIO4 |
| MPU6050 SCL | GPIO3 |
| One button terminal | GPIO7 |
| Other button terminal | GND |

GPIO7 uses the ESP32-S3 internal pull-up. A press connects it to ground and reads LOW; no external pull-up is required for this setup. Check that GPIO7 is available on the specific board.

## Sensor mounting

The current firmware assumes the MPU6050 is mounted approximately vertically, with sensor **+X pointing down and 12 degrees toward the rear** of the car and **+Y pointing left**. Its axes are transformed into vehicle axes: X forward, Y left, Z up. `SENSOR_LEAN_DEG` in the sketch sets the assumed angle.

The display's physical orientation is independent of the sensor. The sketch currently uses `display.setRotation(0)`; a combined upside-down mounting option has not been implemented.

Secure the sensor rigidly. After changing its position or orientation, set the zero reference again on a level surface. A different axis orientation also requires changing the accelerometer **and** gyro transforms; changing the zero alone cannot correct swapped or reversed axes. Verify pitch and roll directions by tilting the assembled unit.

## Possible enclosure

[Sleek, Screwless Enclosure for ESP32 and GCA01](https://makerworld.com/en/models/1997138-sleek-screwless-enclosure-for-esp32-and-gca01#profileId-2149912) by 3DArtisan is a possible starting point. The designer describes it as fitting an ESP32-C3 and compatible mini boards, so fit with a particular ESP32-S3, the sensor and the button is **not verified**. Check dimensions, mounting and the design's license before use. Its wiring example is for a different board; use the project pin tables above.
