// Unit tests of the fixed-width text for the screen and the serial log
// (lib/aura_ui/status_text.cpp). Run on the computer: pio test -e native
//
// Temperatures are in tenths of a degree, light in tenths of a lux, distances in
// centimetres. Short values are padded with spaces on the left, so that a
// screen line does not jump when a sensor fails.

#include <stdint.h>
#include <string.h>

#include <unity.h>

#include "status_text.h"

// Unity looks for these two by their C names.
extern "C" {
void setUp(void) {}
void tearDown(void) {}
}

namespace {

// Each helper formats into a buffer of kStatusTextSize, as the application does.
#define CHECK_TEMPERATURE(expected, valid, tenths)                       \
  do {                                                                   \
    char out[kStatusTextSize];                                           \
    formatTemperature(out, sizeof(out), (valid), (tenths));              \
    TEST_ASSERT_EQUAL_STRING((expected), out);                           \
  } while (0)

#define CHECK_HUMIDITY(expected, valid, percent)                         \
  do {                                                                   \
    char out[kStatusTextSize];                                           \
    formatHumidity(out, sizeof(out), (valid), (percent));                \
    TEST_ASSERT_EQUAL_STRING((expected), out);                           \
  } while (0)

#define CHECK_LUX(expected, valid, tenths)                               \
  do {                                                                   \
    char out[kStatusTextSize];                                           \
    formatLux(out, sizeof(out), (valid), (tenths));                      \
    TEST_ASSERT_EQUAL_STRING((expected), out);                           \
  } while (0)

#define CHECK_PROBE(expected, valid, tenths)                             \
  do {                                                                   \
    char out[kStatusTextSize];                                           \
    formatProbe(out, sizeof(out), (valid), (tenths));                    \
    TEST_ASSERT_EQUAL_STRING((expected), out);                           \
  } while (0)

#define CHECK_TIME(expected, valid, hour, minute)                        \
  do {                                                                   \
    char out[kStatusTextSize];                                           \
    formatTime(out, sizeof(out), (valid), (hour), (minute));             \
    TEST_ASSERT_EQUAL_STRING((expected), out);                           \
  } while (0)

#define CHECK_UPTIME(expected, seconds)                                  \
  do {                                                                   \
    char out[kStatusTextSize];                                           \
    formatUptime(out, sizeof(out), (seconds));                           \
    TEST_ASSERT_EQUAL_STRING((expected), out);                           \
  } while (0)

// stale, state, moving cm, still cm, detection cm
#define CHECK_RADAR(expected, stale, state, movingCm, stillCm, detectionCm)           \
  do {                                                                                \
    char out[kStatusTextSize];                                                        \
    formatRadar(out, sizeof(out), (stale), (state), (movingCm), (stillCm),            \
                (detectionCm));                                                       \
    TEST_ASSERT_EQUAL_STRING((expected), out);                                        \
  } while (0)

// state (the numeric PresenceState), seconds left until empty, degraded
#define CHECK_PRESENCE(expected, state, secondsLeft, degraded)                        \
  do {                                                                                \
    char out[kStatusTextSize];                                                        \
    formatPresence(out, sizeof(out), (state), (secondsLeft), (degraded));             \
    TEST_ASSERT_EQUAL_STRING((expected), out);                                        \
  } while (0)

}  // namespace

// --- Temperature -------------------------------------------------------------

void test_temperature_27_4() { CHECK_TEMPERATURE("27.4C", true, 274); }
void test_temperature_minus_2_5() { CHECK_TEMPERATURE("-2.5C", true, -25); }
void test_temperature_half_a_degree_is_padded() { CHECK_TEMPERATURE(" 0.5C", true, 5); }
void test_temperature_minus_half_a_degree() { CHECK_TEMPERATURE("-0.5C", true, -5); }
void test_temperature_zero() { CHECK_TEMPERATURE(" 0.0C", true, 0); }
void test_temperature_highest_shown_value() { CHECK_TEMPERATURE("99.9C", true, 999); }
void test_temperature_lowest_shown_value() { CHECK_TEMPERATURE("-9.9C", true, -99); }
void test_temperature_100_0_is_not_shown() { CHECK_TEMPERATURE("--.-C", true, 1000); }
void test_temperature_minus_10_0_is_not_shown() { CHECK_TEMPERATURE("--.-C", true, -100); }
void test_invalid_temperature_is_dashes() { CHECK_TEMPERATURE("--.-C", false, 274); }

