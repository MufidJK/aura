// Unit tests of the LD2410 radar frame parser, the ACK readers, and the command
// builders (lib/aura_radar/). Run on the computer: pio test -e native
//
// The frames are written out byte by byte, as in the HLK-LD2410C serial protocol
// v1.00, so that a test does not depend on the code that it checks.

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <unity.h>

#include "ld2410_acks.h"
#include "ld2410_commands.h"
#include "ld2410_parser.h"

// Unity looks for these two by their C names.
extern "C" {
void setUp(void) {}
void tearDown(void) {}
}

namespace {

constexpr uint8_t kReportHeader[4] = {0xF4, 0xF3, 0xF2, 0xF1};
constexpr uint8_t kReportTail[4] = {0xF8, 0xF7, 0xF6, 0xF5};
constexpr uint8_t kAckHeader[4] = {0xFD, 0xFC, 0xFB, 0xFA};
constexpr uint8_t kAckTail[4] = {0x04, 0x03, 0x02, 0x01};

constexpr size_t kMaxFrame = 80;

// Header, 2-byte length of the data (little-endian), data, tail. Returns the
// frame length.
size_t makeFrame(uint8_t *out, const uint8_t *header, const uint8_t *data,
                 size_t dataLength, const uint8_t *tail) {
  size_t at = 0;
  for (size_t i = 0; i < 4; i++) out[at++] = header[i];
  out[at++] = static_cast<uint8_t>(dataLength & 0xFF);
  out[at++] = static_cast<uint8_t>(dataLength >> 8);
  for (size_t i = 0; i < dataLength; i++) out[at++] = data[i];
  for (size_t i = 0; i < 4; i++) out[at++] = tail[i];
  return at;
}

// Basic report: moving and still target, moving 120 cm energy 50, still 85 cm
// energy 40, detection distance 100 cm.
constexpr uint8_t kBasicReportData[13] = {
    0x02, 0xAA,             // basic report, head marker
    0x03,                   // moving and still
    0x78, 0x00, 0x32,       // moving distance 120 cm, energy 50
    0x55, 0x00, 0x28,       // still distance 85 cm, energy 40
    0x64, 0x00,             // detection distance 100 cm
    0x55, 0x00};            // tail marker, check byte

size_t makeBasicReport(uint8_t *out) {
  return makeFrame(out, kReportHeader, kBasicReportData, sizeof(kBasicReportData),
                   kReportTail);
}

// Engineering report: 35 data bytes, the first 11 and the last 2 as in a basic
// report, 22 bytes of per-gate data in between.
size_t makeEngineeringReport(uint8_t *out) {
  uint8_t data[35] = {};
  data[0] = 0x01;  // engineering report
  data[1] = 0xAA;
  data[2] = 0x02;                    // still target
  data[3] = 0x00; data[4] = 0x00;    // moving distance 0
  data[5] = 0x00;                    // moving energy 0
  data[6] = 0x96; data[7] = 0x00;    // still distance 150 cm
  data[8] = 0x46;                    // still energy 70
  data[9] = 0x96; data[10] = 0x00;   // detection distance 150 cm
  for (size_t i = 11; i < 33; i++) data[i] = static_cast<uint8_t>(i);
  data[33] = 0x55;
  data[34] = 0x00;
  return makeFrame(out, kReportHeader, data, sizeof(data), kReportTail);
}

// The engineering report of the protocol document, section 2.3.2: moving and still
// target, moving 30 cm energy 60, still 0 cm energy 57, detection distance 0 cm.
constexpr uint8_t kDocumentEngineeringFrame[45] = {
    0xF4, 0xF3, 0xF2, 0xF1, 0x23, 0x00,                    // header, 35 data bytes
    0x01, 0xAA,                                            // engineering report
    0x03, 0x1E, 0x00, 0x3C, 0x00, 0x00, 0x39, 0x00, 0x00,  // target data
    0x08, 0x08,                                            // farthest zones
    0x3C, 0x22, 0x05, 0x03, 0x03, 0x04, 0x03, 0x06, 0x05,  // moving energies
    0x00, 0x00, 0x39, 0x10, 0x13, 0x06, 0x06, 0x08, 0x04,  // still energies
    0x03, 0x05,                                            // extra bytes
    0x55, 0x00, 0xF8, 0xF7, 0xF6, 0xF5};

// Engineering report with this many data bytes (13 to 64) and the target data of
// kBasicReportData. Every byte after the target data is 7, except the last two.
size_t makeEngineeringReportOfLength(uint8_t *out, size_t dataLength) {
  uint8_t data[64];
  memset(data, 7, sizeof(data));
  memcpy(data, kBasicReportData, 11);
  data[0] = 0x01;
  data[dataLength - 2] = 0x55;
  data[dataLength - 1] = 0x00;
  return makeFrame(out, kReportHeader, data, dataLength, kReportTail);
}

// ACK of "read firmware version": command word 0x01A0, success, firmware type 0,
// version 1.07, build 0x22091516 (what the HLKRadarTool app shows as
// V1.07.22091516).
constexpr uint8_t kVersionAckData[12] = {0xA0, 0x01, 0x00, 0x00, 0x00, 0x00,
                                         0x07, 0x01, 0x16, 0x15, 0x09, 0x22};

size_t makeVersionAck(uint8_t *out) {
  return makeFrame(out, kAckHeader, kVersionAckData, sizeof(kVersionAckData), kAckTail);
}

struct Fed {
  int reports;
  int acks;
};

// Feeds bytes [from, to) and counts the frames that the parser reports.
Fed feedRange(Ld2410Parser &parser, const uint8_t *bytes, size_t from, size_t to) {
  Fed fed = {0, 0};
  for (size_t i = from; i < to; i++) {
    const RadarFrame frame = parser.feed(bytes[i]);
    if (frame == RadarFrame::Report) fed.reports++;
    if (frame == RadarFrame::Ack) fed.acks++;
  }
  return fed;
}

Fed feedAll(Ld2410Parser &parser, const uint8_t *bytes, size_t length) {
  return feedRange(parser, bytes, 0, length);
}

void assertNoZoneEnergies(const RadarReport &report) {
  TEST_ASSERT_FALSE(report.hasZoneEnergies);
  TEST_ASSERT_EACH_EQUAL_UINT8(0, report.movingZoneEnergy, kRadarGateCount);
  TEST_ASSERT_EACH_EQUAL_UINT8(0, report.stillZoneEnergy, kRadarGateCount);
}

void assertTargetDataOfBasicReport(const RadarReport &report) {
  TEST_ASSERT_EQUAL_UINT8(3, report.targetState);
  TEST_ASSERT_EQUAL_UINT16(120, report.movingDistanceCm);
  TEST_ASSERT_EQUAL_UINT8(50, report.movingEnergy);
  TEST_ASSERT_EQUAL_UINT16(85, report.stillDistanceCm);
  TEST_ASSERT_EQUAL_UINT8(40, report.stillEnergy);
  TEST_ASSERT_EQUAL_UINT16(100, report.detectionDistanceCm);
}

// Feeds a good 35-byte engineering report, then an engineering report of another
// length: it must be accepted, without energies.
void checkOtherLengthHasNoZoneEnergies(size_t dataLength) {
  uint8_t frame[kMaxFrame];
  const size_t length = makeEngineeringReportOfLength(frame, dataLength);

  Ld2410Parser fresh;
  TEST_ASSERT_EQUAL_INT(1, feedAll(fresh, frame, length).reports);
  TEST_ASSERT_TRUE(fresh.report().engineeringMode);
  assertTargetDataOfBasicReport(fresh.report());
  assertNoZoneEnergies(fresh.report());

  Ld2410Parser parser;
  feedAll(parser, kDocumentEngineeringFrame, sizeof(kDocumentEngineeringFrame));
  TEST_ASSERT_TRUE(parser.report().hasZoneEnergies);
  TEST_ASSERT_EQUAL_INT(1, feedAll(parser, frame, length).reports);
  TEST_ASSERT_TRUE(parser.report().engineeringMode);
  assertTargetDataOfBasicReport(parser.report());
  assertNoZoneEnergies(parser.report());
  TEST_ASSERT_EQUAL_UINT32(2, parser.reportCount());
  TEST_ASSERT_EQUAL_UINT32(0, parser.rejectedCount());
}

}  // namespace

