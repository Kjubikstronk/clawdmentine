/*
  Clawdmentine: a desk companion for Claude Code.
  Board: ESP32-C3 Super Mini. Display: GC9A01 1.28" round, 240x240.

  Arduino IDE settings: Board "ESP32C3 Dev Module", USB CDC On Boot "Enabled",
  Partition Scheme "Minimal SPIFFS (1.9MB APP with OTA/128KB SPIFFS)", Flash Mode "DIO".
  Libraries: "Adafruit GC9A01A" (with its dependencies) and "ArduinoJson".

  Wiring and options are in config.h. See README.md for the full guide.
*/
#include <Adafruit_GC9A01A.h>
#include <SPI.h>
#include "config.h"
#include "gfx.h"
#include "net.h"
#include "panel.h"
#include "screens.h"
#include "state.h"

static Adafruit_GC9A01A tft(&SPI, PIN_DC, PIN_CS, PIN_RST);
static State state;

static void button(uint32_t now) {
  static bool down = false;
  static uint32_t since = 0;
  bool pressed = digitalRead(PIN_BUTTON) == LOW;
  if (pressed != down && now - since > 30) {
    screens::light(now);
    if (!pressed && !net::cancelUpdate() && !screens::skipStartup()) {
      if (now - since < 1000) {
        if (state.status == ST_SLEEP) state.wake(now);
        else screens::next(now);
      }
      screens::notice(nullptr, nullptr);
    }
    down = pressed;
    since = now;
  }
  if (down && now - since > 2000) screens::notice("Forget WiFi?", "keep holding to confirm");
  if (down && now - since > 8000) net::forgetWifi();
}

static void picture() {
  time_t t = time(nullptr);
  net::updateQuiet(t);
  screens::draw(state, net::info, millis(), t > 1600000000 ? t : 0);
  gfx::adjust(net::tilt, net::right, net::down);
  present(tft, false);
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_BUTTON, INPUT_PULLUP);
  ledcAttach(PIN_BL, 5000, 8);
  ledcWrite(PIN_BL, 0);  // stay dark until the first picture is ready

  SPI.begin(PIN_SCL, -1, PIN_SDA, -1);
  tft.begin(SPI_HZ);
  tft.invertDisplay(DISPLAY_INVERTED);
  net::redraw = picture;
  net::begin(state);
}

void loop() {
  static uint32_t lastFrame = 0;
  uint32_t now = millis();
  net::loop(now);
  now = millis();  // events are stamped inside net::loop, so read the clock again
  if (!net::packed) button(now);
  if (now - lastFrame < (net::hot() ? 125 : 33)) {
    delay(1);
    return;
  }
  lastFrame = now;
  bool all = net::displayDirty;
  if (all) {
    net::displayDirty = false;
    tft.setSPISpeed(net::fast ? SPI_HZ_FAST : SPI_HZ);
    tft.setRotation(net::rotation);
  }
  time_t t = time(nullptr);
  net::updateQuiet(t);
  screens::draw(state, net::info, now, t > 1600000000 ? t : 0);
  gfx::adjust(net::tilt, net::right, net::down);
  present(tft, all);
  net::frameTook(millis() - now);
  static int shown = -1;
  int light = net::brightness * screens::backlight() + .5f;
  if (light != shown) ledcWrite(PIN_BL, shown = light);
}
