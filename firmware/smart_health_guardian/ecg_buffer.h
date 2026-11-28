#pragma once
#include <stdint.h>

// Ring buffer of ECG samples with a running index, so the dashboard can ask
// "everything after sample N" and draw a continuous trace without gaps or repeats.
// Header-only and Arduino-free so the PC tests can use it.

template <int N>
class EcgBuffer {
 public:
  void push(int16_t v) {
    data_[count_ % N] = v;
    count_++;
  }

  uint32_t count() const { return count_; }

  // Copies samples with index >= since into out (at most maxOut).
  // Returns how many were copied; next is the index to ask for next time.
  int readSince(uint32_t since, int16_t* out, int maxOut, uint32_t& next) const {
    uint32_t oldest = count_ > (uint32_t)N ? count_ - N : 0;
    if (since < oldest || since > count_) since = (count_ > (uint32_t)maxOut) ? count_ - maxOut : 0;
    if (since < oldest) since = oldest;
    int n = 0;
    for (uint32_t i = since; i < count_ && n < maxOut; i++) out[n++] = data_[i % N];
    next = since + n;
    return n;
  }

 private:
  int16_t data_[N] = {};
  uint32_t count_ = 0;
};