// --- Report frames -----------------------------------------------------------

void test_new_parser_has_seen_nothing() {
  Ld2410Parser parser;
  TEST_ASSERT_EQUAL_UINT32(0, parser.reportCount());
  TEST_ASSERT_EQUAL_UINT32(0, parser.ackCount());
  TEST_ASSERT_EQUAL_UINT32(0, parser.rejectedCount());
  TEST_ASSERT_EQUAL_UINT8(0, parser.report().targetState);
}

void test_normal_report_frame_is_decoded() {
  uint8_t frame[kMaxFrame];
  const size_t length = makeBasicReport(frame);
  TEST_ASSERT_EQUAL_UINT32(23, length);

  Ld2410Parser parser;
  const Fed fed = feedAll(parser, frame, length);

  TEST_ASSERT_EQUAL_INT(1, fed.reports);
  TEST_ASSERT_EQUAL_INT(0, fed.acks);
  const RadarReport &report = parser.report();
  TEST_ASSERT_EQUAL_UINT8(3, report.targetState);
  TEST_ASSERT_EQUAL_UINT16(120, report.movingDistanceCm);
  TEST_ASSERT_EQUAL_UINT8(50, report.movingEnergy);
  TEST_ASSERT_EQUAL_UINT16(85, report.stillDistanceCm);
  TEST_ASSERT_EQUAL_UINT8(40, report.stillEnergy);
  TEST_ASSERT_EQUAL_UINT16(100, report.detectionDistanceCm);
  TEST_ASSERT_FALSE(report.engineeringMode);
  TEST_ASSERT_TRUE(report.hasTarget());
  TEST_ASSERT_EQUAL_STRING("moving+still", report.stateText());
  TEST_ASSERT_EQUAL_UINT32(1, parser.reportCount());
  TEST_ASSERT_EQUAL_UINT32(0, parser.rejectedCount());
}

