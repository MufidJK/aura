// The animated face on the Home screen. Plain C++ with no Arduino or library headers, so
// it can be unit-tested on a computer. It is a pure function of a frame number and two
// facts about the room, with integers and small tables only.
//
// - Room empty: asleep (closed eyes, floating "z"). Never while presence is unknown or
//   the radar is stale: the screen must not claim that the room is empty (PRD SR-02).
// - AC known ON: snowflakes fall, awake or asleep.
// - AC not known ON and someone there (occupied or leaving): dotted radar rings.

#pragma once

#include <stdint.h>

#include "screen_layout.h"

// About 6 frames per second.
constexpr uint32_t kMascotFrameMs = 167;
// Every part of the animation repeats after a whole number of times in this many frames,
// so frame n + kMascotCycleFrames looks like frame n: the application counts modulo it.
constexpr uint32_t kMascotCycleFrames = 360;

// The centre of the face.
constexpr int kMascotX = 28;
constexpr int kMascotY = 31;

struct MascotState {
  bool asleep;
  bool snow;
  bool rings;
};

// presenceState and acPower are the numbers of PresenceState and AcPowerState.
MascotState mascotState(uint8_t presenceState, bool radarStale, uint8_t acPower);

void addMascot(ScreenLayout &layout, uint32_t frame, const MascotState &state);
