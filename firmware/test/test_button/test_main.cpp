// Unit tests of Button: debounce, press, long press, release, and a button that
// is already pressed at boot (lib/aura_input/). Run on the computer:
// pio test -e native
//
// The tests call update() once per millisecond, like a fast loop(). A "press
// edge" is the first millisecond that the pin reads pressed; the debounce makes
// Pressed come 40 ms later, but the long press and the held time count from the
// edge. Times are unsigned, so the tests can also cross the millis() wrap.

#include <stdint.h>

#include <unity.h>

#include "button.h"

// Unity looks for these two by their C names.
extern "C" {
void setUp(void) {}
void tearDown(void) {}
}

namespace {

struct Seen {
  int pressed = 0;
  int longPress = 0;
  int released = 0;
  int stuckAtStart = 0;
  uint32_t pressedAt = 0;    // time of the first Pressed event
  uint32_t longPressAt = 0;  // time of the first LongPress event
  uint32_t releasedAt = 0;   // time of the first Released event
};

void note(Seen &seen, ButtonEvent event, uint32_t nowMs) {
  switch (event) {
    case ButtonEvent::None:
      break;
    case ButtonEvent::Pressed:
      if (seen.pressed++ == 0) seen.pressedAt = nowMs;
      break;
    case ButtonEvent::LongPress:
      if (seen.longPress++ == 0) seen.longPressAt = nowMs;
      break;
    case ButtonEvent::Released:
      if (seen.released++ == 0) seen.releasedAt = nowMs;
      break;
    case ButtonEvent::StuckAtStart:
      seen.stuckAtStart++;
      break;
  }
}

// Reads the pin as `pressed` at every millisecond from `from` up to, but not
// including, `to`. The counter may wrap in between.
Seen hold(Button &button, bool pressed, uint32_t from, uint32_t to) {
  Seen seen;
  for (uint32_t now = from; now != to; now++) {
    note(seen, button.update(pressed, now), now);
  }
  return seen;
}

// A button that reads released at boot, then waits until `startMs`.
void bootReleased(Button &button, uint32_t startMs) {
  TEST_ASSERT_TRUE(button.update(false, startMs - 100) == ButtonEvent::None);
  hold(button, false, startMs - 99, startMs);
}

}  // namespace

void test_clean_press_gives_one_pressed_and_one_released() {
  Button button;
  bootReleased(button, 100);

  const Seen down = hold(button, true, 100, 500);
  TEST_ASSERT_EQUAL_INT(1, down.pressed);
  TEST_ASSERT_EQUAL_INT(0, down.released);

  const Seen up = hold(button, false, 500, 700);
  TEST_ASSERT_EQUAL_INT(1, up.released);
  TEST_ASSERT_EQUAL_INT(0, up.pressed);
  TEST_ASSERT_EQUAL_INT(0, up.longPress);
}

void test_released_event_gives_the_held_time_from_edge_to_edge() {
  Button button;
  bootReleased(button, 100);
  hold(button, true, 100, 500);  // the press edge is at 100
  hold(button, false, 500, 700);  // the release edge is at 500
  TEST_ASSERT_EQUAL_UINT32(400, button.heldMs());
}

void test_pressed_is_reported_40_ms_after_the_edge() {
  Button button;
  bootReleased(button, 100);
  const Seen down = hold(button, true, 100, 300);
  TEST_ASSERT_EQUAL_UINT32(140, down.pressedAt);
}

void test_press_is_not_reported_before_40_ms() {
  Button button;
  bootReleased(button, 100);
  const Seen down = hold(button, true, 100, 140);  // up to 139: 39 ms
  TEST_ASSERT_EQUAL_INT(0, down.pressed);
  TEST_ASSERT_TRUE(button.update(true, 140) == ButtonEvent::Pressed);
}

void test_five_bounces_on_press_give_one_press() {
  Button button;
  bootReleased(button, 100);
  uint32_t now = 100;
  Seen total;
  for (int bounce = 0; bounce < 5; bounce++) {
    const Seen on = hold(button, true, now, now + 3);
    const Seen off = hold(button, false, now + 3, now + 6);
    total.pressed += on.pressed + off.pressed;
    total.released += on.released + off.released;
    now += 6;
  }
  // Nothing yet: no level lasted 40 ms.
  TEST_ASSERT_EQUAL_INT(0, total.pressed);
  TEST_ASSERT_EQUAL_INT(0, total.released);

  const Seen settled = hold(button, true, now, now + 200);
  TEST_ASSERT_EQUAL_INT(1, settled.pressed);
  TEST_ASSERT_EQUAL_INT(0, settled.released);
}

