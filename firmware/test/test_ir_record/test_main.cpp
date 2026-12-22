// Unit tests of the stored form of a learned IR code (lib/aura_ir_store/ir_record).
// Run on the computer: pio test -e native
//
// These bytes stay in the flash of a device over firmware updates, so an accidental
// change of the format must fail a test, and a damaged record must never be used.

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <unity.h>

#include "ir_record.h"

extern "C" {
void setUp(void) {}
void tearDown(void) {}
}

namespace {

constexpr uint32_t kLibrary = 0x00020900;  // 2.9.0, as IRremoteESP8266 packs it

// Where the fields are in the stored bytes. Written out here on purpose, not taken from
// the code under test.
constexpr size_t kAtMagic = 0;
constexpr size_t kAtFormat = 4;
constexpr size_t kAtLibrary = 6;
constexpr size_t kAtSlot = 10;
constexpr size_t kAtPower = 11;
constexpr size_t kAtRawLength = 25;
constexpr size_t kAtData = 28;

// Room for records that are larger than allowed, for the range tests.
constexpr size_t kTestBufferSize = kIrRecordMaxSize + 64;

}  // namespace

void setText(IrRecord &record, const char *text) {
  size_t i = 0;
  for (; text[i] != '\0'; i++) record.description[i] = text[i];
  record.description[i] = '\0';
}

void setRaw(IrRecord &record, uint16_t length) {
  record.rawLength = length;
  for (uint16_t i = 0; i < length; i++) record.raw[i] = static_cast<uint16_t>(400 + i * 7);
}

// The small record whose bytes are written out in the format test: 61 bytes.
void makeSmall(IrRecord &record) {
  record.used = true;
  record.slot = AcCommand::On;
  record.protocol = 18;
  record.bits = 128;
  record.value = 0x0102030405060708ULL;
  record.stateLength = 2;
  record.state[0] = 0xAA;
  record.state[1] = 0xBB;
  record.rawLength = 12;
  record.raw[0] = 9000;
  record.raw[1] = 4500;
  for (int i = 2; i < 12; i++) record.raw[i] = 560;
  record.power = AcPowerState::On;
  setText(record, "On");
}

void expectSame(const IrRecord &a, const IrRecord &b) {
  TEST_ASSERT_TRUE(a.used);
  TEST_ASSERT_TRUE(b.used);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(a.slot), static_cast<int>(b.slot));
  TEST_ASSERT_EQUAL_INT(a.protocol, b.protocol);
  TEST_ASSERT_EQUAL_UINT32(a.bits, b.bits);
  TEST_ASSERT_TRUE(a.value == b.value);
  TEST_ASSERT_EQUAL_UINT32(a.stateLength, b.stateLength);
  TEST_ASSERT_EQUAL_UINT32(a.rawLength, b.rawLength);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(a.power), static_cast<int>(b.power));
  TEST_ASSERT_EQUAL_STRING(a.description, b.description);
  for (size_t i = 0; i < kIrRecordStateSize; i++) TEST_ASSERT_EQUAL_UINT32(a.state[i], b.state[i]);
  for (size_t i = 0; i < kIrRecordMaxTimings; i++) TEST_ASSERT_EQUAL_UINT32(a.raw[i], b.raw[i]);
}

void expectEmpty(const IrRecord &record) {
  TEST_ASSERT_FALSE(record.used);
  TEST_ASSERT_EQUAL_INT(-1, record.protocol);
  TEST_ASSERT_EQUAL_UINT32(0, record.bits);
  TEST_ASSERT_TRUE(record.value == 0);
  TEST_ASSERT_EQUAL_UINT32(0, record.stateLength);
  TEST_ASSERT_EQUAL_UINT32(0, record.rawLength);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(AcPowerState::Unknown), static_cast<int>(record.power));
  TEST_ASSERT_EQUAL_UINT32(0, record.description[0]);
  for (size_t i = 0; i < kIrRecordStateSize; i++) TEST_ASSERT_EQUAL_UINT32(0, record.state[i]);
  for (size_t i = 0; i < kIrRecordMaxTimings; i++) TEST_ASSERT_EQUAL_UINT32(0, record.raw[i]);
}

