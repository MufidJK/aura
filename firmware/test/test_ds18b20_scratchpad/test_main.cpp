// Unit tests of the DS18B20 scratchpad checks and decoding
// (lib/aura_outlet_probe/ds18b20_scratchpad.cpp). Run on the computer:
// pio test -e native
//
// Every scratchpad below is written out byte by byte. The CRC bytes were worked
// out with a separate CRC-8 (polynomial 0x8C, bits reversed), not with the code
// under test. Layout: temperature LSB, MSB, TH, TL, configuration, three
// reserved bytes, CRC. The configuration 0x7F is 12 bit, 0x5F 11 bit, 0x3F 10
// bit, and 0x1F 9 bit.

#include <stddef.h>
#include <stdint.h>

#include <unity.h>

#include "ds18b20_scratchpad.h"

// Unity looks for these two by their C names.
extern "C" {
void setUp(void) {}
void tearDown(void) {}
}

namespace {

// 0x0191 = 25.0625 C, 12 bit.
const uint8_t k25_0625[kScratchpadSize] = {0x91, 0x01, 0x4B, 0x46, 0x7F,
                                           0xFF, 0x0C, 0x10, 0x70};

#define ASSERT_RESULT(expected, actual) \
  TEST_ASSERT_EQUAL_INT_MESSAGE(static_cast<int>(expected), static_cast<int>(actual), #expected)

}  // namespace

// --- CRC-8 -------------------------------------------------------------------

void test_crc_of_the_maxim_an27_example_rom_is_a2() {
  // Maxim application note 27: ROM 02 1C B8 01 00 00 00, CRC A2.
  const uint8_t rom[7] = {0x02, 0x1C, 0xB8, 0x01, 0x00, 0x00, 0x00};
  TEST_ASSERT_EQUAL_HEX8(0xA2, dallasCrc8(rom, sizeof(rom)));
}

void test_crc_of_a_block_that_ends_with_its_own_crc_is_zero() {
  TEST_ASSERT_EQUAL_HEX8(0x00, dallasCrc8(k25_0625, kScratchpadSize));
}

void test_crc_of_no_data_is_zero() {
  TEST_ASSERT_EQUAL_HEX8(0x00, dallasCrc8(k25_0625, 0));
}

// --- Decoding ----------------------------------------------------------------

void test_0x0191_is_25_0625_degrees() {
  const ScratchpadReading reading = decodeScratchpad(k25_0625);
  ASSERT_RESULT(ProbeResult::Ok, reading.result);
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, 25.0625f, reading.temperatureC);
}

void test_0xff6f_is_minus_9_0625_degrees() {
  const uint8_t scratchpad[kScratchpadSize] = {0x6F, 0xFF, 0x4B, 0x46, 0x7F,
                                               0xFF, 0x0C, 0x10, 0xD5};
  const ScratchpadReading reading = decodeScratchpad(scratchpad);
  ASSERT_RESULT(ProbeResult::Ok, reading.result);
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, -9.0625f, reading.temperatureC);
}

void test_0xff5e_is_minus_10_125_degrees_and_out_of_range() {
  const uint8_t scratchpad[kScratchpadSize] = {0x5E, 0xFF, 0x4B, 0x46, 0x7F,
                                               0xFF, 0x0C, 0x10, 0x6A};
  ASSERT_RESULT(ProbeResult::OutOfRange, decodeScratchpad(scratchpad).result);
}

void test_minus_10_0_degrees_is_accepted() {
  const uint8_t scratchpad[kScratchpadSize] = {0x60, 0xFF, 0x4B, 0x46, 0x7F,
                                               0xFF, 0x0C, 0x10, 0x2F};
  const ScratchpadReading reading = decodeScratchpad(scratchpad);
  ASSERT_RESULT(ProbeResult::Ok, reading.result);
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, -10.0f, reading.temperatureC);
}

void test_0x0008_is_half_a_degree() {
  const uint8_t scratchpad[kScratchpadSize] = {0x08, 0x00, 0x4B, 0x46, 0x7F,
                                               0xFF, 0x0C, 0x10, 0xE2};
  const ScratchpadReading reading = decodeScratchpad(scratchpad);
  ASSERT_RESULT(ProbeResult::Ok, reading.result);
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.5f, reading.temperatureC);
}

