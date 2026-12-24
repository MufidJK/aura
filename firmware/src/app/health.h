// Loop health for the "all blocks together" test (wiring guide block 7, part D):
// how long one pass of loop() took, which steps of it took the time, and how
// many passes were slow. Plain C++ with no Arduino headers: the application
// measures the times and passes them in.
//
// The minimum free heap since boot is not tracked here: the ESP-IDF heap keeps
// it (ESP.getMinFreeHeap()).

#pragma once

#include <stddef.h>
#include <stdint.h>

// The parts of loop() that are timed, in the order they run.
enum class Step : uint8_t {
  Radar,
  Ir,          // IR receive, learn and save, the automation, and any send from them
  Buttons,
  Commands,    // serial commands
  RoomSensor,
  Light,
  Probe,
  Clock,
  Net,         // WiFi, NTP, and MQTT work of loop(): moves messages and flags only
  Display,
  StatusLine,  // the 10 s serial line
  Count,
};

constexpr size_t kStepCount = static_cast<size_t>(Step::Count);

// Short text for a warning line, such as "display redraw".
const char *stepName(Step step);

class Health {
 public:
  // Call at the start of every loop() pass.
  void beginLoop();

  // Adds the time one step took in this pass. A step may be added more than once.
  void addStep(Step step, uint32_t durationUs);

  // Call at the end of the pass with its total time. Returns true if the pass
  // took more than warnAboveUs.
  bool endLoop(uint32_t durationUs, uint32_t warnAboveUs);

  uint32_t loopCount() const { return loopCount_; }
  uint32_t slowLoopCount() const { return slowLoopCount_; }
  uint32_t lastLoopUs() const { return lastLoopUs_; }

  // The longest pass since boot, and the step that took most of it (Count if no
  // step took 1 ms or more).
  uint32_t longestLoopUs() const { return longestLoopUs_; }
  Step longestLoopMainStep() const { return longestLoopMainStep_; }

  // The longest pass since the last call (or boot), for the 10 s status line.
  uint32_t takeLongestSinceLastTakeUs();

  // Describes the steps of the last pass that took 1 ms or more, such as
  // "display redraw 98.4 ms, room sensor 6.1 ms". Says so if there were none.
  // Always terminated; cut short if the buffer is too small.
  void describeLastLoop(char *out, size_t size) const;

 private:
  Step mainStepOfLastLoop() const;

  uint32_t stepUs_[kStepCount] = {};
  uint32_t loopCount_ = 0;
  uint32_t slowLoopCount_ = 0;
  uint32_t lastLoopUs_ = 0;
  uint32_t longestLoopUs_ = 0;
  Step longestLoopMainStep_ = Step::Count;
  uint32_t longestSinceTakeUs_ = 0;
};
