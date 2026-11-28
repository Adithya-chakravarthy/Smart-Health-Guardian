#include <Arduino.h>
#include <WiFi.h>
#include <ESPmDNS.h>
#include "net.h"
#include "config.h"

static bool apMode = false;
static unsigned long lastTry = 0;
static char addr[32] = "";
static uint32_t reconnects = 0;

static void startAP() {
  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASS);
  apMode = true;
  snprintf(addr, sizeof(addr), "%s", WiFi.softAPIP().toString().c_str());
  Serial.printf("wifi: AP \"%s\" (pass %s), dashboard at http://%s/\n", AP_SSID, AP_PASS, addr);
}

void netBegin() {
  if (strlen(WIFI_SSID) == 0) {
    startAP();
  } else {
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);
    WiFi.begin(WIFI_SSID, WIFI_PASS);
    Serial.printf("wifi: joining %s", WIFI_SSID);
    unsigned long t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < WIFI_JOIN_TIMEOUT_MS) {
      delay(300);
      Serial.print('.');
    }
    Serial.println();
    if (WiFi.status() == WL_CONNECTED) {
      snprintf(addr, sizeof(addr), "%s", WiFi.localIP().toString().c_str());
      Serial.printf("wifi: connected, dashboard at http://%s/ (RSSI %d dBm)\n", addr, WiFi.RSSI());
    } else {
      Serial.println("wifi: could not join, falling back to AP");
      startAP();
    }
  }
  if (MDNS.begin(MDNS_NAME)) {
    MDNS.addService("http", "tcp", 80);
    Serial.printf("wifi: also http://%s.local/\n", MDNS_NAME);
  }
}

void netLoop(unsigned long now) {
  if (apMode) return;
  if (WiFi.status() == WL_CONNECTED) return;
  if (now - lastTry < WIFI_RETRY_MS) return;
  lastTry = now;
  reconnects++;
  Serial.printf("wifi: lost connection, reconnect #%lu\n", (unsigned long)reconnects);
  WiFi.reconnect();
}

bool netIsAP() { return apMode; }
int netRssi() { return apMode ? 0 : WiFi.RSSI(); }
const char* netAddress() { return addr; }
