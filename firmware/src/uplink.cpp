#include "uplink.h"

#include <Arduino.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include "config.h"
#include "secrets.h"

namespace telemetry {
  namespace uplink {

    namespace {
      constexpr size_t MAX_BODY_BYTES = 384; // fits the larger health payload with room to spare
      constexpr size_t MAX_URL_BYTES = 128;

      // Serializes doc and POSTs it to API_BASE_URL + path. Shared by every payload type
      // so the timeout and status classification live in exactly one place.
      SendResult post(const char* path, const JsonDocument& doc) {
        char body[MAX_BODY_BYTES]; // fixed buffer: no String, no heap fragmentation
        if (measureJson(doc) >= sizeof(body)) { // >= leaves room for the null terminator
          Serial.printf("[UPLINK] Payload too large for %s, dropping\n", path);
          return SendResult::REJECTED; // too big to send is a firmware bug, not a network problem
        }
        size_t length = serializeJson(doc, body, sizeof(body));

        char url[MAX_URL_BYTES];
        int urlLength = snprintf(url, sizeof(url), "%s%s", API_BASE_URL, path);
        if (urlLength < 0 || static_cast<size_t>(urlLength) >= sizeof(url)) {
          Serial.println("[UPLINK] API URL too long");
          return SendResult::NETWORK_ERROR;
        }

        HTTPClient http;
        http.setConnectTimeout(UPLINK_TIMEOUT_MS); // POST blocks the loop, so cap how long it can wait
        http.setTimeout(UPLINK_TIMEOUT_MS);
        if (!http.begin(url)) {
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
          Serial.printf("[UPLINK] API rejected %s (HTTP %d)\n", path, status);
          return SendResult::REJECTED; // client error: the same bytes will never succeed
        }
        Serial.printf("[UPLINK] %s send failed (status %d)\n", path, status); // negative = no connection, 5xx = server error
        return SendResult::NETWORK_ERROR;
      }
    }

    SendResult send(const Reading& reading) {
      JsonDocument doc;
      doc["device_id"] = DEVICE_ID; // field names must match the API's POST /readings schema
      doc["boot_count"] = reading.bootCount;
      doc["seq"] = reading.seq;
      doc["timestamp"] = reading.timestamp;
      doc["temp_c"] = reading.tempC;
      doc["humidity"] = reading.humidity;
      return post(API_READINGS_PATH, doc);
    }

    SendResult sendHealth(const HealthReport& report) {
      JsonDocument doc;
      doc["device_id"] = DEVICE_ID; // field names must match the API's POST /health schema
      doc["fw_version"] = FIRMWARE_VERSION;
      doc["timestamp"] = report.timestamp;
      doc["boot_count"] = report.bootCount;
      doc["reset_reason"] = report.resetReason;
      doc["uptime_s"] = report.uptimeS;
      doc["rssi"] = report.rssi;
      doc["queue_depth"] = report.queueDepth;
      doc["dropped"] = report.droppedCount;
      doc["rejected"] = report.rejectedCount;
      doc["sensor_failures"] = report.sensorFailures;
      doc["free_heap"] = report.freeHeap;
      doc["min_free_heap"] = report.minFreeHeap;
      return post(API_HEALTH_PATH, doc);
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
