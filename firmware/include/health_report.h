#pragma once
// One housekeeping snapshot of the station's own health. Sent latest-wins:
// a failed report is skipped, never queued, because the next one replaces it.

#include <stdint.h>

namespace telemetry {

  struct HealthReport {
    uint32_t timestamp;       // Unix time, UTC, when the snapshot was taken
    uint32_t bootCount;
    uint8_t  resetReason;     // raw esp_reset_reason_t value
    uint32_t uptimeS;
    int8_t   rssi;            // dBm
    uint16_t queueDepth;      // readings waiting to be sent
    uint32_t droppedCount;    // readings lost to queue overflow
    uint32_t rejectedCount;   // readings dropped as poison messages
    uint32_t sensorFailures;  // failed reads this session, cumulative
    uint32_t freeHeap;        // bytes free now
    uint32_t minFreeHeap;     // lowest free heap since boot; a steady decline means a leak
  };

}
