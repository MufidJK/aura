// The SSD1306 OLED (128 x 64, I2C). It only draws what screen_pages.h builds and
// switches the panel on and off; when to do either is decided elsewhere
// (screen_power.h, the application). If the OLED is missing, every call here does
// nothing and the application runs without it.

#pragma once

#include <Wire.h>
#include <stdint.h>

#include "screen_pages.h"

class Adafruit_SSD1306;

constexpr uint8_t kOledAddress = 0x3C;  // ARCHITECTURE.md, section 4
constexpr int kOledWidth = 128;
constexpr int kOledHeight = 64;

static_assert(kScreenWidth == kOledWidth && kScreenHeight == kOledHeight,
              "the layout of screen_pages.h must be made for this OLED");

class Display {
 public:
  // Starts the OLED at this address on a bus that is already started. i2cHz is
  // the speed of that bus: the library must not speed it up while it draws. False
  // if the OLED does not answer or cannot be started.
  bool begin(TwoWire &wire, uint8_t address, uint32_t i2cHz);

  // True after a successful begin(), and while the OLED keeps answering.
  bool ready() const { return ready_; }
  // True while the panel is switched on.
  bool powered() const { return powered_; }

  // Switches the panel on or off, with one short I2C command, and only when the
  // state changes. The picture is kept in the panel while it is off.
  void setPower(bool on);

  // Draws the screen of this data, unless it looks the same as the last one drawn.
  // Returns true if it drew. A full redraw always sends the same 1024 bytes, whatever
  // the text size, and BLOCKS the loop for 100 to 107 ms at 100 kHz (measured on the
  // board). That is why the application limits how often it redraws.
  bool draw(const StatusData &data);

 private:
  // The OLED may be unplugged while the device runs: ask before drawing.
  bool answers() const;

  Adafruit_SSD1306 *oled_ = nullptr;
  TwoWire *wire_ = nullptr;
  uint8_t address_ = 0;
  bool ready_ = false;
  bool powered_ = true;  // the library switches the panel on in begin()
  bool haveLast_ = false;
  ScreenLayout last_ = {};
};