// --- Humidity ----------------------------------------------------------------

void test_humidity_65_is_padded() { CHECK_HUMIDITY(" 65%", true, 65); }
void test_humidity_100() { CHECK_HUMIDITY("100%", true, 100); }
void test_humidity_0_is_padded_twice() { CHECK_HUMIDITY("  0%", true, 0); }
void test_humidity_101_is_not_shown() { CHECK_HUMIDITY(" --%", true, 101); }
void test_humidity_below_0_is_not_shown() { CHECK_HUMIDITY(" --%", true, -1); }
void test_invalid_humidity_is_dashes() { CHECK_HUMIDITY(" --%", false, 65); }

// --- Light -------------------------------------------------------------------

void test_lux_3_4_has_one_decimal() { CHECK_LUX("  3.4 lx", true, 34); }
void test_lux_9_9_has_one_decimal() { CHECK_LUX("  9.9 lx", true, 99); }
void test_lux_0_0() { CHECK_LUX("  0.0 lx", true, 0); }
void test_lux_10_is_a_whole_number() { CHECK_LUX("   10 lx", true, 100); }
void test_lux_123_is_a_whole_number() { CHECK_LUX("  123 lx", true, 1230); }
void test_lux_rounds_down_to_a_whole_number() { CHECK_LUX("   10 lx", true, 109); }
void test_lux_99999_is_the_highest_value() { CHECK_LUX("99999 lx", true, 999990); }
void test_lux_above_99999_is_clamped() { CHECK_LUX("99999 lx", true, 1000000); }
void test_lux_far_above_99999_is_clamped() { CHECK_LUX("99999 lx", true, INT32_MAX); }
void test_invalid_lux_is_dashes() { CHECK_LUX("   -- lx", false, 123); }
void test_negative_lux_is_dashes() { CHECK_LUX("   -- lx", true, -1); }

// --- Probe -------------------------------------------------------------------

void test_probe_12_3() { CHECK_PROBE("12.3C", true, 123); }
void test_probe_minus_half_a_degree() { CHECK_PROBE("-0.5C", true, -5); }
void test_invalid_probe_is_two_dashes_with_the_same_width() { CHECK_PROBE("   --", false, 123); }
void test_probe_out_of_the_shown_range_is_two_dashes() { CHECK_PROBE("   --", true, 1000); }

// --- Radar -------------------------------------------------------------------

void test_radar_moving_target() { CHECK_RADAR("moving 1.2m", false, 1, 120, 0, 0); }
void test_radar_still_target_rounds_85_cm_up_to_0_9_m() {
  CHECK_RADAR("still 0.9m", false, 2, 0, 85, 0);
}
void test_radar_still_target_rounds_84_cm_down_to_0_8_m() {
  CHECK_RADAR("still 0.8m", false, 2, 0, 84, 0);
}
void test_radar_both_shows_the_detection_distance() {
  CHECK_RADAR("both 1.0m", false, 3, 120, 85, 100);
}
void test_radar_target_at_0_cm() { CHECK_RADAR("moving 0.0m", false, 1, 0, 0, 0); }
void test_radar_with_no_target_says_none() { CHECK_RADAR("none", false, 0, 120, 85, 100); }
void test_radar_stale_says_question_mark() { CHECK_RADAR("radar ?", true, 1, 120, 0, 0); }
void test_radar_stale_with_no_target_says_question_mark() {
  CHECK_RADAR("radar ?", true, 0, 0, 0, 0);
}
void test_radar_unknown_state_code_says_question_mark() {
  CHECK_RADAR("radar ?", false, 4, 120, 85, 100);
  CHECK_RADAR("radar ?", false, 255, 120, 85, 100);
}

void test_longest_radar_text_is_13_characters() {
  char out[kStatusTextSize];
  formatRadar(out, sizeof(out), false, 1, 65535, 65535, 65535);
  TEST_ASSERT_EQUAL_STRING("moving 655.4m", out);
  TEST_ASSERT_EQUAL_UINT32(13, strlen(out));

  formatRadar(out, sizeof(out), false, 2, 65535, 65535, 65535);
  TEST_ASSERT_TRUE(strlen(out) <= 13);
  formatRadar(out, sizeof(out), false, 3, 65535, 65535, 65535);
  TEST_ASSERT_TRUE(strlen(out) <= 13);
}

