#pragma once

// Station mode if secrets.h has a network, otherwise (or if joining fails)
// the ESP32 makes its own AP. In station mode it keeps trying to reconnect,
// weak Wi-Fi was one of the problems we had during testing.

void netBegin();
void netLoop(unsigned long nowMs);
bool netIsAP();
int netRssi();
const char* netAddress();
