// Unit tests of Health, the loop timing record of the application
// (src/app/health.cpp). Run on the computer: pio test -e native
//
// All times are in microseconds, as the application measures them.

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <unity.h>

#include "app/health.h"

// Unity looks for these two by their C names.
extern "C" {
void setUp(void) {}
void tearDown(void) {}
}

namespace {

constexpr uint32_t kLimitUs = 100000;  // 100 ms

// The text that describeLastLoop() gives, in a buffer that is big enough.
struct Description {
  char text[128];
  explicit Description(const Health &health) { health.describeLastLoop(text, sizeof(text)); }
};

}  // namespace

// --- Slow loops --------------------------------------------------------------

void test_loop_of_105_ms_with_a_100_ms_limit_is_slow() {
  Health health;
  health.beginLoop();
  TEST_ASSERT_TRUE(health.endLoop(105000, kLimitUs));
  TEST_ASSERT_EQUAL_UINT32(1, health.slowLoopCount());
  TEST_ASSERT_EQUAL_UINT32(105000, health.lastLoopUs());
}

void test_loop_of_exactly_the_limit_is_not_slow() {
  Health health;
  health.beginLoop();
  TEST_ASSERT_FALSE(health.endLoop(kLimitUs, kLimitUs));
  TEST_ASSERT_EQUAL_UINT32(0, health.slowLoopCount());
}

void test_loop_one_microsecond_over_the_limit_is_slow() {
  Health health;
  health.beginLoop();
  TEST_ASSERT_TRUE(health.endLoop(kLimitUs + 1, kLimitUs));
}

void test_every_loop_is_counted_and_only_slow_ones_are_counted_as_slow() {
  Health health;
  for (int i = 0; i < 3; i++) {
    health.beginLoop();
    health.endLoop(50000, kLimitUs);
  }
  health.beginLoop();
  health.endLoop(150000, kLimitUs);
  TEST_ASSERT_EQUAL_UINT32(4, health.loopCount());
  TEST_ASSERT_EQUAL_UINT32(1, health.slowLoopCount());
  TEST_ASSERT_EQUAL_UINT32(150000, health.lastLoopUs());
}

// --- Describing the last loop ------------------------------------------------

void test_description_lists_the_steps_of_1_ms_or_more_in_order() {
  Health health;
  health.beginLoop();
  // Added in the other order than the loop runs them: the text follows the loop.
  health.addStep(Step::Display, 98400);
  health.addStep(Step::RoomSensor, 6100);
  health.endLoop(105000, kLimitUs);
  TEST_ASSERT_EQUAL_STRING("room sensor read 6.1 ms, display redraw 98.4 ms",
                           Description(health).text);
}

void test_description_leaves_out_steps_shorter_than_1_ms() {
  Health health;
  health.beginLoop();
  health.addStep(Step::Buttons, 999);
  health.addStep(Step::Display, 98400);
  TEST_ASSERT_EQUAL_STRING("display redraw 98.4 ms", Description(health).text);
}

void test_description_includes_a_step_of_exactly_1_ms() {
  Health health;
  health.beginLoop();
  health.addStep(Step::Buttons, 1000);
  TEST_ASSERT_EQUAL_STRING("buttons 1.0 ms", Description(health).text);
}

void test_a_step_added_more_than_once_is_summed() {
  Health health;
  health.beginLoop();
  health.addStep(Step::Display, 40000);
  health.addStep(Step::Display, 58400);
  TEST_ASSERT_EQUAL_STRING("display redraw 98.4 ms", Description(health).text);
}

void test_description_says_so_when_no_single_step_took_1_ms() {
  Health health;
  health.beginLoop();
  health.addStep(Step::Buttons, 400);
  health.addStep(Step::Light, 500);
  TEST_ASSERT_EQUAL_STRING("no single step took 1 ms or more", Description(health).text);
}

void test_description_of_a_new_health_says_no_single_step() {
  Health health;
  TEST_ASSERT_EQUAL_STRING("no single step took 1 ms or more", Description(health).text);
}

