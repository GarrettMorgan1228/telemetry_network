#pragma once
// Wi-Fi link management. Non-blocking: start an attempt, then poll.

#include <stdint.h>

namespace telemetry {
  namespace connectivity {

    void beginConnect(); // start a new connection attempt
    bool isConnected();
    void logStatus(); // print IP address and signal strength
    int8_t rssi(); // signal strength in dBm, for housekeeping later

  }
}
