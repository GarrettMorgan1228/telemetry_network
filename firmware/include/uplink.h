#pragma once
// Sends data to the ground API over HTTP: science readings and housekeeping reports.

#include <stdint.h>
#include "reading.h"
#include "health_report.h"

namespace telemetry {
  namespace uplink {

    enum class SendResult : uint8_t {
      OK,            // stored by the API (HTTP 201)
      NETWORK_ERROR, // no response, timeout, or 5xx: keep it and retry later
      REJECTED       // 4xx: retrying the same data will never work, drop it and log
    };

    SendResult send(const Reading& reading);
    SendResult sendHealth(const HealthReport& report);
    const char* sendResultToString(SendResult result);

  }
}