void test_begin_loop_clears_the_steps_of_the_last_loop() {
  Health health;
  health.beginLoop();
  health.addStep(Step::Display, 98400);
  health.beginLoop();
  TEST_ASSERT_EQUAL_STRING("no single step took 1 ms or more", Description(health).text);
}

void test_adding_the_count_pseudo_step_is_ignored() {
  Health health;
  health.beginLoop();
  health.addStep(Step::Count, 5000000);
  TEST_ASSERT_EQUAL_STRING("no single step took 1 ms or more", Description(health).text);
}

// --- Longest loop ------------------------------------------------------------

void test_longest_loop_names_its_main_step() {
  Health health;
  health.beginLoop();
  health.addStep(Step::RoomSensor, 6100);
  health.addStep(Step::Display, 98400);
  health.endLoop(105000, kLimitUs);
  TEST_ASSERT_EQUAL_UINT32(105000, health.longestLoopUs());
  TEST_ASSERT_TRUE(health.longestLoopMainStep() == Step::Display);
}

void test_longest_loop_has_no_main_step_when_no_step_took_1_ms() {
  Health health;
  health.beginLoop();
  health.addStep(Step::Buttons, 500);
  health.endLoop(600, kLimitUs);
  TEST_ASSERT_EQUAL_UINT32(600, health.longestLoopUs());
  TEST_ASSERT_TRUE(health.longestLoopMainStep() == Step::Count);
}

void test_a_shorter_loop_does_not_replace_the_longest_one() {
  Health health;
  health.beginLoop();
  health.addStep(Step::Display, 98400);
  health.endLoop(105000, kLimitUs);

  health.beginLoop();
  health.addStep(Step::RoomSensor, 40000);
  health.endLoop(50000, kLimitUs);

  TEST_ASSERT_EQUAL_UINT32(105000, health.longestLoopUs());
  TEST_ASSERT_TRUE(health.longestLoopMainStep() == Step::Display);
  TEST_ASSERT_EQUAL_UINT32(50000, health.lastLoopUs());
}

void test_a_longer_loop_replaces_the_longest_one_and_its_main_step() {
  Health health;
  health.beginLoop();
  health.addStep(Step::Display, 40000);
  health.endLoop(50000, kLimitUs);

  health.beginLoop();
  health.addStep(Step::RoomSensor, 90000);
  health.endLoop(105000, kLimitUs);

  TEST_ASSERT_EQUAL_UINT32(105000, health.longestLoopUs());
  TEST_ASSERT_TRUE(health.longestLoopMainStep() == Step::RoomSensor);
}

void test_longest_since_last_take_is_reset_by_taking_it() {
  Health health;
  health.beginLoop();
  health.endLoop(5000, kLimitUs);
  health.beginLoop();
  health.endLoop(9000, kLimitUs);
  health.beginLoop();
  health.endLoop(7000, kLimitUs);

  TEST_ASSERT_EQUAL_UINT32(9000, health.takeLongestSinceLastTakeUs());
  TEST_ASSERT_EQUAL_UINT32(0, health.takeLongestSinceLastTakeUs());
}

void test_longest_since_last_take_starts_again_after_a_take() {
  Health health;
  health.beginLoop();
  health.endLoop(9000, kLimitUs);
  health.takeLongestSinceLastTakeUs();

  health.beginLoop();
  health.endLoop(3000, kLimitUs);
  TEST_ASSERT_EQUAL_UINT32(3000, health.takeLongestSinceLastTakeUs());
}

void test_taking_the_longest_since_last_take_does_not_reset_the_longest_since_boot() {
  Health health;
  health.beginLoop();
  health.endLoop(9000, kLimitUs);
  health.takeLongestSinceLastTakeUs();
  TEST_ASSERT_EQUAL_UINT32(9000, health.longestLoopUs());
}

// --- Saturation and short buffers --------------------------------------------

