#pragma once
#include <stdint.h>

// Heart rate and SpO2 from the MAX30102 using the SparkFun MAX3010x library
// and the Maxim reference algorithm (spo2_algorithm.h).
//
// The algorithm wants 100 samples (4 s at 25 sps). After the first full
// buffer we slide by 25 samples, so a new estimate comes out every second.

struct VitalsReading {
  bool fingerOn;
  bool hrValid;
  float hr;          // bpm, smoothed
  bool spo2Valid;
  float spo2;        // %, smoothed
  uint32_t lastIr;   // raw, handy for checking finger placement
};

bool vitalsBegin();
void vitalsPoll();            // call every loop, cheap when nothing is new
VitalsReading vitalsGet();
