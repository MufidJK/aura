// Device-only file: skipped by the native unit-test build (pio test -e native).
#ifdef ARDUINO

#include "display.h"

#include <Adafruit_SSD1306.h>

namespace {

constexpr int8_t kOledNoResetPin = -1;

}  // namespace

bool Display::answers() const {
  if (wire_ == nullptr) return false;
  wire_->beginTransmission(address_);
  return wire_->endTransmission() == 0;
}

bool Display::begin(TwoWire &wire, uint8_t address, uint32_t i2cHz) {
  wire_ = &wire;
  address_ = address;
  ready_ = false;
  haveLast_ = false;
  if (!answers()) return false;

  // Built here, not as a global, and only once. Both clock arguments are set, or
  // the library would speed the bus up to 400 kHz while it draws (same as the
  // block 3 test).
  static Adafruit_SSD1306 oled(kOledWidth, kOledHeight, &wire, kOledNoResetPin, i2cHz, i2cHz);
  oled_ = &oled;

  // No reset pin, and the bus is already started with our pins (reset = false,
  // periphBegin = false), the same call as in the block 3 test. begin() also
  // switches the panel on.
  ready_ = oled_->begin(SSD1306_SWITCHCAPVCC, address, false, false);
  powered_ = true;
  return ready_;
}

void Display::setPower(bool on) {
  if (oled_ == nullptr || !ready_ || on == powered_) return;
  // ssd1306_command() is public in the library.
  oled_->ssd1306_command(on ? SSD1306_DISPLAYON : SSD1306_DISPLAYOFF);
  powered_ = on;
}

bool Display::draw(const StatusData &data) {
  if (oled_ == nullptr) return false;

  if (!answers()) {
    // Unplugged: start it again and redraw when it comes back.
    ready_ = false;
    haveLast_ = false;
    return false;
  }
  if (!ready_) {
    ready_ = oled_->begin(SSD1306_SWITCHCAPVCC, address_, false, false);
    powered_ = true;
    if (!ready_) return false;
  }

  ScreenLines lines;
  buildScreen(data, lines);
  if (haveLast_ && sameScreen(lines, last_)) return false;

  oled_->clearDisplay();
  oled_->setTextSize(1);
  oled_->setTextColor(SSD1306_WHITE);
  // Lines are at most 21 characters, which is the full width: never wrap.
  oled_->setTextWrap(false);
  for (size_t row = 0; row < kScreenRows; row++) {
    oled_->setCursor(0, static_cast<int16_t>(row * 8));
    oled_->print(lines.row[row]);
  }
  oled_->display();

  last_ = lines;
  haveLast_ = true;
  return true;
}

#endif  // ARDUINO
