# COE 187 — Door/Window Security Alarm using Magnetic Reed Switch

ESP32-S3 | ESP-IDF 5.4/5.5 | C | dual-core FreeRTOS

This source project implements the Activity 7 design, updated for the purchased 3–24 V active buzzer with an active-high external low-side driver. It is not Arduino or Zephyr code. The ESP-IDF toolchain was unavailable during preparation: the portable C classification/debounce unit tests passed, but the firmware itself must be built and validated on the actual ESP32-S3.

## 1. Hardware

Power the development board via its USB connector. Verify the actual board's printed pin labels; use female-to-male jumpers from the board's male headers to breadboard holes. No external 5 V injection into the USB-powered board is required. Use the board's 5 V/VBUS output only if its documentation permits this and the current budget is adequate; otherwise use an independent regulated 5 V source for the buzzer, sharing only ground with the board.

| Net | Connect all listed terminals |
|---|---|
| 3V3 | ESP32 3V3; one end of R3 (10 kΩ) |
| ADC | GPIO4; other end of R3; outgoing sensor cable |
| Remote SENSE | Incoming sensor cable; one end of R1 (4.7 kΩ) |
| Junction A | Other end of R1; reed COM; one end of R2 (10 kΩ) |
| Junction B | Reed NC (or NO, verified by calibration); other end of R2; return cable |
| Ground | ESP32 GND; return cable; LED cathode; driver emitter/source; 5 V supply negative |
| LED input | GPIO17; one end of R4 (1 kΩ) |
| LED anode | Other end of R4; LED anode |
| Buzzer control | GPIO16; input of verified active-high low-side driver |
| Buzzer negative | Driver collector/drain |
| Buzzer positive | Regulated 5 V (within the stated 3–24 V buzzer range) |

R1 and R2 must be at the remote end of the monitored cable. The unused reed terminal is disconnected. The circuit detects a direct short between the cable conductors upstream of R1, but cannot detect every possible bypass across the reed contacts.

For an NPN driver, GPIO16 → 1 kΩ base resistor → base; base → 10 kΩ → GND; emitter → GND; collector → buzzer negative. The 1 kΩ base resistor is provisional and suitable only for a low-current buzzer (roughly 20 mA or less with conservative forced gain); check the buzzer current, transistor datasheet and pinout. For a higher current, select a correctly rated 3.3 V logic-level MOSFET/driver and size its components appropriately. If an inductive buzzer needs flyback protection, the diode cathode (banded end) goes to buzzer positive, anode to the switched negative terminal. Do not connect the unknown-current buzzer directly to GPIO16. The firmware is supplied with buzzer output disabled. Keep it disconnected until the driver has been verified. No 5 V on any ESP32 GPIO. Never short 3V3 or 5 V to ground or to each other.

## 2. Build environment

Install ESP-IDF 5.4.x or 5.5.x with the ESP-IDF VS Code extension or Espressif installation tools. Open the ESP-IDF terminal in the extracted `esp32_security_alarm` project folder (the folder containing the top-level CMakeLists.txt). Verify `idf.py --version`. Use an ESP32-S3, not the original ESP32 target. The supplied partition table assumes at least 4 MB flash (3 MB application partition for Wi-Fi/TLS); confirm the board's flash size. Both CPU cores must be enabled.

First build:

```sh
idf.py set-target esp32s3
idf.py menuconfig
idf.py build
idf.py -p COM5 flash monitor
```

Replace `COM5` with the actual serial port, e.g. `/dev/ttyACM0` on Linux. The monitor defaults to 115200 baud. Exit with Ctrl+]. If the board is not recognized, check the USB data cable, USB port, board's bootloader instructions and serial drivers. In VS Code the equivalent actions are ESP-IDF: Set Espressif Device Target, SDK Configuration Editor, Build, Flash, Monitor.

## 3. First startup: calibration only

In `idf.py menuconfig` → `Security Alarm Configuration`, keep **Enable calibrated sensor classification**, **Enable GPIO16 buzzer driver**, and **Enable Wi-Fi notifications** unchecked. Save and build/flash. Serial logs contain `CAL raw=... mv=... (no alarm)` approximately every 500 ms. The ADC is sampled every 20 ms using ADC1_CH3, 12-bit, 12 dB attenuation and ESP32-S3 curve-fitting calibration. The mV values are estimates, not substitutes for an independently calibrated multimeter.

Record at least 10 stable readings in each condition. Turn power off before changing wiring, and restore it to collect readings.

