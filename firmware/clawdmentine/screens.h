// Chooses what is on the display and draws it.
#pragma once
#include <stdint.h>
#include <time.h>
#include "extras.h"
#include "face.h"
#include "nights.h"
#include "scout.h"
#include "secrets.h"
#include "state.h"

enum Screen : uint8_t { SC_FACE, SC_USAGE, SC_CLOCK, SC_INFO, SC_COUNT };

struct NetInfo {
  bool setup = false;      // running its own hotspot
  bool connected = false;
  bool joining = false;    // trying the saved network
  bool stuck = false;      // the hotspot did not start
  bool failed = false;     // could not join it
  bool lost = false;       // was online, and is looking for the WiFi again
  bool first = false;      // his very first start: he makes his big entrance
  bool guest = false;      // a phone is on the hotspot
  bool moved = false;      // address changed since the computer was linked
  bool tooHot = false;     // the chip is too warm, and saving heat did not help
  char home[33] = "";      // saved network name
  char host[32] = "";      // name.local
  char ssid[33] = "";      // hotspot name
  char pass[16] = "";      // hotspot password
  char ip[16] = "";
  uint32_t connectedAt = 0;
};

namespace screens {
extern Screen current;
extern Weather weather;
// Quiet hours: he is dim, darker still while asleep, and shows no clock, weather or jokes.
extern bool quiet;
float backlight();                              // 0 to 1, for a display whose BL pin is wired
void guide(uint32_t now);                       // lines for centering the picture, for a few seconds
void light(uint32_t now);                       // bright again for a few seconds, for the button
// Is this minute of the day inside quiet hours? They may pass midnight.
bool quietAt(int minute, int from, int to);
extern Scout scout;
void next(uint32_t now);
void show(Screen s, uint32_t now);
void say(const char* text, uint32_t now);
void tryMood(Mood m, uint32_t now);            // shows a mood for a few seconds
void playNewYear(uint32_t now);                 // a short countdown and fireworks, to try it
void playScene(Scene s, uint32_t now, bool quick = false);         // one of the Scout's moments, to try it
void playNight(Night n, uint32_t now, bool asleep);  // one of his scenes in the night, to try it
void playSecret(Secret s, uint32_t now);         // one of his secrets, to try it
void playParty(uint32_t now);                    // the party after a huge task, to try it
void playStartup(uint32_t now);                 // his big entrance, to try it
bool skipStartup();                             // true if there was one to skip
bool startupOver();                             // the hello or the big entrance is done
void notice(const char* a, const char* b);     // full-screen message; nullptr clears it
// unixNow is 0 while the clock has not been set.
void draw(const State& st, const NetInfo& net, uint32_t now, time_t unixNow);
}  // namespace screens
