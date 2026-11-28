# The Smart Health Guardian

**Portable health monitoring system on an ESP32**

Mini project (23EC5PWMPR), Dept. of ECE, B.M.S. College of Engineering, Bengaluru, 2025-26.

A small, low-cost device that tracks heart rate, SpO₂, body temperature and ECG, and detects falls. There is no screen on the device. The ESP32 runs its own web server, and any phone or laptop on the same Wi-Fi opens a live dashboard that refreshes every second and turns red when something crosses a limit (temperature above 38 °C, heart rate above 120 bpm, a fall). ECG and motion also go to the serial port for the Arduino Serial Plotter.

This is a student prototype, **not a medical device**. Don't use it to make health decisions.

<p align="center">
  <img src="docs/images/prototype.jpg" width="46%" alt="Prototype on the bench">
  <img src="docs/images/dashboard_phone_v1.jpg" width="22%" alt="Dashboard on a phone">
  <img src="docs/images/dashboard_preview_fall.png" width="22%" alt="Dashboard with a fall alert">
</p>
<p align="center"><sub>Bench prototype · first dashboard on a phone · current dashboard (rendered with <code>tools/mock_device.py</code> test data)</sub></p>

## Hardware

| Part | What it does | Bus |
|---|---|---|
| ESP32 Dev Module | everything: sampling, processing, Wi-Fi, web server | |
| MAX30102 | heart rate and SpO₂ (red + IR PPG) | I²C 0x57 |
| MPU6050 | accelerometer + gyro, fall detection, roll/pitch | I²C 0x68 |
| DS18B20 (waterproof probe) | temperature | 1-Wire |
| AD8232 | single-lead ECG front end | analog |
| 3.7 V Li-ion + TP4056 charger + 3.3 V LDO | portable power (or just 5 V USB) | |

![architecture](docs/images/system_architecture.png)

### Wiring

| Sensor pin | ESP32 | Note |
|---|---|---|
| MAX30102 / MPU6050 VCC | 3.3 V | |
| MAX30102 / MPU6050 GND | GND | |
| MAX30102 / MPU6050 SDA | GPIO 21 | shared I²C bus |
| MAX30102 / MPU6050 SCL | GPIO 22 | |
| MPU6050 AD0 | GND | address 0x68 |
| MPU6050 INT, XDA, XCL | not connected | polled |
| DS18B20 VCC | 3.3 V | |
| DS18B20 DATA | GPIO 4 | 4.7 kΩ pull-up to 3.3 V |
| AD8232 OUTPUT | GPIO 34 | ADC1, works with Wi-Fi on |
| AD8232 LO+ | GPIO 32 | leads-off detect |
| AD8232 LO- | GPIO 33 | leads-off detect |
| buzzer (optional) | GPIO 27 | off by default |

The BOOT button (GPIO 0) clears a latched fall alert.

## How it works

![flowchart](docs/images/software_flowchart.png)

Everything runs from `loop()` without blocking, each sensor on its own timer:

- **MAX30102**: 100 Hz with 4x averaging = 25 samples/s. The Maxim algorithm (from the SparkFun library) needs 100 samples, so the first value comes after ~4 s, then a new one every second (sliding by 25 samples). Values are lightly smoothed. Below an IR level of 50 000 there's no finger and the buffer resets. In our tests readings settled 5-10 s after placing the finger.
- **DS18B20**: asks for a conversion, comes back 750 ms later. No `delay()`.
- **AD8232**: sampled at 100 Hz on ADC1. If LO+ or LO- is high the leads are off and the trace is flagged. A slow baseline is subtracted for the dashboard; the raw value goes to the Serial Plotter.
- **MPU6050**: read over I²C at 50 Hz, ±8 g. |a| = √(ax² + ay² + az²) feeds the fall detector; roll and pitch come from the accelerometer.
- **Fall detection**: |a| ≥ 2.5 g (impact) → wait 1 s to settle → |a| must stay within 1 g ± 0.3 g with a small spread for 2 s (lying still) → **FALL**. It stays latched until someone presses *Clear* on the dashboard or the BOOT button.
- **Alerts**, checked every second: temperature > 38 °C (with 0.2 °C hysteresis), HR > 120 or < 40 bpm, SpO₂ < 90 %, fall. Leads-off is shown but isn't an alarm.

### Dashboard

| Route | |
|---|---|
| `/` | the page |
| `/data` | latest vitals, roll/pitch, fall state, active alerts (JSON) |
| `/ecg?since=N` | ECG samples after index N, so the trace scrolls without gaps |
| `/history` | last 120 s of HR, SpO₂, temperature |
| `POST /ack` | clear the fall alert |

The page uses plain JavaScript and `<canvas>`, no chart library from a CDN, so it works in AP mode where the phone has no internet.

## Getting it running