void test_step_time_stops_at_the_maximum_instead_of_wrapping() {
  Health health;
  health.beginLoop();
  health.addStep(Step::Display, UINT32_MAX);
  health.addStep(Step::Display, 5000);  // would wrap to 4999
  // UINT32_MAX us = 4294967.295 ms, shown with one decimal.
  TEST_ASSERT_EQUAL_STRING("display redraw 4294967.2 ms", Description(health).text);
}

void test_step_time_saturates_when_the_sum_alone_would_overflow() {
  Health health;
  health.beginLoop();
  health.addStep(Step::Display, 4000000000u);
  health.addStep(Step::Display, 4000000000u);
  TEST_ASSERT_EQUAL_STRING("display redraw 4294967.2 ms", Description(health).text);
}

void test_description_is_cut_in_a_short_buffer_and_terminated() {
  Health health;
  health.beginLoop();
  health.addStep(Step::RoomSensor, 6100);
  char buffer[8];
  memset(buffer, 'X', sizeof(buffer));
  health.describeLastLoop(buffer, 4);
  TEST_ASSERT_EQUAL_STRING("roo", buffer);
  TEST_ASSERT_EQUAL_INT('X', buffer[4]);  // nothing written past the 4 bytes
}

void test_description_is_cut_inside_the_second_step_and_terminated() {
  Health health;
  health.beginLoop();
  health.addStep(Step::RoomSensor, 6100);
  health.addStep(Step::Display, 98400);
  char buffer[32];
  memset(buffer, 'X', sizeof(buffer));
  health.describeLastLoop(buffer, 30);  // "room sensor read 6.1 ms" is 23 characters
  TEST_ASSERT_EQUAL_STRING("room sensor read 6.1 ms, disp", buffer);
  TEST_ASSERT_EQUAL_INT('X', buffer[30]);
}

void test_description_in_a_one_byte_buffer_is_empty() {
  Health health;
  health.beginLoop();
  health.addStep(Step::Display, 98400);
  char buffer[4];
  memset(buffer, 'X', sizeof(buffer));
  health.describeLastLoop(buffer, 1);
  TEST_ASSERT_EQUAL_INT('\0', buffer[0]);
  TEST_ASSERT_EQUAL_INT('X', buffer[1]);
}

void test_description_in_a_zero_byte_buffer_touches_nothing() {
  Health health;
  health.beginLoop();
  health.addStep(Step::Display, 98400);
  char buffer[4];
  memset(buffer, 'X', sizeof(buffer));
  health.describeLastLoop(buffer, 0);
  TEST_ASSERT_EQUAL_INT('X', buffer[0]);
}

void test_description_without_a_buffer_is_survived() {
  Health health;
  health.describeLastLoop(nullptr, 16);
  TEST_ASSERT_TRUE(true);
}

void test_the_no_single_step_text_is_cut_in_a_short_buffer_too() {
  Health health;
  char buffer[8];
  memset(buffer, 'X', sizeof(buffer));
  health.describeLastLoop(buffer, 4);
  TEST_ASSERT_EQUAL_STRING("no ", buffer);
  TEST_ASSERT_EQUAL_INT('X', buffer[4]);
}

// --- Step names --------------------------------------------------------------

void test_step_names() {
  TEST_ASSERT_EQUAL_STRING("radar poll", stepName(Step::Radar));
  TEST_ASSERT_EQUAL_STRING("room sensor read", stepName(Step::RoomSensor));
  TEST_ASSERT_EQUAL_STRING("display redraw", stepName(Step::Display));
  TEST_ASSERT_EQUAL_STRING("?", stepName(Step::Count));
}

void test_the_ir_step_is_named_in_a_slow_loop_description() {
  // A send blocks loop() for the length of the message (software carrier), so a
  // slow-loop warning right after one has to say it was the IR step.
  TEST_ASSERT_EQUAL_STRING("IR send/receive", stepName(Step::Ir));
  Health health;
  health.beginLoop();
  health.addStep(Step::Ir, 420000);
  health.endLoop(420500, 150000);
  char buffer[64];
  health.describeLastLoop(buffer, sizeof(buffer));
  TEST_ASSERT_EQUAL_STRING("IR send/receive 420.0 ms", buffer);
}

