#include "line_reader.h"

bool LineReader::feed(char c) {
  if (lineDone_) {
    // The caller has had its chance to read the finished line.
    lineDone_ = false;
    length_ = 0;
    tooLong_ = false;
    line_[0] = '\0';
  }

  if (c == '\b' || c == 0x7F) {
    if (length_ > 0) length_--;
    return false;
  }
  if (c != '\r' && c != '\n') {
    if (length_ < kCapacity - 1) {
      line_[length_++] = c;
    } else {
      tooLong_ = true;
    }
    return false;
  }

  if (length_ == 0) {
    tooLong_ = false;  // a cut-off line that was erased again
    return false;
  }
  // A cut-off line must not be accepted as a command.
  line_[tooLong_ ? 0 : length_] = '\0';
  lineDone_ = true;
  return true;
}
