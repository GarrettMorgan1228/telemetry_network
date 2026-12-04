#pragma once
// Sends one reading to the ground API over HTTP.

#include <stdint.h>
#include "reading.h"

namespace telemetry {
  namespace uplink {

    enum class SendResult : uint8_t {
      OK, // stored by the API (HTTP 201)
      NETWORK_ERROR, // no response, timeout, or 5xx: keep it and retry later
      REJECTED // 4xx: retrying the same reading will never work, delete it & log
    };

    SendResult send(const Reading& reading);
    const char* sendResultToString(SendResult result);

  }
}