1. Arduino IDE with the **esp32 by Espressif Systems** board package. Board: *ESP32 Dev Module*.
2. Libraries (Library Manager):
   - *SparkFun MAX3010x Pulse and Proximity Sensor Library*
   - *OneWire* (Paul Stoffregen)
   - *DallasTemperature* (Miles Burton)
3. Copy `firmware/smart_health_guardian/secrets.example.h` to `secrets.h` in the same folder and put in your Wi-Fi name and password. (`secrets.h` is git-ignored.)
4. Open `smart_health_guardian.ino`, upload, open the Serial Monitor at 115200:

```
Smart Health Guardian starting
sensors: max30102=1 mpu6050=1 (who_am_i 0x68) ds18b20=1
wifi: joining MyWifi.....
wifi: connected, dashboard at http://192.168.1.42/ (RSSI -58 dBm)
wifi: also http://guardian.local/
HR 78  SpO2 97  T 33.4  |a| 1.00 g  roll -6 pitch 14  fall=0  ecg=ok  ir=112034
```

5. Open that address on a phone or laptop on the same network.

No `secrets.h`, or the network can't be joined in 15 s? The ESP32 starts its own access point **HealthGuardian** (password `guardian123`); connect to it and open `http://192.168.4.1/`.

For the Serial Plotter, set `SERIAL_PLOTTER 1` in `config.h`. It then prints `ECG`, `ECG_filtered` and `AccMag_x1000` at 100 lines/s.

![serial plotter](docs/images/serial_plotter_ecg.jpg)

All thresholds and timings are in `config.h`.

### Working on the page without the hardware

```bash
python3 tools/mock_device.py          # http://localhost:8080/
python3 tools/mock_device.py --fall   # starts with a fall alert
```

Serves the exact HTML from `web_ui.h` with fake vitals and a synthetic ECG.

### Tests

```bash
make -C firmware/test_host
```

Runs the fall detector against a simulated fall, running, a hard jump landing and dropping into a chair, plus the alert rules and the ECG ring buffer.

## Notes

- **Temperature depends on where the probe is.** During our tests the readings settled at 36.5-37.2 °C, but on bare skin the probe reads lower (the first screenshot shows 32.6 °C). The 38 °C fever limit only makes sense when the probe is somewhere that tracks body temperature, e.g. held under the arm.
- **SpO₂ and HR need a still finger.** Any movement and the PPG goes noisy; the code drops values outside 30-220 bpm / 70-100 % and marks a reading stale after 5 s without a valid update.
- **ECG** is noisy if the pads are loose or you move. Medical tape on the electrodes fixed most of it for us. 100 Hz is enough to see the PQRST shape; raise `ECG_SAMPLE_HZ` to 250 for a sharper QRS.
- **Fall threshold** was 1.5 g at first. Running and jumping kept setting it off, so it went up to 2.5 g, and the "lying still afterwards" check was added.
- **I²C**: the MAX30102 and MPU6050 share the bus. Reading them strictly one after another from `loop()` fixed the collisions we had early on.
- **Wi-Fi drops** in weak signal; the firmware retries every 5 s and the page shows "Lost connection" until it's back.
- Pages without `<meta charset="utf-8">` showed "SpOâ‚‚" on the phone (visible in the first screenshot). Fixed.
- Some cheap MPU6050 boards answer 0x70 or 0x98 to WHO_AM_I instead of 0x68. They work the same.

## How it got here

1. First version: OLED display and a buzzer on the device.
2. Swapped the OLED for a web dashboard served by the ESP32 (more readable, any number of viewers, less power).
3. Added the MPU6050 for fall detection.
4. Added the alert banner, ECG trace, 2-minute trends and the fall acknowledge.

The proposal also mentioned Bluetooth to a phone app and ThingSpeak cloud logging. The final build keeps everything local instead, which removes the internet dependency and lowers latency.

## Ideas for later

- R-peak detection on the ECG for a second heart-rate source and basic rhythm checks
- logging to SD card or a small server for long-term history
- low-power mode with deep sleep between readings
- smaller enclosure / wearable band

## Team

- Adithya C (1BM23EC013)
- Arnav Sharma (1BM23EC038)
- Ayush Deep (1BM23EC045)
- Baibhav Giri (1BM23EC049)

Guide: Dr. Vijayalakshmi K, Professor, Dept. of ECE, BMSCE.

## References

- Maxim Integrated, *MAX30102 High-Sensitivity Pulse Oximeter and Heart-Rate Sensor* datasheet
- Analog Devices, *AD8232 Single-Lead Heart Rate Monitor Front End* datasheet
- Espressif Systems, *ESP32 Series Datasheet*
- B. Kaur, S. Sood, "A Cloud-Based Intelligent Healthcare Service for Remote Patient Monitoring," *IEEE IoT Journal* 4(6), 2017
- R. Brugarolas et al., "Wearable Heart Rate Sensor Systems for Wireless Canine Health Monitoring," *IEEE Sensors Journal* 16(10), 2016
