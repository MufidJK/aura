// The SSD1306 OLED (128 x 64, I2C). It only draws what screen_pages.h builds and
// switches the panel on and off; when to do either is decided elsewhere
// (screen_power.h, the application). If the OLED is missing, every call here does
// nothing and the application runs without it.
//
// Drawing does not block the loop: draw() makes the picture in RAM, and sendStep() sends
// only the bytes that changed (panel_copy.h), at most one page of 128 bytes per call,
// which is about 13 ms at 100 kHz. The library's display(), which sends all 1024 bytes
// at once (100 to 107 ms, measured), is not used.

#pragma once

#include <Wire.h>
#include <stdint.h>

#include "panel_copy.h"
#include "screen_pages.h"

class Adafruit_SSD1306;

constexpr uint8_t kOledAddress = 0x3C;  // ARCHITECTURE.md, section 4
constexpr int kOledWidth = 128;
constexpr int kOledHeight = 64;

static_assert(kScreenWidth == kOledWidth && kScreenHeight == kOledHeight,
              "the layout of screen_pages.h must be made for this OLED");
static_assert(kPanelColumns == kOledWidth && kPanelPages * 8 == kOledHeight,
              "panel_copy.h must be made for this OLED");

class Display {
 public:
  // Starts the OLED at this address on a bus that is already started. i2cHz is
  // the speed of that bus: the library must not speed it up. False if the OLED does
  // not answer or cannot be started.
  bool begin(TwoWire &wire, uint8_t address, uint32_t i2cHz);

  // True after a successful begin(), and until the OLED stops answering.
  bool ready() const { return ready_; }
  // True while the panel is switched on.
  bool powered() const { return powered_; }
  // True if the panel was switched off with setPower(false), is started, and answers
  // now: a button press then only has to wake it. Asks the OLED on the bus.
  bool asleep() const { return ready_ && sleeping_ && answers(); }

  // Switches the panel on or off, with one short I2C command, and only when the
  // state changes. After it was off, the whole picture is sent again.
  void setPower(bool on);

  // Makes the picture of this data, unless it looks the same as the one on the panel,
  // and starts to send it. True if it did. Does nothing while a picture is being sent.
  bool draw(const StatusData &data);

  // Sends the next changed page of the picture, if there is one. Call on every loop.
  void sendStep();
  // A picture is being sent.
  bool busy() const { return sending_; }
  // The panel holds the whole latest picture.
  bool upToDate() const { return ready_ && !sending_ && copy_.known(); }

 private:
  // The OLED may be unplugged while the device runs: ask before drawing.
  bool answers() const;
  bool start();
  bool command(const uint8_t *bytes, size_t count);
  bool sendData(const uint8_t *bytes, size_t count);
  // An I2C error or a missing OLED: it is started again and everything is sent again.
  void lose();
  void finish();
  void render(const ScreenLayout &layout);

  Adafruit_SSD1306 *oled_ = nullptr;
  TwoWire *wire_ = nullptr;
  uint8_t address_ = 0;
  uint32_t i2cHz_ = 0;
  bool ready_ = false;
  bool powered_ = true;  // the library switches the panel on in begin()
  bool sleeping_ = false;
  bool sending_ = false;
  uint8_t nextPage_ = 0;
  PanelCopy copy_;
  bool haveLast_ = false;
  ScreenLayout layout_ = {};
  ScreenLayout last_ = {};
};