| Condition | Expected circuit voltage (ideal) | Measured min/max (mV) |
|---|---:|---|
| Magnet near (door closed) | 1055 mV if contact conducts | |
| Magnet away (door opened) | 1964 mV if contact opens | |
| Cable disconnected upstream of R1 | 3300 mV; ADC may saturate near upper range | |
| Short between SENSE and return upstream of R1 | 0 mV | |

For the short test bridge only the ADC/SENSE node (after R3) to ground, never the 3.3 V rail. If the near and away voltages are reversed, set the corresponding CLOSED and OPEN ranges according to physical position, or change NC to NO with power off and recalibrate. If the readings do not separate, fix the wiring before enabling classification. If `mv=-1` persists, investigate ADC calibration/init errors; the provided firmware does not pretend raw counts are mV.

The initial provisional bands in menuconfig are:

- Short: 0–399 mV
- Closed: 800–1300 mV
- Open: 1700–2200 mV
- Disconnected: 2900 mV and above (within measured/saturated range)
- Guard bands: all other valid readings, treated as cut/tamper, consistent with Activity 8 test plan.

Adjust the ranges using the actual measurements, leaving separation for noise. Ensure the normal/open ranges don't overlap each other or the short/cut bands. The code supports either ordering of the two contact bands. A cut voltage may be reported below the actual 3.3 V because the ADC upper measurable range is lower; do not demand a 3300 mV reading. Out-of-band values and ADC read/calibration failure enter the same conservative cut/tamper category after debounce; that category is not proof of a physical cable cut.

## 4. LED and buzzer

In menuconfig, enable calibrated sensor classification after entering calibrated thresholds. Leave buzzer and network disabled while testing the LED. Build and flash again:

```sh
idf.py build
idf.py -p COM5 flash monitor
```

The optional boot output self-test briefly illuminates the LED (and sounds the buzzer only if enabled) for 300 ms. After checking the external buzzer driver, enable GPIO16 buzzer driver in menuconfig and rebuild/flash. The buzzer must be active (DC controlled). The ESP32 outputs a control signal; the driver switches the buzzer supply.

| State | GPIO17 LED | GPIO16 buzzer driver | Remote alert |
|---|---|---|---|
| Normal closed | OFF | LOW/silent | None |
| Intruder open | Solid ON | HIGH/continuous | INTRUDER_DOOR_OPEN |
| Cable cut / guard-band fault | Flashing (100 ms HIGH, 100 ms LOW) | Pulsed (150 ms HIGH, 150 ms LOW) | TAMPER_WIRE_CUT |
| Cable short | Flashing (5 Hz nominal) | Pulsed (3.33 Hz nominal) | TAMPER_SHORT_CIRCUIT |
| Return to normal | OFF | LOW/silent | None |

Three consecutive 20 ms samples confirm a state; physical stimulus-to-confirmation is nominally about 40–60 ms, plus sampling and scheduling overhead. The code logs confirmation and output timestamps in microseconds; the actual end-to-end physical response requires an external trigger/measurement. A brief glitch that overlaps three sample instants may be confirmed, so noise rejection is not an unconditional guarantee.

## 5. Wi-Fi notification (choose one)

The project supports both a local HTTP test webhook and direct Telegram HTTPS notifications. Keep credentials private; use a trusted 2.4 GHz network. `sdkconfig`, the compiled binary and unencrypted NVS can contain secrets. Do not share them or logs containing secrets. The default ZIP has no real credentials.

### A. Local webhook (recommended for first network test)

On a computer on the same Wi-Fi network, open a second terminal in the project folder:

```sh
python tools/webhook_receiver.py
```

Use `ipconfig` on Windows or `ip addr` on Linux to find the computer's LAN IPv4 address. Allow TCP 8080 on the private network firewall if needed. In menuconfig → Security Alarm Configuration, enable Wi-Fi notifications, set SSID and password, choose HTTP(S) webhook and set the URL to `http://YOUR_PC_IP:8080/event`. Rebuild and flash. When a confirmed anomaly occurs, the receiver logs its event ID, state, voltage and uptime and replies HTTP 200. This local HTTP receiver is for trusted-LAN testing only, not public internet or smartphone push notifications. Do not port-forward it.

To test HTTP 500, stop the receiver and run `python tools/webhook_receiver.py --fail`. Generate events. Stop the failing receiver, restart without `--fail`, and confirm the same queued IDs arrive in order. Test router outage and restoration similarly. The FIFO contains at most 16 pending alerts, including the in-flight head; it is volatile, drops new alerts when full with a logged counter, and does not survive power loss. A failed request is retried after 3 seconds (plus HTTP timeout/delivery time). Lost acknowledgements can cause duplicates. The Python receiver flags duplicates only within its current process.

### B. Telegram smartphone alerts (optional)