void test_frame_is_reported_on_its_last_byte_only() {
  uint8_t frame[kMaxFrame];
  const size_t length = makeBasicReport(frame);
  Ld2410Parser parser;
  for (size_t i = 0; i + 1 < length; i++) {
    TEST_ASSERT_TRUE(parser.feed(frame[i]) == RadarFrame::None);
  }
  TEST_ASSERT_TRUE(parser.feed(frame[length - 1]) == RadarFrame::Report);
}

void test_engineering_report_frame_is_decoded() {
  uint8_t frame[kMaxFrame];
  const size_t length = makeEngineeringReport(frame);
  TEST_ASSERT_EQUAL_UINT32(45, length);

  Ld2410Parser parser;
  const Fed fed = feedAll(parser, frame, length);

  TEST_ASSERT_EQUAL_INT(1, fed.reports);
  const RadarReport &report = parser.report();
  TEST_ASSERT_TRUE(report.engineeringMode);
  TEST_ASSERT_EQUAL_UINT8(2, report.targetState);
  TEST_ASSERT_EQUAL_UINT16(0, report.movingDistanceCm);
  TEST_ASSERT_EQUAL_UINT8(0, report.movingEnergy);
  TEST_ASSERT_EQUAL_UINT16(150, report.stillDistanceCm);
  TEST_ASSERT_EQUAL_UINT8(70, report.stillEnergy);
  TEST_ASSERT_EQUAL_UINT16(150, report.detectionDistanceCm);
  TEST_ASSERT_EQUAL_STRING("still", report.stateText());
}

void test_engineering_report_of_the_protocol_document_gives_the_zone_energies() {
  const uint8_t moving[kRadarGateCount] = {60, 34, 5, 3, 3, 4, 3, 6, 5};
  const uint8_t still[kRadarGateCount] = {0, 0, 57, 16, 19, 6, 6, 8, 4};

  Ld2410Parser parser;
  const Fed fed =
      feedAll(parser, kDocumentEngineeringFrame, sizeof(kDocumentEngineeringFrame));

  TEST_ASSERT_EQUAL_INT(1, fed.reports);
  TEST_ASSERT_EQUAL_UINT32(0, parser.rejectedCount());
  const RadarReport &report = parser.report();
  TEST_ASSERT_TRUE(report.engineeringMode);
  TEST_ASSERT_EQUAL_UINT8(3, report.targetState);
  TEST_ASSERT_EQUAL_UINT16(30, report.movingDistanceCm);
  TEST_ASSERT_EQUAL_UINT8(60, report.movingEnergy);
  TEST_ASSERT_EQUAL_UINT16(0, report.stillDistanceCm);
  TEST_ASSERT_EQUAL_UINT8(57, report.stillEnergy);
  TEST_ASSERT_EQUAL_UINT16(0, report.detectionDistanceCm);
  TEST_ASSERT_TRUE(report.hasZoneEnergies);
  TEST_ASSERT_EQUAL_UINT8_ARRAY(moving, report.movingZoneEnergy, kRadarGateCount);
  TEST_ASSERT_EQUAL_UINT8_ARRAY(still, report.stillZoneEnergy, kRadarGateCount);
}

void test_basic_report_clears_the_zone_energies() {
  uint8_t frame[kMaxFrame];
  const size_t length = makeBasicReport(frame);

  Ld2410Parser parser;
  assertNoZoneEnergies(parser.report());  // before the first report
  feedAll(parser, kDocumentEngineeringFrame, sizeof(kDocumentEngineeringFrame));
  TEST_ASSERT_TRUE(parser.report().hasZoneEnergies);

  TEST_ASSERT_EQUAL_INT(1, feedAll(parser, frame, length).reports);
  TEST_ASSERT_FALSE(parser.report().engineeringMode);
  assertNoZoneEnergies(parser.report());
}

void test_engineering_report_of_34_bytes_is_valid_without_zone_energies() {
  checkOtherLengthHasNoZoneEnergies(34);
}

void test_engineering_report_of_36_bytes_is_valid_without_zone_energies() {
  checkOtherLengthHasNoZoneEnergies(36);
}

