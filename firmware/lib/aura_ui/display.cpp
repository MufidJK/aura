// Device-only file: skipped by the native unit-test build (pio test -e native).
#ifdef ARDUINO

#include "display.h"

#include <Adafruit_SSD1306.h>
// GNU FreeFont, shipped with Adafruit GFX (see firmware/README.md).
#include <Fonts/FreeSansBold12pt7b.h>
#include <Fonts/FreeSansBold18pt7b.h>
#include <Fonts/FreeSansBold9pt7b.h>

namespace {

constexpr int8_t kOledNoResetPin = -1;
// The first byte of a transmission: commands or picture data follow (SSD1306 datasheet).
constexpr uint8_t kControlCommand = 0x00;
constexpr uint8_t kControlData = 0x40;
// The picture bytes in one transmission: the Wire driver of the ESP32 buffers
// I2C_BUFFER_LENGTH bytes, and the first one is the control byte.
constexpr size_t kChunkBytes = I2C_BUFFER_LENGTH - 1;

const GFXfont *boldFont(uint8_t size) {
  if (size == kBold18) return &FreeSansBold18pt7b;
  if (size == kBold12) return &FreeSansBold12pt7b;
  return &FreeSansBold9pt7b;
}

}  // namespace

bool Display::answers() const {
  if (wire_ == nullptr) return false;
  wire_->beginTransmission(address_);
  return wire_->endTransmission() == 0;
}

bool Display::start() {
  // No reset pin, and the bus is already started with our pins (reset = false,
  // periphBegin = false), the same call as in the block 3 test. begin() does not send a
  // picture, but it switches the panel on.
  ready_ = oled_->begin(SSD1306_SWITCHCAPVCC, address_, false, false);
  powered_ = true;
  sleeping_ = false;
  sending_ = false;
  haveLast_ = false;
  copy_.forget();
  if (!ready_) return false;
  // Off again until it holds a whole picture: its memory has an old or random one. This
  // is not "asleep": a button press at boot acts as usual.
  const uint8_t off = SSD1306_DISPLAYOFF;
  if (!command(&off, 1)) {
    lose();
    return false;
  }
  powered_ = false;
  return true;
}

bool Display::begin(TwoWire &wire, uint8_t address, uint32_t i2cHz) {
  wire_ = &wire;
  address_ = address;
  i2cHz_ = i2cHz;
  ready_ = false;
  if (!answers()) return false;

  // Built here, not as a global, and only once. Both clock arguments are set, or
  // the library would speed the bus up to 400 kHz (same as the block 3 test).
  static Adafruit_SSD1306 oled(kOledWidth, kOledHeight, &wire, kOledNoResetPin, i2cHz, i2cHz);
  oled_ = &oled;
  return start();
}

bool Display::command(const uint8_t *bytes, size_t count) {
  wire_->beginTransmission(address_);
  const bool written =
      wire_->write(kControlCommand) == 1 && wire_->write(bytes, count) == count;
  // Always ended, also after a failed write, so that the bus is released.
  return wire_->endTransmission() == 0 && written;
}

bool Display::sendData(const uint8_t *bytes, size_t count) {
  while (count > 0) {
    const size_t chunk = count < kChunkBytes ? count : kChunkBytes;
    wire_->beginTransmission(address_);
    const bool written = wire_->write(kControlData) == 1 && wire_->write(bytes, chunk) == chunk;
    if (wire_->endTransmission() != 0 || !written) return false;
    bytes += chunk;
    count -= chunk;
  }
  return true;
}

void Display::lose() {
  ready_ = false;
  sending_ = false;
  haveLast_ = false;
  copy_.forget();
}

void Display::setPower(bool on) {
  if (oled_ == nullptr || !ready_ || on == powered_) return;
  const uint8_t byte = on ? SSD1306_DISPLAYON : SSD1306_DISPLAYOFF;
  if (!command(&byte, 1)) {
    lose();
    return;
  }
  powered_ = on;
  sleeping_ = !on;
  if (!on) {
    // It comes on again with a picture that is sent whole.
    sending_ = false;
    copy_.forget();
  }
}