void expectRoundTrip(const IrRecord &record) {
  uint8_t bytes[kTestBufferSize] = {};
  size_t length = 0;
  TEST_ASSERT_TRUE(encodeIrRecord(record, kLibrary, bytes, sizeof(bytes), length));
  IrRecord out;
  TEST_ASSERT_EQUAL_INT(static_cast<int>(IrRecordResult::Ok),
                        static_cast<int>(decodeIrRecord(bytes, length, record.slot, kLibrary, out)));
  expectSame(record, out);
}

// Decodes and expects this reason, and that nothing of the record is left in out.
void expectRefused(IrRecordResult reason, const uint8_t *bytes, size_t length,
                   AcCommand slot = AcCommand::On, uint32_t library = kLibrary) {
  IrRecord out;
  makeSmall(out);  // something that must disappear
  TEST_ASSERT_EQUAL_INT(static_cast<int>(reason),
                        static_cast<int>(decodeIrRecord(bytes, length, slot, library, out)));
  expectEmpty(out);
}

size_t encodeSmall(uint8_t *bytes, size_t capacity) {
  IrRecord record;
  makeSmall(record);
  size_t length = 0;
  TEST_ASSERT_TRUE(encodeIrRecord(record, kLibrary, bytes, capacity, length));
  return length;
}

// Writes the right CRC again after a test changed a field.
void fixCrc(uint8_t *bytes, size_t length) {
  const uint32_t crc = irRecordCrc32(bytes, length - 4);
  for (int i = 0; i < 4; i++) bytes[length - 4 + i] = static_cast<uint8_t>(crc >> (8 * i));
}

// A record with these lengths, a correct total length, and a correct CRC, whatever the
// lengths are. The description is all 'x', with a zero at the end if terminated.
size_t buildRaw(uint8_t *bytes, uint8_t stateLength, uint16_t rawLength, uint8_t descriptionLength,
                bool terminated) {
  encodeSmall(bytes, kTestBufferSize);  // for the fields before the lengths
  bytes[24] = stateLength;
  bytes[25] = static_cast<uint8_t>(rawLength & 0xFF);
  bytes[26] = static_cast<uint8_t>(rawLength >> 8);
  bytes[27] = descriptionLength;
  size_t at = kAtData;
  for (size_t i = 0; i < stateLength + 2u * rawLength; i++) bytes[at++] = 1;
  for (size_t i = 0; i < descriptionLength; i++) bytes[at++] = 'x';
  if (terminated) bytes[at - 1] = 0;
  fixCrc(bytes, at + 4);
  return at + 4;
}

// ---------------------------------------------------------------- CRC and format

void test_crc32_of_the_check_text_is_the_known_value() {
  const uint8_t text[] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
  TEST_ASSERT_EQUAL_HEX32(0xCBF43926, irRecordCrc32(text, sizeof(text)));
}

// The expected bytes and the CRC were made with Python (struct and zlib), not with this code.
void test_the_bytes_of_a_record_do_not_change() {
  const uint8_t expected[61] = {
      0x41, 0x49, 0x52, 0x43,                          // magic "AIRC"
      0x01, 0x00,                                      // format version
      0x00, 0x09, 0x02, 0x00,                          // IR library 2.9.0
      0x01, 0x02,                                      // slot ON, power on
      0x12, 0x00, 0x80, 0x00,                          // protocol 18, 128 bits
      0x08, 0x07, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01,  // value
      0x02, 0x0C, 0x00, 0x03,                          // lengths: state, raw, description
      0xAA, 0xBB,                                      // state
      0x28, 0x23, 0x94, 0x11, 0x30, 0x02, 0x30, 0x02, 0x30, 0x02, 0x30, 0x02,
      0x30, 0x02, 0x30, 0x02, 0x30, 0x02, 0x30, 0x02, 0x30, 0x02, 0x30, 0x02,
      0x4F, 0x6E, 0x00,                                // "On"
      0x49, 0x41, 0x87, 0x20};                         // CRC-32
  uint8_t bytes[kTestBufferSize] = {};
  TEST_ASSERT_EQUAL_UINT32(sizeof(expected), encodeSmall(bytes, sizeof(bytes)));
  for (size_t i = 0; i < sizeof(expected); i++) TEST_ASSERT_EQUAL_HEX32(expected[i], bytes[i]);
}

void test_the_largest_record_is_2333_bytes() {
  TEST_ASSERT_EQUAL_UINT32(2333, kIrRecordMaxSize);
}

// ---------------------------------------------------------------- Round trips