void test_five_bounces_on_release_give_one_release() {
  Button button;
  bootReleased(button, 100);
  hold(button, true, 100, 1000);
  uint32_t now = 1000;
  Seen total;
  for (int bounce = 0; bounce < 5; bounce++) {
    const Seen off = hold(button, false, now, now + 3);
    const Seen on = hold(button, true, now + 3, now + 6);
    total.pressed += on.pressed + off.pressed;
    total.released += on.released + off.released;
    now += 6;
  }
  TEST_ASSERT_EQUAL_INT(0, total.pressed);
  TEST_ASSERT_EQUAL_INT(0, total.released);

  const Seen settled = hold(button, false, now, now + 200);
  TEST_ASSERT_EQUAL_INT(1, settled.released);
  TEST_ASSERT_EQUAL_INT(0, settled.pressed);
}

void test_glitch_of_39_ms_gives_nothing() {
  Button button;
  bootReleased(button, 100);
  const Seen glitch = hold(button, true, 100, 139);  // 39 ms
  const Seen after = hold(button, false, 139, 1000);
  TEST_ASSERT_EQUAL_INT(0, glitch.pressed + after.pressed);
  TEST_ASSERT_EQUAL_INT(0, glitch.released + after.released);
  TEST_ASSERT_EQUAL_INT(0, glitch.longPress + after.longPress);
}

void test_seven_second_hold_gives_one_long_press_5000_ms_after_the_edge() {
  Button button(kLongPressMs);
  bootReleased(button, 1000);

  const Seen down = hold(button, true, 1000, 8000);  // the edge is at 1000
  TEST_ASSERT_EQUAL_INT(1, down.pressed);
  TEST_ASSERT_EQUAL_INT(1, down.longPress);
  TEST_ASSERT_EQUAL_UINT32(1000 + 5000, down.longPressAt);
  TEST_ASSERT_EQUAL_INT(0, down.released);
}

void test_released_after_a_long_press_says_the_long_press_fired() {
  Button button(kLongPressMs);
  bootReleased(button, 1000);
  hold(button, true, 1000, 8000);
  const Seen up = hold(button, false, 8000, 8200);
  TEST_ASSERT_EQUAL_INT(1, up.released);
  TEST_ASSERT_EQUAL_INT(0, up.longPress);
  TEST_ASSERT_EQUAL_UINT32(7000, button.heldMs());
  TEST_ASSERT_TRUE(button.longPressFired());
}

void test_release_at_4_95_seconds_gives_no_long_press() {
  Button button(kLongPressMs);
  bootReleased(button, 1000);

  const Seen down = hold(button, true, 1000, 5950);
  const Seen up = hold(button, false, 5950, 8000);  // the release edge is at 5950
  TEST_ASSERT_EQUAL_INT(1, down.pressed);
  TEST_ASSERT_EQUAL_INT(0, down.longPress + up.longPress);
  TEST_ASSERT_EQUAL_INT(1, up.released);
  TEST_ASSERT_EQUAL_UINT32(4950, button.heldMs());
  TEST_ASSERT_FALSE(button.longPressFired());
}

void test_button_without_a_long_press_never_gives_one() {
  Button button;  // longPressMs = 0
  bootReleased(button, 1000);
  const Seen down = hold(button, true, 1000, 20000);
  TEST_ASSERT_EQUAL_INT(1, down.pressed);
  TEST_ASSERT_EQUAL_INT(0, down.longPress);
}

void test_long_press_fires_again_on_the_next_press() {
  Button button(kLongPressMs);
  bootReleased(button, 1000);
  hold(button, true, 1000, 7000);
  hold(button, false, 7000, 8000);
  const Seen second = hold(button, true, 8000, 14000);  // the new edge is at 8000
  TEST_ASSERT_EQUAL_INT(1, second.longPress);
  TEST_ASSERT_EQUAL_UINT32(8000 + 5000, second.longPressAt);
}

void test_long_press_across_the_millis_wrap() {
  const uint32_t edge = 4294965296u;  // 2000 ms before the wrap
  Button button(kLongPressMs);
  bootReleased(button, edge);

  const Seen down = hold(button, true, edge, edge + 7000);
  TEST_ASSERT_EQUAL_INT(1, down.pressed);
  TEST_ASSERT_EQUAL_INT(1, down.longPress);
  TEST_ASSERT_EQUAL_UINT32(3000, down.longPressAt);  // edge + 5000, wrapped

  hold(button, false, edge + 7000, edge + 7200);
  TEST_ASSERT_EQUAL_UINT32(7000, button.heldMs());
}

