#pragma once
#include <stdint.h>

// Impact followed by inactivity (report section 4.2.5).
//
//   IDLE --|a| >= impact--> IMPACT --settle time--> CHECK_STILL --still long enough--> FALL
//                                                   |
//                                         moved again -> IDLE
//
// FALL stays latched until acknowledge() (dashboard button or BOOT button).
// Plain C++, no Arduino calls, so it's tested on the PC in firmware/test_host.

struct FallConfig {
  float impactG;
  uint32_t settleMs;
  uint32_t stillMs;
  float stillTolG;
  float stillStdG;
};

class FallDetector {
 public:
  enum State : uint8_t { IDLE, IMPACT, CHECK_STILL, FALL };

  explicit FallDetector(const FallConfig& cfg) : cfg_(cfg) {}

  void update(float accelMagG, uint32_t nowMs);
  void acknowledge();

  bool fallen() const { return state_ == FALL; }
  State state() const { return state_; }
  float lastPeakG() const { return peakG_; }
  uint32_t fallTimeMs() const { return fallMs_; }

 private:
  FallConfig cfg_;
  State state_ = IDLE;
  uint32_t tMark_ = 0;
  uint32_t fallMs_ = 0;
  float peakG_ = 0;
  double sum_ = 0, sumSq_ = 0;
  uint32_t n_ = 0;
};