void test_0x0550_is_the_power_on_value() {
  // 85.0 degrees C: what the chip holds before its first conversion.
  const uint8_t scratchpad[kScratchpadSize] = {0x50, 0x05, 0x4B, 0x46, 0x7F,
                                               0xFF, 0x0C, 0x10, 0x1C};
  ASSERT_RESULT(ProbeResult::PowerOnValue, decodeScratchpad(scratchpad).result);
}

void test_125_degrees_is_out_of_range() {
  const uint8_t scratchpad[kScratchpadSize] = {0xD0, 0x07, 0x4B, 0x46, 0x7F,
                                               0xFF, 0x0C, 0x10, 0xF4};
  ASSERT_RESULT(ProbeResult::OutOfRange, decodeScratchpad(scratchpad).result);
}

void test_60_0_degrees_is_accepted() {
  const uint8_t scratchpad[kScratchpadSize] = {0xC0, 0x03, 0x4B, 0x46, 0x7F,
                                               0xFF, 0x0C, 0x10, 0x54};
  const ScratchpadReading reading = decodeScratchpad(scratchpad);
  ASSERT_RESULT(ProbeResult::Ok, reading.result);
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, 60.0f, reading.temperatureC);
}

void test_60_0625_degrees_is_out_of_range() {
  const uint8_t scratchpad[kScratchpadSize] = {0xC1, 0x03, 0x4B, 0x46, 0x7F,
                                               0xFF, 0x0C, 0x10, 0x17};
  ASSERT_RESULT(ProbeResult::OutOfRange, decodeScratchpad(scratchpad).result);
}

// --- Bad scratchpads ---------------------------------------------------------

void test_one_flipped_bit_gives_a_crc_error() {
  uint8_t scratchpad[kScratchpadSize];
  for (size_t i = 0; i < kScratchpadSize; i++) scratchpad[i] = k25_0625[i];
  scratchpad[0] ^= 0x01;  // 0x91 becomes 0x90, the CRC byte is not changed
  ASSERT_RESULT(ProbeResult::CrcError, decodeScratchpad(scratchpad).result);
}

void test_a_flipped_bit_in_the_crc_byte_gives_a_crc_error() {
  uint8_t scratchpad[kScratchpadSize];
  for (size_t i = 0; i < kScratchpadSize; i++) scratchpad[i] = k25_0625[i];
  scratchpad[8] ^= 0x80;
  ASSERT_RESULT(ProbeResult::CrcError, decodeScratchpad(scratchpad).result);
}

void test_all_zeros_gives_all_zero() {
  // Zeros pass the CRC check, so this is told apart first.
  const uint8_t scratchpad[kScratchpadSize] = {};
  TEST_ASSERT_EQUAL_HEX8(0x00, dallasCrc8(scratchpad, kScratchpadSize));
  ASSERT_RESULT(ProbeResult::AllZero, decodeScratchpad(scratchpad).result);
}

void test_all_ones_gives_all_ones() {
  const uint8_t scratchpad[kScratchpadSize] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
                                               0xFF, 0xFF, 0xFF, 0xFF};
  ASSERT_RESULT(ProbeResult::AllOnes, decodeScratchpad(scratchpad).result);
}

// --- Lower resolutions -------------------------------------------------------

void test_12_bit_uses_every_bit() {
  // 0x0193 = 403 / 16 = 25.1875
  const uint8_t scratchpad[kScratchpadSize] = {0x93, 0x01, 0x4B, 0x46, 0x7F,
                                               0xFF, 0x0C, 0x10, 0xF6};
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, 25.1875f, decodeScratchpad(scratchpad).temperatureC);
}

void test_11_bit_ignores_the_lowest_bit() {
  // 0x0193 with the lowest bit cleared is 0x0192 = 402 / 16 = 25.125
  const uint8_t scratchpad[kScratchpadSize] = {0x93, 0x01, 0x4B, 0x46, 0x5F,
                                               0xFF, 0x0C, 0x10, 0x86};
  const ScratchpadReading reading = decodeScratchpad(scratchpad);
  ASSERT_RESULT(ProbeResult::Ok, reading.result);
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, 25.125f, reading.temperatureC);
}