void test_round_trip_of_a_state_protocol() {
  IrRecord record;
  makeSmall(record);
  record.value = 0;
  record.bits = 424;
  record.stateLength = kIrRecordStateSize;
  for (size_t i = 0; i < kIrRecordStateSize; i++) record.state[i] = static_cast<uint8_t>(255 - i);
  setRaw(record, 300);
  expectRoundTrip(record);
}

void test_round_trip_of_a_value_protocol() {
  IrRecord record;
  makeSmall(record);
  record.value = 0xFEDCBA9876543210ULL;
  record.bits = 64;
  record.stateLength = 0;
  record.state[0] = 0;
  record.state[1] = 0;
  expectRoundTrip(record);
}

void test_round_trip_of_an_unknown_protocol() {
  IrRecord record;
  record.used = true;
  record.slot = AcCommand::Off;
  record.protocol = -1;
  setRaw(record, 199);
  expectRoundTrip(record);  // no state, an empty description, power unknown
}

void test_round_trip_of_the_smallest_raw_length() {
  IrRecord record;
  makeSmall(record);
  setRaw(record, kIrRecordMinTimings);
  expectRoundTrip(record);
}

void test_round_trip_of_the_largest_record() {
  IrRecord record;
  makeSmall(record);
  record.stateLength = kIrRecordStateSize;
  for (size_t i = 0; i < kIrRecordStateSize; i++) record.state[i] = static_cast<uint8_t>(i + 1);
  setRaw(record, kIrRecordMaxTimings);
  record.raw[kIrRecordMaxTimings - 1] = 65535;
  for (size_t i = 0; i < kIrRecordDescriptionSize - 1; i++) record.description[i] = 'd';
  record.description[kIrRecordDescriptionSize - 1] = '\0';
  uint8_t bytes[kIrRecordMaxSize] = {};
  size_t length = 0;
  TEST_ASSERT_TRUE(encodeIrRecord(record, kLibrary, bytes, sizeof(bytes), length));
  TEST_ASSERT_EQUAL_UINT32(kIrRecordMaxSize, length);
  expectRoundTrip(record);
}

void test_round_trip_of_every_power_value_a_slot_allows() {
  IrRecord record;
  makeSmall(record);
  record.power = AcPowerState::On;
  expectRoundTrip(record);
  record.power = AcPowerState::Unknown;
  expectRoundTrip(record);
  record.slot = AcCommand::Off;
  expectRoundTrip(record);
  record.power = AcPowerState::Off;
  expectRoundTrip(record);
}

// ---------------------------------------------------------------- Refused records

void test_every_shortened_record_is_refused() {
  uint8_t bytes[kTestBufferSize] = {};
  const size_t full = encodeSmall(bytes, sizeof(bytes));
  for (size_t length = 0; length < full; length++) {
    // A copy of exactly this many bytes, with junk behind it, which must not be used.
    uint8_t cut[80] = {};
    for (size_t i = 0; i < sizeof(cut); i++) cut[i] = i < length ? bytes[i] : 0xEE;
    expectRefused(IrRecordResult::BadLength, cut, length);
  }
}

void test_a_record_with_extra_bytes_is_refused() {
  uint8_t bytes[kTestBufferSize] = {};
  const size_t length = encodeSmall(bytes, sizeof(bytes));
  expectRefused(IrRecordResult::BadLength, bytes, length + 1);
}

void test_a_null_record_is_refused() {
  expectRefused(IrRecordResult::BadLength, nullptr, 61);
}

void test_every_single_changed_byte_is_refused() {
  uint8_t bytes[kTestBufferSize] = {};
  const size_t length = encodeSmall(bytes, sizeof(bytes));
  const uint8_t masks[] = {0x01, 0x80, 0xFF};
  for (size_t i = 0; i < length; i++) {
    for (uint8_t mask : masks) {
      bytes[i] ^= mask;
      IrRecord out;
      makeSmall(out);
      TEST_ASSERT_FALSE(decodeIrRecord(bytes, length, AcCommand::On, kLibrary, out) ==
                        IrRecordResult::Ok);
      expectEmpty(out);
      bytes[i] ^= mask;
    }
  }
}

void test_a_wrong_magic_is_refused() {
  uint8_t bytes[kTestBufferSize] = {};
  const size_t length = encodeSmall(bytes, sizeof(bytes));
  bytes[kAtMagic] = 'X';
  fixCrc(bytes, length);
  expectRefused(IrRecordResult::BadMagic, bytes, length);
}

