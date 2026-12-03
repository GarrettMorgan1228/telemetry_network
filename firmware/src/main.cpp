//
// Created by Garrett on 12/2/2026.
//
// First goal is to make sure our hardware works and acquires
// the desired data we want to report to our API

#include <Arduino.h>
#include <DHT.h>

DHT dht(D2, DHT11);
constexpr unsigned long STARTUP_DELAY_MS = 5000; // wait a few seconds delay after initializing Serial port
uint32_t count = 0; // incremental counter of current reading #
constexpr unsigned long READ_INTERVAL_MS = 2000; // delay between dht11 readings, 1 second is minimum
unsigned long lastReadMS = 0; // stores time of previous read cycle
constexpr unsigned long LED_TOGGLE_MS = 250; // 1/4 second delay between toggling onboard led (2 flashes per sec)
bool ledON = false; // led state off/on
unsigned long lastToggleMS = 0; // holds time of last led toggle

void setup() {
    pinMode(LED_BUILTIN, OUTPUT); // define onboard led pin as output
    digitalWrite(LED_BUILTIN, LOW); // start led as off
    Serial.begin(115200); // serial bitrate or baud (bits/second)
    delay(STARTUP_DELAY_MS);  // native USB serial needs time to connect
    dht.begin(); // setup sensor pins
    Serial.println("DHT11 sensor reading test starting");
    lastReadMS = millis(); // start timers for sensor reading and led toggle
    lastToggleMS = millis(); // set to begin after boot function, no drifting
}

void loop() {
    if (millis() - lastReadMS >= READ_INTERVAL_MS) {
        ++count; // increment new count reading #
        float t = dht.readTemperature(); // temperature is output in Celsius decimal
        float h = dht.readHumidity(); // humidity is output as a whole percent decimal
        if (isnan(t) || isnan(h)) { // fail if either temp or humidity are not read correctly
            Serial.printf("[#%lu] Read failed - check system\n", static_cast<unsigned long>(count));
        } else {                    // output successful reading to the serial monitor
            Serial.printf("[#%lu] %.1f C  %.0f %%\n", static_cast<unsigned long>(count), t, h);
        }
        lastReadMS += READ_INTERVAL_MS; // increment timer by interval ms to negate reading time differential
    }
    if (millis() - lastToggleMS >= LED_TOGGLE_MS) {
        ledON = !ledON; // simple bool toggle for led state
        lastToggleMS += LED_TOGGLE_MS; // increment led toggle timer
        digitalWrite(LED_BUILTIN, ledON); // set led to on=true, off=false
    }
}
