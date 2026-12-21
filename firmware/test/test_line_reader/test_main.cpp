// Unit tests of LineReader, which collects typed characters into one serial
// command line (src/app/line_reader.cpp). Run on the computer:
// pio test -e native

#include <stddef.h>
#include <string.h>

#include <unity.h>

#include "app/line_reader.h"

// Unity looks for these two by their C names.
extern "C" {
void setUp(void) {}
void tearDown(void) {}
}

namespace {

// Feeds the text, one character at a time. Returns how many times feed() said
// "a line is complete". The line itself is read with line() by the caller, so
// this is only for texts that end at most one line.
int feedText(LineReader &reader, const char *text) {
  int lines = 0;
  for (const char *p = text; *p != '\0'; p++) {
    if (reader.feed(*p)) lines++;
  }
  return lines;
}

// `count` copies of one character.
void feedRepeated(LineReader &reader, char c, size_t count) {
  for (size_t i = 0; i < count; i++) TEST_ASSERT_FALSE(reader.feed(c));
}

}  // namespace

void test_line_is_complete_at_the_line_feed() {
  LineReader reader;
  TEST_ASSERT_EQUAL_INT(0, feedText(reader, "time"));
  TEST_ASSERT_TRUE(reader.feed('\n'));
  TEST_ASSERT_EQUAL_STRING("time", reader.line());
  TEST_ASSERT_FALSE(reader.tooLong());
}

void test_line_is_complete_at_the_carriage_return() {
  LineReader reader;
  feedText(reader, "status");
  TEST_ASSERT_TRUE(reader.feed('\r'));
  TEST_ASSERT_EQUAL_STRING("status", reader.line());
}

void test_backspace_removes_the_last_character() {
  LineReader reader;
  feedText(reader, "ab\b");
  feedText(reader, "c");
  TEST_ASSERT_TRUE(reader.feed('\n'));
  TEST_ASSERT_EQUAL_STRING("ac", reader.line());
}

void test_delete_removes_the_last_character_too() {
  LineReader reader;
  feedText(reader, "ab");
  TEST_ASSERT_FALSE(reader.feed(0x7F));
  feedText(reader, "c");
  TEST_ASSERT_TRUE(reader.feed('\n'));
  TEST_ASSERT_EQUAL_STRING("ac", reader.line());
}

void test_several_backspaces_remove_several_characters() {
  LineReader reader;
  feedText(reader, "abcde\b\b\bxy");
  TEST_ASSERT_TRUE(reader.feed('\n'));
  TEST_ASSERT_EQUAL_STRING("abxy", reader.line());
}

void test_backspace_on_an_empty_line_does_nothing() {
  LineReader reader;
  feedText(reader, "\b\b");
  feedText(reader, "X");
  TEST_ASSERT_TRUE(reader.feed('\n'));
  TEST_ASSERT_EQUAL_STRING("X", reader.line());
}

void test_a_line_that_is_erased_completely_gives_no_line() {
  LineReader reader;
  feedText(reader, "ab\b\b");
  TEST_ASSERT_FALSE(reader.feed('\n'));
}

void test_carriage_return_and_line_feed_end_the_line_once() {
  LineReader reader;
  feedText(reader, "hi");
  TEST_ASSERT_TRUE(reader.feed('\r'));
  TEST_ASSERT_EQUAL_STRING("hi", reader.line());
  TEST_ASSERT_FALSE(reader.feed('\n'));  // the second half of CR+LF
}

void test_line_feed_and_carriage_return_end_the_line_once() {
  LineReader reader;
  feedText(reader, "hi");
  TEST_ASSERT_TRUE(reader.feed('\n'));
  TEST_ASSERT_EQUAL_STRING("hi", reader.line());
  TEST_ASSERT_FALSE(reader.feed('\r'));  // the second half of LF+CR
}

void test_the_next_line_works_after_carriage_return_and_line_feed() {
  LineReader reader;
  feedText(reader, "one\r\n");
  feedText(reader, "two");
  TEST_ASSERT_TRUE(reader.feed('\r'));
  TEST_ASSERT_EQUAL_STRING("two", reader.line());
}

