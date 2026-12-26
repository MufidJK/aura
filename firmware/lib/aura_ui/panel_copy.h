// A copy of what the OLED panel shows, to send only the bytes that changed. Plain C++
// with no Arduino or library headers, so it can be unit-tested on a computer.
//
// A picture is laid out as in the SSD1306 (and in the Adafruit buffer): 8 pages of 128
// bytes, one byte for 8 pixels in a column.

#pragma once

#include <stddef.h>
#include <stdint.h>

constexpr uint8_t kPanelColumns = 128;
constexpr uint8_t kPanelPages = 8;
constexpr size_t kPanelBytes = static_cast<size_t>(kPanelColumns) * kPanelPages;

// The columns of one page that have to be sent, both included.
struct PageSpan {
  uint8_t first;
  uint8_t last;
};

class PanelCopy {
 public:
  // The panel may show anything: send everything.
  void forget() { known_ = false; }
  bool known() const { return known_; }
  // Every page was sent since forget().
  void markKnown() { known_ = true; }

  // The first page from fromPage on that differs from the panel, and its columns from the
  // first to the last changed one. A whole page while the copy is unknown.
  bool nextChange(const uint8_t *picture, uint8_t fromPage, uint8_t &page, PageSpan &span) const;

  // These columns of the page were sent.
  void sent(const uint8_t *picture, uint8_t page, const PageSpan &span);

 private:
  bool known_ = false;
  uint8_t copy_[kPanelBytes] = {};
};
