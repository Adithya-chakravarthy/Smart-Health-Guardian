#include "health_alerts.h"
#include <stdio.h>
#include <string.h>

uint8_t evaluateAlerts(const VitalsSnapshot& v, const AlertLimits& lim, uint8_t prev) {
  uint8_t a = 0;

  if (v.tempValid) {
    bool wasHigh = prev & ALERT_TEMP_HIGH;
    float limit = wasHigh ? lim.tempHighC - lim.tempHystC : lim.tempHighC;
    if (v.tempC > limit) a |= ALERT_TEMP_HIGH;
  }
  if (v.hrValid) {
    if (v.hr > lim.hrHigh) a |= ALERT_HR_HIGH;
    if (v.hr < lim.hrLow) a |= ALERT_HR_LOW;
  }
  if (v.spo2Valid && v.spo2 < lim.spo2Low) a |= ALERT_SPO2_LOW;
  if (v.fall) a |= ALERT_FALL;
  if (v.leadsOff) a |= ALERT_LEADS_OFF;
  return a;
}

int alertNames(uint8_t bits, char* out, int outLen) {
  static const struct { uint8_t bit; const char* name; } names[] = {
      {ALERT_FALL, "FALL"},         {ALERT_TEMP_HIGH, "TEMP_HIGH"}, {ALERT_HR_HIGH, "HR_HIGH"},
      {ALERT_HR_LOW, "HR_LOW"},     {ALERT_SPO2_LOW, "SPO2_LOW"},   {ALERT_LEADS_OFF, "LEADS_OFF"},
  };
  int len = 0;
  out[0] = '\0';
  for (const auto& n : names) {
    if (!(bits & n.bit)) continue;
    int w = snprintf(out + len, outLen - len, "%s%s", len ? "," : "", n.name);
    if (w < 0 || w >= outLen - len) break;
    len += w;
  }
  return len;
}