void test_two_lines_in_a_row_give_two_lines() {
  LineReader reader;
  feedText(reader, "one");
  TEST_ASSERT_TRUE(reader.feed('\n'));
  TEST_ASSERT_EQUAL_STRING("one", reader.line());
  feedText(reader, "two");
  TEST_ASSERT_TRUE(reader.feed('\n'));
  TEST_ASSERT_EQUAL_STRING("two", reader.line());
}

void test_empty_lines_are_ignored() {
  LineReader reader;
  TEST_ASSERT_EQUAL_INT(0, feedText(reader, "\n\n\r\n\r"));
}

void test_39_characters_fit() {
  LineReader reader;
  feedRepeated(reader, 'x', 39);
  TEST_ASSERT_TRUE(reader.feed('\n'));
  TEST_ASSERT_EQUAL_UINT32(39, strlen(reader.line()));
  TEST_ASSERT_FALSE(reader.tooLong());
}

void test_the_time_command_fits() {
  LineReader reader;
  feedText(reader, "time 2026-12-22 09:30:00");
  TEST_ASSERT_TRUE(reader.feed('\n'));
  TEST_ASSERT_EQUAL_STRING("time 2026-12-22 09:30:00", reader.line());
}

void test_40_characters_are_too_long() {
  LineReader reader;
  feedRepeated(reader, 'x', 40);
  TEST_ASSERT_TRUE(reader.feed('\n'));
  TEST_ASSERT_TRUE(reader.tooLong());
  TEST_ASSERT_EQUAL_STRING("", reader.line());
}

void test_a_line_of_60_characters_is_refused_as_too_long() {
  LineReader reader;
  feedRepeated(reader, 'x', 60);
  TEST_ASSERT_TRUE(reader.feed('\n'));
  TEST_ASSERT_TRUE(reader.tooLong());
  // A cut-off line must not be taken for a command.
  TEST_ASSERT_EQUAL_STRING("", reader.line());
}

void test_the_next_line_works_after_a_line_that_was_too_long() {
  LineReader reader;
  feedRepeated(reader, 'x', 60);
  TEST_ASSERT_TRUE(reader.feed('\n'));

  feedText(reader, "ok");
  TEST_ASSERT_TRUE(reader.feed('\n'));
  TEST_ASSERT_EQUAL_STRING("ok", reader.line());
  TEST_ASSERT_FALSE(reader.tooLong());
}

void test_a_line_that_was_too_long_and_is_erased_again_gives_no_line() {
  LineReader reader;
  feedRepeated(reader, 'x', 60);
  feedRepeated(reader, '\b', 39);  // the 39 characters that were kept
  TEST_ASSERT_FALSE(reader.feed('\n'));
  TEST_ASSERT_FALSE(reader.tooLong());
}

void test_a_new_reader_has_an_empty_line() {
  LineReader reader;
  TEST_ASSERT_EQUAL_STRING("", reader.line());
  TEST_ASSERT_FALSE(reader.tooLong());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_line_is_complete_at_the_line_feed);
  RUN_TEST(test_line_is_complete_at_the_carriage_return);
  RUN_TEST(test_backspace_removes_the_last_character);
  RUN_TEST(test_delete_removes_the_last_character_too);
  RUN_TEST(test_several_backspaces_remove_several_characters);
  RUN_TEST(test_backspace_on_an_empty_line_does_nothing);
  RUN_TEST(test_a_line_that_is_erased_completely_gives_no_line);
  RUN_TEST(test_carriage_return_and_line_feed_end_the_line_once);
  RUN_TEST(test_line_feed_and_carriage_return_end_the_line_once);
  RUN_TEST(test_the_next_line_works_after_carriage_return_and_line_feed);
  RUN_TEST(test_two_lines_in_a_row_give_two_lines);
  RUN_TEST(test_empty_lines_are_ignored);
  RUN_TEST(test_39_characters_fit);
  RUN_TEST(test_the_time_command_fits);
  RUN_TEST(test_40_characters_are_too_long);
  RUN_TEST(test_a_line_of_60_characters_is_refused_as_too_long);
  RUN_TEST(test_the_next_line_works_after_a_line_that_was_too_long);
  RUN_TEST(test_a_line_that_was_too_long_and_is_erased_again_gives_no_line);
  RUN_TEST(test_a_new_reader_has_an_empty_line);
  return UNITY_END();
}
