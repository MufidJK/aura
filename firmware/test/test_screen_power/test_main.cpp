// Unit tests of ScreenPower: when the OLED is on or off (lib/aura_ui/). Run on
// the computer: pio test -e native
//
// Rules under test: lux below 5 for 10 s in a row switches the screen off; it
// comes back on above 15 lux (between 5 and 15 it keeps its state); a button
// press wakes it for 30 s; a light sensor that has no value keeps it on. All
// times are unsigned milliseconds, so the tests can also cross the millis() wrap.

#include <stdint.h>

#include <unity.h>

#include "screen_power.h"

// Unity looks for these two by their C names.
extern "C" {
void setUp(void) {}
void tearDown(void) {}
}

namespace {

constexpr float kDarkLux = 1.0f;
constexpr float kBrightLux = 100.0f;

// Dark since `startMs`: the first dark reading is at startMs, and the screen
// goes off exactly kScreenDarkHoldMs (10 s) later.
void goDark(ScreenPower &power, uint32_t startMs) {
  power.update(startMs, true, kDarkLux);
  power.update(startMs + kScreenDarkHoldMs, true, kDarkLux);
  TEST_ASSERT_FALSE(power.screenOn());
}

}  // namespace

void test_screen_is_on_before_any_update() {
  ScreenPower power;
  TEST_ASSERT_TRUE(power.screenOn());
  TEST_ASSERT_FALSE(power.dark());
}

void test_screen_is_on_in_bright_light() {
  ScreenPower power;
  power.update(0, true, kBrightLux);
  power.update(60000, true, kBrightLux);
  TEST_ASSERT_TRUE(power.screenOn());
  TEST_ASSERT_FALSE(power.dark());
}

void test_screen_is_still_on_after_9_9_seconds_of_dark() {
  ScreenPower power;
  power.update(0, true, kDarkLux);
  power.update(9900, true, kDarkLux);
  TEST_ASSERT_TRUE(power.screenOn());
}

void test_screen_is_still_on_after_9999_ms_of_dark() {
  ScreenPower power;
  power.update(0, true, kDarkLux);
  power.update(9999, true, kDarkLux);
  TEST_ASSERT_TRUE(power.screenOn());
  TEST_ASSERT_FALSE(power.dark());
}

void test_screen_goes_off_after_10_seconds_of_dark() {
  ScreenPower power;
  power.update(0, true, kDarkLux);
  power.update(10000, true, kDarkLux);
  TEST_ASSERT_FALSE(power.screenOn());
  TEST_ASSERT_TRUE(power.dark());
}

void test_exactly_5_lux_is_not_dark() {
  ScreenPower power;
  power.update(0, true, 5.0f);
  power.update(20000, true, 5.0f);
  TEST_ASSERT_TRUE(power.screenOn());
}

void test_just_below_5_lux_is_dark() {
  ScreenPower power;
  power.update(0, true, 4.9f);
  power.update(10000, true, 4.9f);
  TEST_ASSERT_FALSE(power.screenOn());
}

void test_screen_stays_off_at_10_lux() {
  ScreenPower power;
  goDark(power, 0);
  power.update(11000, true, 10.0f);
  TEST_ASSERT_FALSE(power.screenOn());
}

void test_screen_stays_off_at_exactly_15_lux() {
  ScreenPower power;
  goDark(power, 0);
  power.update(11000, true, 15.0f);
  TEST_ASSERT_FALSE(power.screenOn());
}

void test_screen_comes_on_at_16_lux() {
  ScreenPower power;
  goDark(power, 0);
  power.update(11000, true, 16.0f);
  TEST_ASSERT_TRUE(power.screenOn());
  TEST_ASSERT_FALSE(power.dark());
}

void test_screen_needs_a_full_dark_hold_again_after_coming_on() {
  ScreenPower power;
  goDark(power, 0);
  power.update(11000, true, 16.0f);  // on again
  power.update(12000, true, kDarkLux);
  power.update(21999, true, kDarkLux);
  TEST_ASSERT_TRUE(power.screenOn());
  power.update(22000, true, kDarkLux);
  TEST_ASSERT_FALSE(power.screenOn());
}

void test_a_bright_moment_restarts_the_10_second_hold() {
  ScreenPower power;
  power.update(0, true, kDarkLux);
  power.update(5000, true, kDarkLux);
  power.update(6000, true, kBrightLux);  // restarts the hold
  power.update(7000, true, kDarkLux);
  // 10 s after the first dark reading, but only 3 s after the restart.
  power.update(10000, true, kDarkLux);
  TEST_ASSERT_TRUE(power.screenOn());
  power.update(16999, true, kDarkLux);
  TEST_ASSERT_TRUE(power.screenOn());
  power.update(17000, true, kDarkLux);
  TEST_ASSERT_FALSE(power.screenOn());
}