void test_short_press_across_the_millis_wrap() {
  const uint32_t edge = 4294967256u;  // 40 ms before the wrap
  Button button(kLongPressMs);
  bootReleased(button, edge);

  const Seen down = hold(button, true, edge, edge + 300);
  TEST_ASSERT_EQUAL_INT(1, down.pressed);
  hold(button, false, edge + 300, edge + 500);
  TEST_ASSERT_EQUAL_UINT32(300, button.heldMs());
}

void test_bounce_of_10_ms_in_the_middle_of_a_hold_does_not_restart_the_long_press() {
  Button button(kLongPressMs);
  bootReleased(button, 1000);

  const Seen first = hold(button, true, 1000, 4000);
  const Seen bounce = hold(button, false, 4000, 4010);  // 10 ms
  const Seen rest = hold(button, true, 4010, 8000);

  TEST_ASSERT_EQUAL_INT(1, first.pressed + bounce.pressed + rest.pressed);
  TEST_ASSERT_EQUAL_INT(0, first.released + bounce.released + rest.released);
  TEST_ASSERT_EQUAL_INT(1, first.longPress + bounce.longPress + rest.longPress);
  // Still 5000 ms after the first edge, not after the bounce.
  TEST_ASSERT_EQUAL_UINT32(1000 + 5000, rest.longPressAt);
}

// --- Pressed at boot ---------------------------------------------------------

void test_pressed_at_boot_gives_only_stuck_at_start() {
  Button button(kLongPressMs);
  TEST_ASSERT_TRUE(button.update(true, 0) == ButtonEvent::StuckAtStart);
  TEST_ASSERT_TRUE(button.stuck());

  // Held for 10 s: no Pressed, and no LongPress either.
  const Seen held = hold(button, true, 1, 10000);
  TEST_ASSERT_EQUAL_INT(0, held.pressed);
  TEST_ASSERT_EQUAL_INT(0, held.longPress);
  TEST_ASSERT_EQUAL_INT(0, held.stuckAtStart);
  TEST_ASSERT_EQUAL_INT(0, held.released);
}

void test_letting_go_of_a_stuck_button_gives_no_released() {
  Button button(kLongPressMs);
  button.update(true, 0);
  hold(button, true, 1, 1000);

  const Seen up = hold(button, false, 1000, 2000);
  TEST_ASSERT_EQUAL_INT(0, up.released);
  TEST_ASSERT_EQUAL_INT(0, up.pressed);
  TEST_ASSERT_FALSE(button.stuck());
}

void test_next_press_after_a_stuck_button_works() {
  Button button(kLongPressMs);
  button.update(true, 0);
  hold(button, true, 1, 1000);
  hold(button, false, 1000, 2000);

  const Seen down = hold(button, true, 2000, 8000);
  TEST_ASSERT_EQUAL_INT(1, down.pressed);
  TEST_ASSERT_EQUAL_INT(1, down.longPress);
  const Seen up = hold(button, false, 8000, 8200);
  TEST_ASSERT_EQUAL_INT(1, up.released);
  TEST_ASSERT_EQUAL_UINT32(6000, button.heldMs());
}

void test_released_at_boot_is_not_stuck() {
  Button button;
  TEST_ASSERT_TRUE(button.update(false, 0) == ButtonEvent::None);
  TEST_ASSERT_FALSE(button.stuck());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_clean_press_gives_one_pressed_and_one_released);
  RUN_TEST(test_released_event_gives_the_held_time_from_edge_to_edge);
  RUN_TEST(test_pressed_is_reported_40_ms_after_the_edge);
  RUN_TEST(test_press_is_not_reported_before_40_ms);
  RUN_TEST(test_five_bounces_on_press_give_one_press);
  RUN_TEST(test_five_bounces_on_release_give_one_release);
  RUN_TEST(test_glitch_of_39_ms_gives_nothing);
  RUN_TEST(test_seven_second_hold_gives_one_long_press_5000_ms_after_the_edge);
  RUN_TEST(test_released_after_a_long_press_says_the_long_press_fired);
  RUN_TEST(test_release_at_4_95_seconds_gives_no_long_press);
  RUN_TEST(test_button_without_a_long_press_never_gives_one);
  RUN_TEST(test_long_press_fires_again_on_the_next_press);
  RUN_TEST(test_long_press_across_the_millis_wrap);
  RUN_TEST(test_short_press_across_the_millis_wrap);
  RUN_TEST(test_bounce_of_10_ms_in_the_middle_of_a_hold_does_not_restart_the_long_press);
  RUN_TEST(test_pressed_at_boot_gives_only_stuck_at_start);
  RUN_TEST(test_letting_go_of_a_stuck_button_gives_no_released);
  RUN_TEST(test_next_press_after_a_stuck_button_works);
  RUN_TEST(test_released_at_boot_is_not_stuck);
  return UNITY_END();
}
