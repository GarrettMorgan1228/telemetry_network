#pragma once
// Fixed-size FIFO of readings waiting to be sent. Pure C++, no Arduino
// dependencies, so it can be unit-tested on a PC. When full, the oldest
// reading is overwritten and counted as dropped.

#include <stdint.h>
#include "reading.h"

namespace telemetry {
  namespace telemetryQueue {

    constexpr uint16_t CAPACITY = 2880; // 24 h of readings at 30 s intervals

    void clear();                // empty the queue and reset the dropped count
    void push(const Reading& r); // add newest; overwrites oldest when full
    bool peek(Reading& out);     // copy oldest without removing it; false if empty
    bool pop();                  // remove oldest; false if empty
    uint16_t size();
    bool isEmpty();
    bool isFull();
    uint32_t droppedCount();     // readings lost to overflow since clear()

  }
}
