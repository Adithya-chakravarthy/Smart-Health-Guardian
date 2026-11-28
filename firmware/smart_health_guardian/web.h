#pragma once
#include <stdint.h>

// HTTP server on port 80.
//   GET  /           dashboard
//   GET  /data       latest vitals + alerts as JSON (polled every second)
//   GET  /ecg?since= ECG samples after index `since`
//   GET  /history    last HISTORY_LEN seconds of HR, SpO2, temperature
//   POST /ack        clear a latched fall alert

struct LiveState {
  bool fingerOn;
  bool hrValid;
  float hr;
  bool spo2Valid;
  float spo2;
  bool tempValid;
  float tempC;
  bool motionOk;
  float roll, pitch, accMag;
  bool fall;
  bool leadsOff;
  uint8_t alerts;
};

void webBegin();
void webLoop();
void webPublish(const LiveState& s);           // once per second
void webPushHistory(const LiveState& s);       // once per second
void webPushEcg(int16_t sample);
bool webTakeAckRequest();                      // true once after someone pressed "Clear"
