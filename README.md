# IoT Monitor

A command-line program in C that listens to IoT sensor devices over MQTT.

It receives telemetry (temperature, humidity, battery) from many devices, shows it in
the console, and checks the values. If a value is too high or too low, it prints a
warning and publishes an alert message back to MQTT. It can also write everything
to a log file.

What it does:
- subscribes to all devices with one wildcard topic (QoS 1)
- reads and checks the JSON messages (bad messages are skipped, the program does not crash)
- keeps the latest data of every device
- prints a warning and publishes an alert when a limit is crossed
- alert limits can be changed with `-T`, `-U` and `-B`
- prints a summary of all devices every 60 seconds, with the time since each one last sent data
- warns when a device has sent nothing for 30 seconds, and again when it comes back
- reconnects by itself if the broker goes down
- shuts down cleanly on Ctrl+C or `systemctl stop`
- has unit tests (`make test`) and a systemd service

Libraries used:
- **libmosquitto**: MQTT client (connect, subscribe, publish)
- **cJSON**: reading the telemetry JSON and building the alert JSON
- **cmocka**: unit tests only

## Dependencies

Linux (tested on Ubuntu 24.04 in WSL).

Install the compiler, the Mosquitto broker, the MQTT command-line tools, the two libraries
and cmocka (for the tests):

```bash
sudo apt update
sudo apt install build-essential mosquitto mosquitto-clients libmosquitto-dev libcjson-dev libcmocka-dev
```

The simulator needs Python 3 and paho-mqtt 2.0 or newer:

```bash
sudo apt install python3 python3-venv
python3 -m venv venv
source venv/bin/activate
pip install "paho-mqtt>=2.0"
```

## Build

```bash
make          # builds ./iot_monitor
make test     # builds and runs the unit tests
make clean    # removes the build files
```

The code is compiled with `-Wall -Wextra -Werror`.

## Usage

```
./iot_monitor [-H HOST] [-P PORT] [-o FILE] [-T TEMP] [-U HUM] [-B BAT] [-h]

  -H HOST   MQTT broker hostname or IP address (default: localhost)
  -P PORT   MQTT broker port, 1-65535 (default: 1883)
  -o FILE   Also write received messages and alerts to FILE
  -T TEMP   High temperature limit, -50..150 (default: 30)
  -U HUM    High humidity limit, 0..100 (default: 80)
  -B BAT    Low battery limit, 0..100 whole number (default: 20)
  -h        Show this help and exit
```

Examples:

```bash
./iot_monitor                                         # local broker, console only
./iot_monitor -o monitor.log                          # also write to monitor.log
./iot_monitor -H 192.168.1.100 -P 1883 -o monitor.log # broker on another machine
./iot_monitor -T 35 -U 90 -B 15                       # own alert limits
```

Bad values are rejected with an error, for example `-T abc`, `-T nan`, `-T 200` or `-B 50.5`.
Words without a flag are also rejected (`./iot_monitor localhost` is an error, use `-H localhost`).

The log file is opened in append mode, so old logs are not deleted.

Stop the program with **Ctrl+C**.

## MQTT topics and message format

| Direction | Topic                            | QoS |
|-----------|----------------------------------|-----|
| In        | `iot/devices/+/telemetry`        | 1   |
| Out       | `iot/devices/<device_id>/alert`  | 1   |

### Telemetry (in)

```json
{
  "device_id": "sensor_01",
  "temperature": 24.5,
  "humidity": 56.2,
  "battery": 85,
  "timestamp": 1794301200
}
```

All 5 fields are required. A message is skipped (with an error message) if:
- it is not valid JSON
- a field is missing
- a field has the wrong type (for example `"temperature": "hot"`)
- a value is not possible: temperature outside -50..150, humidity or battery outside 0..100,
  battery or timestamp not a whole number, timestamp not between 1 and 4102444800 (year 2100),
  device_id empty, longer than 63 characters, or containing `/`, `+` or `#`

Output for one message:

```
[10:00:01] Device: sensor_01
Temperature: 24.5 C
Humidity:    56.2 %
Battery:     85 %
```

The time is the message `timestamp`, shown in the computer's local time zone.

### Alerts (out)

| Alert              | When (default limits) | Change with |
|--------------------|-----------------------|-------------|
| `HIGH_TEMPERATURE` | temperature > 30      | `-T`        |
| `HIGH_HUMIDITY`    | humidity > 80         | `-U`        |
| `LOW_BATTERY`      | battery < 20          | `-B`        |

When a limit is crossed, the program prints:

```
[10:00:02] WARNING sensor_01: LOW_BATTERY (15)
```

and publishes to `iot/devices/sensor_01/alert`:

```json
{"device_id": "sensor_01", "alert": "LOW_BATTERY", "value": 15, "timestamp": 1794301200}
```

