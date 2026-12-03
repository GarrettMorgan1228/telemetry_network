#pragma once
// Boot housekeeping: boot count, reset reason and uptime.

#include <stdint.h>
#include "esp_system.h"

namespace telemetry {
  namespace systemInfo {

    // Reads and increments the boot count in NVS and captures the reset reason.
    // Call once, after Serial is started.
    void init();

    uint32_t bootCount(); // 0 means unknown (NVS unavailable)
    esp_reset_reason_t resetReason(); // raw value, captured once at boot
    uint32_t uptimeSeconds(); // overflow-safe, from the 64-bit ESP timer

    const char* resetReasonToString(esp_reset_reason_t reason); // for display only

  }
}
