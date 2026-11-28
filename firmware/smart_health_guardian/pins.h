#pragma once

// Wiring from the report, Tables 4.1 - 4.4

// I2C bus shared by the MAX30102 (0x57) and the MPU6050 (0x68, AD0 -> GND)
#define PIN_SDA          21
#define PIN_SCL          22

// DS18B20 data, needs a 4.7k pull-up to 3.3 V
#define PIN_ONEWIRE       4

// AD8232
#define PIN_ECG_OUT      34   // ADC1, so it still works with Wi-Fi on
#define PIN_ECG_LO_PLUS  32
#define PIN_ECG_LO_MINUS 33

// optional local buzzer (the first version had one, the web dashboard replaced it)
#define PIN_BUZZER       27

// BOOT button on the DevKit, used to clear a latched fall alert
#define PIN_ACK_BUTTON    0