void test_target_data_is_the_same_in_both_report_types() {
  uint8_t basic[kMaxFrame];
  const size_t basicLength = makeBasicReport(basic);
  uint8_t engineering[kMaxFrame];
  const size_t engineeringLength = makeEngineeringReportOfLength(engineering, 35);

  Ld2410Parser parser;
  TEST_ASSERT_EQUAL_INT(1, feedAll(parser, basic, basicLength).reports);
  TEST_ASSERT_FALSE(parser.report().engineeringMode);
  assertTargetDataOfBasicReport(parser.report());

  TEST_ASSERT_EQUAL_INT(1, feedAll(parser, engineering, engineeringLength).reports);
  TEST_ASSERT_TRUE(parser.report().engineeringMode);
  TEST_ASSERT_TRUE(parser.report().hasZoneEnergies);
  assertTargetDataOfBasicReport(parser.report());
}

void test_frame_split_over_several_feed_calls_is_decoded_once() {
  uint8_t frame[kMaxFrame];
  const size_t length = makeBasicReport(frame);
  Ld2410Parser parser;

  TEST_ASSERT_EQUAL_INT(0, feedRange(parser, frame, 0, 3).reports);
  TEST_ASSERT_EQUAL_INT(0, feedRange(parser, frame, 3, 10).reports);
  TEST_ASSERT_EQUAL_INT(0, feedRange(parser, frame, 10, 22).reports);
  TEST_ASSERT_EQUAL_UINT32(0, parser.reportCount());
  TEST_ASSERT_EQUAL_INT(1, feedRange(parser, frame, 22, length).reports);

  TEST_ASSERT_EQUAL_UINT32(1, parser.reportCount());
  TEST_ASSERT_EQUAL_UINT16(120, parser.report().movingDistanceCm);
}

void test_two_frames_in_a_row_give_two_reports() {
  uint8_t stream[2 * kMaxFrame];
  const size_t length = makeBasicReport(stream);
  memcpy(stream + length, stream, length);

  Ld2410Parser parser;
  TEST_ASSERT_EQUAL_INT(2, feedAll(parser, stream, 2 * length).reports);
  TEST_ASSERT_EQUAL_UINT32(2, parser.reportCount());
}

void test_garbage_before_a_frame_is_skipped() {
  const uint8_t garbage[] = {0x00, 0x13, 0x37, 0xFF, 0x55, 0xAA};
  uint8_t frame[kMaxFrame];
  const size_t length = makeBasicReport(frame);

  Ld2410Parser parser;
  TEST_ASSERT_EQUAL_INT(0, feedAll(parser, garbage, sizeof(garbage)).reports);
  TEST_ASSERT_EQUAL_INT(1, feedAll(parser, frame, length).reports);
  TEST_ASSERT_EQUAL_UINT16(120, parser.report().movingDistanceCm);
  // Bytes that never looked like a header are not counted as rejected frames.
  TEST_ASSERT_EQUAL_UINT32(0, parser.rejectedCount());
}

void test_half_a_header_before_a_frame_does_not_hide_it() {
  uint8_t stream[kMaxFrame];
  stream[0] = 0xF4;  // the first byte of a header, then a whole frame
  const size_t length = makeBasicReport(stream + 1);

  Ld2410Parser parser;
  TEST_ASSERT_EQUAL_INT(1, feedAll(parser, stream, length + 1).reports);
  TEST_ASSERT_EQUAL_UINT16(120, parser.report().movingDistanceCm);
}

void test_wrong_header_is_not_a_frame_and_is_not_counted() {
  uint8_t frame[kMaxFrame];
  const size_t length = makeBasicReport(frame);
  frame[3] = 0xF0;  // the last header byte is wrong

  Ld2410Parser parser;
  TEST_ASSERT_EQUAL_INT(0, feedAll(parser, frame, length).reports);
  TEST_ASSERT_EQUAL_UINT32(0, parser.reportCount());
  // It never was a complete header, so it is not a "rejected frame".
  TEST_ASSERT_EQUAL_UINT32(0, parser.rejectedCount());
}

void test_wrong_tail_is_rejected_and_counted() {
  uint8_t frame[kMaxFrame];
  const size_t length = makeBasicReport(frame);
  frame[length - 1] = 0x00;  // the last tail byte is wrong

  Ld2410Parser parser;
  TEST_ASSERT_EQUAL_INT(0, feedAll(parser, frame, length).reports);
  TEST_ASSERT_EQUAL_UINT32(0, parser.reportCount());
  TEST_ASSERT_EQUAL_UINT32(1, parser.rejectedCount());
}

void test_parser_recovers_after_a_rejected_frame() {
  uint8_t stream[2 * kMaxFrame];
  const size_t length = makeBasicReport(stream);
  stream[length - 1] = 0x00;  // wrong tail
  makeBasicReport(stream + length);

  Ld2410Parser parser;
  TEST_ASSERT_EQUAL_INT(1, feedAll(parser, stream, 2 * length).reports);
  TEST_ASSERT_EQUAL_UINT32(1, parser.reportCount());
  TEST_ASSERT_EQUAL_UINT32(1, parser.rejectedCount());
}

