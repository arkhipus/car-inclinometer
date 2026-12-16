// Car Inclinometer using ESP32S3 and MPU6050 with GC9A01 Round Display
// An open source project by LazyDays Creation https://www.facebook.com/lazydayyt

#include <Arduino.h>
#include <lvgl.h>
#include <Wire.h>
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>
#include <Preferences.h>

#include <LovyanGFX.hpp>
#include "LGFX_GC9A01.hpp"

extern "C"
{
#include "ui.h"
#include "ui_Screen1.h"
}

#define PIN_SCL 3
#define PIN_SDA 4
#define PIN_ZERO_BUTTON 7

// ---------------- Display (GC9A01, config in LGFX_GC9A01.hpp) ----------------
LGFX display;

static const uint16_t screenWidth = 240;
static const uint16_t screenHeight = 240;

static lv_disp_draw_buf_t draw_buf;
static lv_color_t buf1[screenWidth * 20];
static lv_color_t buf2[screenWidth * 20];

void my_disp_flush(lv_disp_drv_t *disp, const lv_area_t *area, lv_color_t *color_p)
{
    uint32_t w = area->x2 - area->x1 + 1;
    uint32_t h = area->y2 - area->y1 + 1;

    display.startWrite();
    display.setAddrWindow(area->x1, area->y1, w, h);
    display.pushImage(area->x1, area->y1, w, h, (uint16_t *)&color_p->full);
    display.endWrite();

    lv_disp_flush_ready(disp);
}

void my_touchpad_read(lv_indev_drv_t *indev, lv_indev_data_t *data)
{
    data->state = LV_INDEV_STATE_RELEASED;
}

// ---------------- Inclinometer UI ----------------
// Gauge: 0 at top, clockwise. Roll zero at 270 deg (left), pitch zero at 90 deg (right).
// +-40 deg of tilt spans 54 deg of gauge arc -> 1.35 gauge deg per tilt deg.
static const float MAX_TILT = 40.0f;
static const float GAUGE_DEG_PER_DEG = 1.35f;

// Car icon rotation: flip the sign if an icon tilts the wrong way
static const float ROLL_ICON_SIGN = 1.0f;
static const float PITCH_ICON_SIGN = -1.0f;

static int32_t lastRollAng = -1, lastPitchAng = -1;
static int32_t lastRollIcon = -1, lastPitchIcon = -1;
static int lastRollLbl = -1000, lastPitchLbl = -1000;
static lv_obj_t *zeroStatusLabel;
static uint32_t zeroStatusStartMs = 0, zeroStatusDurationMs = 0;