// --- Time of day -------------------------------------------------------------

void test_time_14_32() { CHECK_TIME("14:32", true, 14, 32); }
void test_time_09_05_has_leading_zeros() { CHECK_TIME("09:05", true, 9, 5); }
void test_time_midnight() { CHECK_TIME("00:00", true, 0, 0); }
void test_time_23_59() { CHECK_TIME("23:59", true, 23, 59); }
void test_time_24_00_is_invalid() { CHECK_TIME("--:--", true, 24, 0); }
void test_time_with_minute_60_is_invalid() { CHECK_TIME("--:--", true, 0, 60); }
void test_invalid_time_is_dashes() { CHECK_TIME("--:--", false, 14, 32); }

// --- Uptime ------------------------------------------------------------------

void test_uptime_3_days_4_hours_12_minutes() { CHECK_UPTIME("3d 04:12", 274320u); }
void test_uptime_zero() { CHECK_UPTIME("0d 00:00", 0u); }
void test_uptime_under_a_minute_shows_zero_minutes() { CHECK_UPTIME("0d 00:00", 59u); }
void test_uptime_one_day() { CHECK_UPTIME("1d 00:00", 86400u); }
void test_uptime_23_hours_59_minutes() { CHECK_UPTIME("0d 23:59", 86340u); }

void test_longest_uptime_fits() {
  char out[kStatusTextSize];
  formatUptime(out, sizeof(out), UINT32_MAX);
  TEST_ASSERT_EQUAL_STRING("49710d 06:28", out);
  TEST_ASSERT_TRUE(strlen(out) < kStatusTextSize);
}

// --- Presence ----------------------------------------------------------------
// state: 0 unknown, 1 occupied, 2 leaving, 3 empty (PresenceState in lib/aura_presence)

void test_presence_unknown() { CHECK_PRESENCE("unknown", 0, 0, false); }
void test_presence_occupied() { CHECK_PRESENCE("occupied", 1, 0, false); }
void test_presence_empty() { CHECK_PRESENCE("empty", 3, 0, false); }
void test_presence_leaving_shows_the_minutes_left() { CHECK_PRESENCE("leaving 14m", 2, 840, false); }

void test_presence_unknown_occupied_and_empty_ignore_the_seconds_left() {
  CHECK_PRESENCE("unknown", 0, 840, false);
  CHECK_PRESENCE("occupied", 1, 840, false);
  CHECK_PRESENCE("empty", 3, 840, false);
}

void test_presence_leaving_rounds_the_minutes_up() {
  CHECK_PRESENCE("leaving 14m", 2, 840, false);  // exactly 14 minutes
  CHECK_PRESENCE("leaving 15m", 2, 841, false);  // one second more
  CHECK_PRESENCE("leaving 15m", 2, 900, false);
  CHECK_PRESENCE("leaving 2m", 2, 61, false);
  CHECK_PRESENCE("leaving 1m", 2, 60, false);
}

void test_presence_leaving_shows_at_least_one_minute() {
  CHECK_PRESENCE("leaving 1m", 2, 59, false);
  CHECK_PRESENCE("leaving 1m", 2, 1, false);
  CHECK_PRESENCE("leaving 1m", 2, 0, false);
}

void test_presence_leaving_with_the_longest_timeout_is_120_minutes() {
  CHECK_PRESENCE("leaving 120m", 2, 7200, false);
  CHECK_PRESENCE("leaving 100m", 2, 6000, false);
  CHECK_PRESENCE("leaving 99m", 2, 5940, false);
}

void test_presence_degraded_appends_out() {
  CHECK_PRESENCE("leaving 14m OUT", 2, 840, true);
  CHECK_PRESENCE("occupied OUT", 1, 0, true);
  CHECK_PRESENCE("unknown OUT", 0, 0, true);
  CHECK_PRESENCE("empty OUT", 3, 0, true);
}

void test_presence_not_degraded_has_no_out() {
  char out[kStatusTextSize];
  formatPresence(out, sizeof(out), 2, 840, false);
  TEST_ASSERT_NULL(strstr(out, "OUT"));
}

void test_presence_an_invalid_state_is_a_question_mark() {
  CHECK_PRESENCE("?", 4, 840, false);
  CHECK_PRESENCE("?", 255, 0, false);
  CHECK_PRESENCE("? OUT", 4, 0, true);
}

