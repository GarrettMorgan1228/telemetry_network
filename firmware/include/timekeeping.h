#pragma once
// Wall-clock time from NTP(Network Time Protocol). Non-blocking: start a sync, then poll.

#include <stdint.h>

namespace telemetry {
  namespace timekeeping {

    void beginSync();     // start NTP sync in the background
    bool isTimeValid();   // true once the clock is past MIN_VALID_EPOCH
    uint32_t nowEpoch();  // current Unix time, UTC
    void logTime();       // print current UTC time, human-readable

  }
}