void test_wrong_tail_marker_in_the_data_is_rejected_and_counted() {
  uint8_t data[13];
  memcpy(data, kBasicReportData, sizeof(data));
  data[11] = 0x56;  // must be 0x55
  uint8_t frame[kMaxFrame];
  const size_t length = makeFrame(frame, kReportHeader, data, sizeof(data), kReportTail);

  Ld2410Parser parser;
  TEST_ASSERT_EQUAL_INT(0, feedAll(parser, frame, length).reports);
  TEST_ASSERT_EQUAL_UINT32(1, parser.rejectedCount());
}

void test_missing_head_marker_is_rejected_and_counted() {
  uint8_t data[13];
  memcpy(data, kBasicReportData, sizeof(data));
  data[1] = 0xAB;  // must be 0xAA
  uint8_t frame[kMaxFrame];
  const size_t length = makeFrame(frame, kReportHeader, data, sizeof(data), kReportTail);

  Ld2410Parser parser;
  TEST_ASSERT_EQUAL_INT(0, feedAll(parser, frame, length).reports);
  TEST_ASSERT_EQUAL_UINT32(1, parser.rejectedCount());
}

void test_unknown_report_type_is_rejected_and_counted() {
  uint8_t data[13];
  memcpy(data, kBasicReportData, sizeof(data));
  data[0] = 0x03;  // only 0x01 (engineering) and 0x02 (basic) exist
  uint8_t frame[kMaxFrame];
  const size_t length = makeFrame(frame, kReportHeader, data, sizeof(data), kReportTail);

  Ld2410Parser parser;
  TEST_ASSERT_EQUAL_INT(0, feedAll(parser, frame, length).reports);
  TEST_ASSERT_EQUAL_UINT32(1, parser.rejectedCount());
}

void test_report_shorter_than_a_basic_report_is_rejected_and_counted() {
  uint8_t frame[kMaxFrame];
  const size_t length =
      makeFrame(frame, kReportHeader, kBasicReportData, 12, kReportTail);

  Ld2410Parser parser;
  TEST_ASSERT_EQUAL_INT(0, feedAll(parser, frame, length).reports);
  TEST_ASSERT_EQUAL_UINT32(1, parser.rejectedCount());
}

void test_data_longer_than_64_bytes_is_rejected_and_counted() {
  uint8_t data[65] = {};
  data[0] = 0x01;
  data[1] = 0xAA;
  data[63] = 0x55;
  uint8_t frame[kMaxFrame];
  const size_t length = makeFrame(frame, kReportHeader, data, sizeof(data), kReportTail);

  Ld2410Parser parser;
  TEST_ASSERT_EQUAL_INT(0, feedAll(parser, frame, length).reports);
  TEST_ASSERT_EQUAL_UINT32(1, parser.rejectedCount());
}

void test_state_text_covers_every_state() {
  TEST_ASSERT_EQUAL_STRING("none", radarStateText(0));
  TEST_ASSERT_EQUAL_STRING("moving", radarStateText(1));
  TEST_ASSERT_EQUAL_STRING("still", radarStateText(2));
  TEST_ASSERT_EQUAL_STRING("moving+still", radarStateText(3));
  TEST_ASSERT_EQUAL_STRING("unknown", radarStateText(4));
  TEST_ASSERT_EQUAL_STRING("unknown", radarStateText(255));
}

void test_only_states_1_to_3_have_a_target() {
  RadarReport report = {};
  report.targetState = 0;
  TEST_ASSERT_FALSE(report.hasTarget());
  report.targetState = 1;
  TEST_ASSERT_TRUE(report.hasTarget());
  report.targetState = 3;
  TEST_ASSERT_TRUE(report.hasTarget());
  report.targetState = 4;
  TEST_ASSERT_FALSE(report.hasTarget());
}

// --- ACK frames --------------------------------------------------------------

void test_version_ack_frame_is_decoded() {
  uint8_t frame[kMaxFrame];
  const size_t length = makeVersionAck(frame);

  Ld2410Parser parser;
  const Fed fed = feedAll(parser, frame, length);

  TEST_ASSERT_EQUAL_INT(0, fed.reports);
  TEST_ASSERT_EQUAL_INT(1, fed.acks);
  TEST_ASSERT_EQUAL_UINT32(1, parser.ackCount());
  const RadarAck &ack = parser.ack();
  TEST_ASSERT_EQUAL_HEX16(0x01A0, ack.commandWord);
  TEST_ASSERT_EQUAL_HEX16(kRadarCmdReadFirmwareVersion, ack.command());
  TEST_ASSERT_TRUE(ack.success());
  TEST_ASSERT_EQUAL_UINT8(8, ack.returnLength);
}

