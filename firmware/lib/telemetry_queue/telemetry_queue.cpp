#include "telemetry_queue.h"

namespace telemetry {
  namespace telemetryQueue {

    namespace {
      Reading buffer[CAPACITY];
      uint16_t head = 0;    // index where the next push goes
      uint16_t tail = 0;    // index of the oldest reading
      uint16_t count = 0;   // readings currently stored
      uint32_t dropped = 0; // readings lost to overflow since clear()

      uint16_t next(uint16_t index) {
        return (index + 1 == CAPACITY) ? 0 : index + 1; // last valid index is CAPACITY - 1
      }
    }

    void clear() {
      head = 0;
      tail = 0;
      count = 0;
      dropped = 0;
    }

    void push(const Reading& r) {
      buffer[head] = r;
      head = next(head);

      if (count == CAPACITY) {
        tail = next(tail); // the write overwrote the oldest reading, so skip past it
        ++dropped;
      } else {
        ++count;
      }
    }

    bool peek(Reading& out) {
      if (isEmpty()) {
        return false;
      }
      out = buffer[tail];
      return true;
    }

    bool pop() {
      if (isEmpty()) {
        return false;
      }
      tail = next(tail); // only called after a successful send
      --count;
      return true;
    }

    uint16_t size() { return count; }
    bool isEmpty() { return count == 0; }
    bool isFull() { return count == CAPACITY; }
    uint32_t droppedCount() { return dropped; }

  }
}
