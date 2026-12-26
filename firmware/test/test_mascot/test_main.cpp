// Unit tests of the mascot on the Home screen (lib/aura_ui/mascot.cpp). Run on the
// computer: pio test -e native

#include <stdint.h>

#include <unity.h>

#include "icons.h"
#include "mascot.h"

// Unity looks for these two by their C names.
extern "C" {
void setUp(void) {}
void tearDown(void) {}
}

namespace {

constexpr uint8_t kUnknown = 0;
constexpr uint8_t kOccupied = 1;
constexpr uint8_t kLeaving = 2;
constexpr uint8_t kEmpty = 3;
constexpr uint8_t kAcUnknown = 0;
constexpr uint8_t kAcOff = 1;
constexpr uint8_t kAcOn = 2;

ScreenLayout draw(uint32_t frame, const MascotState &state) {
  ScreenLayout layout = {};
  addMascot(layout, frame, state);
  TEST_ASSERT_EQUAL_UINT8(0, layout.dropped);
  for (size_t i = 0; i < layout.count; i++) {
    const ScreenBox box = itemBox(layout.items[i]);
    TEST_ASSERT_TRUE(box.left >= 0 && box.top >= 0);
    TEST_ASSERT_TRUE(box.right <= kScreenWidth && box.bottom <= kScreenHeight);
    // The right half belongs to the texts, which begin at column 58.
    TEST_ASSERT_TRUE(box.right <= 58);
  }
  return layout;
}

int countOf(const ScreenLayout &layout, DrawKind kind, const uint8_t *bitmap = nullptr) {
  int n = 0;
  for (size_t i = 0; i < layout.count; i++) {
    if (layout.items[i].kind == kind && (bitmap == nullptr || layout.items[i].bitmap == bitmap)) n++;
  }
  return n;
}

}  // namespace

void test_asleep_only_when_the_room_is_known_to_be_empty() {
  TEST_ASSERT_TRUE(mascotState(kEmpty, false, kAcOff).asleep);
  TEST_ASSERT_FALSE(mascotState(kEmpty, true, kAcOff).asleep);  // the radar is stale
  TEST_ASSERT_FALSE(mascotState(kUnknown, false, kAcOff).asleep);
  TEST_ASSERT_FALSE(mascotState(kOccupied, false, kAcOff).asleep);
  TEST_ASSERT_FALSE(mascotState(kLeaving, false, kAcOff).asleep);
  TEST_ASSERT_FALSE(mascotState(200, false, kAcOff).asleep);
}

void test_snow_only_when_the_ac_is_known_on() {
  for (uint8_t presence = 0; presence < 4; presence++) {
    TEST_ASSERT_TRUE(mascotState(presence, false, kAcOn).snow);
    TEST_ASSERT_FALSE(mascotState(presence, false, kAcOff).snow);
    TEST_ASSERT_FALSE(mascotState(presence, false, kAcUnknown).snow);
  }
}

void test_rings_only_without_the_ac_and_with_someone_there() {
  TEST_ASSERT_TRUE(mascotState(kOccupied, false, kAcOff).rings);
  TEST_ASSERT_TRUE(mascotState(kLeaving, false, kAcUnknown).rings);
  TEST_ASSERT_FALSE(mascotState(kOccupied, false, kAcOn).rings);
  TEST_ASSERT_FALSE(mascotState(kEmpty, false, kAcOff).rings);
  TEST_ASSERT_FALSE(mascotState(kUnknown, false, kAcOff).rings);
}

void test_every_frame_of_every_state_stays_on_the_screen() {
  for (uint8_t presence = 0; presence < 4; presence++) {
    for (uint8_t ac = 0; ac < 3; ac++) {
      for (uint32_t frame = 0; frame < kMascotCycleFrames; frame++) {
        draw(frame, mascotState(presence, false, ac));
      }
    }
  }
}