void test_version_ack_gives_the_version_text() {
  uint8_t frame[kMaxFrame];
  const size_t length = makeVersionAck(frame);
  Ld2410Parser parser;
  feedAll(parser, frame, length);

  RadarFirmwareVersion version = {};
  TEST_ASSERT_TRUE(parseFirmwareVersionAck(parser.ack(), version));
  TEST_ASSERT_EQUAL_UINT16(0, version.type);
  TEST_ASSERT_EQUAL_HEX16(0x0107, version.major);
  TEST_ASSERT_EQUAL_HEX32(0x22091516, version.minor);

  char text[kRadarVersionTextSize];
  formatFirmwareVersion(version, text, sizeof(text));
  TEST_ASSERT_EQUAL_STRING("V1.07.22091516", text);
}

void test_failed_ack_is_a_frame_but_not_a_success() {
  // The radar answers "read firmware version" with status 1 and no data.
  const uint8_t data[4] = {0xA0, 0x01, 0x01, 0x00};
  uint8_t frame[kMaxFrame];
  const size_t length = makeFrame(frame, kAckHeader, data, sizeof(data), kAckTail);

  Ld2410Parser parser;
  TEST_ASSERT_EQUAL_INT(1, feedAll(parser, frame, length).acks);
  TEST_ASSERT_FALSE(parser.ack().success());
  TEST_ASSERT_EQUAL_UINT8(0, parser.ack().returnLength);

  RadarFirmwareVersion version = {0xAAAA, 0xBBBB, 0xCCCCCCCC};
  TEST_ASSERT_FALSE(parseFirmwareVersionAck(parser.ack(), version));
  // The result is left untouched.
  TEST_ASSERT_EQUAL_HEX16(0xAAAA, version.type);
  TEST_ASSERT_EQUAL_HEX16(0xBBBB, version.major);
  TEST_ASSERT_EQUAL_HEX32(0xCCCCCCCC, version.minor);
}

void test_ack_of_another_command_is_not_a_version() {
  // Same data as the version ACK, but for "read parameters" (0x0161).
  uint8_t data[12];
  memcpy(data, kVersionAckData, sizeof(data));
  data[0] = 0x61;
  uint8_t frame[kMaxFrame];
  const size_t length = makeFrame(frame, kAckHeader, data, sizeof(data), kAckTail);

  Ld2410Parser parser;
  TEST_ASSERT_EQUAL_INT(1, feedAll(parser, frame, length).acks);
  RadarFirmwareVersion version = {};
  TEST_ASSERT_FALSE(parseFirmwareVersionAck(parser.ack(), version));
}

void test_version_ack_with_the_wrong_data_length_is_refused() {
  const uint8_t data[10] = {0xA0, 0x01, 0x00, 0x00, 0x00, 0x00,
                            0x07, 0x01, 0x16, 0x15};  // 6 bytes of data, not 8
  uint8_t frame[kMaxFrame];
  const size_t length = makeFrame(frame, kAckHeader, data, sizeof(data), kAckTail);

  Ld2410Parser parser;
  TEST_ASSERT_EQUAL_INT(1, feedAll(parser, frame, length).acks);
  RadarFirmwareVersion version = {};
  TEST_ASSERT_FALSE(parseFirmwareVersionAck(parser.ack(), version));
}

void test_ack_with_a_wrong_tail_is_rejected_and_counted() {
  uint8_t frame[kMaxFrame];
  const size_t length = makeVersionAck(frame);
  frame[length - 1] = 0x00;

  Ld2410Parser parser;
  TEST_ASSERT_EQUAL_INT(0, feedAll(parser, frame, length).acks);
  TEST_ASSERT_EQUAL_UINT32(1, parser.rejectedCount());
}

void test_command_frame_without_the_ack_bit_is_rejected_and_counted() {
  // What AURA itself sends is not an answer, so an echo of it is not accepted.
  uint8_t command[kRadarMaxCommandLength];
  const size_t length = buildReadFirmwareVersionCommand(command, sizeof(command));
  TEST_ASSERT_EQUAL_UINT32(12, length);

  Ld2410Parser parser;
  TEST_ASSERT_EQUAL_INT(0, feedAll(parser, command, length).acks);
  TEST_ASSERT_EQUAL_UINT32(1, parser.rejectedCount());
}

