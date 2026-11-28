#include <Arduino.h>
#include <OneWire.h>
#include <DallasTemperature.h>

#include "body_temp.h"
#include "config.h"
#include "pins.h"

static OneWire oneWire(PIN_ONEWIRE);
static DallasTemperature sensors(&oneWire);
static bool present = false;
static bool waiting = false;
static unsigned long requestedAt = 0, lastRequest = 0;
static float value = NAN;
static bool valid = false;

bool tempBegin() {
  sensors.begin();
  present = sensors.getDeviceCount() > 0;
  if (present) {
    sensors.setResolution(12);
    sensors.setWaitForConversion(false);
  }
  return present;
}

void tempPoll(unsigned long now) {
  if (!present) return;
  if (!waiting && now - lastRequest >= TEMP_PERIOD_MS) {
    sensors.requestTemperatures();
    waiting = true;
    requestedAt = lastRequest = now;
  } else if (waiting && now - requestedAt >= TEMP_CONVERT_MS) {
    float t = sensors.getTempCByIndex(0);
    waiting = false;
    // -127 = disconnected, 85 = power-on value before a real conversion
    if (t == DEVICE_DISCONNECTED_C || t == 85.0f) {
      valid = false;
    } else {
      value = t;
      valid = true;
    }
  }
}

bool tempValid() { return valid; }
float tempC() { return value; }