1. In Telegram, use the official @BotFather account to create a bot with `/newbot`. Keep its token secret.
2. Open the new bot's chat and send `/start` or a message. The bot cannot initiate a private chat before you contact it.
3. Determine the chat ID by requesting `getUpdates` using the bot token privately. For example, in a local Python terminal run the snippet below; it prompts for the token instead of hardcoding it. Do not share the output or the token.

```python
import getpass, json, urllib.request
from urllib.error import HTTPError, URLError
token = getpass.getpass('Bot token: ')
try:
    with urllib.request.urlopen('https://api.telegram.org/bot'+token+'/getUpdates') as r:
        data = json.load(r)
    for item in data.get('result', []):
        if 'message' in item:
            print('Chat ID:', item['message']['chat']['id'])
except (HTTPError, URLError):
    print('Request failed; check token, internet, and bot configuration.')
```

4. In menuconfig, enable Wi-Fi, fill SSID/password, select Telegram Bot API, and set the token and chat ID. Rebuild/flash. Internet access, DNS and SNTP time are required; TLS certificates are verified through the ESP-IDF CA bundle. Trigger an alarm and check the Telegram chat. Actual notification appearance depends on phone settings and internet connectivity. This mode checks both HTTP 200 and Telegram's JSON `ok` field before removing the event.

## 6. Software architecture

| Module | Core | Priority | Role |
|---|---:|---:|---|
| sensor_adc.c | 0 | 5 | 20 ms calibrated ADC sampling, FSM, three-sample debounce |
| led_indicator.c | 0 | 4 | GPIO17 visual alarm |
| buzzer_alarm.c | 0 | 4 | GPIO16 audible alarm control |
| wifi_notify.c | 1 | 2 | Wi-Fi station connection, HTTP(S) send, FIFO retry |
| nvs_storage.c | 1 | 2 | Coalesced last-confirmed-state persistence |

The LED and buzzer use independent FreeRTOS task notifications (latest state). The network task alone consumes the separate 16-entry queue, peeking the head until a successful acknowledgement. The Wi-Fi driver core preference is Core 1; SDK system/event-loop scheduling remains managed by ESP-IDF. Local tasks never wait for a network transaction or NVS write. Flash operations and SDK tasks can still cause timing jitter, so latency must be measured.

NVS stores a versioned copy of menuconfig settings including thresholds, credentials and endpoint, writing only when the settings change. On boot the compiled menuconfig values are authoritative; matching saved settings are loaded, changed settings replace the older record. No interactive runtime configuration is implemented. The latest confirmed state is saved asynchronously (coalesced for 1 second); after restart the live sensor is reclassified rather than restoring stale alarm outputs. NVS is not a persistent notification queue. There is no guarantee of saving an event immediately before power loss. If NVS init fails, local monitoring remains available and Wi-Fi is disabled. The code does not erase unrelated flash data automatically.

## 7. Verification

Run classification and debounce unit tests on a computer with a C compiler:

```sh
gcc -std=c11 -Wall -Wextra -Werror -I main tests/test_alarm_logic.c main/alarm_logic.c -o test_alarm_logic
./test_alarm_logic
```

This test has been run successfully in the preparation environment. It tests the portable classifier and debounce logic, not ESP32 hardware, Wi-Fi, NVS, FreeRTOS timing or actual alarm outputs. The Python receiver syntax has also been checked. The full firmware has not been compiled in ESP-IDF here. For Activity 9, record actual sensor bands, each state, alarm pattern, recovery, queue retry, power-cycle settings and 24-hour stability; do not treat sample logs or expected values as measurements. Observe queue overflow and duplicates explicitly. Compare physical timing using an oscilloscope or logic analyzer (analog triggering requires an analog-capable instrument). Do not use a bare potentiometer connected to GPIO4 without a safe 3.3 V-only circuit and suitable current limiting.

## References

- ESP-IDF ADC oneshot: https://docs.espressif.com/projects/esp-idf/en/v5.4.4/esp32s3/api-reference/peripherals/adc_oneshot.html
- ESP-IDF ADC calibration: https://docs.espressif.com/projects/esp-idf/en/v5.4.4/esp32s3/api-reference/peripherals/adc_calibration.html
- ESP-IDF FreeRTOS: https://docs.espressif.com/projects/esp-idf/en/v5.4.4/esp32s3/api-reference/system/freertos_idf.html
- ESP-IDF HTTP client: https://docs.espressif.com/projects/esp-idf/en/v5.4.4/esp32s3/api-reference/protocols/esp_http_client.html
- Telegram Bot API: https://core.telegram.org/bots/api
