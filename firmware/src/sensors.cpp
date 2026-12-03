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

    bool read(float& tempC, float& humidity) {
      float t = dht.readTemperature();
      float h = dht.readHumidity(); // uses the same sample as the temperature read
      if (isnan(t) || isnan(h)) {
        return false; // NaN means no valid data; outputs are left untouched
      }
      tempC = t;
      humidity = h;
      return true;
    }

  }
}
