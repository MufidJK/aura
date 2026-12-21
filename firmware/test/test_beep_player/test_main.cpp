// Unit tests of BeepPlayer: the beep patterns and quiet mode (lib/aura_buzzer/).
// Run on the computer: pio test -e native
//
// The tests call shouldSound() once per millisecond, like a fast loop(). Times
// are unsigned milliseconds, so the tests can also cross the millis() wrap.

#include <stdint.h>

#include <unity.h>

#include "beep_player.h"

// Unity looks for these two by their C names.
extern "C" {
void setUp(void) {}
void tearDown(void) {}
}

namespace {

struct Sound {
  uint32_t onMs;  // milliseconds in which shouldSound() was true
  int beeps;      // changes from silent to sounding
};

// Asks shouldSound() at `startMs`, `startMs` + 1, and so on, `count` times.
Sound listen(BeepPlayer &player, uint32_t startMs, uint32_t count) {
  Sound sound = {0, 0};
  bool wasOn = false;
  for (uint32_t i = 0; i < count; i++) {
    const bool on = player.shouldSound(startMs + i);  // wraps like millis()
    if (on) sound.onMs++;
    if (on && !wasOn) sound.beeps++;
    wasOn = on;
  }
  return sound;
}

}  // namespace

void test_idle_player_is_silent() {
  BeepPlayer player;
  TEST_ASSERT_FALSE(player.shouldSound(0));
  TEST_ASSERT_FALSE(player.shouldSound(123456));
}

void test_quiet_mode_is_off_by_default() {
  BeepPlayer player;
  TEST_ASSERT_FALSE(player.quiet());
  player.setQuiet(true);
  TEST_ASSERT_TRUE(player.quiet());
}

void test_short_is_one_beep_of_80_ms() {
  BeepPlayer player;
  TEST_ASSERT_TRUE(player.play(BeepPattern::Short, 1000));
  const Sound sound = listen(player, 1000, 500);
  TEST_ASSERT_EQUAL_INT(1, sound.beeps);
  TEST_ASSERT_EQUAL_UINT32(80, sound.onMs);
}

void test_short_sounds_from_the_first_millisecond_to_the_79th() {
  BeepPlayer player;
  player.play(BeepPattern::Short, 1000);
  TEST_ASSERT_TRUE(player.shouldSound(1000));
  TEST_ASSERT_TRUE(player.shouldSound(1079));
  TEST_ASSERT_FALSE(player.shouldSound(1080));
}

void test_confirm_is_two_beeps() {
  BeepPlayer player;
  TEST_ASSERT_TRUE(player.play(BeepPattern::Confirm, 1000));
  const Sound sound = listen(player, 1000, 1000);
  TEST_ASSERT_EQUAL_INT(2, sound.beeps);
  TEST_ASSERT_EQUAL_UINT32(160, sound.onMs);
}

void test_confirm_has_an_80_ms_gap() {
  BeepPlayer player;
  player.play(BeepPattern::Confirm, 0);
  TEST_ASSERT_TRUE(player.shouldSound(79));
  TEST_ASSERT_FALSE(player.shouldSound(80));
  TEST_ASSERT_FALSE(player.shouldSound(159));
  TEST_ASSERT_TRUE(player.shouldSound(160));
  TEST_ASSERT_TRUE(player.shouldSound(239));
  TEST_ASSERT_FALSE(player.shouldSound(240));
}

void test_error_is_three_beeps() {
  BeepPlayer player;
  TEST_ASSERT_TRUE(player.play(BeepPattern::Error, 1000));
  const Sound sound = listen(player, 1000, 1000);
  TEST_ASSERT_EQUAL_INT(3, sound.beeps);
  TEST_ASSERT_EQUAL_UINT32(240, sound.onMs);
}

void test_quiet_mode_mutes_short() {
  BeepPlayer player;
  player.setQuiet(true);
  TEST_ASSERT_FALSE(player.play(BeepPattern::Short, 0));
  TEST_ASSERT_EQUAL_INT(0, listen(player, 0, 500).beeps);
}

void test_quiet_mode_mutes_error() {
  BeepPlayer player;
  player.setQuiet(true);
  TEST_ASSERT_FALSE(player.play(BeepPattern::Error, 0));
  TEST_ASSERT_EQUAL_INT(0, listen(player, 0, 500).beeps);
}

void test_quiet_mode_does_not_mute_confirm() {
  BeepPlayer player;
  player.setQuiet(true);
  TEST_ASSERT_TRUE(player.play(BeepPattern::Confirm, 0));
  TEST_ASSERT_EQUAL_INT(2, listen(player, 0, 500).beeps);
}