void test_parameters_ack_is_decoded() {
  // Return data: 0xAA, highest gate 8, highest moving gate 8, highest still gate
  // 8, 9 moving sensitivities, 9 still sensitivities, no-one duration 5 s.
  const uint8_t data[28] = {
      0x61, 0x01, 0x00, 0x00,  // command word 0x0161, success
      0xAA, 0x08, 0x08, 0x08,
      0x32, 0x32, 0x28, 0x1E, 0x14, 0x0F, 0x0F, 0x0F, 0x0F,  // moving
      0x00, 0x00, 0x28, 0x28, 0x1E, 0x1E, 0x14, 0x14, 0x14,  // still
      0x05, 0x00};
  uint8_t frame[kMaxFrame];
  const size_t length = makeFrame(frame, kAckHeader, data, sizeof(data), kAckTail);

  Ld2410Parser parser;
  TEST_ASSERT_EQUAL_INT(1, feedAll(parser, frame, length).acks);
  RadarParameters parameters = {};
  TEST_ASSERT_TRUE(parseParametersAck(parser.ack(), parameters));
  TEST_ASSERT_EQUAL_UINT8(8, parameters.maxDistanceGate);
  TEST_ASSERT_EQUAL_UINT8(8, parameters.maxMovingGate);
  TEST_ASSERT_EQUAL_UINT8(8, parameters.maxStillGate);
  TEST_ASSERT_EQUAL_UINT8(0x32, parameters.movingSensitivity[0]);
  TEST_ASSERT_EQUAL_UINT8(0x0F, parameters.movingSensitivity[8]);
  TEST_ASSERT_EQUAL_UINT8(0x00, parameters.stillSensitivity[0]);
  TEST_ASSERT_EQUAL_UINT8(0x28, parameters.stillSensitivity[2]);
  TEST_ASSERT_EQUAL_UINT8(0x14, parameters.stillSensitivity[8]);
  TEST_ASSERT_EQUAL_UINT16(5, parameters.unoccupiedDurationS);
}

void test_parameters_ack_with_the_wrong_length_is_refused() {
  // The highest gate says 8, so 24 bytes follow; only 23 are there.
  const uint8_t data[27] = {
      0x61, 0x01, 0x00, 0x00,
      0xAA, 0x08, 0x08, 0x08,
      0x32, 0x32, 0x28, 0x1E, 0x14, 0x0F, 0x0F, 0x0F, 0x0F,
      0x00, 0x00, 0x28, 0x28, 0x1E, 0x1E, 0x14, 0x14,
      0x05, 0x00};
  uint8_t frame[kMaxFrame];
  const size_t length = makeFrame(frame, kAckHeader, data, sizeof(data), kAckTail);

  Ld2410Parser parser;
  TEST_ASSERT_EQUAL_INT(1, feedAll(parser, frame, length).acks);
  RadarParameters parameters = {};
  TEST_ASSERT_FALSE(parseParametersAck(parser.ack(), parameters));
}

// --- Commands, byte for byte -------------------------------------------------

void test_enable_config_command_bytes() {
  const uint8_t expected[] = {0xFD, 0xFC, 0xFB, 0xFA, 0x04, 0x00, 0xFF, 0x00,
                              0x01, 0x00, 0x04, 0x03, 0x02, 0x01};
  uint8_t buffer[kRadarMaxCommandLength];
  const size_t length = buildEnableConfigCommand(buffer, sizeof(buffer));
  TEST_ASSERT_EQUAL_UINT32(sizeof(expected), length);
  TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, buffer, sizeof(expected));
}

void test_end_config_command_bytes() {
  const uint8_t expected[] = {0xFD, 0xFC, 0xFB, 0xFA, 0x02, 0x00,
                              0xFE, 0x00, 0x04, 0x03, 0x02, 0x01};
  uint8_t buffer[kRadarMaxCommandLength];
  const size_t length = buildEndConfigCommand(buffer, sizeof(buffer));
  TEST_ASSERT_EQUAL_UINT32(sizeof(expected), length);
  TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, buffer, sizeof(expected));
}

void test_read_firmware_version_command_bytes() {
  const uint8_t expected[] = {0xFD, 0xFC, 0xFB, 0xFA, 0x02, 0x00,
                              0xA0, 0x00, 0x04, 0x03, 0x02, 0x01};
  uint8_t buffer[kRadarMaxCommandLength];
  const size_t length = buildReadFirmwareVersionCommand(buffer, sizeof(buffer));
  TEST_ASSERT_EQUAL_UINT32(sizeof(expected), length);
  TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, buffer, sizeof(expected));
}

void test_read_parameters_command_bytes() {
  const uint8_t expected[] = {0xFD, 0xFC, 0xFB, 0xFA, 0x02, 0x00,
                              0x61, 0x00, 0x04, 0x03, 0x02, 0x01};
  uint8_t buffer[kRadarMaxCommandLength];
  const size_t length = buildReadParametersCommand(buffer, sizeof(buffer));
  TEST_ASSERT_EQUAL_UINT32(sizeof(expected), length);
  TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, buffer, sizeof(expected));
}

void test_enable_engineering_mode_command_bytes() {
  const uint8_t expected[] = {0xFD, 0xFC, 0xFB, 0xFA, 0x02, 0x00,
                              0x62, 0x00, 0x04, 0x03, 0x02, 0x01};
  uint8_t buffer[kRadarMaxCommandLength];
  const size_t length = buildEnableEngineeringModeCommand(buffer, sizeof(buffer));
  TEST_ASSERT_EQUAL_UINT32(sizeof(expected), length);
  TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, buffer, sizeof(expected));
}

