#include "uplink.h"

#include <Arduino.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include "config.h"
#include "secrets.h"

namespace telemetry {
  namespace uplink {

    SendResult send(const Reading& reading) {
      JsonDocument doc;
      doc["device_id"] = DEVICE_ID; // field names must match the API's POST /readings schema
      doc["seq"] = reading.seq;
      doc["timestamp"] = reading.timestamp;
      doc["temp_c"] = reading.tempC;
      doc["humidity"] = reading.humidity;

      char body[192]; // fixed buffer: no String, no heap fragmentation
      if (measureJson(doc) >= sizeof(body)) { // >= leaves room for the null terminator
        Serial.println("[UPLINK] Payload too large for buffer, dropping reading");
        return SendResult::REJECTED; // a reading too big to send is a firmware bug, not a network problem
      }
      size_t length = serializeJson(doc, body, sizeof(body));

      HTTPClient http;
      http.setConnectTimeout(UPLINK_TIMEOUT_MS); // POST blocks the loop, so cap how long it can wait
      http.setTimeout(UPLINK_TIMEOUT_MS);
      if (!http.begin(API_URL)) {
        Serial.println("[UPLINK] Invalid API URL");
        return SendResult::NETWORK_ERROR;
      }
      http.addHeader("Content-Type", "application/json");
      int status = http.POST(reinterpret_cast<uint8_t*>(body), length);
      http.end();

      if (status == 201) {
        return SendResult::OK;
      }
      if (status >= 400 && status <= 499) {
        Serial.printf("[UPLINK] API rejected reading (HTTP %d)\n", status);
        return SendResult::REJECTED; // client error: the same bytes will never succeed
      }
      Serial.printf("[UPLINK] Send failed (status %d)\n", status); // negative = no connection, 5xx = server error
      return SendResult::NETWORK_ERROR;
    }

    const char* sendResultToString(SendResult result) {
      switch (result) {
        case SendResult::OK:            return "OK";
        case SendResult::NETWORK_ERROR: return "NETWORK_ERROR";
        case SendResult::REJECTED:      return "REJECTED";
        default:                        return "UNKNOWN";
      }
    }

  }
}