void test_presence_longest_text_is_cut_to_fit_the_buffer() {
  // "leaving 120m OUT" is 16 characters; kStatusTextSize holds 15 and the zero.
  char out[kStatusTextSize];
  formatPresence(out, sizeof(out), 2, 7200, true);
  TEST_ASSERT_EQUAL_STRING("leaving 120m OU", out);
  TEST_ASSERT_EQUAL_UINT32(kStatusTextSize - 1, strlen(out));
}

void test_presence_huge_seconds_do_not_overflow_and_are_cut() {
  char out[kStatusTextSize];
  formatPresence(out, sizeof(out), 2, UINT32_MAX, true);
  TEST_ASSERT_EQUAL_STRING("leaving 7158278", out);  // 71582789 minutes (rounded up), cut
  formatPresence(out, sizeof(out), 2, UINT32_MAX, false);
  TEST_ASSERT_EQUAL_STRING("leaving 7158278", out);
}

void test_presence_is_cut_in_a_short_buffer_and_terminated() {
  char buffer[16];
  memset(buffer, 'X', sizeof(buffer));
  formatPresence(buffer, 5, 1, 0, false);
  TEST_ASSERT_EQUAL_STRING("occu", buffer);
  TEST_ASSERT_EQUAL_INT('X', buffer[5]);  // nothing written past the 5 bytes
}

void test_presence_in_a_buffer_of_one_byte_gets_an_empty_string() {
  char buffer[4];
  memset(buffer, 'X', sizeof(buffer));
  formatPresence(buffer, 1, 3, 0, true);
  TEST_ASSERT_EQUAL_INT('\0', buffer[0]);
  TEST_ASSERT_EQUAL_INT('X', buffer[1]);
}

void test_presence_in_a_buffer_of_zero_bytes_is_not_touched_and_no_buffer_is_survived() {
  char buffer[4];
  memset(buffer, 'X', sizeof(buffer));
  formatPresence(buffer, 0, 1, 0, false);
  TEST_ASSERT_EQUAL_INT('X', buffer[0]);
  formatPresence(nullptr, 16, 1, 0, false);
  TEST_ASSERT_TRUE(true);
}

// --- Short buffers -----------------------------------------------------------

void test_temperature_is_cut_in_a_4_byte_buffer_and_terminated() {
  char buffer[8];
  memset(buffer, 'X', sizeof(buffer));
  formatTemperature(buffer, 4, true, 274);
  TEST_ASSERT_EQUAL_STRING("27.", buffer);
  TEST_ASSERT_EQUAL_INT('X', buffer[4]);  // nothing written past the 4 bytes
}

void test_padding_is_cut_too_in_a_short_buffer() {
  char buffer[8];
  memset(buffer, 'X', sizeof(buffer));
  formatHumidity(buffer, 3, true, 5);  // "  5%" needs 5 bytes
  TEST_ASSERT_EQUAL_STRING("  ", buffer);
  TEST_ASSERT_EQUAL_INT('X', buffer[3]);
}

void test_a_buffer_of_one_byte_gets_an_empty_string() {
  char buffer[4];
  memset(buffer, 'X', sizeof(buffer));
  formatTime(buffer, 1, true, 14, 32);
  TEST_ASSERT_EQUAL_INT('\0', buffer[0]);
  TEST_ASSERT_EQUAL_INT('X', buffer[1]);
}

void test_a_buffer_of_zero_bytes_is_not_touched() {
  char buffer[4];
  memset(buffer, 'X', sizeof(buffer));
  formatTemperature(buffer, 0, true, 274);
  formatUptime(buffer, 0, 100);
  TEST_ASSERT_EQUAL_INT('X', buffer[0]);
}

void test_no_buffer_is_survived() {
  formatTemperature(nullptr, 16, true, 274);
  formatRadar(nullptr, 16, false, 1, 120, 0, 0);
  formatUptime(nullptr, 16, 100);
  TEST_ASSERT_TRUE(true);
}

void test_every_formatter_terminates_in_a_4_byte_buffer() {
  char buffer[8];
  const size_t size = 4;
  auto check = [&buffer]() {
    TEST_ASSERT_NOT_NULL(memchr(buffer, '\0', 4));
    TEST_ASSERT_EQUAL_INT('X', buffer[4]);
    memset(buffer, 'X', sizeof(buffer));
  };
  memset(buffer, 'X', sizeof(buffer));
  formatTemperature(buffer, size, true, 274);
  check();
  formatHumidity(buffer, size, true, 65);
  check();
  formatLux(buffer, size, true, 1230);
  check();
  formatProbe(buffer, size, true, 123);
  check();
  formatRadar(buffer, size, false, 1, 120, 0, 0);
  check();
  formatTime(buffer, size, true, 14, 32);
  check();
  formatUptime(buffer, size, 274320u);
  check();
}