void test_an_unknown_format_version_is_refused() {
  uint8_t bytes[kTestBufferSize] = {};
  const size_t length = encodeSmall(bytes, sizeof(bytes));
  bytes[kAtFormat] = 2;
  fixCrc(bytes, length);
  expectRefused(IrRecordResult::UnknownFormat, bytes, length);
}

void test_a_wrong_crc_is_refused() {
  uint8_t bytes[kTestBufferSize] = {};
  const size_t length = encodeSmall(bytes, sizeof(bytes));
  bytes[kAtData] ^= 0x10;  // a state byte: everything else is right
  expectRefused(IrRecordResult::BadCrc, bytes, length);
}

void test_another_ir_library_version_is_refused() {
  uint8_t bytes[kTestBufferSize] = {};
  const size_t length = encodeSmall(bytes, sizeof(bytes));
  expectRefused(IrRecordResult::OtherLibrary, bytes, length, AcCommand::On, kLibrary + 1);
  bytes[kAtLibrary + 3] = 1;  // the highest byte counts too
  fixCrc(bytes, length);
  expectRefused(IrRecordResult::OtherLibrary, bytes, length);
}

void test_an_on_record_in_the_off_key_is_refused() {
  uint8_t bytes[kTestBufferSize] = {};
  const size_t length = encodeSmall(bytes, sizeof(bytes));
  expectRefused(IrRecordResult::WrongSlot, bytes, length, AcCommand::Off);
}

void test_an_off_record_in_the_on_key_is_refused() {
  IrRecord record;
  makeSmall(record);
  record.slot = AcCommand::Off;
  record.power = AcPowerState::Off;
  uint8_t bytes[kTestBufferSize] = {};
  size_t length = 0;
  TEST_ASSERT_TRUE(encodeIrRecord(record, kLibrary, bytes, sizeof(bytes), length));
  expectRefused(IrRecordResult::WrongSlot, bytes, length, AcCommand::On);
}

void test_a_slot_that_does_not_exist_is_refused() {
  uint8_t bytes[kTestBufferSize] = {};
  const size_t length = encodeSmall(bytes, sizeof(bytes));
  bytes[kAtSlot] = 2;
  fixCrc(bytes, length);
  expectRefused(IrRecordResult::WrongSlot, bytes, length);
}

void test_a_raw_length_below_the_minimum_is_refused() {
  uint8_t bytes[kTestBufferSize] = {};
  expectRefused(IrRecordResult::BadRawLength, bytes, buildRaw(bytes, 0, 11, 1, true));
  expectRefused(IrRecordResult::BadRawLength, bytes, buildRaw(bytes, 0, 0, 1, true));
}

void test_a_raw_length_above_1024_is_refused() {
  uint8_t bytes[kTestBufferSize] = {};
  expectRefused(IrRecordResult::BadRawLength, bytes, buildRaw(bytes, 0, 1025, 1, true));
}

// 65535 timings are announced, but the bytes are not there: nothing behind the end is read.
void test_a_raw_length_that_points_past_the_end_is_refused() {
  uint8_t bytes[kTestBufferSize] = {};
  const size_t length = encodeSmall(bytes, sizeof(bytes));
  bytes[kAtRawLength] = 0xFF;
  bytes[kAtRawLength + 1] = 0xFF;
  fixCrc(bytes, length);
  expectRefused(IrRecordResult::BadLength, bytes, length);
}

void test_a_state_longer_than_the_maximum_is_refused() {
  uint8_t bytes[kTestBufferSize] = {};
  expectRefused(IrRecordResult::BadStateLength, bytes,
                buildRaw(bytes, kIrRecordStateSize + 1, 12, 1, true));
}

void test_an_unknown_power_value_is_refused() {
  uint8_t bytes[kTestBufferSize] = {};
  const size_t length = encodeSmall(bytes, sizeof(bytes));
  bytes[kAtPower] = 3;
  fixCrc(bytes, length);
  expectRefused(IrRecordResult::BadPower, bytes, length);
}

void test_a_description_without_an_end_is_refused() {
  uint8_t bytes[kTestBufferSize] = {};
  expectRefused(IrRecordResult::BadDescription, bytes, buildRaw(bytes, 0, 12, 5, false));
  expectRefused(IrRecordResult::BadDescription, bytes, buildRaw(bytes, 0, 12, 0, false));
}