void test_command_does_not_fit_in_a_buffer_that_is_one_byte_too_small() {
  uint8_t buffer[kRadarMaxCommandLength];
  memset(buffer, 0xEE, sizeof(buffer));
  TEST_ASSERT_EQUAL_UINT32(0, buildEnableConfigCommand(buffer, 13));
  TEST_ASSERT_EQUAL_UINT32(0, buildEndConfigCommand(buffer, 11));
  TEST_ASSERT_EQUAL_UINT32(0, buildReadFirmwareVersionCommand(buffer, 11));
  TEST_ASSERT_EQUAL_UINT32(0, buildReadParametersCommand(buffer, 11));
  TEST_ASSERT_EQUAL_UINT32(0, buildEnableEngineeringModeCommand(buffer, 11));
  // Nothing was written.
  for (size_t i = 0; i < sizeof(buffer); i++) TEST_ASSERT_EQUAL_HEX8(0xEE, buffer[i]);
}

void test_command_without_a_buffer_gives_zero() {
  TEST_ASSERT_EQUAL_UINT32(0, buildEnableConfigCommand(nullptr, 20));
  TEST_ASSERT_EQUAL_UINT32(0, buildEndConfigCommand(nullptr, 20));
}

void test_command_in_an_exactly_sized_buffer_does_not_write_past_it() {
  uint8_t buffer[kRadarMaxCommandLength + 1];
  memset(buffer, 0xEE, sizeof(buffer));
  TEST_ASSERT_EQUAL_UINT32(14, buildEnableConfigCommand(buffer, 14));
  TEST_ASSERT_EQUAL_HEX8(0xEE, buffer[14]);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_new_parser_has_seen_nothing);
  RUN_TEST(test_normal_report_frame_is_decoded);
  RUN_TEST(test_frame_is_reported_on_its_last_byte_only);
  RUN_TEST(test_engineering_report_frame_is_decoded);
  RUN_TEST(test_engineering_report_of_the_protocol_document_gives_the_zone_energies);
  RUN_TEST(test_basic_report_clears_the_zone_energies);
  RUN_TEST(test_engineering_report_of_34_bytes_is_valid_without_zone_energies);
  RUN_TEST(test_engineering_report_of_36_bytes_is_valid_without_zone_energies);
  RUN_TEST(test_target_data_is_the_same_in_both_report_types);
  RUN_TEST(test_frame_split_over_several_feed_calls_is_decoded_once);
  RUN_TEST(test_two_frames_in_a_row_give_two_reports);
  RUN_TEST(test_garbage_before_a_frame_is_skipped);
  RUN_TEST(test_half_a_header_before_a_frame_does_not_hide_it);
  RUN_TEST(test_wrong_header_is_not_a_frame_and_is_not_counted);
  RUN_TEST(test_wrong_tail_is_rejected_and_counted);
  RUN_TEST(test_parser_recovers_after_a_rejected_frame);
  RUN_TEST(test_wrong_tail_marker_in_the_data_is_rejected_and_counted);
  RUN_TEST(test_missing_head_marker_is_rejected_and_counted);
  RUN_TEST(test_unknown_report_type_is_rejected_and_counted);
  RUN_TEST(test_report_shorter_than_a_basic_report_is_rejected_and_counted);
  RUN_TEST(test_data_longer_than_64_bytes_is_rejected_and_counted);
  RUN_TEST(test_state_text_covers_every_state);
  RUN_TEST(test_only_states_1_to_3_have_a_target);
  RUN_TEST(test_version_ack_frame_is_decoded);
  RUN_TEST(test_version_ack_gives_the_version_text);
  RUN_TEST(test_failed_ack_is_a_frame_but_not_a_success);
  RUN_TEST(test_ack_of_another_command_is_not_a_version);
  RUN_TEST(test_version_ack_with_the_wrong_data_length_is_refused);
  RUN_TEST(test_ack_with_a_wrong_tail_is_rejected_and_counted);
  RUN_TEST(test_command_frame_without_the_ack_bit_is_rejected_and_counted);
  RUN_TEST(test_parameters_ack_is_decoded);
  RUN_TEST(test_parameters_ack_with_the_wrong_length_is_refused);
  RUN_TEST(test_enable_config_command_bytes);
  RUN_TEST(test_end_config_command_bytes);
  RUN_TEST(test_read_firmware_version_command_bytes);
  RUN_TEST(test_read_parameters_command_bytes);
  RUN_TEST(test_enable_engineering_mode_command_bytes);
  RUN_TEST(test_command_does_not_fit_in_a_buffer_that_is_one_byte_too_small);
  RUN_TEST(test_command_without_a_buffer_gives_zero);
  RUN_TEST(test_command_in_an_exactly_sized_buffer_does_not_write_past_it);
  return UNITY_END();
}