bool Display::draw(const StatusData &data) {
  if (oled_ == nullptr || sending_) return false;

  if (!answers()) {
    // Unplugged: start it again and redraw when it comes back.
    lose();
    return false;
  }
  if (!ready_ && !start()) return false;

  buildScreen(data, layout_);
  if (haveLast_ && copy_.known() && sameScreen(layout_, last_)) return false;

  render(layout_);
  last_ = layout_;
  haveLast_ = true;
  sending_ = true;
  nextPage_ = 0;
  return true;
}

void Display::finish() {
  sending_ = false;
  copy_.markKnown();
}

void Display::sendStep() {
  if (!sending_) return;
  const uint8_t *picture = oled_->getBuffer();
  uint8_t page = 0;
  PageSpan span = {};
  if (!copy_.nextChange(picture, nextPage_, page, span)) {
    finish();
    return;
  }
  // The window that the data fills: these columns of this page.
  const uint8_t window[] = {SSD1306_COLUMNADDR, span.first, span.last,
                            SSD1306_PAGEADDR,   page,       page};
  const size_t start = static_cast<size_t>(page) * kPanelColumns + span.first;
  if (!command(window, sizeof(window)) ||
      !sendData(picture + start, static_cast<size_t>(span.last - span.first) + 1)) {
    lose();
    return;
  }
  copy_.sent(picture, page, span);
  nextPage_ = page + 1;
  if (!copy_.nextChange(picture, nextPage_, page, span)) finish();
}

void Display::render(const ScreenLayout &layout) {
  oled_->clearDisplay();
  oled_->setTextWrap(false);  // the layout has done the line breaks
  for (size_t i = 0; i < layout.count; i++) {
    const ScreenItem &item = layout.items[i];
    const uint16_t color = item.white ? SSD1306_WHITE : SSD1306_BLACK;
    switch (item.kind) {
      case DrawKind::Text:
        oled_->setFont(nullptr);
        oled_->setTextSize(item.param);
        oled_->setTextColor(color);
        oled_->setCursor(item.x, item.y);
        oled_->print(item.text);
        break;
      case DrawKind::BoldText:
        oled_->setFont(boldFont(item.param));
        oled_->setTextSize(1);
        oled_->setTextColor(color);
        oled_->setCursor(item.x, item.y);  // y is the baseline
        oled_->print(item.text);
        break;
      case DrawKind::Line:
        oled_->drawLine(item.x, item.y, item.w, item.h, color);
        break;
      case DrawKind::Rect:
        oled_->drawRect(item.x, item.y, item.w, item.h, color);
        break;
      case DrawKind::FillRect:
        oled_->fillRect(item.x, item.y, item.w, item.h, color);
        break;
      case DrawKind::RoundRect:
        oled_->drawRoundRect(item.x, item.y, item.w, item.h, item.param, color);
        break;
      case DrawKind::FillRoundRect:
        oled_->fillRoundRect(item.x, item.y, item.w, item.h, item.param, color);
        break;
      case DrawKind::Circle:
        oled_->drawCircle(item.x, item.y, item.param, color);
        break;
      case DrawKind::FillCircle:
        oled_->fillCircle(item.x, item.y, item.param, color);
        break;
      case DrawKind::Bitmap:
        oled_->drawBitmap(item.x, item.y, item.bitmap, item.w, item.h, color);
        break;
      case DrawKind::DotLine: {
        const bool level = item.y == item.h;
        const int end = level ? item.w : item.h;
        for (int at = level ? item.x : item.y; at <= end; at += item.param) {
          oled_->drawPixel(level ? at : item.x, level ? item.y : at, color);
        }
        break;
      }
      case DrawKind::DotRing:
        for (int degrees = 0; degrees < 360; degrees += item.param) {
          int x = 0;
          int y = 0;
          ringDot(item.x, item.y, item.w, degrees, x, y);
          oled_->drawPixel(x, y, color);
        }
        break;
    }
  }
  oled_->setFont(nullptr);
}

#endif  // ARDUINO