static void initZeroStatus()
{
    zeroStatusLabel = lv_label_create(ui_Screen1);
    lv_obj_set_style_text_color(zeroStatusLabel, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_align(zeroStatusLabel, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_bg_color(zeroStatusLabel, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(zeroStatusLabel, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(zeroStatusLabel, 10, 0);
    lv_obj_set_style_radius(zeroStatusLabel, 6, 0);
    lv_obj_set_align(zeroStatusLabel, LV_ALIGN_CENTER);
    lv_obj_add_flag(zeroStatusLabel, LV_OBJ_FLAG_HIDDEN);
}

static void showZeroStatus(const char *text, uint32_t durationMs)
{
    lv_label_set_text(zeroStatusLabel, text);
    lv_obj_clear_flag(zeroStatusLabel, LV_OBJ_FLAG_HIDDEN);
    zeroStatusStartMs = millis();
    zeroStatusDurationMs = durationMs;
}

static void updateZeroStatus()
{
    if (zeroStatusDurationMs != 0 && (uint32_t)(millis() - zeroStatusStartMs) >= zeroStatusDurationMs)
    {
        lv_obj_add_flag(zeroStatusLabel, LV_OBJ_FLAG_HIDDEN);
        zeroStatusDurationMs = 0;
    }
}

static inline int32_t wrapAngle(float deg) // deg -> LVGL 0.1 deg units, 0..3599
{
    int32_t a = (int32_t)lroundf(deg * 10.0f) % 3600;
    if (a < 0) a += 3600;
    return a;
}

// pitch: deg, + = nose up. roll: deg, + = right side down (clockwise)
static void setInclination(float pitch, float roll)
{
    // Labels (true values): pitch with sign, roll without
    int rl = (int)lroundf(fabsf(roll));
    int pl = (int)lroundf(pitch);
    if (rl != lastRollLbl)
    {
        lastRollLbl = rl;
        lv_label_set_text_fmt(ui_labelroll, "%d", rl);
    }
    if (pl != lastPitchLbl)
    {
        lastPitchLbl = pl;
        if (pl == 0) lv_label_set_text(ui_labelpitch, "0");
        else lv_label_set_text_fmt(ui_labelpitch, "%+d", pl);
    }

    // Pointers and icons capped at +-40
    if (pitch > MAX_TILT) pitch = MAX_TILT;
    if (pitch < -MAX_TILT) pitch = -MAX_TILT;
    if (roll > MAX_TILT) roll = MAX_TILT;
    if (roll < -MAX_TILT) roll = -MAX_TILT;

    // Roll pointer: clockwise roll -> clockwise rotation
    int32_t rollAng = wrapAngle(roll * GAUGE_DEG_PER_DEG);
    if (rollAng != lastRollAng)
    {
        lastRollAng = rollAng;
        lv_img_set_angle(ui_rollpointer, rollAng);
    }

    // Pitch pointer: +pitch moves toward the top (counter-clockwise on the right side)
    int32_t pitchAng = wrapAngle(-pitch * GAUGE_DEG_PER_DEG);
    if (pitchAng != lastPitchAng)
    {
        lastPitchAng = pitchAng;
        lv_img_set_angle(ui_pitchpointer, pitchAng);
    }

    // Car icons
    int32_t rollIcon = wrapAngle(roll * ROLL_ICON_SIGN);
    if (rollIcon != lastRollIcon)
    {
        lastRollIcon = rollIcon;
        lv_img_set_angle(ui_rollicon, rollIcon);
    }
    int32_t pitchIcon = wrapAngle(pitch * PITCH_ICON_SIGN);
    if (pitchIcon != lastPitchIcon)
    {
        lastPitchIcon = pitchIcon;
        lv_img_set_angle(ui_pitchicon, pitchIcon);
    }
}

// ---------------- MPU6050 ----------------
// Flip these if the display moves the wrong way for your mounting
//  Disclaimer : This project is part of a cockpit dashboard for an FPV RC plane. It is a hobby build for unmanned model aircraft only.

static const float ROLL_SIGN = 1.0f;
static const float PITCH_SIGN = -1.0f;

// Sensor +X points down and 12 degrees toward the rear; +Y points left.
static const float SENSOR_LEAN_DEG = 12.0f;
static const float ALPHA = 0.98f; // complementary filter: gyro weight (higher = smoother, slower drift correction)
static const uint16_t ZERO_CALIBRATION_SAMPLES = 200;
static const char *ZERO_CALIBRATION_KEY = "zero-vert";

Adafruit_MPU6050 mpu;
Preferences calibrationStorage;
static bool sensorOk = false;
static bool calibrationStorageReady = false;
static float gyroBiasX = 0, gyroBiasY = 0; // rad/s
static float rollOffset = 0, pitchOffset = 0; // persisted accel angle offsets
static float rollDeg = 0, pitchDeg = 0;
static bool zeroCalibrationInProgress = false;
static uint16_t zeroCalibrationSampleCount = 0;
static float zeroCalibrationRollSum = 0, zeroCalibrationPitchSum = 0;

struct ZeroCalibration
{
    float roll;
    float pitch;
};

struct VehicleAxes
{
    float x; // forward
    float y; // left
    float z; // up
};

static VehicleAxes sensorToVehicleAxes(float x, float y, float z);

static VehicleAxes sensorToVehicleAxes(float x, float y, float z)
{
    static const float sinLean = sinf(SENSOR_LEAN_DEG * DEG_TO_RAD);
    static const float cosLean = cosf(SENSOR_LEAN_DEG * DEG_TO_RAD);
    return {-sinLean * x + cosLean * z, y, -cosLean * x - sinLean * z};
}

static void rawAccelAngles(const sensors_event_t &a, float &roll, float &pitch)
{
    VehicleAxes axes = sensorToVehicleAxes(a.acceleration.x, a.acceleration.y, a.acceleration.z);
    float ax = axes.x, ay = axes.y, az = axes.z;
    roll = atan2f(ay, az) * RAD_TO_DEG;
    pitch = atan2f(-ax, sqrtf(ay * ay + az * az)) * RAD_TO_DEG;
}

static bool loadZeroCalibration()
{
    if (!calibrationStorage.begin("inclinometer", false))
    {
        Serial.println("Calibration storage unavailable; zero will not persist.");
        return false;
    }

    calibrationStorageReady = true;
    if (calibrationStorage.getBytesLength(ZERO_CALIBRATION_KEY) != sizeof(ZeroCalibration))
    {
        Serial.println("No saved zero calibration; current position will be used on first setup.");
        return false;
    }

    ZeroCalibration saved;
    if (calibrationStorage.getBytes(ZERO_CALIBRATION_KEY, &saved, sizeof(saved)) != sizeof(saved) ||
        !isfinite(saved.roll) || !isfinite(saved.pitch))
    {
        Serial.println("Saved zero calibration is invalid; recalibrating.");
        return false;
    }

    rollOffset = saved.roll;
    pitchOffset = saved.pitch;
    Serial.printf("Loaded zero calibration: roll %.2f, pitch %.2f\n", rollOffset, pitchOffset);
    return true;
}

static bool saveZeroCalibration()
{
    if (!calibrationStorageReady)
    {
        Serial.println("Cannot save zero calibration: storage is unavailable.");
        return false;
    }

    ZeroCalibration calibration = {rollOffset, pitchOffset};
    if (calibrationStorage.putBytes(ZERO_CALIBRATION_KEY, &calibration, sizeof(calibration)) != sizeof(calibration))
    {
        Serial.println("Failed to save zero calibration.");
        return false;
    }

    Serial.printf("Saved zero calibration: roll %.2f, pitch %.2f\n", rollOffset, pitchOffset);
    return true;
}

// Keep the board still: averages gyro bias and, on first setup, the zero angles.
static void calibrateSensor(bool haveSavedZero)
{
    float sgx = 0, sgy = 0, sr = 0, sp = 0;
    for (uint16_t i = 0; i < ZERO_CALIBRATION_SAMPLES; i++)
    {
        sensors_event_t a, g, t;
        mpu.getEvent(&a, &g, &t);
        float r, p;
        rawAccelAngles(a, r, p);
        VehicleAxes gyro = sensorToVehicleAxes(g.gyro.x, g.gyro.y, g.gyro.z);
        sgx += gyro.x;
        sgy += gyro.y;
        sr += r;
        sp += p;
        delay(5);
    }
    gyroBiasX = sgx / ZERO_CALIBRATION_SAMPLES;
    gyroBiasY = sgy / ZERO_CALIBRATION_SAMPLES;
    if (!haveSavedZero)
    {
        rollOffset = sr / ZERO_CALIBRATION_SAMPLES;
        pitchOffset = sp / ZERO_CALIBRATION_SAMPLES;
        saveZeroCalibration();
    }
    rollDeg = sr / ZERO_CALIBRATION_SAMPLES - rollOffset;
    pitchDeg = sp / ZERO_CALIBRATION_SAMPLES - pitchOffset;
}

static void startZeroCalibration()
{
    if (zeroCalibrationInProgress)
    {
        Serial.println("Zero calibration is already in progress.");
        return;
    }

    zeroCalibrationRollSum = 0;
    zeroCalibrationPitchSum = 0;
    zeroCalibrationSampleCount = 0;
    zeroCalibrationInProgress = true;
    showZeroStatus("ZEROING\nKEEP STILL", 0);
    Serial.println("Zero calibration started; keep the vehicle still for about 2 seconds.");
}

// ~100 Hz, non-blocking
static void updateSensor()
{
    static uint32_t lastUs = 0;
    uint32_t nowUs = micros();
    if (lastUs == 0) { lastUs = nowUs; return; }

    float dt = (nowUs - lastUs) * 1e-6f;
    if (dt < 0.01f) return;
    lastUs = nowUs;
    if (dt > 0.1f) dt = 0.1f;

    sensors_event_t a, g, t;
    mpu.getEvent(&a, &g, &t);

    float rawRoll, rawPitch;
    rawAccelAngles(a, rawRoll, rawPitch);
    if (zeroCalibrationInProgress)
    {
        zeroCalibrationRollSum += rawRoll;
        zeroCalibrationPitchSum += rawPitch;
        zeroCalibrationSampleCount++;
        if (zeroCalibrationSampleCount >= ZERO_CALIBRATION_SAMPLES)
        {
            rollOffset = zeroCalibrationRollSum / ZERO_CALIBRATION_SAMPLES;
            pitchOffset = zeroCalibrationPitchSum / ZERO_CALIBRATION_SAMPLES;
            rollDeg = 0;
            pitchDeg = 0;
            zeroCalibrationInProgress = false;
            if (saveZeroCalibration())
                showZeroStatus("ZERO SAVED", 1500);
            else
                showZeroStatus("ZERO SET\nSAVE FAILED", 4000);
            return;
        }
    }

    float accRoll = rawRoll - rollOffset;
    float accPitch = rawPitch - pitchOffset;

    VehicleAxes gyro = sensorToVehicleAxes(g.gyro.x, g.gyro.y, g.gyro.z);
    float gx = (gyro.x - gyroBiasX) * RAD_TO_DEG; // roll rate
    float gy = (gyro.y - gyroBiasY) * RAD_TO_DEG; // pitch rate

    rollDeg = ALPHA * (rollDeg + gx * dt) + (1.0f - ALPHA) * accRoll;
    pitchDeg = ALPHA * (pitchDeg + gy * dt) + (1.0f - ALPHA) * accPitch;
}

static void checkZeroButton()
{
    static int lastReading = HIGH;
    static int stableState = HIGH;
    static uint32_t lastDebounceMs = 0;
    const uint32_t debounceMs = 30;

    int reading = digitalRead(PIN_ZERO_BUTTON);
    uint32_t now = millis();
    if (reading != lastReading)
    {
        lastReading = reading;
        lastDebounceMs = now;
    }

    if ((uint32_t)(now - lastDebounceMs) >= debounceMs && reading != stableState)
    {
        stableState = reading;
        if (stableState == LOW)
        {
            if (sensorOk)
                startZeroCalibration();
            else
            {
                Serial.println("Cannot reset zero: MPU6050 is unavailable.");
                showZeroStatus("SENSOR ERROR", 4000);
            }
        }
    }
}

void setup()
{
    Serial.begin(115200);
    delay(500);

    pinMode(PIN_ZERO_BUTTON, INPUT_PULLUP);
    bool haveSavedZero = loadZeroCalibration();

    display.init();
    display.setRotation(0);
    display.setSwapBytes(true);

    lv_init();
    lv_disp_draw_buf_init(&draw_buf, buf1, buf2, screenWidth * 20);

    static lv_disp_drv_t disp_drv;
    lv_disp_drv_init(&disp_drv);
    disp_drv.hor_res = screenWidth;
    disp_drv.ver_res = screenHeight;
    disp_drv.flush_cb = my_disp_flush;
    disp_drv.draw_buf = &draw_buf;
    lv_disp_drv_register(&disp_drv);

    static lv_indev_drv_t indev_drv;
    lv_indev_drv_init(&indev_drv);
    indev_drv.type = LV_INDEV_TYPE_POINTER;
    indev_drv.read_cb = my_touchpad_read;
    lv_indev_drv_register(&indev_drv);

    ui_init();
    initZeroStatus();
    setInclination(0, 0);

    Wire.setPins(PIN_SDA, PIN_SCL);
    if (mpu.begin())
    {
        Wire.setClock(400000);
        mpu.setAccelerometerRange(MPU6050_RANGE_2_G);
        mpu.setGyroRange(MPU6050_RANGE_500_DEG);
        mpu.setFilterBandwidth(MPU6050_BAND_44_HZ);
        delay(100);
        calibrateSensor(haveSavedZero); // keep the board still for ~1 s
        sensorOk = true;
    }
    else
    {
        Serial.println("MPU6050 not found!");
    }

    Serial.printf("Free heap: %u, largest block: %u\n",
                  (unsigned)ESP.getFreeHeap(),
                  (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
}

void loop()
{
    static uint32_t lastTick = 0;
    static uint32_t lastUpdate = 0;

    uint32_t now = millis();
    lv_tick_inc(now - lastTick);
    lastTick = now;

    if (sensorOk) updateSensor();
    checkZeroButton();
    updateZeroStatus();

    if (now - lastUpdate >= 20)
    {
        lastUpdate = now;
        if (sensorOk) setInclination(pitchDeg * PITCH_SIGN, rollDeg * ROLL_SIGN);
    }
    static uint32_t lastPrint = 0; // Serial debug
    if (sensorOk && now - lastPrint >= 100)
    {
        lastPrint = now;
        Serial.printf("pitch: %.1f  roll: %.1f\n", pitchDeg, rollDeg);
    }
    lv_timer_handler();
}
