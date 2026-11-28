#include <Arduino.h>
#include <WebServer.h>

#include "web.h"
#include "web_ui.h"
#include "config.h"
#include "net.h"
#include "ecg_buffer.h"
#include "health_alerts.h"

static WebServer server(80);
static LiveState live = {};
static EcgBuffer<ECG_BUFFER_LEN> ecgBuf;
static bool ackRequested = false;

// one value per second; NAN = no valid reading that second
static float histHr[HISTORY_LEN], histSpo2[HISTORY_LEN], histTemp[HISTORY_LEN];
static int histHead = 0, histCount = 0;

static void appendNum(String& s, float v, int decimals) {
  if (isnan(v)) s += "null";
  else s += String(v, decimals);
}

static void handleData() {
  char names[80];
  alertNames(live.alerts, names, sizeof(names));

  String js;
  js.reserve(420);
  js += "{\"hr\":";       appendNum(js, live.hr, 1);
  js += ",\"hr_valid\":";   js += live.hrValid ? "true" : "false";
  js += ",\"spo2\":";     appendNum(js, live.spo2, 0);
  js += ",\"spo2_valid\":"; js += live.spo2Valid ? "true" : "false";
  js += ",\"temp\":";     appendNum(js, live.tempC, 2);
  js += ",\"temp_valid\":"; js += live.tempValid ? "true" : "false";
  js += ",\"finger\":";   js += live.fingerOn ? "true" : "false";
  js += ",\"motion_ok\":"; js += live.motionOk ? "true" : "false";
  js += ",\"roll\":";     appendNum(js, live.roll, 1);
  js += ",\"pitch\":";    appendNum(js, live.pitch, 1);
  js += ",\"acc_g\":";    appendNum(js, live.accMag, 2);
  js += ",\"fall\":";     js += live.fall ? "true" : "false";
  js += ",\"leads_off\":"; js += live.leadsOff ? "true" : "false";
  js += ",\"alerts\":[";
  // names is "A,B,C" -> ["A","B","C"]
  if (names[0]) {
    js += '"';
    for (const char* p = names; *p; p++) {
      if (*p == ',') js += "\",\"";
      else js += *p;
    }
    js += '"';
  }
  js += "],\"ap\":";      js += netIsAP() ? "true" : "false";
  js += ",\"rssi\":";     js += String(netRssi());
  js += ",\"uptime\":";   js += String(millis() / 1000);
  js += "}";
  server.send(200, "application/json", js);
}

static void handleEcg() {
  static int16_t tmp[256];
  uint32_t since = server.hasArg("since") ? strtoul(server.arg("since").c_str(), nullptr, 10) : 0;
  uint32_t next;
  int n = ecgBuf.readSince(since, tmp, 256, next);

  String js;
  js.reserve(64 + n * 6);
  js += "{\"fs\":" + String(ECG_SAMPLE_HZ) + ",\"next\":" + String(next) + ",\"samples\":[";
  for (int i = 0; i < n; i++) {
    if (i) js += ',';
    js += String(tmp[i]);
  }
  js += "]}";
  server.send(200, "application/json", js);
}

static void appendSeries(String& js, const char* name, const float* arr, int decimals) {
  js += '"';
  js += name;
  js += "\":[";
  for (int i = 0; i < histCount; i++) {
    int idx = (histHead - histCount + i + HISTORY_LEN) % HISTORY_LEN;
    if (i) js += ',';
    appendNum(js, arr[idx], decimals);
  }
  js += ']';
}

static void handleHistory() {
  String js;
  js.reserve(histCount * 18 + 64);
  js += '{';
  appendSeries(js, "hr", histHr, 0);
  js += ',';
  appendSeries(js, "spo2", histSpo2, 0);
  js += ',';
  appendSeries(js, "temp", histTemp, 2);
  js += '}';
  server.send(200, "application/json", js);
}

void webBegin() {
  server.on("/", HTTP_GET, []() { server.send_P(200, "text/html; charset=utf-8", INDEX_HTML); });
  server.on("/data", HTTP_GET, handleData);
  server.on("/ecg", HTTP_GET, handleEcg);
  server.on("/history", HTTP_GET, handleHistory);
  server.on("/ack", HTTP_POST, []() {
    ackRequested = true;
    server.send(200, "text/plain", "ok");
  });
  server.onNotFound([]() { server.send(404, "text/plain", "not found"); });
  server.begin();
}

void webLoop() { server.handleClient(); }

void webPublish(const LiveState& s) { live = s; }

void webPushHistory(const LiveState& s) {
  histHr[histHead] = s.hrValid ? s.hr : NAN;
  histSpo2[histHead] = s.spo2Valid ? s.spo2 : NAN;
  histTemp[histHead] = s.tempValid ? s.tempC : NAN;
  histHead = (histHead + 1) % HISTORY_LEN;
  if (histCount < HISTORY_LEN) histCount++;
}

void webPushEcg(int16_t sample) { ecgBuf.push(sample); }

bool webTakeAckRequest() {
  bool r = ackRequested;
  ackRequested = false;
  return r;
}
