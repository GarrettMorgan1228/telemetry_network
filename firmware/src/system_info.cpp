#include "system_info.h"

#include <Arduino.h>
#include <Preferences.h>

#include "config.h"
#include "esp_timer.h"

namespace telemetry {
  namespace systemInfo {

    // Private to this file
    namespace {
      // NVS is an exclusive Espressif (ESP32) microcontroller key-value storage in flash memory
      constexpr const char* NVS_NAMESPACE = "telemetry"; // namespace (folder name, 15 character max)
      constexpr const char* NVS_KEY_BOOT_COUNT = "boot_count"; // key (variable name, 15 character max)

      uint32_t bootCountValue = 0; // intermediate holder for boot count
      esp_reset_reason_t resetReasonValue = ESP_RST_UNKNOWN; // init to unknown
    }

    void init() {
      Preferences preferences; // only needed during boot
      Serial.println(); // break a new line to distinguish reboots in serial monitor
      if (preferences.begin(NVS_NAMESPACE, false)) { // open NVS in read/write mode
        bootCountValue = preferences.getUInt(NVS_KEY_BOOT_COUNT, 0) + 1; // new count = stored value + 1
        preferences.putUInt(NVS_KEY_BOOT_COUNT, bootCountValue); // writeback new boot count to NVS
        preferences.end();
      } else {
        Serial.println("[WARN] NVS open failed, unknown boot count. Continuing anyway...");
        bootCountValue = 0; // TODO: flag unknown boot count in housekeeping telemetry
      }

      resetReasonValue = esp_reset_reason(); // update stored reset enum value then serial print it w/ boot count
      Serial.printf("[LOG] Reset reason: %s (%d)\n",
                    resetReasonToString(resetReasonValue), static_cast<int>(resetReasonValue));
      Serial.printf("[LOG] System boot count: %lu\n", static_cast<unsigned long>(bootCountValue));
      Serial.printf("[LOG] Device ID: %s\n", DEVICE_ID);
      Serial.printf("[LOG] Firmware version: %s\n", FIRMWARE_VERSION);
      Serial.flush();
    }

    uint32_t bootCount() { // public getter
      return bootCountValue;
    }

    esp_reset_reason_t resetReason() { // public getter
      return resetReasonValue;
    }

    uint32_t uptimeSeconds() { // public helper/getter
      constexpr uint64_t MICROSECONDS_PER_SECOND = 1000000ULL; // 1 microsecond = 1E-6 seconds
      return static_cast<uint32_t>(esp_timer_get_time() / MICROSECONDS_PER_SECOND); // uptime microseconds to seconds
    }

    const char* resetReasonToString(esp_reset_reason_t reason) {
      switch (reason) {
        case ESP_RST_POWERON:   return "POWERON"; // power applied, or reset button
        case ESP_RST_SW:        return "SOFTWARE"; // ESP.restart() was called
        case ESP_RST_PANIC:     return "PANIC"; // firmware crashed
        case ESP_RST_INT_WDT:
        case ESP_RST_TASK_WDT:
        case ESP_RST_WDT:       return "WATCHDOG"; // a watchdog timer reset the chip
        case ESP_RST_BROWNOUT:  return "BROWNOUT"; // supply voltage dipped too low
        case ESP_RST_DEEPSLEEP: return "DEEPSLEEP"; // woke from deep sleep
        default:                return "UNKNOWN";
      }
    }

  }
}
