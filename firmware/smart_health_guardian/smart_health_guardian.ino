// The Smart Health Guardian - portable health monitoring system
// ESP32 + MAX30102 (HR/SpO2) + DS18B20 (temperature) + AD8232 (ECG) + MPU6050 (fall detection)
//
// No display on the device: the ESP32 hosts the dashboard itself, open it from
// any phone or laptop on the same network. ECG and acceleration also go to the
// serial port for the Arduino Serial Plotter (set SERIAL_PLOTTER 1 in config.h).
//
// Libraries (Arduino IDE, board package "esp32 by Espressif Systems"):
//   SparkFun MAX3010x Pulse and Proximity Sensor Library
//   OneWire, DallasTemperature
// WiFi, WebServer and ESPmDNS come with the ESP32 core.

#include <Wire.h>
#include "config.h"
#include "pins.h"
#include "vitals_max30102.h"
#include "body_temp.h"
#include "motion_mpu6050.h"
#include "fall_detector.h"
#include "health_alerts.h"
#include "net.h"
#include "web.h"

static FallDetector fall({FALL_IMPACT_G, FALL_SETTLE_MS, FALL_STILL_MS, FALL_STILL_TOL_G, FALL_STILL_STD_G});
static const AlertLimits limits = {TEMP_HIGH_C, TEMP_HYST_C, HR_HIGH_BPM, HR_LOW_BPM, SPO2_LOW_PCT};

static bool maxOk = false, tempOk = false, mpuOk = false;
static MotionSample motion = {};
static bool motionValid = false;

static uint32_t lastEcgUs = 0;
static unsigned long lastMotionMs = 0, lastReportMs = 0, lastRetryMs = 0;
static uint8_t alerts = 0, prevAlerts = 0;
static bool leadsOff = true;

// ECG: remove the slow baseline wander for the dashboard trace, keep raw for the plotter
static float ecgBaseline = 2048;
static int ecgRaw = 0;

static void sampleEcg() {
  uint32_t now = micros();
  const uint32_t period = 1000000UL / ECG_SAMPLE_HZ;
  if ((uint32_t)(now - lastEcgUs) < period) return;
  lastEcgUs += period;
  if ((uint32_t)(now - lastEcgUs) > 4 * period) lastEcgUs = now;

  leadsOff = digitalRead(PIN_ECG_LO_PLUS) || digitalRead(PIN_ECG_LO_MINUS);
  int16_t shown = 0;
  if (!leadsOff) {
    ecgRaw = analogRead(PIN_ECG_OUT);
    ecgBaseline += (ecgRaw - ecgBaseline) * 0.01f;   // ~1 s time constant at 100 Hz
    shown = (int16_t)(ecgRaw - ecgBaseline);
  } else {
    ecgRaw = 0;
  }
  webPushEcg(shown);

#if SERIAL_PLOTTER
  Serial.printf("ECG:%d,ECG_filtered:%d,AccMag_x1000:%d\n", ecgRaw, shown, (int)(motion.magG * 1000));
#endif
}

static void sampleMotion(unsigned long now) {
  if (!mpuOk || now - lastMotionMs < MOTION_PERIOD_MS) return;
  lastMotionMs = now;
  motionValid = motionRead(motion);
  if (motionValid) fall.update(motion.magG, now);
}

static void report(unsigned long now) {
  VitalsReading v = vitalsGet();

  VitalsSnapshot snap;
  snap.hrValid = v.hrValid;
  snap.hr = v.hr;
  snap.spo2Valid = v.spo2Valid;
  snap.spo2 = v.spo2;
  snap.tempValid = tempValid();
  snap.tempC = tempC();
  snap.fall = fall.fallen();
  snap.leadsOff = leadsOff;
  alerts = evaluateAlerts(snap, limits, prevAlerts);

  if ((alerts & CRITICAL_ALERTS) && !(prevAlerts & CRITICAL_ALERTS)) {
    char names[80];
    alertNames(alerts, names, sizeof(names));
    Serial.printf("ALERT: %s\n", names);
  }
  prevAlerts = alerts;

#if ENABLE_BUZZER
  // short beeps while anything critical is active
  digitalWrite(PIN_BUZZER, (alerts & CRITICAL_ALERTS) && ((now / 250) % 2) ? HIGH : LOW);
#endif

  LiveState s;
  s.fingerOn = v.fingerOn;
  s.hrValid = v.hrValid;
  s.hr = v.hr;
  s.spo2Valid = v.spo2Valid;
  s.spo2 = v.spo2;
  s.tempValid = snap.tempValid;
  s.tempC = snap.tempC;
  s.motionOk = motionValid;
  s.roll = motion.rollDeg;
  s.pitch = motion.pitchDeg;
  s.accMag = motion.magG;
  s.fall = snap.fall;
  s.leadsOff = leadsOff;
  s.alerts = alerts;
  webPublish(s);
  webPushHistory(s);

#if !SERIAL_PLOTTER
  Serial.printf("HR %s  SpO2 %s  T %s  |a| %.2f g  roll %.0f pitch %.0f  fall=%d  ecg=%s  ir=%lu\n",
                v.hrValid ? String(v.hr, 0).c_str() : "--", v.spo2Valid ? String(v.spo2, 0).c_str() : "--",
                snap.tempValid ? String(snap.tempC, 1).c_str() : "--", motion.magG, motion.rollDeg,
                motion.pitchDeg, snap.fall, leadsOff ? "leads-off" : "ok", (unsigned long)v.lastIr);
#endif
  (void)now;
}

static void retrySensors() {
  // MAX30102 and MPU6050 share the bus; everything is polled from loop(), one
  // at a time, which is what fixed the I2C collisions we had early on.
  if (!maxOk && (maxOk = vitalsBegin())) Serial.println("max30102: back");
  if (!mpuOk && (mpuOk = motionBegin())) Serial.println("mpu6050: back");
  if (!tempOk && (tempOk = tempBegin())) Serial.println("ds18b20: back");
}

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("\nSmart Health Guardian starting");

  pinMode(PIN_ECG_LO_PLUS, INPUT);
  pinMode(PIN_ECG_LO_MINUS, INPUT);
  pinMode(PIN_ACK_BUTTON, INPUT_PULLUP);
#if ENABLE_BUZZER
  pinMode(PIN_BUZZER, OUTPUT);
#endif
  analogReadResolution(12);

  Wire.begin(PIN_SDA, PIN_SCL);
  Wire.setClock(400000);

  maxOk = vitalsBegin();
  mpuOk = motionBegin();
  tempOk = tempBegin();
  Serial.printf("sensors: max30102=%d mpu6050=%d (who_am_i 0x%02X) ds18b20=%d\n", maxOk, mpuOk,
                motionWhoAmI(), tempOk);

  netBegin();
  webBegin();
  lastEcgUs = micros();
}

void loop() {
  unsigned long now = millis();

  sampleEcg();
  vitalsPoll();
  sampleMotion(now);
  tempPoll(now);

  if (now - lastReportMs >= REPORT_PERIOD_MS) {
    lastReportMs = now;
    report(now);
  }

  // clear a latched fall from the dashboard or with the BOOT button
  if (webTakeAckRequest() || digitalRead(PIN_ACK_BUTTON) == LOW) {
    if (fall.fallen()) Serial.println("fall alert cleared");
    fall.acknowledge();
  }

  if (now - lastRetryMs > 5000) {
    lastRetryMs = now;
    retrySensors();
  }

  webLoop();
  netLoop(now);
}
