#pragma once

// ------------------------------------------------------------ Wi-Fi
// Put your network in secrets.h (copy secrets.example.h). If secrets.h is
// missing, or the network can't be joined within WIFI_JOIN_TIMEOUT_MS, the
// ESP32 starts its own access point instead and the dashboard is at 192.168.4.1
#if __has_include("secrets.h")
#include "secrets.h"
#else
#define WIFI_SSID ""
#define WIFI_PASS ""
#endif

#define AP_SSID               "HealthGuardian"
#define AP_PASS               "guardian123"     // at least 8 characters
#define MDNS_NAME             "guardian"        // http://guardian.local on laptops
#define WIFI_JOIN_TIMEOUT_MS  15000
#define WIFI_RETRY_MS         5000

// ------------------------------------------------------------ sampling
#define ECG_SAMPLE_HZ         100     // as in the report; 250 gives a nicer QRS if you need it
#define MOTION_PERIOD_MS      20      // 50 Hz
#define TEMP_PERIOD_MS        1000
#define TEMP_CONVERT_MS       750     // DS18B20 at 12 bit
#define REPORT_PERIOD_MS      1000

// MAX30102 setup (SparkFun library). 100 Hz with 4x averaging = 25 samples/s,
// which is what the Maxim algorithm expects.
#define MAX_LED_BRIGHTNESS    60
#define MAX_SAMPLE_AVG        4
#define MAX_LED_MODE          2       // red + IR
#define MAX_SAMPLE_RATE       100
#define MAX_PULSE_WIDTH       411
#define MAX_ADC_RANGE         4096
#define FINGER_IR_THRESHOLD   50000   // below this there's no finger on the sensor

// ------------------------------------------------------------ alerts
#define TEMP_HIGH_C           38.0f
#define TEMP_HYST_C           0.2f
#define HR_HIGH_BPM           120.0f
#define HR_LOW_BPM            40.0f
#define SPO2_LOW_PCT          90.0f

// fall detection: impact, then lying still
#define FALL_IMPACT_G         2.5f    // was 1.5 g, running set it off
#define FALL_SETTLE_MS        1000
#define FALL_STILL_MS         2000
#define FALL_STILL_TOL_G      0.30f   // |a| must stay within 1 g +/- this
#define FALL_STILL_STD_G      0.08f

#define ENABLE_BUZZER         0

// ------------------------------------------------------------ output
// 1: label:value lines for the Arduino Serial Plotter at the ECG rate
// 0: one readable line per second for the Serial Monitor
#define SERIAL_PLOTTER        0

#define HISTORY_LEN           120     // seconds of HR/SpO2/temp kept for the dashboard
#define ECG_BUFFER_LEN        512
