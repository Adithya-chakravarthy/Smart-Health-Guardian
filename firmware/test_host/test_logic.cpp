// PC tests for the hardware-free parts: fall detector, alert rules, ECG buffer.
//   make -C firmware/test_host

#include <cmath>
#include <cstdio>
#include <cstring>
#include <random>

#include "../smart_health_guardian/ecg_buffer.h"
#include "../smart_health_guardian/fall_detector.h"
#include "../smart_health_guardian/health_alerts.h"

static int failures = 0;
#define CHECK(c)                                                         \
  do {                                                                   \
    if (!(c)) {                                                          \
      std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c);           \
      failures++;                                                        \
    }                                                                    \
  } while (0)

static const FallConfig CFG = {2.5f, 1000, 2000, 0.30f, 0.08f};
static std::mt19937 rng(7);

// feeds |a| at 50 Hz for `ms` milliseconds
static void feed(FallDetector& d, uint32_t& t, uint32_t ms, float g, float noise = 0.02f) {
  std::normal_distribution<float> n(0.0f, noise);
  for (uint32_t end = t + ms; t < end; t += 20) d.update(g + n(rng), t);
}

static void testRealFall() {
  FallDetector d(CFG);
  uint32_t t = 0;
  feed(d, t, 3000, 1.0f, 0.05f);     // walking about
  feed(d, t, 300, 0.3f);             // short free fall
  feed(d, t, 60, 3.4f);              // impact
  feed(d, t, 500, 1.6f, 0.4f);       // bouncing / settling
  feed(d, t, 3000, 1.0f, 0.02f);     // lying still
  CHECK(d.fallen());
  CHECK(d.lastPeakG() > 3.0f);
  d.acknowledge();
  CHECK(!d.fallen() && d.state() == FallDetector::IDLE);
}

static void testRunningIsNotAFall() {
  // running: repeated ~2.2 g peaks, below the 2.5 g impact threshold
  FallDetector d(CFG);
  uint32_t t = 0;
  for (int stride = 0; stride < 40; stride++) {
    feed(d, t, 100, 2.2f, 0.1f);
    feed(d, t, 200, 0.6f, 0.1f);
  }
  CHECK(!d.fallen());

  // the old 1.5 g threshold would have triggered on the strides
  FallConfig old = CFG;
  old.impactG = 1.5f;
  FallDetector d2(old);
  t = 0;
  bool everLeftIdle = false;
  for (int stride = 0; stride < 10; stride++) {
    feed(d2, t, 100, 2.2f, 0.1f);
    everLeftIdle |= d2.state() != FallDetector::IDLE;
    feed(d2, t, 200, 0.6f, 0.1f);
  }
  CHECK(everLeftIdle);
}

static void testJumpThenWalkAway() {
  // hard landing from a jump (> 2.5 g) but the person keeps moving
  FallDetector d(CFG);
  uint32_t t = 0;
  feed(d, t, 1000, 1.0f, 0.05f);
  feed(d, t, 60, 3.0f);
  feed(d, t, 1000, 1.2f, 0.3f);
  feed(d, t, 3000, 1.0f, 0.35f);     // walking, swings outside the still band
  CHECK(!d.fallen());
}

static void testSitDownHard() {
  // dropping into a chair: impact, then still for a moment, then moves again
  FallDetector d(CFG);
  uint32_t t = 0;
  feed(d, t, 60, 2.7f);
  feed(d, t, 1000, 1.0f, 0.05f);
  feed(d, t, 800, 1.0f, 0.02f);      // still, but not for the full 2 s
  feed(d, t, 500, 1.5f, 0.2f);       // stands up
  CHECK(!d.fallen());
}

static void testAlerts() {
  AlertLimits lim = {38.0f, 0.2f, 120.0f, 40.0f, 90.0f};
  VitalsSnapshot v = {true, 75, true, 97, true, 36.8f, false, false};
  CHECK(evaluateAlerts(v, lim, 0) == 0);

  v.tempC = 38.3f;
  uint8_t a = evaluateAlerts(v, lim, 0);
  CHECK(a == ALERT_TEMP_HIGH);
  v.tempC = 37.9f;                                   // inside the hysteresis band: stays on
  CHECK(evaluateAlerts(v, lim, a) & ALERT_TEMP_HIGH);
  CHECK(!(evaluateAlerts(v, lim, 0) & ALERT_TEMP_HIGH));
  v.tempC = 37.7f;
  CHECK(!(evaluateAlerts(v, lim, a) & ALERT_TEMP_HIGH));

  v = {true, 131, true, 88, true, 36.5f, true, true};
  a = evaluateAlerts(v, lim, 0);
  CHECK(a == (ALERT_HR_HIGH | ALERT_SPO2_LOW | ALERT_FALL | ALERT_LEADS_OFF));
  CHECK((a & CRITICAL_ALERTS) == (ALERT_HR_HIGH | ALERT_SPO2_LOW | ALERT_FALL));

  // invalid readings never raise alerts
  v = {false, 200, false, 50, false, 45, false, false};
  CHECK(evaluateAlerts(v, lim, 0) == 0);

  char buf[80];
  alertNames(ALERT_FALL | ALERT_TEMP_HIGH, buf, sizeof(buf));
  CHECK(std::strcmp(buf, "FALL,TEMP_HIGH") == 0);
  alertNames(0, buf, sizeof(buf));
  CHECK(buf[0] == '\0');
}

static void testEcgBuffer() {
  EcgBuffer<8> b;
  int16_t out[16];
  uint32_t next;
  CHECK(b.readSince(0, out, 16, next) == 0 && next == 0);

  for (int i = 0; i < 5; i++) b.push(i);
  CHECK(b.readSince(0, out, 16, next) == 5 && next == 5 && out[4] == 4);
  CHECK(b.readSince(3, out, 16, next) == 2 && out[0] == 3 && next == 5);

  for (int i = 5; i < 20; i++) b.push(i);       // wraps; only 12..19 are kept
  int n = b.readSince(5, out, 16, next);        // asked for something already overwritten
  CHECK(n == 8 && out[0] == 12 && out[7] == 19 && next == 20);
  CHECK(b.readSince(20, out, 16, next) == 0 && next == 20);
  CHECK(b.readSince(999, out, 4, next) == 4 && out[0] == 16);   // stale client index from before a reboot
}

int main() {
  testRealFall();
  testRunningIsNotAFall();
  testJumpThenWalkAway();
  testSitDownHard();
  testAlerts();
  testEcgBuffer();
  if (failures) {
    std::printf("%d check(s) failed\n", failures);
    return 1;
  }
  std::printf("all good\n");
  return 0;
}
