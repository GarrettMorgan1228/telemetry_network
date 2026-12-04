#include "state_machine.h"

#include <Arduino.h>
#include "config.h"
#include "system_info.h"
#include "connectivity.h"
#include "timekeeping.h"
#include "sensors.h"
#include "reading.h"
#include "telemetry_queue.h"
#include "uplink.h"

namespace telemetry {
  namespace stateMachine {

    // Private to this file: only the code below can change state
    namespace {
      State activeState = State::BOOT; // init to BOOT state
      FaultReason faultReason = FaultReason::NONE; // active fault = NONE if no fault
      unsigned long stateEnteredAt = 0; // millis() when the current state began, for timeouts
      bool justEntered = false; // true on the first pass through a new state

      uint32_t sampleSeq = 0; // last sequence number used
      unsigned long lastSampleAt = 0; // millis() of the last sample attempt
      uint8_t consecutiveSensorFailures = 0;

      bool samplingStarted = false; // first sample happens once, on the first NOMINAL or OFFLINE entry
      unsigned long lastSendFailureAt = 0; // millis() of the last network error, for backoff
      bool sendBackoffActive = false; // true while waiting out SEND_RETRY_BACKOFF_MS
      uint32_t rejectedCount = 0; // poison readings dropped (housekeeping later)
      unsigned long lastReconnectAt = 0; // millis() of the last OFFLINE reconnect attempt

      void changeState(State next) { // this function must be called within this file to change state
        Serial.printf("[STATE] %s -> %s\n", stateToString(activeState), stateToString(next));
        activeState = next; // update the current state
        stateEnteredAt = millis(); // record the current runtime in ms when state was entered
        justEntered = true; // set justEntered true so we run the first pass code in next state
      }

      unsigned long timeInStateMs() {
        return millis() - stateEnteredAt;
      }

      void takeSample() {
        Reading reading;

        if (!sensors::read(reading.tempC, reading.humidity)) {
          ++consecutiveSensorFailures;
          Serial.printf("[DATA] Sensor read failed (%u/%u)\n", consecutiveSensorFailures, MAX_CONSECUTIVE_SENSOR_FAILURES);
          if (consecutiveSensorFailures >= MAX_CONSECUTIVE_SENSOR_FAILURES) {
            enterFault(FaultReason::SENSOR_FAILURE); // one bad read is noise, several in a row is a fault
          }
          return;
        }

        consecutiveSensorFailures = 0; // a good read clears the failure streak
        reading.seq = ++sampleSeq; // first reading is #1; 0 means "none yet"
        reading.timestamp = timekeeping::nowEpoch(); // stamped when sampled, not when sent

        telemetryQueue::push(reading); // held until the API confirms it

        Serial.printf("[DATA] #%lu  t=%lu  %.1f C  %.0f %%  (queued: %u)\n",
                      static_cast<unsigned long>(reading.seq),
                      static_cast<unsigned long>(reading.timestamp),
                      reading.tempC, reading.humidity,
                      static_cast<unsigned>(telemetryQueue::size()));
      }

      // Takes the first sample of the session. Called on NOMINAL and OFFLINE entry, so
      // whichever comes first after boot starts the schedule (no catch-up burst from 0).
      void startSamplingIfNeeded() {
        if (samplingStarted) { return; }
        samplingStarted = true;
        lastSampleAt = millis();
        takeSample();
      }

      void sampleIfDue() {
        if (millis() - lastSampleAt >= READ_INTERVAL_MS) {
          lastSampleAt += READ_INTERVAL_MS; // advance by the interval so samples don't drift
          takeSample();
        }
      }

      void sendNext() {
        Reading reading;
        if (!telemetryQueue::peek(reading)) {
          return; // nothing waiting
        }

        uplink::SendResult result = uplink::send(reading);
        switch (result) {
          case uplink::SendResult::OK:
            telemetryQueue::pop(); // only remove a reading once the API confirms it
            sendBackoffActive = false;
            Serial.printf("[UPLINK] #%lu sent (queued: %u)\n",
                          static_cast<unsigned long>(reading.seq),
                          static_cast<unsigned>(telemetryQueue::size()));
            break;
          case uplink::SendResult::REJECTED:
            telemetryQueue::pop(); // poison message: retrying would block the whole queue
            ++rejectedCount;
            Serial.printf("[UPLINK] #%lu dropped as %s (total rejected: %lu)\n",
                          static_cast<unsigned long>(reading.seq),
                          uplink::sendResultToString(result),
                          static_cast<unsigned long>(rejectedCount));
            break;
          case uplink::SendResult::NETWORK_ERROR:
            sendBackoffActive = true; // keep it queued and wait before retrying
            lastSendFailureAt = millis();
            Serial.printf("[UPLINK] #%lu kept, retrying in %lu s (queued: %u)\n",
                          static_cast<unsigned long>(reading.seq),
                          SEND_RETRY_BACKOFF_MS / 1000UL,
                          static_cast<unsigned>(telemetryQueue::size()));
            break;
        }
      }

