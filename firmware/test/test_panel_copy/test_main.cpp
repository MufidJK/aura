// Unit tests of PanelCopy: which bytes of a new picture must be sent to the OLED
// (lib/aura_ui/panel_copy.cpp). Run on the computer: pio test -e native
//
// The picture is laid out as in the SSD1306 and in the Adafruit buffer: 8 pages of 128
// bytes, one byte is 8 pixels in a column.

#include <stdint.h>
#include <string.h>

#include <unity.h>

#include "panel_copy.h"

// Unity looks for these two by their C names.
extern "C" {
void setUp(void) {}
void tearDown(void) {}
}

namespace {

uint8_t picture[kPanelBytes];

void clearPicture() { memset(picture, 0, sizeof(picture)); }

// Sends everything that differs, as the display does. Returns the number of pages sent.
int sendAll(PanelCopy &copy) {
  int pages = 0;
  uint8_t page = 0;
  uint8_t from = 0;
  PageSpan span = {};
  while (copy.nextChange(picture, from, page, span)) {
    copy.sent(picture, page, span);
    from = page + 1;
    pages++;
  }
  copy.markKnown();
  return pages;
}

}  // namespace

void test_at_the_start_the_copy_is_unknown_and_everything_is_sent() {
  clearPicture();
  PanelCopy copy;
  TEST_ASSERT_FALSE(copy.known());
  uint8_t page = 99;
  PageSpan span = {};
  for (uint8_t from = 0; from < kPanelPages; from++) {
    TEST_ASSERT_TRUE(copy.nextChange(picture, from, page, span));
    TEST_ASSERT_EQUAL_UINT8(from, page);
    TEST_ASSERT_EQUAL_UINT8(0, span.first);
    TEST_ASSERT_EQUAL_UINT8(kPanelColumns - 1, span.last);
  }
  TEST_ASSERT_FALSE(copy.nextChange(picture, kPanelPages, page, span));
  TEST_ASSERT_EQUAL_INT(kPanelPages, sendAll(copy));
  TEST_ASSERT_TRUE(copy.known());
}

void test_an_unchanged_picture_sends_nothing() {
  clearPicture();
  PanelCopy copy;
  sendAll(copy);
  uint8_t page = 0;
  PageSpan span = {};
  TEST_ASSERT_FALSE(copy.nextChange(picture, 0, page, span));
}

void test_one_changed_byte_is_one_page_and_one_column() {
  clearPicture();
  PanelCopy copy;
  sendAll(copy);
  picture[3 * kPanelColumns + 17] = 0x01;
  uint8_t page = 0;
  PageSpan span = {};
  TEST_ASSERT_TRUE(copy.nextChange(picture, 0, page, span));
  TEST_ASSERT_EQUAL_UINT8(3, page);
  TEST_ASSERT_EQUAL_UINT8(17, span.first);
  TEST_ASSERT_EQUAL_UINT8(17, span.last);
}

void test_the_range_goes_from_the_first_to_the_last_changed_column() {
  clearPicture();
  PanelCopy copy;
  sendAll(copy);
  picture[5 * kPanelColumns + 0] = 0xFF;
  picture[5 * kPanelColumns + 127] = 0xFF;
  uint8_t page = 0;
  PageSpan span = {};
  TEST_ASSERT_TRUE(copy.nextChange(picture, 0, page, span));
  TEST_ASSERT_EQUAL_UINT8(5, page);
  TEST_ASSERT_EQUAL_UINT8(0, span.first);
  TEST_ASSERT_EQUAL_UINT8(127, span.last);
}

void test_two_changed_pages_are_two_sends_in_order() {
  clearPicture();
  PanelCopy copy;
  sendAll(copy);
  picture[0] = 1;
  picture[kPanelBytes - 1] = 1;
  uint8_t page = 0;
  PageSpan span = {};
  TEST_ASSERT_TRUE(copy.nextChange(picture, 0, page, span));
  TEST_ASSERT_EQUAL_UINT8(0, page);
  TEST_ASSERT_TRUE(copy.nextChange(picture, 1, page, span));
  TEST_ASSERT_EQUAL_UINT8(7, page);
  TEST_ASSERT_EQUAL_UINT8(127, span.first);
  TEST_ASSERT_EQUAL_INT(2, sendAll(copy));
  TEST_ASSERT_EQUAL_INT(0, sendAll(copy));
}

void test_forget_sends_everything_again() {
  clearPicture();
  PanelCopy copy;
  sendAll(copy);
  copy.forget();
  TEST_ASSERT_FALSE(copy.known());
  TEST_ASSERT_EQUAL_INT(kPanelPages, sendAll(copy));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_at_the_start_the_copy_is_unknown_and_everything_is_sent);
  RUN_TEST(test_an_unchanged_picture_sends_nothing);
  RUN_TEST(test_one_changed_byte_is_one_page_and_one_column);
  RUN_TEST(test_the_range_goes_from_the_first_to_the_last_changed_column);
  RUN_TEST(test_two_changed_pages_are_two_sends_in_order);
  RUN_TEST(test_forget_sends_everything_again);
  return UNITY_END();
}