An alert is sent **once** when the value goes over the limit, not again for every
message while it stays over. When the value goes back to normal and crosses the
limit again, a new alert is sent.

### Device summary

Every 60 seconds, and once more when the program stops, it prints all known devices
and how long ago each one last sent data:

```
--- Devices (3) ---
DEVICE           TEMP      HUM   BAT  LAST SEEN
sensor_01      24.5 C   56.2 %  85 %  2s ago
sensor_02      31.2 C   42.1 %  45 %  2s ago
sensor_03      22.0 C   50.0 %  18 %  41s ago (SILENT)
```

The summary is shown in the console only, not in the log file.

### Silent devices

If a device sends nothing for **30 seconds**, the program warns once:

```
WARNING sensor_03: no data for 31s
```

When it sends again:

```
sensor_03 is back online
```

Both lines are also written to the `-o` log file. Silent devices are not published as MQTT alerts.

## Starting the broker and the simulator

### 1. Start and check the broker

```bash
sudo systemctl start mosquitto
sudo systemctl status mosquitto    # should say "active (running)"
```

To make it start on every boot: `sudo systemctl enable mosquitto`.

### 2. Start the monitor (terminal 1)

```bash
./iot_monitor
```

You should see:

```
Connecting to localhost:1883
Connected to broker
Subscribed to iot/devices/+/telemetry (QoS 1)
```

### 3. Start the simulator (terminal 2)

```bash
source venv/bin/activate
python3 mqtt_simulator.py
```

The simulator has no options. It sends data for `sensor_01`, `sensor_02` and
`sensor_03` every 2 seconds to `localhost:1883`.

### 4. Watch the alerts (terminal 3)

```bash
mosquitto_sub -t 'iot/devices/+/alert' -v
```

### Testing MQTT without the simulator

You can send your own message with `mosquitto_pub`:

```bash
mosquitto_pub -t iot/devices/test_dev/telemetry \
  -m '{"device_id":"test_dev","temperature":35.5,"humidity":50,"battery":90,"timestamp":1794301200}'
```

## Running as a systemd service

The file `systemd/iot-monitor.service` starts the monitor at boot and restarts it
5 seconds after a failure (for example when the broker is not up yet).
It runs as a temporary user without root rights.

Install and start it:

```bash
make
sudo cp iot_monitor /usr/local/bin/
sudo cp systemd/iot-monitor.service /etc/systemd/system/
sudo systemctl daemon-reload
sudo systemctl enable --now iot-monitor
```

Check it and see its output:

```bash
systemctl status iot-monitor       # should say "active (running)"
journalctl -u iot-monitor -f       # live output
```

Stop it, or remove it from boot:

```bash
sudo systemctl stop iot-monitor
sudo systemctl disable --now iot-monitor
```

The service uses the default settings (`localhost:1883`, limits 30 / 80 / 20). Its output goes
to the systemd journal, so it does not use `-o`.

**Do not run `./iot_monitor` by hand while the service is running.** Both use the same
MQTT client id, so the broker keeps kicking one of them off (see Known limitations).

## Testing

Tested on 2026-11-29 and 2026-11-30, Ubuntu 24.04 (WSL), Mosquitto 2.0.

### Required scenarios

| #  | Scenario                              | How                                                       | Result |
|----|---------------------------------------|-----------------------------------------------------------|--------|
| 1  | Connect to a running broker           | `./iot_monitor`                                           | ✅ "Connected to broker", "Subscribed to ..." |
| 2  | Telemetry from many devices           | run the simulator                                         | ✅ sensor_01, sensor_02, sensor_03 all shown |
| 3  | Parse and display JSON                | run the simulator                                         | ✅ every message shown in the format above |
| 4  | High temperature                      | `mosquitto_pub` with `"temperature":35.5`                 | ✅ `WARNING test_dev: HIGH_TEMPERATURE (35.5)` |
| 5  | High humidity                         | `mosquitto_pub` with `"humidity":91.2`                    | ✅ `WARNING test_dev: HIGH_HUMIDITY (91.2)` |
| 6  | Low battery                           | `mosquitto_pub` with `"battery":15`                       | ✅ `WARNING test_dev: LOW_BATTERY (15)` |
| 7  | Alerts published to the right topic   | `mosquitto_sub -t 'iot/devices/+/alert' -v`               | ✅ every alert came on `iot/devices/<id>/alert` |
| 8  | Malformed JSON                        | `mosquitto_pub` with broken / incomplete messages         | ✅ error printed, program keeps running |
| 9  | Broker disconnect and reconnect       | stop the broker for 8 s, start it again                   | ✅ reconnected, next message received |
| 10 | Ctrl+C                                | press Ctrl+C                                              | ✅ "Shutting Down...", final summary, exit code 0 |