// --- formatAcLine: the AC line of the home page ------------------------------------

namespace {

// The AC line is up to 21 characters, so it needs kAcLineSize, not kStatusTextSize.
#define CHECK_AC_LINE(expected, learning, power, autoOn)                         \
  do {                                                                           \
    char out[kAcLineSize];                                                       \
    formatAcLine(out, sizeof(out), (learning), (power), (autoOn));               \
    TEST_ASSERT_EQUAL_STRING((expected), out);                                   \
  } while (0)

}  // namespace

void test_ac_line_for_each_power_state_with_auto_on() {
  CHECK_AC_LINE("AC on   auto on", false, 2, true);
  CHECK_AC_LINE("AC off  auto on", false, 1, true);
  CHECK_AC_LINE("AC ?    auto on", false, 0, true);
}

void test_ac_line_with_auto_off() {
  CHECK_AC_LINE("AC on   auto off", false, 2, false);
  CHECK_AC_LINE("AC off  auto off", false, 1, false);
  CHECK_AC_LINE("AC ?    auto off", false, 0, false);
}

void test_ac_line_while_learning_asks_to_press_the_remote_button() {
  CHECK_AC_LINE("AC learn: press btn", true, 2, true);
  CHECK_AC_LINE("AC learn: press btn", true, 0, false);
}

void test_ac_line_with_a_power_number_outside_the_list_is_a_question_mark() {
  CHECK_AC_LINE("AC ?    auto on", false, 3, true);
  CHECK_AC_LINE("AC ?    auto off", false, 255, false);
}

void test_ac_line_never_needs_more_than_21_characters() {
  for (int learning = 0; learning < 2; learning++) {
    for (int power = 0; power < 4; power++) {
      for (int autoOn = 0; autoOn < 2; autoOn++) {
        char out[kAcLineSize];
        formatAcLine(out, sizeof(out), learning != 0, static_cast<uint8_t>(power), autoOn != 0);
        TEST_ASSERT_TRUE(strlen(out) <= 21);
      }
    }
  }
  TEST_ASSERT_EQUAL_UINT32(22, kAcLineSize);
}

void test_ac_line_is_cut_in_a_short_buffer_and_terminated() {
  char out[8];
  memset(out, 'X', sizeof(out));
  formatAcLine(out, sizeof(out), false, 2, true);
  TEST_ASSERT_EQUAL_STRING("AC on  ", out);
}

void test_ac_line_in_a_buffer_of_one_byte_gets_an_empty_string() {
  char out[1] = {'X'};
  formatAcLine(out, sizeof(out), false, 2, true);
  TEST_ASSERT_EQUAL_STRING("", out);
}

void test_ac_line_with_no_buffer_or_a_size_of_zero_is_survived() {
  char out[2] = {'X', 'Y'};
  formatAcLine(out, 0, false, 2, true);
  TEST_ASSERT_EQUAL_INT('X', out[0]);
  formatAcLine(nullptr, 5, false, 2, true);
}

// --- The network line of the home page ---

NetStatus netStatus(bool wifiStored, bool wifiUp, bool mqttConfigured, bool mqttUp) {
  NetStatus status;
  status.wifiStored = wifiStored;
  status.wifiUp = wifiUp;
  status.mqttConfigured = mqttConfigured;
  status.mqttUp = mqttUp;
  return status;
}

void test_net_line_online_when_wifi_and_the_broker_are_up() {
  char out[kNetLineSize];
  formatNetLine(out, sizeof(out), netStatus(true, true, true, true));
  TEST_ASSERT_EQUAL_STRING("net: online", out);
}

void test_net_line_wifi_without_the_broker() {
  char out[kNetLineSize];
  formatNetLine(out, sizeof(out), netStatus(true, true, true, false));
  TEST_ASSERT_EQUAL_STRING("net: wifi, no mqtt", out);
}

void test_net_line_no_wifi_when_a_stored_wifi_is_not_connected() {
  char out[kNetLineSize];
  formatNetLine(out, sizeof(out), netStatus(true, false, true, false));
  TEST_ASSERT_EQUAL_STRING("net: no wifi", out);
}

