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

- **Firmware:** Samples sensors, timestamps readings, and sends them as JSON. Being rebuilt as modules; see [Firmware](#firmware).
- **API:** Validates incoming readings and is the only component that talks to the database.
- **Database:** One `readings` table of time-series data.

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

Example payload:

```json
{
  "device_id": "fresno-01",
  "timestamp": 1796195675,
  "temp_c": 26.7,
  "humidity": 42
}
```

Timestamps are Unix time in UTC. Temperatures are stored in Celsius and converted only for display.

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

**Current state:** modular structure with boot housekeeping, a state machine, and real Wi-Fi connection, NTP time sync, scheduled sensor sampling, and an onboard telemetry queue. API reporting is not wired in yet.

| Module          | Responsibility                                                          |
| --------------- | ----------------------------------------------------------------------- |
| `config.h`      | Device ID, firmware version, pins, timing and fault settings            |
| `system_info`   | Boot count (persisted in NVS flash), reset reason, overflow-safe uptime |
| `sensors`       | DHT11 initialization and validated reads                                |
| `telemetry_queue` (`lib/`) | 24 h ring buffer of readings awaiting upload; when full, overwrites the oldest and counts it as dropped. Includes `reading.h`, one timestamped sample with a sequence number for gap detection. Pure C++, unit-tested on PC |
| `connectivity`  | Non-blocking Wi-Fi connect, link status, signal strength (RSSI)         |
| `timekeeping`   | NTP sync in UTC, clock validity check, Unix timestamps                  |
| `state_machine` | Station modes and fault handling                                        |

The state machine runs `BOOT -> CONNECTING -> SYNCING_TIME -> NOMINAL <-> OFFLINE`, with `FAULT` reachable from any state. State changes are private to the module; other code can only read the state or raise a fault with a reason. `CONNECTING`, `SYNCING_TIME` and `NOMINAL` are implemented. CONNECTING retries every 20 s, or falls back to `OFFLINE` once the clock is valid. SYNCING_TIME faults with `TIME_SYNC_TIMEOUT` after 30 s. NOMINAL samples every 30 s, faults with `SENSOR_FAILURE` after 3 failed reads in a row, and moves to `OFFLINE` when Wi-Fi drops. `OFFLINE` is still a placeholder.

### Build and flash

Requires [PlatformIO Core](https://platformio.org). Libraries are listed in `platformio.ini` and download on the first build.

```
cd firmware
cp include/secrets.example.h include/secrets.h   # then fill in Wi-Fi and API URL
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