#### Test 7: alerts seen with mosquitto_sub

```
iot/devices/sensor_03/alert {"device_id":"sensor_03","alert":"HIGH_TEMPERATURE","value":37.64,"timestamp":1795980943}
iot/devices/sensor_03/alert {"device_id":"sensor_03","alert":"LOW_BATTERY","value":18,"timestamp":1795980943}
iot/devices/test_dev/alert {"device_id":"test_dev","alert":"HIGH_HUMIDITY","value":91.2,"timestamp":1794301205}
```

#### Test 8: messages that were sent and what the program printed

```bash
mosquitto_pub -t iot/devices/test_dev/telemetry -m '{"device_id":"test_dev", "temperature": 20,'
mosquitto_pub -t iot/devices/test_dev/telemetry -m '{"device_id":"test_dev","temperature":20,"battery":15,"timestamp":1794301210}'
mosquitto_pub -t iot/devices/test_dev/telemetry -m '{"device_id":"test_dev","temperature":"hot","humidity":50,"battery":15,"timestamp":1794301210}'
mosquitto_pub -t iot/devices/test_dev/telemetry -m 'hello'
```

```
Invalid telemetry on iot/devices/test_dev/telemetry: invalid JSON
Invalid telemetry on iot/devices/test_dev/telemetry: missing required field
Invalid telemetry on iot/devices/test_dev/telemetry: field has wrong type
Invalid telemetry on iot/devices/test_dev/telemetry: invalid JSON
```

After these, a normal message was still shown correctly.

#### Tests 9 and 10: broker stopped and started again, then Ctrl+C

```
Connecting to localhost:1999
Connected to broker
Subscribed to iot/devices/+/telemetry (QoS 1)
Connection lost: The connection was lost. Reconnecting...
Connected to broker
Subscribed to iot/devices/+/telemetry (QoS 1)
[09:01:40] Device: sensor_09
Temperature: 22.0 C
Humidity:    40.0 %
Battery:     70 %

Shutting Down...
--- Devices (1) ---
DEVICE           TEMP      HUM   BAT  LAST SEEN
sensor_09      22.0 C   40.0 %  70 %  1s ago
```

The monitor tries again after 1 s, 2 s, 4 s, 8 s, and then every 10 s.
(This test used a separate broker on port 1999 so it could be stopped without sudo:
`mosquitto -p 1999` and `./iot_monitor -P 1999`.)

### Extra features

| Feature | How | Result |
|---------|-----|--------|
| Alert limit flags | `-T 25 -U 60 -B 50`, then values exactly on and just past the limits | ✅ exactly 25 / 60 / 50: no alert; 25.1 / 60.1 / 49: all 3 alerts |
| Bad limit values | `-T abc`, `-T nan`, `-T inf`, `-T 200`, `-U -5`, `-B 50.5`, `-B 101` | ✅ all rejected, exit code 1 |
| QoS 1 while offline | stop the monitor, `mosquitto_pub -q 1 ...`, start the monitor | ✅ the message arrived after reconnect; with `-q 0` it was lost |
| Broker gives lower QoS | broker with `max_qos 0` | ✅ `Broker granted QoS 0 instead of 1` |
| Silent devices | 3 devices, 2 stop sending, 1 starts again | ✅ one warning per silent device, one "back online", `(SILENT)` in the summary |
| Unit tests | `make test` | ✅ 13 / 13 passed |
| Odd input | 5 MB payload, random binary data, `1e400`, a JSON array, 10,000 devices | ✅ no crash, bad ones skipped, AddressSanitizer clean |
| Stop while reconnecting | broker down, Ctrl+C during the reconnect wait | ✅ exit code 0 in about 20 ms |
| systemd service | `systemd-analyze verify`, broker off then on, `systemctl stop` | ✅ file valid; restarted until the broker was up; stop gave exit code 0 |

### Unit tests

`make test` runs `tests/test_telemetry.c` (cmocka). It tests `telemetry_parse` directly,
without a broker:

- a valid message: all 5 fields read correctly
- broken JSON, `hello`, an empty payload
- each of the 5 fields missing, wrong field name case (`"Temperature"`)
- wrong types (`"hot"`, `null`, `true`, a number as device_id)
- battery / timestamp that are not whole numbers
- every limit: exactly on it is accepted, just outside it is rejected
- device_id of 0, 63 and 64 characters, and with `/`, `+` or `#`
- a payload without `\0` at the end (MQTT payloads are not strings)
- extra fields are ignored
- on any error the output is left unchanged

```
[==========] tests: 13 test(s) run.
[  PASSED  ] 13 test(s).
```

### Memory and threads

- **AddressSanitizer** (`-fsanitize=address,undefined`): the program and the unit tests
  reported no memory errors and no leaks.
