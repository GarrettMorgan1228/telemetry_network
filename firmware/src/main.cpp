//
// Created by Garrett on 12/2/2026.
//
// Minimized to entry point only. Each module lives in its own header/source pair.
//

#include <Arduino.h>
#include "config.h"
#include "system_info.h"
#include "sensors.h"
#include "state_machine.h"

void setup() {
  Serial.begin(telemetry::SERIAL_BAUD); // serial bitrate and startup delay in config.h
  delay(telemetry::SERIAL_STARTUP_DELAY_MS); // native USB serial needs time to connect

  telemetry::systemInfo::init(); // read/increment/writeback boot count and log reset reason
  telemetry::sensors::begin(); // activate DHT11 sensor
  telemetry::stateMachine::begin(); // transition BOOT -> CONNECTING, enter main loop
}

void loop() {
  telemetry::stateMachine::run(); // state machine handles itself indefinitely
}
