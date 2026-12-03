#pragma once
// Station mode state machine. Other modules can read the state and raise
// faults, but only the state machine itself can change states.

#include <stdint.h>

namespace telemetry {
  namespace stateMachine {

    enum class State : uint8_t { BOOT, CONNECTING, SYNCING_TIME, NOMINAL, OFFLINE, FAULT };
    enum class FaultReason : uint8_t { NONE, INVALID_STATE, TIME_SYNC_TIMEOUT, SENSOR_FAILURE, TEST };

    void begin(); // leave BOOT, call once at the end of setup()
    void run(); // call every loop()
    void enterFault(FaultReason reason); // don't enter fault state without a reason

    State currentState();
    FaultReason lastFaultReason();

    const char* stateToString(State state);
    const char* faultReasonToString(FaultReason reason);

  }
}
