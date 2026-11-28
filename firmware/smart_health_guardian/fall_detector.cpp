#include "fall_detector.h"
#include <math.h>

void FallDetector::update(float g, uint32_t now) {
  switch (state_) {
    case IDLE:
      if (g >= cfg_.impactG) {
        state_ = IMPACT;
        tMark_ = now;
        peakG_ = g;
      }
      break;

    case IMPACT:
      // let the body come to rest before judging stillness
      if (g > peakG_) peakG_ = g;
      if (now - tMark_ >= cfg_.settleMs) {
        state_ = CHECK_STILL;
        tMark_ = now;
        sum_ = sumSq_ = 0;
        n_ = 0;
      }
      break;

    case CHECK_STILL:
      if (fabsf(g - 1.0f) > cfg_.stillTolG) {
        state_ = IDLE;   // moving again: a jump, a stumble, running...
        break;
      }
      sum_ += g;
      sumSq_ += (double)g * g;
      n_++;
      if (now - tMark_ >= cfg_.stillMs && n_ > 1) {
        double mean = sum_ / n_;
        double var = sumSq_ / n_ - mean * mean;
        double sd = var > 0 ? sqrt(var) : 0;
        if (sd <= cfg_.stillStdG) {
          state_ = FALL;
          fallMs_ = now;
        } else {
          state_ = IDLE;
        }
      }
      break;

    case FALL:
      break;   // latched
  }
}

void FallDetector::acknowledge() {
  state_ = IDLE;
  peakG_ = 0;
}