void test_a_description_that_is_too_long_is_refused() {
  uint8_t bytes[kTestBufferSize] = {};
  expectRefused(IrRecordResult::BadDescription, bytes,
                buildRaw(bytes, 0, 12, kIrRecordDescriptionSize + 1, true));
}

void test_a_description_that_ends_early_is_refused() {
  uint8_t bytes[kTestBufferSize] = {};
  const size_t length = buildRaw(bytes, 0, 12, 5, true);
  bytes[length - 4 - 3] = 0;  // a second zero, in the middle
  fixCrc(bytes, length);
  expectRefused(IrRecordResult::BadDescription, bytes, length);
}

// Such a code must never be sent: "ac on" would turn the AC off, or the reverse.
void test_a_code_that_contradicts_its_slot_is_refused() {
  uint8_t bytes[kTestBufferSize] = {};
  const size_t length = encodeSmall(bytes, sizeof(bytes));
  bytes[kAtPower] = static_cast<uint8_t>(AcPowerState::Off);
  fixCrc(bytes, length);
  expectRefused(IrRecordResult::ContradictsSlot, bytes, length);
  bytes[kAtPower] = static_cast<uint8_t>(AcPowerState::On);
  bytes[kAtSlot] = static_cast<uint8_t>(AcCommand::Off);
  fixCrc(bytes, length);
  expectRefused(IrRecordResult::ContradictsSlot, bytes, length, AcCommand::Off);
}

// ---------------------------------------------------------------- Encoding

void expectNotEncoded(const IrRecord &record) {
  uint8_t bytes[80] = {};
  size_t length = 99;
  TEST_ASSERT_FALSE(encodeIrRecord(record, kLibrary, bytes, sizeof(bytes), length));
  TEST_ASSERT_EQUAL_UINT32(0, length);
  for (size_t i = 0; i < sizeof(bytes); i++) TEST_ASSERT_EQUAL_UINT32(0, bytes[i]);
}

void test_a_buffer_that_is_too_small_gets_nothing() {
  IrRecord record;
  makeSmall(record);
  uint8_t bytes[80] = {};
  size_t length = 99;
  TEST_ASSERT_FALSE(encodeIrRecord(record, kLibrary, bytes, 60, length));
  TEST_ASSERT_EQUAL_UINT32(0, length);
  for (size_t i = 0; i < sizeof(bytes); i++) TEST_ASSERT_EQUAL_UINT32(0, bytes[i]);
  TEST_ASSERT_TRUE(encodeIrRecord(record, kLibrary, bytes, 61, length));  // exactly enough
}

void test_a_null_buffer_is_refused() {
  IrRecord record;
  makeSmall(record);
  size_t length = 99;
  TEST_ASSERT_FALSE(encodeIrRecord(record, kLibrary, nullptr, 100, length));
  TEST_ASSERT_EQUAL_UINT32(0, length);
}

void test_an_invalid_record_is_not_encoded() {
  IrRecord record;
  expectNotEncoded(record);  // unused

  makeSmall(record);
  record.rawLength = kIrRecordMinTimings - 1;
  expectNotEncoded(record);
  record.rawLength = kIrRecordMaxTimings + 1;
  expectNotEncoded(record);

  makeSmall(record);
  record.stateLength = kIrRecordStateSize + 1;
  expectNotEncoded(record);

  makeSmall(record);
  record.power = AcPowerState::Off;  // contradicts the ON slot
  expectNotEncoded(record);

  makeSmall(record);
  for (char &c : record.description) c = 'x';  // no end
  expectNotEncoded(record);
}

// ---------------------------------------------------------------- Comparing with stored bytes

void test_a_record_matches_its_own_bytes() {
  IrRecord record;
  makeSmall(record);
  uint8_t bytes[kTestBufferSize] = {};
  const size_t length = encodeSmall(bytes, sizeof(bytes));
  TEST_ASSERT_TRUE(irRecordMatches(record, kLibrary, bytes, length));
}

void test_a_record_does_not_match_any_changed_byte() {
  IrRecord record;
  makeSmall(record);
  uint8_t bytes[kTestBufferSize] = {};
  const size_t length = encodeSmall(bytes, sizeof(bytes));
  for (size_t i = 0; i < length; i++) {
    bytes[i] ^= 0x01;
    TEST_ASSERT_FALSE(irRecordMatches(record, kLibrary, bytes, length));
    bytes[i] ^= 0x01;
  }
}

