// Device-only file: skipped by the native unit-test build (pio test -e native).
#ifdef ARDUINO

#include "ir_store.h"

#include <Preferences.h>
#include <string.h>

#include <IRremoteESP8266.h>
#include <IRutils.h>

#include "ir_record.h"

// Space in flash. The "nvs" partition is 20 kB (default_16MB.csv): 5 pages of 126 entries
// of 32 bytes. NVS keeps one page free, so 4 x 126 = 504 entries can hold data.
//
//   One largest code: 2333 bytes = 73 entries, + 1 index entry, + 1 header entry for each
//   page it is spread over (at most 4)                                        =  78
//   Two codes, and the new copy of one that is being replaced (NVS writes the
//   new one before it erases the old one): 3 x 78                             = 234
//   WiFi stack (estimate): about 80 keys, 1 entry each, + about 60 for the
//   data of the larger ones (access point info, names, passwords, keys)       = 140
//   Radio calibration: a blob of 1904 bytes (60 + 2), 2 small values, and
//   the namespace                                                             =  65
//   Device ID (2), the namespaces "aura" and "aura_ir" (2)                    =   4
//                                                                       Total = 443
//
// 443 of 504: it fits, with about 60 entries to spare. The WiFi part is an estimate from
// the key names in the WiFi library, not a measurement. If the space ever runs out,
// save() returns false and the application says so.

static_assert(kIrRecordMinTimings == kIrMinTimings, "ir_record.h: kIrRecordMinTimings");
static_assert(kIrRecordMaxTimings == kIrCaptureBufferSize, "ir_record.h: kIrRecordMaxTimings");
static_assert(kIrRecordStateSize == kStateSizeMax, "ir_record.h: kIrRecordStateSize");
static_assert(kIrRecordDescriptionSize == kIrDescriptionSize,
              "ir_record.h: kIrRecordDescriptionSize");
static_assert(static_cast<int>(decode_type_t::UNKNOWN) == -1,
              "ir_record.h: protocol -1 must mean UNKNOWN");

namespace {

constexpr char kNamespace[] = "aura_ir";  // not "aura", which has the device ID
constexpr uint32_t kLibraryVersion = _IRREMOTEESP8266_VERSION;

// Static, because together they are larger than half of the stack of loop() (8 kB).
uint8_t buffer[kIrRecordMaxSize];
IrRecord record;

const char *keyOf(AcCommand slot) { return slot == AcCommand::On ? "on" : "off"; }

void recordFromCode(AcCommand slot, const IrCode &code) {
  irRecordClear(record);
  record.used = code.used;
  record.slot = slot;
  record.protocol = static_cast<int16_t>(code.protocol);
  record.bits = code.bits;
  record.value = code.value;
  if (hasACState(code.protocol)) {
    // Only the bytes that belong to the message: the rest of the capture is not cleared
    // by the library.
    size_t bytes = (code.bits + 7u) / 8u;
    if (bytes > kIrRecordStateSize) bytes = kIrRecordStateSize;
    record.stateLength = static_cast<uint8_t>(bytes);
    memcpy(record.state, code.state, bytes);
  }
  record.rawLength = code.rawLength;
  if (code.rawLength <= kIrRecordMaxTimings) {  // otherwise the encoder refuses it
    memcpy(record.raw, code.raw, code.rawLength * sizeof(code.raw[0]));
  }
  record.power = code.power;
  memcpy(record.description, code.description, sizeof(record.description));
}

void codeFromRecord(IrCode &code) {
  irCodeClear(code);
  code.protocol = static_cast<decode_type_t>(record.protocol);
  code.bits = record.bits;
  code.value = record.value;
  memcpy(code.state, record.state, sizeof(code.state));
  code.rawLength = record.rawLength;
  memcpy(code.raw, record.raw, sizeof(code.raw));
  code.power = record.power;
  memcpy(code.description, record.description, sizeof(code.description));
  code.used = record.used;
}

// The stored bytes of the key into the buffer. Their number, or 0 if there are none, they
// are too many, or the read failed.
size_t readStored(Preferences &preferences, const char *key) {
  if (!preferences.isKey(key)) return 0;
  return preferences.getBytes(key, buffer, sizeof(buffer));
}

}  // namespace

IrLoadResult IrStore::load(AcCommand slot, IrCode &code) {
  irCodeClear(code);
  Preferences preferences;
  if (!preferences.begin(kNamespace, false)) {
    return {IrLoadOutcome::Refused, "the flash storage could not be opened"};
  }
  const bool stored = preferences.isKey(keyOf(slot));
  const size_t length = stored ? readStored(preferences, keyOf(slot)) : 0;
  preferences.end();
  if (!stored) return {IrLoadOutcome::Nothing, ""};

  const IrRecordResult result = decodeIrRecord(buffer, length, slot, kLibraryVersion, record);
  if (result != IrRecordResult::Ok) return {IrLoadOutcome::Refused, irRecordResultText(result)};
  codeFromRecord(code);
  return {IrLoadOutcome::Found, ""};
}

bool IrStore::save(AcCommand slot, const IrCode &code) {
  recordFromCode(slot, code);
  const char *key = keyOf(slot);
  Preferences preferences;
  if (!preferences.begin(kNamespace, false)) return false;

  bool ok = irRecordMatches(record, kLibraryVersion, buffer, readStored(preferences, key));
  if (!ok) {
    size_t length = 0;
    ok = encodeIrRecord(record, kLibraryVersion, buffer, sizeof(buffer), length) &&
         preferences.putBytes(key, buffer, length) == length;
    // What counts is what is in flash now, not what the write said.
    if (ok) {
      ok = irRecordMatches(record, kLibraryVersion, buffer, readStored(preferences, key));
    }
  }
  preferences.end();
  return ok;
}

bool IrStore::forget() {
  Preferences preferences;
  if (!preferences.begin(kNamespace, false)) return false;
  bool gone = true;
  for (const AcCommand slot : {AcCommand::On, AcCommand::Off}) {
    const char *key = keyOf(slot);
    if (preferences.isKey(key)) preferences.remove(key);
    if (preferences.isKey(key)) gone = false;
  }
  preferences.end();
  return gone;
}

#endif  // ARDUINO
