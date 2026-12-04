#pragma once
// One sensor sample. Raw values only; formatting happens at display time.

#include <stdint.h>

namespace telemetry {

  struct Reading {
    uint32_t bootCount;  // boot session this reading belongs to
    uint32_t seq;        // increments on every successful sample; gaps mean lost data
    uint32_t timestamp;  // Unix time, UTC, stamped when sampled
    float tempC;
    float humidity;      // percent
  };

}
