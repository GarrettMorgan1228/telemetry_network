#include "sensors.h"

#include <DHT.h>
#include "config.h"

namespace telemetry {
  namespace sensors {

    // Private to this file
    namespace {
      DHT dht(DHT_PIN, DHT11);
    }

    void begin() {
      dht.begin();
    }

  }
}
