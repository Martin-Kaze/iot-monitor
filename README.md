# IoT Monitor

A command-line program in C that listens to IoT sensor devices over MQTT.

It receives telemetry (temperature, humidity, battery) from many devices, shows it in
the console, and checks the values. If a value is too high or too low, it prints a
warning and publishes an alert message back to MQTT. It can also write everything
to a log file.

What it does:
- subscribes to all devices with one wildcard topic
- reads and checks the JSON messages (bad messages are skipped, the program does not crash)
- keeps the latest data of every device
- prints a warning and publishes an alert when a limit is crossed
- reconnects by itself if the broker goes down
- shuts down cleanly on Ctrl+C

Libraries used:
- **libmosquitto**: MQTT client (connect, subscribe, publish)
- **cJSON**: reading the telemetry JSON and building the alert JSON

## Dependencies

Linux (tested on Ubuntu 24.04 in WSL).

Install the compiler, the Mosquitto broker, the MQTT command-line tools and the two libraries:

```bash
sudo apt update
sudo apt install build-essential mosquitto mosquitto-clients libmosquitto-dev libcjson-dev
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
make clean    # removes the build files
```

The code is compiled with `-Wall -Wextra -Werror`.

## Usage

```
./iot_monitor [-H HOST] [-P PORT] [-o FILE] [-h]

  -H HOST   MQTT broker hostname or IP address (default: localhost)
  -P PORT   MQTT broker port, 1-65535 (default: 1883)
  -o FILE   Also write received messages and alerts to FILE
  -h        Show this help and exit
```

Examples:

```bash
./iot_monitor                                         # local broker, console only
./iot_monitor -o monitor.log                          # also write to monitor.log
./iot_monitor -H 192.168.1.100 -P 1883 -o monitor.log # broker on another machine
```

The log file is opened in append mode, so old logs are not deleted.

Stop the program with **Ctrl+C**.

## MQTT topics and message format

| Direction | Topic                            |
|-----------|----------------------------------|
| In        | `iot/devices/+/telemetry`        |
| Out       | `iot/devices/<device_id>/alert`  |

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
  device_id empty or longer than 63 characters

Output for one message:

```
[10:00:01] Device: sensor_01
Temperature: 24.5 C
Humidity:    56.2 %
Battery:     85 %
```

The time is the message `timestamp`, shown in the computer's local time zone.

### Alerts (out)

| Alert              | When              |
|--------------------|-------------------|
| `HIGH_TEMPERATURE` | temperature > 30  |
| `HIGH_HUMIDITY`    | humidity > 80     |
| `LOW_BATTERY`      | battery < 20      |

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
Subscribed to iot/devices/+/telemetry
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

## Testing

Tested on 2026-11-29, Ubuntu 24.04 (WSL), Mosquitto 2.0.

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
| 10 | Ctrl+C                                | press Ctrl+C                                              | ✅ "Shutting Down...", exit code 0 |

### Test 7: alerts seen with mosquitto_sub

```
iot/devices/sensor_03/alert {"device_id":"sensor_03","alert":"HIGH_TEMPERATURE","value":37.64,"timestamp":1795980943}
iot/devices/sensor_03/alert {"device_id":"sensor_03","alert":"LOW_BATTERY","value":18,"timestamp":1795980943}
iot/devices/test_dev/alert {"device_id":"test_dev","alert":"HIGH_HUMIDITY","value":91.2,"timestamp":1794301205}
```

### Test 8: messages that were sent and what the program printed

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

### Test 9: broker stopped and started again

```
Connecting to localhost:1999
Connected to broker
Subscribed to iot/devices/+/telemetry
Connection lost: The connection was lost. Reconnecting...
Connected to broker
Subscribed to iot/devices/+/telemetry
[09:01:40] Device: sensor_09
...
```

The monitor tries again after 1 s, 2 s, 4 s, 8 s, and then every 10 s.
(This test used a separate broker on port 1999 so it could be stopped without sudo:
`mosquitto -p 1999` and `./iot_monitor -P 1999`.)

### Test 10: memory

The tests were also run with a build that uses AddressSanitizer
(`-fsanitize=address,undefined`). After Ctrl+C it reported no memory errors and no leaks.

## Design decisions

The task says messages must have "valid values" but does not say what valid means.
These are the choices I made and why.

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
- **Limits are strict.** Exactly 30 °C, 80 % or 20 % does not give an alert.
- **Alerts are sent once per crossing**, not on every message, so a device that stays hot
  does not flood the alert topic.
- **Invalid messages are only printed to the console (stderr)**, not written to the `-o` log file.
  The log file only has valid readings and alerts.
- **The log file is appended**, never overwritten, so old data is not lost.
- **If the log file can't be opened, the program exits** instead of running without a log,
  because the user asked for one.
- **If the broker is down at start, the program exits** with an error instead of waiting.
  When the connection is lost later, it reconnects by itself.

## Known limitations

- Alert limits are fixed (30 / 80 / 20) and cannot be changed yet.
- QoS 0 is used, and messages sent while the monitor is disconnected are lost.
- If the broker is not running when the monitor starts, it exits with an error.
  It only reconnects when the connection is lost later.
- If a value goes up and down around a limit (30.1, 29.9, 30.1 ...), an alert is sent on every crossing.
- device_id can be at most 63 characters.
- Devices are found by going through the list one by one, so it gets slower with a very large number of devices.
- Times are shown as HH:MM:SS without the date, in the log file too.
