#pragma once

// DS18B20 without the 750 ms blocking wait: request a conversion, come back
// later for the result.

bool tempBegin();
void tempPoll(unsigned long nowMs);
bool tempValid();
float tempC();
