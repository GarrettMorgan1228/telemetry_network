#include "connectivity.h"

#include <Arduino.h>
#include <WiFi.h>
#include "secrets.h"

namespace telemetry {
  namespace connectivity {

    void beginConnect() {
      WiFi.disconnect(); // drop any half-finished attempt so a retry starts clean
      WiFi.mode(WIFI_MODE_STA); // station mode: join an existing network
      WiFi.begin(WIFI_SSID, WIFI_PASS); // credentials come from git-ignored secrets.h
      Serial.println("[NET] Connecting to Wi-Fi...");
    }

    bool isConnected() {
      return WiFi.status() == WL_CONNECTED;
    }

    void logStatus() {
      Serial.printf("[NET] Connected, IP: %s", WiFi.localIP().toString().c_str());
      Serial.printf(", RSSI: %d dBm\n", rssi());
    }

    int8_t rssi() {
      return WiFi.RSSI(); // closer to 0 is stronger, below about -80 dBm is unreliable
    }

  }
}
