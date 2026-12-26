#include "screen_layout.h"

#include <string.h>

#include "font_metrics.h"

namespace {

// round(1024 * sin(a)) for a = 0, 3, 6, ... 90 degrees.
constexpr int16_t kSine[31] = {0,   54,  107, 160, 213, 265, 316, 367, 416, 465,  512,
                               558, 602, 644, 685, 724, 761, 796, 828, 859, 887,  912,
                               935, 955, 974, 989, 1002, 1012, 1018, 1022, 1024};

int sine(int degrees) {
  degrees %= 360;
  if (degrees < 0) degrees += 360;
  const int sign = degrees < 180 ? 1 : -1;
  degrees %= 180;
  if (degrees > 90) degrees = 180 - degrees;
  return sign * kSine[degrees / 3];
}

// value / 1024, rounded half away from zero.
int scaled(int value) { return (value + (value < 0 ? -512 : 512)) / 1024; }

const GlyphMetrics &glyph(uint8_t font, char c) {
  const GlyphMetrics *table = font == kBold18   ? kBold18Metrics
                              : font == kBold12 ? kBold12Metrics
                                                : kBold9Metrics;
  if (c < kFirstGlyph || c > kLastGlyph) c = '?';
  return table[c - kFirstGlyph];
}

ScreenItem *add(ScreenLayout &layout, DrawKind kind, bool white) {
  if (layout.count >= kMaxScreenItems) {
    if (layout.dropped < UINT8_MAX) layout.dropped++;
    return nullptr;
  }
  ScreenItem &item = layout.items[layout.count++];
  item = {};
  item.kind = kind;
  item.white = white;
  return &item;
}

}  // namespace

bool isText(const ScreenItem &item) {
  return item.kind == DrawKind::Text || item.kind == DrawKind::BoldText;
}

int boldWidth(uint8_t font, const char *text) {
  int width = 0;
  for (; *text != '\0'; text++) width += glyph(font, *text).advance;
  return width;
}

void ringDot(int cx, int cy, int radius, int degrees, int &x, int &y) {
  x = cx + scaled(radius * sine(degrees + 90));
  y = cy + scaled(radius * sine(degrees));
}

ScreenBox itemBox(const ScreenItem &item) {
  switch (item.kind) {
    case DrawKind::Text:
      return {item.x, item.y,
              item.x + static_cast<int>(strlen(item.text)) * kCharWidth * item.param,
              item.y + kCharHeight * item.param};
    case DrawKind::BoldText: {
      int top = 0;
      int bottom = 0;
      for (const char *c = item.text; *c != '\0'; c++) {
        const GlyphMetrics &metrics = glyph(item.param, *c);
        if (metrics.top < top) top = metrics.top;
        if (metrics.bottom > bottom) bottom = metrics.bottom;
      }
      return {item.x, item.y + top, item.x + boldWidth(item.param, item.text), item.y + bottom};
    }
    case DrawKind::Line:
    case DrawKind::DotLine:
      return {item.x < item.w ? item.x : item.w, item.y < item.h ? item.y : item.h,
              (item.x > item.w ? item.x : item.w) + 1, (item.y > item.h ? item.y : item.h) + 1};
    case DrawKind::Circle:
    case DrawKind::FillCircle:
      return {item.x - item.param, item.y - item.param, item.x + item.param + 1,
              item.y + item.param + 1};
    case DrawKind::DotRing:
      return {item.x - item.w, item.y - item.w, item.x + item.w + 1, item.y + item.w + 1};
    case DrawKind::Rect:
    case DrawKind::FillRect:
    case DrawKind::RoundRect:
    case DrawKind::FillRoundRect:
    case DrawKind::Bitmap:
      break;
  }
  return {item.x, item.y, item.x + item.w, item.y + item.h};
}

void addTextPart(ScreenLayout &layout, int x, int y, const char *text, size_t length, bool white,
                 uint8_t size) {
  while (length > 0 && *text == ' ') {
    text++;
    length--;
  }
  const int room = (kScreenWidth - x) / (kCharWidth * size);
  if (room <= 0) return;
  if (length > static_cast<size_t>(room)) length = static_cast<size_t>(room);
  if (length > kScreenColumns) length = kScreenColumns;
  if (length == 0) return;

  ScreenItem *item = add(layout, DrawKind::Text, white);
  if (item == nullptr) return;
  item->x = static_cast<int16_t>(x);
  item->y = static_cast<int16_t>(y);
  item->param = size;
  memcpy(item->text, text, length);
}

void addText(ScreenLayout &layout, int x, int y, const char *text, bool white, uint8_t size) {
  addTextPart(layout, x, y, text, strlen(text), white, size);
}

void addTextRight(ScreenLayout &layout, int right, int y, const char *text, bool white) {
  while (*text == ' ') text++;
  const int x = right - static_cast<int>(strlen(text)) * kCharWidth;
  addText(layout, x < 0 ? 0 : x, y, text, white);
}

void addBold(ScreenLayout &layout, int x, int baseline, uint8_t font, const char *text) {
  while (*text == ' ') text++;
  char cut[kScreenColumns + 1] = {};
  int width = 0;
  for (size_t i = 0; text[i] != '\0' && i < kScreenColumns; i++) {
    width += glyph(font, text[i]).advance;
    if (x + width > kScreenWidth) break;
    cut[i] = text[i];
  }
  if (cut[0] == '\0') return;

  ScreenItem *item = add(layout, DrawKind::BoldText, true);
  if (item == nullptr) return;
  item->x = static_cast<int16_t>(x);
  item->y = static_cast<int16_t>(baseline);
  item->param = font;
  memcpy(item->text, cut, sizeof(cut));
}

void addBoldCentred(ScreenLayout &layout, int baseline, uint8_t font, const char *text) {
  const int x = (kScreenWidth - boldWidth(font, text)) / 2;
  addBold(layout, x < 0 ? 0 : x, baseline, font, text);
}

void addShape(ScreenLayout &layout, DrawKind kind, int x, int y, int w, int h, bool white,
              uint8_t param) {
  ScreenItem *item = add(layout, kind, white);
  if (item == nullptr) return;
  item->x = static_cast<int16_t>(x);
  item->y = static_cast<int16_t>(y);
  item->w = static_cast<int16_t>(w);
  item->h = static_cast<int16_t>(h);
  item->param = param;
}

void addBitmap(ScreenLayout &layout, int x, int y, int w, int h, const uint8_t *bitmap,
               bool white) {
  ScreenItem *item = add(layout, DrawKind::Bitmap, white);
  if (item == nullptr) return;
  item->x = static_cast<int16_t>(x);
  item->y = static_cast<int16_t>(y);
  item->w = static_cast<int16_t>(w);
  item->h = static_cast<int16_t>(h);
  item->bitmap = bitmap;
}

bool sameScreen(const ScreenLayout &a, const ScreenLayout &b) {
  if (a.count != b.count) return false;
  for (size_t i = 0; i < a.count; i++) {
    const ScreenItem &p = a.items[i];
    const ScreenItem &q = b.items[i];
    if (p.kind != q.kind || p.white != q.white || p.x != q.x || p.y != q.y || p.w != q.w ||
        p.h != q.h || p.param != q.param || p.bitmap != q.bitmap || strcmp(p.text, q.text) != 0) {
      return false;
    }
  }
  return true;
}