void test_muted_pattern_does_not_cut_the_one_that_is_playing() {
  BeepPlayer player;
  player.play(BeepPattern::Confirm, 0);
  player.setQuiet(true);
  TEST_ASSERT_FALSE(player.play(BeepPattern::Short, 10));
  const Sound sound = listen(player, 10, 500);
  TEST_ASSERT_EQUAL_UINT32(160 - 10, sound.onMs);  // what is left of the Confirm
}

void test_new_pattern_replaces_the_running_one() {
  BeepPlayer player;
  player.play(BeepPattern::Error, 0);
  TEST_ASSERT_TRUE(player.shouldSound(10));
  // At 100 ms the Error pattern is in its first gap. The new pattern starts
  // sounding at once, and the rest of the Error pattern does not come back.
  player.play(BeepPattern::Short, 100);
  const Sound sound = listen(player, 100, 500);
  TEST_ASSERT_EQUAL_INT(1, sound.beeps);
  TEST_ASSERT_EQUAL_UINT32(80, sound.onMs);
}

void test_pattern_can_be_played_again_after_it_finished() {
  BeepPlayer player;
  player.play(BeepPattern::Short, 0);
  TEST_ASSERT_EQUAL_INT(1, listen(player, 0, 300).beeps);
  player.play(BeepPattern::Short, 1000);
  TEST_ASSERT_EQUAL_INT(1, listen(player, 1000, 300).beeps);
}

void test_finished_pattern_stays_silent_after_the_counter_wraps() {
  BeepPlayer player;
  player.play(BeepPattern::Short, 1000);
  TEST_ASSERT_FALSE(player.shouldSound(2000));  // finished
  // 49 days later the counter is back near the start time of the old pattern.
  TEST_ASSERT_FALSE(player.shouldSound(1010));
  TEST_ASSERT_FALSE(player.shouldSound(1079));
}

void test_beep_across_the_millis_wrap_lasts_80_ms() {
  const uint32_t start = 4294967256u;  // 40 ms before the wrap
  BeepPlayer player;
  player.play(BeepPattern::Short, start);
  const Sound sound = listen(player, start, 300);
  TEST_ASSERT_EQUAL_INT(1, sound.beeps);
  TEST_ASSERT_EQUAL_UINT32(80, sound.onMs);
}

void test_confirm_across_the_millis_wrap_keeps_its_timing() {
  const uint32_t start = 4294967256u;  // 40 ms before the wrap
  BeepPlayer player;
  player.play(BeepPattern::Confirm, start);
  const Sound sound = listen(player, start, 600);
  TEST_ASSERT_EQUAL_INT(2, sound.beeps);
  TEST_ASSERT_EQUAL_UINT32(160, sound.onMs);
}

void test_stop_silences_a_running_pattern() {
  BeepPlayer player;
  player.play(BeepPattern::Error, 0);
  TEST_ASSERT_TRUE(player.shouldSound(10));
  player.stop();
  TEST_ASSERT_FALSE(player.shouldSound(10));
  TEST_ASSERT_FALSE(player.shouldSound(170));
}

void test_stop_on_an_idle_player_is_harmless() {
  BeepPlayer player;
  player.stop();
  TEST_ASSERT_FALSE(player.shouldSound(0));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_idle_player_is_silent);
  RUN_TEST(test_quiet_mode_is_off_by_default);
  RUN_TEST(test_short_is_one_beep_of_80_ms);
  RUN_TEST(test_short_sounds_from_the_first_millisecond_to_the_79th);
  RUN_TEST(test_confirm_is_two_beeps);
  RUN_TEST(test_confirm_has_an_80_ms_gap);
  RUN_TEST(test_error_is_three_beeps);
  RUN_TEST(test_quiet_mode_mutes_short);
  RUN_TEST(test_quiet_mode_mutes_error);
  RUN_TEST(test_quiet_mode_does_not_mute_confirm);
  RUN_TEST(test_muted_pattern_does_not_cut_the_one_that_is_playing);
  RUN_TEST(test_new_pattern_replaces_the_running_one);
  RUN_TEST(test_pattern_can_be_played_again_after_it_finished);
  RUN_TEST(test_finished_pattern_stays_silent_after_the_counter_wraps);
  RUN_TEST(test_beep_across_the_millis_wrap_lasts_80_ms);
  RUN_TEST(test_confirm_across_the_millis_wrap_keeps_its_timing);
  RUN_TEST(test_stop_silences_a_running_pattern);
  RUN_TEST(test_stop_on_an_idle_player_is_harmless);
  return UNITY_END();
}
