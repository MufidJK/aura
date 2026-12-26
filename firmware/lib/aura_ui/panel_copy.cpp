#include "panel_copy.h"

#include <string.h>

bool PanelCopy::nextChange(const uint8_t *picture, uint8_t fromPage, uint8_t &page,
                           PageSpan &span) const {
  for (uint8_t candidate = fromPage; candidate < kPanelPages; candidate++) {
    const size_t start = static_cast<size_t>(candidate) * kPanelColumns;
    if (!known_) {
      page = candidate;
      span = {0, kPanelColumns - 1};
      return true;
    }
    int first = -1;
    int last = -1;
    for (int column = 0; column < kPanelColumns; column++) {
      if (picture[start + column] == copy_[start + column]) continue;
      if (first < 0) first = column;
      last = column;
    }
    if (first < 0) continue;
    page = candidate;
    span = {static_cast<uint8_t>(first), static_cast<uint8_t>(last)};
    return true;
  }
  return false;
}

void PanelCopy::sent(const uint8_t *picture, uint8_t page, const PageSpan &span) {
  const size_t start = static_cast<size_t>(page) * kPanelColumns + span.first;
  memcpy(copy_ + start, picture + start, static_cast<size_t>(span.last - span.first) + 1);
}
