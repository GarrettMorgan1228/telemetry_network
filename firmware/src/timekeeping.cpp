#include "timekeeping.h"

#include <Arduino.h>
#include <time.h>
#include "config.h"

namespace telemetry {
  namespace timekeeping {

    void beginSync() {
      configTime(0, 0, NTP_SERVER_PRIMARY, NTP_SERVER_BACKUP); // 0 offsets: keep the clock in UTC
      Serial.println("[TIME] Syncing with NTP...");
    }

    bool isTimeValid() {
      return time(nullptr) >= MIN_VALID_EPOCH; // an unset clock starts near 1970
    }

    uint32_t nowEpoch() {
      return static_cast<uint32_t>(time(nullptr));
    }

    void logTime() {
      time_t now = time(nullptr);
      struct tm utc;
      gmtime_r(&now, &utc); // thread-safe version of gmtime()

      char buffer[32];
      strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", &utc);

      Serial.printf("[TIME] Synced: %s UTC (epoch %lu)\n",
                    buffer, static_cast<unsigned long>(nowEpoch()));
    }

  }
}