void test_net_line_no_setup_when_no_wifi_is_stored() {
  char out[kNetLineSize];
  formatNetLine(out, sizeof(out), netStatus(false, false, true, false));
  TEST_ASSERT_EQUAL_STRING("net: no setup", out);
}

void test_net_line_off_when_the_wifi_is_up_but_there_are_no_secrets() {
  char out[kNetLineSize];
  formatNetLine(out, sizeof(out), netStatus(true, true, false, false));
  TEST_ASSERT_EQUAL_STRING("net: off (no secrets)", out);
}

void test_net_line_wifi_problems_come_before_the_missing_secrets() {
  // Nothing to fix about the broker until the WiFi works: show the WiFi step first.
  char out[kNetLineSize];
  formatNetLine(out, sizeof(out), netStatus(false, false, false, false));
  TEST_ASSERT_EQUAL_STRING("net: no setup", out);
  formatNetLine(out, sizeof(out), netStatus(true, false, false, false));
  TEST_ASSERT_EQUAL_STRING("net: no wifi", out);
}

void test_net_line_a_wifi_that_is_up_without_a_stored_login_counts_as_stored() {
  // The WiFi stack can be connected from a login that was just saved: up wins.
  char out[kNetLineSize];
  formatNetLine(out, sizeof(out), netStatus(false, true, true, true));
  TEST_ASSERT_EQUAL_STRING("net: online", out);
}

void test_net_line_a_connected_broker_is_not_shown_without_wifi() {
  char out[kNetLineSize];
  formatNetLine(out, sizeof(out), netStatus(true, false, true, true));
  TEST_ASSERT_EQUAL_STRING("net: no wifi", out);
}

void test_net_line_never_needs_more_than_21_characters() {
  for (int mask = 0; mask < 64; mask++) {
    char out[kNetLineSize];
    NetStatus status = netStatus((mask & 1) != 0, (mask & 2) != 0, (mask & 4) != 0, (mask & 8) != 0);
    status.mqttRefused = (mask & 16) != 0;
    status.mqttPlain = (mask & 32) != 0;
    formatNetLine(out, sizeof(out), status);
    TEST_ASSERT_TRUE(strlen(out) > 0);
    TEST_ASSERT_TRUE(strlen(out) <= 21);
    TEST_ASSERT_TRUE(strncmp(out, "net: ", 5) == 0);
  }
  TEST_ASSERT_EQUAL_UINT32(22, kNetLineSize);
}

void test_net_line_plain_mqtt_connected_shows_the_no_tls_marker() {
  char out[kNetLineSize];
  NetStatus status = netStatus(true, true, true, true);
  status.mqttPlain = true;
  formatNetLine(out, sizeof(out), status);
  TEST_ASSERT_EQUAL_STRING("net: mqtt ok (no TLS)", out);
  TEST_ASSERT_EQUAL_UINT32(21, strlen(out));
}

void test_net_line_plain_mqtt_not_connected_still_shows_the_no_tls_marker() {
  char out[kNetLineSize];
  NetStatus status = netStatus(true, true, true, false);
  status.mqttPlain = true;
  formatNetLine(out, sizeof(out), status);
  TEST_ASSERT_EQUAL_STRING("net: no mqtt (no TLS)", out);
}

void test_net_line_tls_mqtt_has_no_marker() {
  char out[kNetLineSize];
  NetStatus status = netStatus(true, true, true, true);
  status.mqttPlain = false;
  formatNetLine(out, sizeof(out), status);
  TEST_ASSERT_EQUAL_STRING("net: online", out);
}

void test_net_line_refused_broker_settings_are_shown() {
  char out[kNetLineSize];
  NetStatus status = netStatus(true, true, true, false);
  status.mqttRefused = true;
  formatNetLine(out, sizeof(out), status);
  TEST_ASSERT_EQUAL_STRING("net: off (bad config)", out);
}

void test_net_line_missing_secrets_come_before_refused_settings() {
  char out[kNetLineSize];
  NetStatus status = netStatus(true, true, false, false);
  status.mqttRefused = true;
  formatNetLine(out, sizeof(out), status);
  TEST_ASSERT_EQUAL_STRING("net: off (no secrets)", out);
}

