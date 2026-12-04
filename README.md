# Telemetry Network

Planned Outcome:
A distributed environmental telemetry network: ESP32 sensor stations sample
temperature and humidity and report to a ground-side API that stores the data
in SQLite. The firmware is structured like small spacecraft flight software,
with a mode-based finite state machine, housekeeping telemetry, and fault handling.

> **Status:** Early prototype. One indoor node on a breadboard, API running locally.

## Architecture

```
[ESP32 + DHT11] --HTTP POST (JSON)--> [C++ API] --SQL--> [SQLite]
                                          ^
[Dashboard (planned)] --HTTP GET (JSON)---+
```

- **Firmware:** Samples sensors, timestamps and numbers each reading, buffers it, and sends it as JSON. See [Firmware](#firmware).
- **API:** Validates incoming readings and is the only component that talks to the database.
- **Database:** A `readings` table of science data and a `health` table of station housekeeping.

## Repository layout

| Path        | Contents                                            |
| ----------- | --------------------------------------------------- |
| `api/`      | C++17 HTTP API (cpp-httplib, nlohmann/json, SQLite) |
| `firmware/` | Arduino Nano ESP32 station firmware                 |

## Hardware

- Arduino Nano ESP32
- DHT11 temperature/humidity module (signal on D2, powered from 3.3V)

## API

| Method | Route                   | Purpose                                                               |
| ------ | ----------------------- | --------------------------------------------------------------------- |
| `POST` | `/readings`             | Store one reading. Returns `201` on success, `400` on malformed JSON. |
| `GET`  | `/readings/{device_id}` | Return the 100 most recent readings for a device.                     |
| `POST` | `/health`               | Store one housekeeping report. Same status codes as `/readings`.      |
| `GET`  | `/health/{device_id}`   | Return the 50 most recent health reports for a device.                |

Example reading payload:

```json
{
  "device_id": "fresno_telemetry_prototype",
  "boot_count": 109,
  "seq": 42,
  "timestamp": 1796195675,
  "temp_c": 26.7,
  "humidity": 42
}
```

All fields are required. `seq` restarts at 1 each boot, so `(boot_count, seq)` uniquely identifies a reading, and a gap in `seq` within one `boot_count` means a reading was lost between station and database. Timestamps are Unix time in UTC, set when the reading is sampled. Temperatures are stored in Celsius and converted only for display.

Health reports carry `fw_version`, `timestamp`, `boot_count`, `reset_reason` (raw ESP32 reset code), `uptime_s`, `rssi`, `queue_depth`, `dropped` (queue overflow), `rejected` (poison readings), `sensor_failures`, `free_heap` and `min_free_heap`.

### Build and run

Requires CMake 3.20+ and a C++17 compiler. The libraries are vendored in `api/`.

```
cd api
cmake -B build
cmake --build build
./build/telemetry_api
```

The server listens on port 8000 on all interfaces so stations on the local network can reach it.

## Firmware

PlatformIO project for the Arduino Nano ESP32 (`firmware/`).

**Current state:** modular structure with boot housekeeping, a state machine, and real Wi-Fi connection, NTP time sync, scheduled sensor sampling, an onboard telemetry queue, store-and-forward upload to the API, and housekeeping telemetry.

| Module          | Responsibility                                                          |
| --------------- | ----------------------------------------------------------------------- |
| `config.h`      | Device ID, firmware version, pins, timing and fault settings            |
| `system_info`   | Boot count (persisted in NVS flash), reset reason, overflow-safe uptime |
| `sensors`       | DHT11 initialization and validated reads                                |
| `telemetry_queue` (`lib/`) | 24 h ring buffer of readings awaiting upload; when full, overwrites the oldest and counts it as dropped. Includes `reading.h`, one timestamped sample with a sequence number for gap detection. Pure C++, unit-tested on PC |
| `connectivity`  | Non-blocking Wi-Fi connect, link status, signal strength (RSSI)         |
| `timekeeping`   | NTP sync in UTC, clock validity check, Unix timestamps                  |
| `uplink`        | Serializes readings and health reports to JSON and POSTs them; classifies the result as OK, network error or rejected |
| `health_report.h` | One snapshot of station health: boot count, reset reason, uptime, RSSI, queue depth, drop/reject/sensor-failure counts, heap |
| `state_machine` | Station modes and fault handling                                        |

The state machine runs `BOOT -> CONNECTING -> SYNCING_TIME -> NOMINAL <-> OFFLINE`, with `FAULT` reachable from any state. State changes are private to the module; other code can only read the state or raise a fault with a reason. - **CONNECTING** (boot only): retries every 20 s, or falls back to `OFFLINE` once the clock is valid.
- **SYNCING_TIME:** faults with `TIME_SYNC_TIMEOUT` after 30 s.
- **NOMINAL:** samples every 30 s and sends the oldest queued reading each loop pass, so a backlog drains while sampling stays on schedule. Faults with `SENSOR_FAILURE` after 3 failed reads in a row and moves to `OFFLINE` when Wi-Fi drops.
- **OFFLINE:** keeps sampling into the queue and retries Wi-Fi every 60 s in the background, returning to `NOMINAL` when the link is back.

**Housekeeping policy:** a health report is sent on the first `NOMINAL` pass and every 5 min after. Health is latest-wins: a failed report is skipped, never queued, because the next one replaces it. Science readings are the opposite: every one is queued until the API confirms it.

**Store-and-forward policy:** a reading leaves the queue only after the API returns `201`. Network errors (no response, timeout, 5xx) keep it queued and retry after a 10 s backoff. A `4xx` rejection drops it and counts it, so one bad reading can never block the queue.

### Build and flash

Requires [PlatformIO Core](https://platformio.org). Libraries are listed in `platformio.ini` and download on the first build.

```
cd firmware
cp include/secrets.example.h include/secrets.h   # then fill in Wi-Fi and API_BASE_URL
pio run --target upload
pio device monitor
```

`secrets.h` is git-ignored and must never be committed.

### Unit tests

Pure-logic modules in `lib/` are tested on the host PC with Unity. Requires a host C++ compiler (`gcc`/`g++` on PATH).

```
cd firmware
pio test -e native
```

## Third-party code

- [cpp-httplib](https://github.com/yhirose/cpp-httplib) (MIT)
- [nlohmann/json](https://github.com/nlohmann/json) (MIT)
- [SQLite](https://sqlite.org) (public domain)
