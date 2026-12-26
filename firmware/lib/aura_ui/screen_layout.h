// The display list: what is on the OLED (128 x 64 pixels, one colour) as a fixed-size list
// of texts and simple shapes. Plain C++ with no Arduino or library headers, so layouts can
// be unit-tested on a computer. Display (display.h) draws the list with Adafruit GFX. No
// heap is used.

#pragma once

#include <stddef.h>
#include <stdint.h>

constexpr int kScreenWidth = 128;
constexpr int kScreenHeight = 64;
// The classic font: 6 x 8 pixels for each character, times the size.
constexpr int kCharWidth = 6;
constexpr int kCharHeight = 8;
// Characters in a line at size 1.
constexpr size_t kScreenColumns = kScreenWidth / kCharWidth;
// The busiest screens (Home asleep, a slide with its dots) use about 30.
constexpr size_t kMaxScreenItems = 48;

// The bold fonts: FreeSansBold at these point sizes.
constexpr uint8_t kBold9 = 9;
constexpr uint8_t kBold12 = 12;
constexpr uint8_t kBold18 = 18;

enum class DrawKind : uint8_t {
  Text,           // classic font; (x, y) top left, param = size 1 or 2
  BoldText,       // (x, y) left end of the baseline, param = kBold9, 12, or 18
  Line,           // from (x, y) to (w, h)
  Rect,           // outline; top left (x, y), size w x h
  FillRect,
  RoundRect,      // param = corner radius
  FillRoundRect,
  Circle,         // centre (x, y), param = radius
  FillCircle,
  Bitmap,         // top left (x, y), size w x h; only the set bits are drawn
  DotLine,        // a dot every param pixels from (x, y) to (w, h), level or upright
  DotRing,        // a circle of dots: centre (x, y), radius w, a dot every param degrees
};

struct ScreenItem {
  DrawKind kind;
  bool white;  // false: draws black, on something white
  int16_t x;
  int16_t y;
  int16_t w;
  int16_t h;
  uint8_t param;
  const uint8_t *bitmap;  // static data
  char text[kScreenColumns + 1];
};

struct ScreenLayout {
  uint8_t count;
  uint8_t dropped;  // items that did not fit in the list
  ScreenItem items[kMaxScreenItems];
};

// The pixels an item covers: left and top included, right and bottom not.
struct ScreenBox {
  int left;
  int top;
  int right;
  int bottom;
};
ScreenBox itemBox(const ScreenItem &item);

bool isText(const ScreenItem &item);

// The width of a text in a bold font: the sum of the advances of its characters.
int boldWidth(uint8_t font, const char *text);

// Degrees are a multiple of 3, from 0 (to the right) clockwise on the screen.
void ringDot(int cx, int cy, int radius, int degrees, int &x, int &y);

// Classic text. Spaces on the left (the padding of status_text.h) are skipped, and the
// text is cut at the right edge. An empty text is not added.
void addText(ScreenLayout &layout, int x, int y, const char *text, bool white = true,
             uint8_t size = 1);
void addTextPart(ScreenLayout &layout, int x, int y, const char *text, size_t length,
                 bool white, uint8_t size);
// Text that ends at the column before `right`.
void addTextRight(ScreenLayout &layout, int right, int y, const char *text, bool white = true);
// Bold text, cut at the right edge.
void addBold(ScreenLayout &layout, int x, int baseline, uint8_t font, const char *text);
void addBoldCentred(ScreenLayout &layout, int baseline, uint8_t font, const char *text);
void addShape(ScreenLayout &layout, DrawKind kind, int x, int y, int w, int h, bool white = true,
              uint8_t param = 0);
void addBitmap(ScreenLayout &layout, int x, int y, int w, int h, const uint8_t *bitmap,
               bool white = true);

// True if both screens look the same.
bool sameScreen(const ScreenLayout &a, const ScreenLayout &b);
