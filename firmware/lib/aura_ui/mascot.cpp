#include "mascot.h"

#include <initializer_list>

#include "icons.h"

namespace {

constexpr uint8_t kPresenceOccupied = 1;
constexpr uint8_t kPresenceLeaving = 2;
constexpr uint8_t kPresenceEmpty = 3;
constexpr uint8_t kAcPowerOn = 2;

constexpr int kFaceRadius = 13;

// The face grows by 1 pixel and shrinks again; more slowly while asleep.
constexpr uint8_t kBreath[6] = {0, 0, 1, 1, 1, 0};
constexpr uint8_t kSleepBreath[6] = {0, 0, 0, 1, 1, 1};

// Rings: two of them, each moving from radius 16 to 27.
constexpr uint32_t kRingSteps = 12;

// Snowflakes: the column relative to the face, and pixels per 2 frames.
struct Flake {
  int8_t dx;
  uint8_t speed;
};
constexpr Flake kFlakes[4] = {{-23, 3}, {-15, 6}, {16, 3}, {22, 6}};
constexpr uint32_t kFlakeFall = 60;  // rows 2 to 61: the 5 x 5 flake stays on the screen
constexpr int8_t kSway[6] = {0, 1, 1, 0, -1, -1};

void addSnow(ScreenLayout &layout, uint32_t n) {
  for (uint32_t k = 0; k < 4; k++) {
    const int y = 2 + static_cast<int>((n * kFlakes[k].speed / 2 + k * 17) % kFlakeFall);
    const int dx = kFlakes[k].dx + kSway[(n + k * 3) / 4 % 6];
    const int dy = y - kMascotY;
    if (dx * dx + dy * dy <= 18 * 18) continue;  // behind the face
    addBitmap(layout, kMascotX + dx - 2, y - 2, kIconFlakeWidth, kIconFlakeHeight, kIconFlake);
  }
}

void addRings(ScreenLayout &layout, uint32_t n) {
  for (uint32_t k = 0; k < 2; k++) {
    const int radius = 16 + static_cast<int>((n + k * 6) % kRingSteps);
    // The farther out, the fewer dots: the ring fades.
    const uint8_t step = radius < 20 ? 6 : (radius < 24 ? 9 : 15);
    addShape(layout, DrawKind::DotRing, kMascotX, kMascotY, radius, 0, true, step);
  }
}

void addSleep(ScreenLayout &layout, uint32_t n) {
  for (const int side : {-6, 6}) {
    addBitmap(layout, kMascotX + side - 3, kMascotY, kIconSleepEyeWidth, kIconSleepEyeHeight,
              kIconSleepEye, false);
  }
  for (uint32_t k = 0; k < 3; k++) {
    const int p = static_cast<int>((n + k * 6) % 18);
    if (p >= 17) continue;
    const int x = kMascotX + 13 + p * 6 / 10;
    const int y = kMascotY - 10 - p;
    const int size = p < 8 ? 2 : 4;
    addShape(layout, DrawKind::Line, x, y, x + size, y);
    addShape(layout, DrawKind::Line, x + size, y, x, y + size);
    addShape(layout, DrawKind::Line, x, y + size, x + size, y + size);
  }
}

void addEyes(ScreenLayout &layout, uint32_t n, bool mouth) {
  const uint32_t m = n % 30;
  int look = 0;
  if (m >= 10 && m < 16) look = -3;
  if (m >= 18 && m < 24) look = 3;
  const bool blink = m == 8 || m == 17 || m == 26;
  for (const int side : {-5, 5}) {
    const int x = kMascotX + side + look;
    if (blink) {
      addShape(layout, DrawKind::Line, x - 2, kMascotY, x + 2, kMascotY, false);
    } else {
      addShape(layout, DrawKind::FillRoundRect, x - 2, kMascotY - 5, 5, 9, false, 2);
      addShape(layout, DrawKind::FillRect, x + 1, kMascotY - 3, 1, 1, true);
    }
  }
  if (mouth) {
    addShape(layout, DrawKind::Line, kMascotX - 2 + look, kMascotY + 7, kMascotX + 2 + look,
             kMascotY + 7, false);
  }
}

}  // namespace

MascotState mascotState(uint8_t presenceState, bool radarStale, uint8_t acPower) {
  MascotState state = {};
  state.asleep = presenceState == kPresenceEmpty && !radarStale;
  state.snow = acPower == kAcPowerOn;
  state.rings = !state.snow &&
                (presenceState == kPresenceOccupied || presenceState == kPresenceLeaving);
  return state;
}

void addMascot(ScreenLayout &layout, uint32_t frame, const MascotState &state) {
  const uint32_t n = frame % kMascotCycleFrames;
  if (state.rings) addRings(layout, n);
  if (state.snow) addSnow(layout, n);
  const int breath = state.asleep ? kSleepBreath[n / 3 % 6] : kBreath[n / 2 % 6];
  addShape(layout, DrawKind::FillCircle, kMascotX, kMascotY, 0, 0, true,
           static_cast<uint8_t>(kFaceRadius + breath));
  if (state.asleep) {
    addSleep(layout, n);
  } else {
    addEyes(layout, n, state.snow);
  }
}