void test_a_button_wakes_the_screen_for_exactly_30_seconds() {
  ScreenPower power;
  goDark(power, 0);
  power.wake(20000);
  TEST_ASSERT_TRUE(power.screenOn());
  power.update(49999, true, kDarkLux);
  TEST_ASSERT_TRUE(power.screenOn());
  power.update(50000, true, kDarkLux);
  TEST_ASSERT_FALSE(power.screenOn());
}

void test_the_room_still_counts_as_dark_while_the_screen_is_woken() {
  ScreenPower power;
  goDark(power, 0);
  power.wake(20000);
  TEST_ASSERT_TRUE(power.screenOn());
  TEST_ASSERT_TRUE(power.dark());
}

void test_a_new_press_restarts_the_30_seconds() {
  ScreenPower power;
  goDark(power, 0);
  power.wake(20000);
  power.wake(40000);
  power.update(69999, true, kDarkLux);
  TEST_ASSERT_TRUE(power.screenOn());
  power.update(70000, true, kDarkLux);
  TEST_ASSERT_FALSE(power.screenOn());
}

void test_light_sensor_error_keeps_the_screen_on() {
  ScreenPower power;
  power.update(0, false, 0.0f);
  power.update(60000, false, 0.0f);
  TEST_ASSERT_TRUE(power.screenOn());
}

void test_light_sensor_error_switches_a_dark_screen_back_on() {
  ScreenPower power;
  goDark(power, 0);
  power.update(11000, false, 0.0f);
  TEST_ASSERT_TRUE(power.screenOn());
  TEST_ASSERT_FALSE(power.dark());
}

void test_light_sensor_error_restarts_the_dark_hold() {
  ScreenPower power;
  power.update(0, true, kDarkLux);
  power.update(5000, false, 0.0f);  // no value: the dark hold is forgotten
  power.update(6000, true, kDarkLux);
  power.update(15999, true, kDarkLux);
  TEST_ASSERT_TRUE(power.screenOn());
  power.update(16000, true, kDarkLux);
  TEST_ASSERT_FALSE(power.screenOn());
}

void test_dark_hold_across_the_millis_wrap() {
  const uint32_t start = 4294962296u;  // 5000 ms before the wrap
  ScreenPower power;
  power.update(start, true, kDarkLux);
  power.update(4999, true, kDarkLux);  // start + 9999
  TEST_ASSERT_TRUE(power.screenOn());
  power.update(5000, true, kDarkLux);  // start + 10000
  TEST_ASSERT_FALSE(power.screenOn());
}

void test_wake_across_the_millis_wrap() {
  const uint32_t wakeAt = 4294957296u;  // 10000 ms before the wrap
  ScreenPower power;
  goDark(power, 4294900000u);
  power.wake(wakeAt);
  power.update(19999, true, kDarkLux);  // wakeAt + 29999
  TEST_ASSERT_TRUE(power.screenOn());
  power.update(20000, true, kDarkLux);  // wakeAt + 30000
  TEST_ASSERT_FALSE(power.screenOn());
}

void test_an_ended_wake_does_not_come_back_when_the_counter_wraps() {
  ScreenPower power;
  goDark(power, 0);
  power.wake(20000);
  power.update(60000, true, kDarkLux);  // the wake ended at 50000
  TEST_ASSERT_FALSE(power.screenOn());
  // 49 days later the counter is close to 20000 again.
  power.update(25000, true, kDarkLux);
  TEST_ASSERT_FALSE(power.screenOn());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_screen_is_on_before_any_update);
  RUN_TEST(test_screen_is_on_in_bright_light);
  RUN_TEST(test_screen_is_still_on_after_9_9_seconds_of_dark);
  RUN_TEST(test_screen_is_still_on_after_9999_ms_of_dark);
  RUN_TEST(test_screen_goes_off_after_10_seconds_of_dark);
  RUN_TEST(test_exactly_5_lux_is_not_dark);
  RUN_TEST(test_just_below_5_lux_is_dark);
  RUN_TEST(test_screen_stays_off_at_10_lux);
  RUN_TEST(test_screen_stays_off_at_exactly_15_lux);
  RUN_TEST(test_screen_comes_on_at_16_lux);
  RUN_TEST(test_screen_needs_a_full_dark_hold_again_after_coming_on);
  RUN_TEST(test_a_bright_moment_restarts_the_10_second_hold);
  RUN_TEST(test_a_button_wakes_the_screen_for_exactly_30_seconds);
  RUN_TEST(test_the_room_still_counts_as_dark_while_the_screen_is_woken);
  RUN_TEST(test_a_new_press_restarts_the_30_seconds);
  RUN_TEST(test_light_sensor_error_keeps_the_screen_on);
  RUN_TEST(test_light_sensor_error_switches_a_dark_screen_back_on);
  RUN_TEST(test_light_sensor_error_restarts_the_dark_hold);
  RUN_TEST(test_dark_hold_across_the_millis_wrap);
  RUN_TEST(test_wake_across_the_millis_wrap);
  RUN_TEST(test_an_ended_wake_does_not_come_back_when_the_counter_wraps);
  return UNITY_END();
}
