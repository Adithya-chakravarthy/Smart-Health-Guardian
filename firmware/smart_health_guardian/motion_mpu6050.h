#pragma once
#include <stdint.h>

// MPU6050 read straight over I2C (no library). Accel at +/-8 g so a 2.5 g
// impact doesn't clip, gyro at +/-500 dps, DLPF ~44 Hz.

struct MotionSample {
  float ax, ay, az;   // g
  float gx, gy, gz;   // deg/s
  float magG;         // |a|
  float rollDeg;
  float pitchDeg;
};

bool motionBegin();
bool motionRead(MotionSample& s);
uint8_t motionWhoAmI();
