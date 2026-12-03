#pragma once
// Sensor hardware: initialization and validated reads.

namespace telemetry {
  namespace sensors {

    void begin(); // initialize sensor hardware
    bool read(float& tempC, float& humidity); // false if the sensor returned no data

  }
}
