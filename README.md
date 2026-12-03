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

- **Firmware:** Samples sensors, timestamps readings, and sends them as JSON.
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

## Third-party code

- [cpp-httplib](https://github.com/yhirose/cpp-httplib) (MIT)
- [nlohmann/json](https://github.com/nlohmann/json) (MIT)
- [SQLite](https://sqlite.org) (public domain)