      // ===== STATE HANDLERS =====
      void handleConnecting() {
        if (justEntered) {
          justEntered = false;
          connectivity::beginConnect(); // start one non-blocking attempt per entry
        }

        if (connectivity::isConnected()) {
          connectivity::logStatus(); // record IP and signal strength for this session
          changeState(timekeeping::isTimeValid() ? State::NOMINAL : State::SYNCING_TIME); // skip NTP if clock already set
        } else if (timeInStateMs() >= WIFI_CONNECT_TIMEOUT_MS) {
          if (timekeeping::isTimeValid()) {
            Serial.println("[NET] Timed out connecting to Wi-Fi. Continuing offline...");
            changeState(State::OFFLINE); // clock is set, so readings can still be timestamped
          } else {
            Serial.println("[NET] Timed out connecting to Wi-Fi. Re-trying...");
            changeState(State::CONNECTING); // no valid time yet, keep trying to reach NTP
          }
        }
      }

      void handleSyncingTime() {
        if (justEntered) {
          justEntered = false;
          timekeeping::beginSync(); // non-blocking, SNTP runs in the background
        }

        if (timekeeping::isTimeValid()) {
          timekeeping::logTime(); // confirm the synced UTC time in the log
          changeState(State::NOMINAL);
        } else if (timeInStateMs() >= TIME_SYNC_TIMEOUT_MS) {
          enterFault(FaultReason::TIME_SYNC_TIMEOUT);
        }
      }

      void handleNominal() {
        if (justEntered) {
          justEntered = false;
          startSamplingIfNeeded();
          if (activeState != State::NOMINAL) { return; } // first sample may have faulted
          sendBackoffActive = false; // fresh link, try sending right away
        }

        if (!connectivity::isConnected()) {
          Serial.println("[NET] Wi-Fi connection lost");
          changeState(State::OFFLINE);
          return;
        }

        sampleIfDue();
        if (activeState != State::NOMINAL) { return; } // takeSample() may have faulted

        if (sendBackoffActive && millis() - lastSendFailureAt >= SEND_RETRY_BACKOFF_MS) {
          sendBackoffActive = false; // backoff over, try the oldest reading again
        }
        if (!sendBackoffActive && !telemetryQueue::isEmpty()) {
          sendNext(); // one reading per loop pass, so sampling stays on schedule during a drain
        }
      }

      void handleOffline() {
        if (justEntered) {
          justEntered = false;
          Serial.printf("[NET] Offline, buffering readings (queued: %u)\n",
                        static_cast<unsigned>(telemetryQueue::size()));
          startSamplingIfNeeded(); // covers booting straight into OFFLINE
          if (activeState != State::OFFLINE) { return; }
          connectivity::beginConnect(); // first reconnect attempt, in the background
          lastReconnectAt = millis();
        }

        sampleIfDue(); // keep the data flowing even without a link
        if (activeState != State::OFFLINE) { return; }

        if (connectivity::isConnected()) {
          connectivity::logStatus();
          changeState(State::NOMINAL); // the backlog drains from NOMINAL
          return;
        }

        if (millis() - lastReconnectAt >= RECONNECT_INTERVAL_MS) {
          lastReconnectAt = millis();
          connectivity::beginConnect(); // sampling continues while this attempt runs
        }
      }

      void handleFault() {
        if (justEntered) {
          justEntered = false;
          if (FAULT_AUTO_REBOOT_ENABLED) {
            Serial.printf("[ERROR] System fault -> Rebooting in %lu seconds.\n", FAULT_REBOOT_DELAY_MS / 1000UL);
          } else {
            Serial.println("[ERROR] System fault -> Auto-Reboot disabled.");
          }
          Serial.printf("[LOG] System uptime: %lu seconds\n",
                        static_cast<unsigned long>(systemInfo::uptimeSeconds()));
          Serial.printf("[LOG] Fault reported: %s\n", faultReasonToString(faultReason));
          Serial.flush();
        }

        if (FAULT_AUTO_REBOOT_ENABLED && timeInStateMs() >= FAULT_REBOOT_DELAY_MS) {
          Serial.flush();
          delay(100);
          ESP.restart();
        }
      }
    }

    // ===== PUBLIC API =====
    void begin() {
      changeState(State::CONNECTING); // called while exiting setup, BOOT -> CONNECTING
    }

    void run() {
      switch (activeState) { // switch enum for handlers
        case State::CONNECTING:   handleConnecting();  break;
        case State::SYNCING_TIME: handleSyncingTime(); break;
        case State::NOMINAL:      handleNominal();     break;
        case State::OFFLINE:      handleOffline();     break;
        case State::FAULT:        handleFault();       break;
        case State::BOOT: // begin() leaves BOOT, so run() should never see it
        default:                  enterFault(FaultReason::INVALID_STATE); break;
      }
    }

    void enterFault(FaultReason reason) {
      faultReason = reason;
      changeState(State::FAULT);
    }

    State currentState() {
      return activeState;
    }

    FaultReason lastFaultReason() {
      return faultReason;
    }

    const char* stateToString(State state) {
      switch (state) {
        case State::BOOT:         return "BOOT";
        case State::CONNECTING:   return "CONNECTING";
        case State::SYNCING_TIME: return "SYNCING_TIME";
        case State::NOMINAL:      return "NOMINAL";
        case State::OFFLINE:      return "OFFLINE";
        case State::FAULT:        return "FAULT";
        default:                  return "UNKNOWN";
      }
    }

    const char* faultReasonToString(FaultReason reason) {
      switch (reason) {
        case FaultReason::NONE:              return "NONE";
        case FaultReason::INVALID_STATE:     return "INVALID_STATE";
        case FaultReason::TIME_SYNC_TIMEOUT: return "TIME_SYNC_TIMEOUT";
        case FaultReason::SENSOR_FAILURE:    return "SENSOR_FAILURE";
        default:                             return "UNKNOWN";
      }
    }

  }
}