void test_10_bit_ignores_the_lowest_2_bits() {
  // 0x0193 with the lowest 2 bits cleared is 0x0190 = 400 / 16 = 25.0
  const uint8_t scratchpad[kScratchpadSize] = {0x93, 0x01, 0x4B, 0x46, 0x3F,
                                               0xFF, 0x0C, 0x10, 0x16};
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, 25.0f, decodeScratchpad(scratchpad).temperatureC);
}

void test_9_bit_ignores_the_lowest_3_bits() {
  // 0x0197 with the lowest 3 bits cleared is 0x0190 = 400 / 16 = 25.0
  const uint8_t scratchpad[kScratchpadSize] = {0x97, 0x01, 0x4B, 0x46, 0x1F,
                                               0xFF, 0x0C, 0x10, 0x73};
  const ScratchpadReading reading = decodeScratchpad(scratchpad);
  ASSERT_RESULT(ProbeResult::Ok, reading.result);
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, 25.0f, reading.temperatureC);
}

void test_9_bit_negative_value_rounds_down() {
  // 0xFF6F (-9.0625 at 12 bit) with the lowest 3 bits cleared is 0xFF68 = -152 / 16.
  const uint8_t scratchpad[kScratchpadSize] = {0x6F, 0xFF, 0x4B, 0x46, 0x1F,
                                               0xFF, 0x0C, 0x10, 0x45};
  const ScratchpadReading reading = decodeScratchpad(scratchpad);
  ASSERT_RESULT(ProbeResult::Ok, reading.result);
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, -9.5f, reading.temperatureC);
}

// --- Texts -------------------------------------------------------------------

void test_every_result_has_a_text() {
  for (size_t i = 0; i < kProbeResultCount; i++) {
    const char *text = probeResultText(static_cast<ProbeResult>(i));
    TEST_ASSERT_NOT_NULL(text);
    TEST_ASSERT_TRUE(text[0] != '\0');
  }
}

void test_ok_and_crc_error_texts() {
  TEST_ASSERT_EQUAL_STRING("ok", probeResultText(ProbeResult::Ok));
  TEST_ASSERT_EQUAL_STRING("CRC error", probeResultText(ProbeResult::CrcError));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_crc_of_the_maxim_an27_example_rom_is_a2);
  RUN_TEST(test_crc_of_a_block_that_ends_with_its_own_crc_is_zero);
  RUN_TEST(test_crc_of_no_data_is_zero);
  RUN_TEST(test_0x0191_is_25_0625_degrees);
  RUN_TEST(test_0xff6f_is_minus_9_0625_degrees);
  RUN_TEST(test_0xff5e_is_minus_10_125_degrees_and_out_of_range);
  RUN_TEST(test_minus_10_0_degrees_is_accepted);
  RUN_TEST(test_0x0008_is_half_a_degree);
  RUN_TEST(test_0x0550_is_the_power_on_value);
  RUN_TEST(test_125_degrees_is_out_of_range);
  RUN_TEST(test_60_0_degrees_is_accepted);
  RUN_TEST(test_60_0625_degrees_is_out_of_range);
  RUN_TEST(test_one_flipped_bit_gives_a_crc_error);
  RUN_TEST(test_a_flipped_bit_in_the_crc_byte_gives_a_crc_error);
  RUN_TEST(test_all_zeros_gives_all_zero);
  RUN_TEST(test_all_ones_gives_all_ones);
  RUN_TEST(test_12_bit_uses_every_bit);
  RUN_TEST(test_11_bit_ignores_the_lowest_bit);
  RUN_TEST(test_10_bit_ignores_the_lowest_2_bits);
  RUN_TEST(test_9_bit_ignores_the_lowest_3_bits);
  RUN_TEST(test_9_bit_negative_value_rounds_down);
  RUN_TEST(test_every_result_has_a_text);
  RUN_TEST(test_ok_and_crc_error_texts);
  return UNITY_END();
}