void test_net_line_wifi_problems_come_before_the_plain_marker_and_refusal() {
  char out[kNetLineSize];
  NetStatus status = netStatus(true, false, true, true);
  status.mqttPlain = true;
  status.mqttRefused = true;
  formatNetLine(out, sizeof(out), status);
  TEST_ASSERT_EQUAL_STRING("net: no wifi", out);
}

void test_net_line_is_cut_in_a_short_buffer_and_terminated() {
  char out[8];
  formatNetLine(out, sizeof(out), netStatus(true, true, false, false));
  TEST_ASSERT_EQUAL_STRING("net: of", out);
}

void test_net_line_in_a_buffer_of_one_byte_gets_an_empty_string() {
  char out[1] = {'X'};
  formatNetLine(out, sizeof(out), netStatus(true, true, true, true));
  TEST_ASSERT_EQUAL_STRING("", out);
}

void test_net_line_with_no_buffer_or_a_size_of_zero_is_survived() {
  char out[2] = {'X', 'Y'};
  formatNetLine(out, 0, netStatus(true, true, true, true));
  TEST_ASSERT_EQUAL_INT('X', out[0]);
  formatNetLine(nullptr, 5, netStatus(true, true, true, true));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_temperature_27_4);
  RUN_TEST(test_temperature_minus_2_5);
  RUN_TEST(test_temperature_half_a_degree_is_padded);
  RUN_TEST(test_temperature_minus_half_a_degree);
  RUN_TEST(test_temperature_zero);
  RUN_TEST(test_temperature_highest_shown_value);
  RUN_TEST(test_temperature_lowest_shown_value);
  RUN_TEST(test_temperature_100_0_is_not_shown);
  RUN_TEST(test_temperature_minus_10_0_is_not_shown);
  RUN_TEST(test_invalid_temperature_is_dashes);
  RUN_TEST(test_humidity_65_is_padded);
  RUN_TEST(test_humidity_100);
  RUN_TEST(test_humidity_0_is_padded_twice);
  RUN_TEST(test_humidity_101_is_not_shown);
  RUN_TEST(test_humidity_below_0_is_not_shown);
  RUN_TEST(test_invalid_humidity_is_dashes);
  RUN_TEST(test_lux_3_4_has_one_decimal);
  RUN_TEST(test_lux_9_9_has_one_decimal);
  RUN_TEST(test_lux_0_0);
  RUN_TEST(test_lux_10_is_a_whole_number);
  RUN_TEST(test_lux_123_is_a_whole_number);
  RUN_TEST(test_lux_rounds_down_to_a_whole_number);
  RUN_TEST(test_lux_99999_is_the_highest_value);
  RUN_TEST(test_lux_above_99999_is_clamped);
  RUN_TEST(test_lux_far_above_99999_is_clamped);
  RUN_TEST(test_invalid_lux_is_dashes);
  RUN_TEST(test_negative_lux_is_dashes);
  RUN_TEST(test_probe_12_3);
  RUN_TEST(test_probe_minus_half_a_degree);
  RUN_TEST(test_invalid_probe_is_two_dashes_with_the_same_width);
  RUN_TEST(test_probe_out_of_the_shown_range_is_two_dashes);
  RUN_TEST(test_radar_moving_target);
  RUN_TEST(test_radar_still_target_rounds_85_cm_up_to_0_9_m);
  RUN_TEST(test_radar_still_target_rounds_84_cm_down_to_0_8_m);
  RUN_TEST(test_radar_both_shows_the_detection_distance);
  RUN_TEST(test_radar_target_at_0_cm);
  RUN_TEST(test_radar_with_no_target_says_none);
  RUN_TEST(test_radar_stale_says_question_mark);
  RUN_TEST(test_radar_stale_with_no_target_says_question_mark);
  RUN_TEST(test_radar_unknown_state_code_says_question_mark);
  RUN_TEST(test_longest_radar_text_is_13_characters);
  RUN_TEST(test_time_14_32);
  RUN_TEST(test_time_09_05_has_leading_zeros);
  RUN_TEST(test_time_midnight);
  RUN_TEST(test_time_23_59);
  RUN_TEST(test_time_24_00_is_invalid);
  RUN_TEST(test_time_with_minute_60_is_invalid);
  RUN_TEST(test_invalid_time_is_dashes);
  RUN_TEST(test_uptime_3_days_4_hours_12_minutes);
  RUN_TEST(test_uptime_zero);
  RUN_TEST(test_uptime_under_a_minute_shows_zero_minutes);
  RUN_TEST(test_uptime_one_day);
  RUN_TEST(test_uptime_23_hours_59_minutes);
  RUN_TEST(test_longest_uptime_fits);
  RUN_TEST(test_presence_unknown);
  RUN_TEST(test_presence_occupied);
  RUN_TEST(test_presence_empty);
  RUN_TEST(test_presence_leaving_shows_the_minutes_left);
  RUN_TEST(test_presence_unknown_occupied_and_empty_ignore_the_seconds_left);
  RUN_TEST(test_presence_leaving_rounds_the_minutes_up);
  RUN_TEST(test_presence_leaving_shows_at_least_one_minute);
  RUN_TEST(test_presence_leaving_with_the_longest_timeout_is_120_minutes);
  RUN_TEST(test_presence_degraded_appends_out);
  RUN_TEST(test_presence_not_degraded_has_no_out);
  RUN_TEST(test_presence_an_invalid_state_is_a_question_mark);
  RUN_TEST(test_presence_longest_text_is_cut_to_fit_the_buffer);
  RUN_TEST(test_presence_huge_seconds_do_not_overflow_and_are_cut);
  RUN_TEST(test_presence_is_cut_in_a_short_buffer_and_terminated);
  RUN_TEST(test_presence_in_a_buffer_of_one_byte_gets_an_empty_string);
  RUN_TEST(test_presence_in_a_buffer_of_zero_bytes_is_not_touched_and_no_buffer_is_survived);
  RUN_TEST(test_temperature_is_cut_in_a_4_byte_buffer_and_terminated);
  RUN_TEST(test_padding_is_cut_too_in_a_short_buffer);
  RUN_TEST(test_a_buffer_of_one_byte_gets_an_empty_string);
  RUN_TEST(test_a_buffer_of_zero_bytes_is_not_touched);
  RUN_TEST(test_no_buffer_is_survived);
  RUN_TEST(test_every_formatter_terminates_in_a_4_byte_buffer);
  RUN_TEST(test_ac_line_for_each_power_state_with_auto_on);
  RUN_TEST(test_ac_line_with_auto_off);
  RUN_TEST(test_ac_line_while_learning_asks_to_press_the_remote_button);
  RUN_TEST(test_ac_line_with_a_power_number_outside_the_list_is_a_question_mark);
  RUN_TEST(test_ac_line_never_needs_more_than_21_characters);
  RUN_TEST(test_ac_line_is_cut_in_a_short_buffer_and_terminated);
  RUN_TEST(test_ac_line_in_a_buffer_of_one_byte_gets_an_empty_string);
  RUN_TEST(test_ac_line_with_no_buffer_or_a_size_of_zero_is_survived);
  RUN_TEST(test_net_line_online_when_wifi_and_the_broker_are_up);
  RUN_TEST(test_net_line_wifi_without_the_broker);
  RUN_TEST(test_net_line_no_wifi_when_a_stored_wifi_is_not_connected);
  RUN_TEST(test_net_line_no_setup_when_no_wifi_is_stored);
  RUN_TEST(test_net_line_off_when_the_wifi_is_up_but_there_are_no_secrets);
  RUN_TEST(test_net_line_wifi_problems_come_before_the_missing_secrets);
  RUN_TEST(test_net_line_a_wifi_that_is_up_without_a_stored_login_counts_as_stored);
  RUN_TEST(test_net_line_a_connected_broker_is_not_shown_without_wifi);
  RUN_TEST(test_net_line_never_needs_more_than_21_characters);
  RUN_TEST(test_net_line_plain_mqtt_connected_shows_the_no_tls_marker);
  RUN_TEST(test_net_line_plain_mqtt_not_connected_still_shows_the_no_tls_marker);
  RUN_TEST(test_net_line_tls_mqtt_has_no_marker);
  RUN_TEST(test_net_line_refused_broker_settings_are_shown);
  RUN_TEST(test_net_line_missing_secrets_come_before_refused_settings);
  RUN_TEST(test_net_line_wifi_problems_come_before_the_plain_marker_and_refusal);
  RUN_TEST(test_net_line_is_cut_in_a_short_buffer_and_terminated);
  RUN_TEST(test_net_line_in_a_buffer_of_one_byte_gets_an_empty_string);
  RUN_TEST(test_net_line_with_no_buffer_or_a_size_of_zero_is_survived);
  return UNITY_END();
}