void test_a_record_does_not_match_another_length_or_library_or_null() {
  IrRecord record;
  makeSmall(record);
  uint8_t bytes[kTestBufferSize] = {};
  const size_t length = encodeSmall(bytes, sizeof(bytes));
  TEST_ASSERT_FALSE(irRecordMatches(record, kLibrary, bytes, 0));
  TEST_ASSERT_FALSE(irRecordMatches(record, kLibrary, bytes, length - 1));
  TEST_ASSERT_FALSE(irRecordMatches(record, kLibrary, bytes, length + 1));
  TEST_ASSERT_FALSE(irRecordMatches(record, kLibrary + 1, bytes, length));
  TEST_ASSERT_FALSE(irRecordMatches(record, kLibrary, nullptr, length));
}

// ---------------------------------------------------------------- Texts

void test_every_result_has_its_own_text() {
  const IrRecordResult all[] = {
      IrRecordResult::Ok,           IrRecordResult::BadLength,     IrRecordResult::BadMagic,
      IrRecordResult::UnknownFormat, IrRecordResult::BadCrc,       IrRecordResult::OtherLibrary,
      IrRecordResult::WrongSlot,    IrRecordResult::BadRawLength,  IrRecordResult::BadStateLength,
      IrRecordResult::BadPower,     IrRecordResult::BadDescription, IrRecordResult::ContradictsSlot};
  for (size_t i = 0; i < sizeof(all) / sizeof(all[0]); i++) {
    TEST_ASSERT_TRUE(strcmp(irRecordResultText(all[i]), "?") != 0);
    for (size_t j = 0; j < i; j++) {
      TEST_ASSERT_TRUE(strcmp(irRecordResultText(all[i]), irRecordResultText(all[j])) != 0);
    }
  }
  TEST_ASSERT_EQUAL_STRING("?", irRecordResultText(static_cast<IrRecordResult>(200)));
}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_crc32_of_the_check_text_is_the_known_value);
  RUN_TEST(test_the_bytes_of_a_record_do_not_change);
  RUN_TEST(test_the_largest_record_is_2333_bytes);
  RUN_TEST(test_round_trip_of_a_state_protocol);
  RUN_TEST(test_round_trip_of_a_value_protocol);
  RUN_TEST(test_round_trip_of_an_unknown_protocol);
  RUN_TEST(test_round_trip_of_the_smallest_raw_length);
  RUN_TEST(test_round_trip_of_the_largest_record);
  RUN_TEST(test_round_trip_of_every_power_value_a_slot_allows);
  RUN_TEST(test_every_shortened_record_is_refused);
  RUN_TEST(test_a_record_with_extra_bytes_is_refused);
  RUN_TEST(test_a_null_record_is_refused);
  RUN_TEST(test_every_single_changed_byte_is_refused);
  RUN_TEST(test_a_wrong_magic_is_refused);
  RUN_TEST(test_an_unknown_format_version_is_refused);
  RUN_TEST(test_a_wrong_crc_is_refused);
  RUN_TEST(test_another_ir_library_version_is_refused);
  RUN_TEST(test_an_on_record_in_the_off_key_is_refused);
  RUN_TEST(test_an_off_record_in_the_on_key_is_refused);
  RUN_TEST(test_a_slot_that_does_not_exist_is_refused);
  RUN_TEST(test_a_raw_length_below_the_minimum_is_refused);
  RUN_TEST(test_a_raw_length_above_1024_is_refused);
  RUN_TEST(test_a_raw_length_that_points_past_the_end_is_refused);
  RUN_TEST(test_a_state_longer_than_the_maximum_is_refused);
  RUN_TEST(test_an_unknown_power_value_is_refused);
  RUN_TEST(test_a_description_without_an_end_is_refused);
  RUN_TEST(test_a_description_that_is_too_long_is_refused);
  RUN_TEST(test_a_description_that_ends_early_is_refused);
  RUN_TEST(test_a_code_that_contradicts_its_slot_is_refused);
  RUN_TEST(test_a_buffer_that_is_too_small_gets_nothing);
  RUN_TEST(test_a_null_buffer_is_refused);
  RUN_TEST(test_an_invalid_record_is_not_encoded);
  RUN_TEST(test_a_record_matches_its_own_bytes);
  RUN_TEST(test_a_record_does_not_match_any_changed_byte);
  RUN_TEST(test_a_record_does_not_match_another_length_or_library_or_null);
  RUN_TEST(test_every_result_has_its_own_text);
  return UNITY_END();
}
