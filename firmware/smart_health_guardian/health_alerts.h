#pragma once
#include <stdint.h>

enum AlertBits : uint8_t {
  ALERT_TEMP_HIGH = 0x01,
  ALERT_HR_HIGH   = 0x02,
  ALERT_HR_LOW    = 0x04,
  ALERT_SPO2_LOW  = 0x08,
  ALERT_FALL      = 0x10,
  ALERT_LEADS_OFF = 0x20,   // informational, not critical
};

static const uint8_t CRITICAL_ALERTS = ALERT_TEMP_HIGH | ALERT_HR_HIGH | ALERT_HR_LOW | ALERT_SPO2_LOW | ALERT_FALL;

struct AlertLimits {
  float tempHighC;
  float tempHystC;
  float hrHigh;
  float hrLow;
  float spo2Low;
};

struct VitalsSnapshot {
  bool hrValid;
  float hr;
  bool spo2Valid;
  float spo2;
  bool tempValid;
  float tempC;
  bool fall;
  bool leadsOff;
};

// prev is last second's result, used for the temperature hysteresis
uint8_t evaluateAlerts(const VitalsSnapshot& v, const AlertLimits& lim, uint8_t prev);

// "TEMP_HIGH,FALL" style list for the JSON
int alertNames(uint8_t bits, char* out, int outLen);