void test_the_network_step_is_named_in_a_slow_loop_description() {
  // The network step is the WiFi, NTP, and MQTT work that loop() does itself (it only
  // moves messages and flags: the connections live in other tasks).
  TEST_ASSERT_EQUAL_STRING("network", stepName(Step::Net));
  Health health;
  health.beginLoop();
  health.addStep(Step::Net, 12300);
  health.endLoop(12500, 150000);
  char buffer[64];
  health.describeLastLoop(buffer, sizeof(buffer));
  TEST_ASSERT_EQUAL_STRING("network 12.3 ms", buffer);
}

void test_every_real_step_has_its_own_name() {
  for (size_t i = 0; i < kStepCount; i++) {
    const char *name = stepName(static_cast<Step>(i));
    TEST_ASSERT_TRUE(strcmp(name, "?") != 0);
    for (size_t j = i + 1; j < kStepCount; j++) {
      TEST_ASSERT_TRUE(strcmp(name, stepName(static_cast<Step>(j))) != 0);
    }
  }
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_loop_of_105_ms_with_a_100_ms_limit_is_slow);
  RUN_TEST(test_loop_of_exactly_the_limit_is_not_slow);
  RUN_TEST(test_loop_one_microsecond_over_the_limit_is_slow);
  RUN_TEST(test_every_loop_is_counted_and_only_slow_ones_are_counted_as_slow);
  RUN_TEST(test_description_lists_the_steps_of_1_ms_or_more_in_order);
  RUN_TEST(test_description_leaves_out_steps_shorter_than_1_ms);
  RUN_TEST(test_description_includes_a_step_of_exactly_1_ms);
  RUN_TEST(test_a_step_added_more_than_once_is_summed);
  RUN_TEST(test_description_says_so_when_no_single_step_took_1_ms);
  RUN_TEST(test_description_of_a_new_health_says_no_single_step);
  RUN_TEST(test_begin_loop_clears_the_steps_of_the_last_loop);
  RUN_TEST(test_adding_the_count_pseudo_step_is_ignored);
  RUN_TEST(test_longest_loop_names_its_main_step);
  RUN_TEST(test_longest_loop_has_no_main_step_when_no_step_took_1_ms);
  RUN_TEST(test_a_shorter_loop_does_not_replace_the_longest_one);
  RUN_TEST(test_a_longer_loop_replaces_the_longest_one_and_its_main_step);
  RUN_TEST(test_longest_since_last_take_is_reset_by_taking_it);
  RUN_TEST(test_longest_since_last_take_starts_again_after_a_take);
  RUN_TEST(test_taking_the_longest_since_last_take_does_not_reset_the_longest_since_boot);
  RUN_TEST(test_step_time_stops_at_the_maximum_instead_of_wrapping);
  RUN_TEST(test_step_time_saturates_when_the_sum_alone_would_overflow);
  RUN_TEST(test_description_is_cut_in_a_short_buffer_and_terminated);
  RUN_TEST(test_description_is_cut_inside_the_second_step_and_terminated);
  RUN_TEST(test_description_in_a_one_byte_buffer_is_empty);
  RUN_TEST(test_description_in_a_zero_byte_buffer_touches_nothing);
  RUN_TEST(test_description_without_a_buffer_is_survived);
  RUN_TEST(test_the_no_single_step_text_is_cut_in_a_short_buffer_too);
  RUN_TEST(test_step_names);
  RUN_TEST(test_the_ir_step_is_named_in_a_slow_loop_description);
  RUN_TEST(test_the_network_step_is_named_in_a_slow_loop_description);
  RUN_TEST(test_every_real_step_has_its_own_name);
  return UNITY_END();
}
