#include <Arduino.h>
#include <Wire.h>
#include <math.h>
#include "motion_mpu6050.h"

static const uint8_t MPU_ADDR = 0x68;   // AD0 -> GND
static const uint8_t REG_SMPLRT_DIV = 0x19;
static const uint8_t REG_CONFIG = 0x1A;
static const uint8_t REG_GYRO_CONFIG = 0x1B;
static const uint8_t REG_ACCEL_CONFIG = 0x1C;
static const uint8_t REG_ACCEL_XOUT_H = 0x3B;
static const uint8_t REG_PWR_MGMT_1 = 0x6B;
static const uint8_t REG_WHO_AM_I = 0x75;

static const float ACCEL_LSB_PER_G = 4096.0f;   // +/-8 g
static const float GYRO_LSB_PER_DPS = 65.5f;    // +/-500 dps

static bool writeReg(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(reg);
  Wire.write(val);
  return Wire.endTransmission() == 0;
}

uint8_t motionWhoAmI() {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(REG_WHO_AM_I);
  if (Wire.endTransmission(false) != 0) return 0;
  if (Wire.requestFrom(MPU_ADDR, (uint8_t)1) != 1) return 0;
  return Wire.read();
}

bool motionBegin() {
  if (!writeReg(REG_PWR_MGMT_1, 0x01)) return false;   // wake up, PLL with X gyro
  delay(50);
  writeReg(REG_CONFIG, 0x03);         // DLPF ~44 Hz
  writeReg(REG_SMPLRT_DIV, 0x13);     // 1 kHz / 20 = 50 Hz
  writeReg(REG_GYRO_CONFIG, 0x08);    // +/-500 dps
  writeReg(REG_ACCEL_CONFIG, 0x10);   // +/-8 g
  // genuine parts answer 0x68; several clone boards answer 0x70 or 0x98 and work the same
  return motionWhoAmI() != 0;
}

bool motionRead(MotionSample& s) {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(REG_ACCEL_XOUT_H);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(MPU_ADDR, (uint8_t)14) != 14) return false;

  int16_t raw[7];
  for (int i = 0; i < 7; i++) {
    uint8_t hi = Wire.read();
    uint8_t lo = Wire.read();
    raw[i] = (int16_t)((hi << 8) | lo);
  }
  // raw[3] is the die temperature, not used
  s.ax = raw[0] / ACCEL_LSB_PER_G;
  s.ay = raw[1] / ACCEL_LSB_PER_G;
  s.az = raw[2] / ACCEL_LSB_PER_G;
  s.gx = raw[4] / GYRO_LSB_PER_DPS;
  s.gy = raw[5] / GYRO_LSB_PER_DPS;
  s.gz = raw[6] / GYRO_LSB_PER_DPS;
  s.magG = sqrtf(s.ax * s.ax + s.ay * s.ay + s.az * s.az);
  s.rollDeg = atan2f(s.ay, s.az) * 57.2958f;
  s.pitchDeg = atan2f(-s.ax, sqrtf(s.ay * s.ay + s.az * s.az)) * 57.2958f;
  return true;
}
