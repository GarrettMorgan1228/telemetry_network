#pragma once
// Tunable settings for the station firmware. Header-only: constants only.

#include <Arduino.h>

namespace telemetry {

  // Identity
  constexpr const char* DEVICE_ID = "fresno_telemetry_prototype"; // unique device name
  constexpr const char* FIRMWARE_VERSION = "1.1.0"; // bump on each release, report in telemetry

  // Serial
  constexpr unsigned long SERIAL_BAUD = 115200; // must match monitor_speed in platformio.ini
  constexpr unsigned long SERIAL_STARTUP_DELAY_MS = 5000; // native USB serial needs time to connect

  // Pins
  constexpr uint8_t DHT_PIN = D2; // update if you change pin layout to microcontroller

  // Fault handling
  constexpr bool FAULT_AUTO_REBOOT_ENABLED = false; // set true before deploying
  constexpr unsigned long FAULT_REBOOT_DELAY_MS = 10000; // time between fault log and reboot

  // Network
  constexpr unsigned long WIFI_CONNECT_TIMEOUT_MS = 20000; // give up on one attempt after this

  // Time
  constexpr const char* NTP_SERVER_PRIMARY = "pool.ntp.org";
  constexpr const char* NTP_SERVER_BACKUP = "time.nist.gov";
  constexpr unsigned long TIME_SYNC_TIMEOUT_MS = 30000; // give up on NTP after this
  constexpr uint32_t MIN_VALID_EPOCH = 1735689600; // 2025-01-01 UTC; earlier means "never synced"

  // Sensors
  constexpr unsigned long READ_INTERVAL_MS = 30000; // DHT11 needs at least 1 s between reads
  constexpr uint8_t MAX_CONSECUTIVE_SENSOR_FAILURES = 3; // fault after this many failed reads in a row

  // Uplink
  constexpr unsigned long UPLINK_TIMEOUT_MS = 5000; // max time one POST can block
  constexpr unsigned long SEND_RETRY_BACKOFF_MS = 10000; // wait after a network error
  constexpr unsigned long RECONNECT_INTERVAL_MS = 60000; // OFFLINE Wi-Fi retry period
  constexpr const char* API_READINGS_PATH = "/readings"; // appended to API_BASE_URL from secrets.h
  constexpr const char* API_HEALTH_PATH = "/health";

  // Housekeeping
  constexpr unsigned long HEALTH_INTERVAL_MS = 300000; // 5 min between health reports

}