- **ThreadSanitizer** (`-fsanitize=thread`): with 3,000 new devices sent as fast as possible
  and a summary every second, it reported **0 data races**. (Before the mutex was added,
  the same test reported 6.)

## Design decisions

The task says messages must have "valid values" but does not say what valid means.
These are the choices I made and why.

### Messages

- **Value ranges** (temperature -50..150, humidity and battery 0..100) were chosen by me.
  Normal sensors can't measure outside these, so a value outside is treated as broken data.
  This means a message with 200 °C is skipped as invalid and **no alert is sent** for it.
- **The device_id in the JSON is used, the id in the topic is ignored.** A message on
  `iot/devices/A/telemetry` with `"device_id": "B"` updates device B and alerts go to
  `iot/devices/B/alert`.
- **Battery must be a whole number.** `85` and `85.0` are fine, `85.5` is rejected
  ("field has wrong type").
- **Timestamp** must be a whole number from 1 to 4102444800 (year 2100).
- **Field names are case-sensitive.** `"Temperature"` counts as a missing field.
- **Extra fields are ignored.** A message with an extra `"pressure"` field still works.
- **device_id can't contain `/`, `+` or `#`.** It is used in the alert topic, where these
  characters would send the alert to the wrong topic or make publishing fail.

### Alerts and limits

- **Limits are strict.** Exactly on the limit (for example 30 °C) does not give an alert.
- **Alerts are sent once per crossing**, not on every message, so a device that stays hot
  does not flood the alert topic.
- **Limit flags are checked.** `-T` must be in -50..150, because a limit outside the accepted
  readings could never trigger. `nan` and `inf` are rejected, because a comparison with
  `nan` is always false and the alert would never fire.

### Output and log

- **Invalid messages are only printed to the console (stderr)**, not written to the `-o` log file.
  The log file has valid readings, alerts and silent / back online messages.
- **The log file is appended**, never overwritten, so old data is not lost.
- **If the log file can't be opened, the program exits** instead of running without a log,
  because the user asked for one.
- **The summary is not written to the log**, to keep the log to events only.

### Connection

- **QoS 1 with a persistent session.** The client id is always `iot_monitor` and the session
  is not cleaned, so the broker remembers the subscription and keeps QoS 1 messages while
  the monitor is offline. Alerts are also published with QoS 1.
- **The broker's answer to the subscription is checked.** If it gives a lower QoS, a warning
  is printed. If it refuses, an error is printed.
- **If the broker is down at start, the program exits** with an error instead of waiting.
  When the connection is lost later, it reconnects by itself. Under systemd, the service
  restarts it after 5 seconds, so a late broker is handled there.

### Threads

- libmosquitto handles the network in its **own thread**, which calls our message code.
  The **main thread** wakes up every second to check for silent devices and print the summary.
- Both threads use the device table, so it is protected by **one mutex**. Without it, the
  main thread could read the table while the network thread is changing or moving it
  (ThreadSanitizer showed this before the mutex was added).
- "Silent" is checked in the main thread on a timer, not when messages arrive, because a
  silent device sends no messages that could trigger the check.
- **Time since last message uses our own clock** (when the message was received), not the
  device's timestamp, because device clocks can be wrong and QoS 1 messages can arrive late.
- **A silent device is reported once.** A flag remembers that it was reported, so the warning
  does not repeat every second, and "back online" is printed only for devices that were reported.

## Known limitations

- If the broker is not running when the monitor starts, it exits with an error.
  It only reconnects when the connection is lost later. (The systemd service covers this
  by restarting it.)
- Only **one copy** can run per broker. The client id is fixed (`iot_monitor`), and when a second
  copy connects with the same id, the broker drops the first one, which reconnects and drops
  the second one, every second.
- The simulator publishes with **QoS 0**, so its messages are not kept while the monitor is
  offline. Only QoS 1 messages are kept.
- Messages kept for an offline monitor are lost if the **broker itself restarts**, unless
  the broker has `persistence true` in its config (Ubuntu's default config has it).
- With Mosquitto and MQTT 3.1.1, a subscription that is **denied by an ACL looks successful**.
  The broker accepts it and then never sends the messages, so the refused check cannot see it.
- If a value goes up and down around a limit (30.1, 29.9, 30.1 ...), an alert is sent on every crossing.
- The **summary interval (60 s) and silent timeout (30 s) are fixed** in the code, not flags.
- Silent detection uses the **system clock**. If the clock jumps (for example a big time
  correction), devices can be reported as silent by mistake.
- device_id can be at most 63 characters.
- Devices are found by going through the list one by one, so it gets slower with a very large number of devices.
  There is also no upper limit on how many devices are kept in memory.
- Times are shown as HH:MM:SS without the date, in the log file too. Silent warnings have no time.
