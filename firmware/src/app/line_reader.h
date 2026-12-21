// Collects typed characters into one line for the serial commands. Plain C++ with
// no Arduino headers, so it can be unit-tested on a computer.
//
// - CR, LF, or both end a line. An empty line is ignored (this also swallows the
//   second half of CR+LF).
// - Backspace (0x08) and Delete (0x7F) remove the last character: the serial
//   monitor sends keys as they are typed, so typos arrive with their corrections.
// - A line that does not fit is not accepted as a command: line() is empty and
//   tooLong() is true.

#pragma once

#include <stddef.h>

class LineReader {
 public:
  // The longest line, with its terminating zero. Longer than "time YYYY-MM-DD
  // HH:MM:SS" (23 characters) with room for stray spaces.
  static constexpr size_t kCapacity = 40;

  // Takes one character. Returns true when a line is complete: read it with
  // line() before the next call.
  bool feed(char c);

  const char *line() const { return line_; }
  bool tooLong() const { return tooLong_; }

 private:
  char line_[kCapacity] = {};
  size_t length_ = 0;
  bool tooLong_ = false;
  bool lineDone_ = false;  // the last feed() returned true
};