void test_the_animation_repeats_without_a_jump() {
  for (uint8_t presence = 0; presence < 4; presence++) {
    for (uint8_t ac = 0; ac < 3; ac++) {
      const MascotState state = mascotState(presence, false, ac);
      for (uint32_t frame = 0; frame < kMascotCycleFrames; frame += 7) {
        const ScreenLayout a = draw(frame, state);
        const ScreenLayout b = draw(frame + kMascotCycleFrames, state);
        TEST_ASSERT_TRUE(sameScreen(a, b));
      }
    }
  }
}

void test_the_face_is_solid_white_also_asleep() {
  const MascotState states[] = {mascotState(kEmpty, false, kAcOff),
                                mascotState(kOccupied, false, kAcOff)};
  for (const MascotState &state : states) {
    const ScreenLayout layout = draw(0, state);
    bool face = false;
    for (size_t i = 0; i < layout.count; i++) {
      const ScreenItem &item = layout.items[i];
      if (item.kind == DrawKind::FillCircle && item.white && item.param >= 13) face = true;
    }
    TEST_ASSERT_TRUE(face);
  }
}

void test_asleep_has_closed_eyes_and_z_letters() {
  const ScreenLayout layout = draw(0, mascotState(kEmpty, false, kAcOff));
  TEST_ASSERT_EQUAL_INT(2, countOf(layout, DrawKind::Bitmap, kIconSleepEye));
  TEST_ASSERT_TRUE(countOf(layout, DrawKind::Line) >= 6);  // at least two "z"
  TEST_ASSERT_EQUAL_INT(0, countOf(layout, DrawKind::DotRing));
}

void test_asleep_with_the_ac_on_has_snow() {
  const MascotState state = mascotState(kEmpty, false, kAcOn);
  int flakes = 0;
  for (uint32_t frame = 0; frame < 60; frame++) {
    flakes += countOf(draw(frame, state), DrawKind::Bitmap, kIconFlake);
  }
  TEST_ASSERT_TRUE(flakes > 0);
}

void test_awake_blinks_and_looks_to_both_sides() {
  const MascotState state = mascotState(kOccupied, false, kAcOff);
  TEST_ASSERT_EQUAL_INT(2, countOf(draw(0, state), DrawKind::FillRoundRect));
  TEST_ASSERT_EQUAL_INT(0, countOf(draw(8, state), DrawKind::FillRoundRect));
  TEST_ASSERT_FALSE(sameScreen(draw(0, state), draw(12, state)));
  TEST_ASSERT_FALSE(sameScreen(draw(12, state), draw(20, state)));
  TEST_ASSERT_EQUAL_INT(2, countOf(draw(0, state), DrawKind::DotRing));
}

void test_the_ring_dots_stay_on_the_circle() {
  for (int degrees = 0; degrees < 360; degrees += 3) {
    int x = 0;
    int y = 0;
    ringDot(100, 100, 27, degrees, x, y);
    const int d2 = (x - 100) * (x - 100) + (y - 100) * (y - 100);
    TEST_ASSERT_TRUE(d2 >= 26 * 26 && d2 <= 28 * 28);
  }
  int x = 0;
  int y = 0;
  ringDot(10, 10, 5, 90, x, y);
  TEST_ASSERT_EQUAL_INT(10, x);
  TEST_ASSERT_EQUAL_INT(15, y);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_asleep_only_when_the_room_is_known_to_be_empty);
  RUN_TEST(test_snow_only_when_the_ac_is_known_on);
  RUN_TEST(test_rings_only_without_the_ac_and_with_someone_there);
  RUN_TEST(test_every_frame_of_every_state_stays_on_the_screen);
  RUN_TEST(test_the_animation_repeats_without_a_jump);
  RUN_TEST(test_the_face_is_solid_white_also_asleep);
  RUN_TEST(test_asleep_has_closed_eyes_and_z_letters);
  RUN_TEST(test_asleep_with_the_ac_on_has_snow);
  RUN_TEST(test_awake_blinks_and_looks_to_both_sides);
  RUN_TEST(test_the_ring_dots_stay_on_the_circle);
  return UNITY_END();
}
