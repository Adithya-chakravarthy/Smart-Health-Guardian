#include <Arduino.h>
#include <Wire.h>
#include <string.h>
#include "MAX30105.h"          // SparkFun MAX3010x library, works for the MAX30102
#include "spo2_algorithm.h"

#include "vitals_max30102.h"
#include "config.h"

static MAX30105 sensor;
static bool ok = false;

static const int BUF_LEN = 100;
static const int STEP = 25;
static uint32_t irBuf[BUF_LEN];
static uint32_t redBuf[BUF_LEN];
static int fill = 0;

static VitalsReading cur = {};
static uint32_t lastValidHrMs = 0, lastValidSpo2Ms = 0;

static float smooth(float prev, float x, bool havePrev) {
  return havePrev ? prev * 0.7f + x * 0.3f : x;
}

bool vitalsBegin() {
  ok = sensor.begin(Wire, I2C_SPEED_FAST);
  if (!ok) return false;
  sensor.setup(MAX_LED_BRIGHTNESS, MAX_SAMPLE_AVG, MAX_LED_MODE, MAX_SAMPLE_RATE, MAX_PULSE_WIDTH, MAX_ADC_RANGE);
  return true;
}

static void runAlgorithm() {
  int32_t spo2, hr;
  int8_t spo2Valid, hrValid;
  maxim_heart_rate_and_oxygen_saturation(irBuf, BUF_LEN, redBuf, &spo2, &spo2Valid, &hr, &hrValid);

  uint32_t now = millis();
  // the algorithm happily reports 0 or 200+ when the finger moves, keep only sane values
  if (hrValid && hr >= 30 && hr <= 220) {
    cur.hr = smooth(cur.hr, (float)hr, cur.hrValid);
    cur.hrValid = true;
    lastValidHrMs = now;
  }
  if (spo2Valid && spo2 >= 70 && spo2 <= 100) {
    cur.spo2 = smooth(cur.spo2, (float)spo2, cur.spo2Valid);
    cur.spo2Valid = true;
    lastValidSpo2Ms = now;
  }
  // a value nobody has confirmed for 5 s is stale
  if (now - lastValidHrMs > 5000) cur.hrValid = false;
  if (now - lastValidSpo2Ms > 5000) cur.spo2Valid = false;
}

void vitalsPoll() {
  if (!ok) return;
  sensor.check();
  while (sensor.available()) {
    uint32_t red = sensor.getFIFORed();
    uint32_t ir = sensor.getFIFOIR();
    sensor.nextSample();
    cur.lastIr = ir;

    if (ir < FINGER_IR_THRESHOLD) {
      // no finger: start over, otherwise old samples poison the next estimate
      cur.fingerOn = false;
      cur.hrValid = cur.spo2Valid = false;
      fill = 0;
      continue;
    }
    cur.fingerOn = true;
    redBuf[fill] = red;
    irBuf[fill] = ir;
    fill++;

    if (fill == BUF_LEN) {
      runAlgorithm();
      memmove(redBuf, redBuf + STEP, (BUF_LEN - STEP) * sizeof(uint32_t));
      memmove(irBuf, irBuf + STEP, (BUF_LEN - STEP) * sizeof(uint32_t));
      fill = BUF_LEN - STEP;
    }
  }
}

VitalsReading vitalsGet() { return cur; }
