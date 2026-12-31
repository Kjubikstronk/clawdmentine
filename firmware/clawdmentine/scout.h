// The Little Scout: decides when he goes out, what he brings back, and when he tells
// news about the weather. Plain C++ with no hardware access and no drawing, covered by
// tests/test_scout.cpp. screens.cpp plays the moments, extras.cpp draws them.
#pragma once
#include <stdint.h>
#include <time.h>
#include "state.h"

enum Scene : uint8_t {
  SCENE_NONE,
  TRIP_PEBBLE, TRIP_FEATHER, TRIP_BLOSSOM,        // ordinary trips: a sprout, a tiny cloud, a blossom
  TRIP_UMBRELLA, TRIP_HOURGLASS, TRIP_SNAIL, TRIP_TEA,
  NEWS_RAIN, NEWS_SNOW, NEWS_HOT, NEWS_COLD, NEWS_WIND, NEWS_SUN,
  SCENE_COUNT
};
inline bool isTrip(Scene s) { return s >= TRIP_PEBBLE && s <= TRIP_TEA; }
const char* sceneName(Scene s);
Scene sceneFromName(const char* name);  // SCENE_NONE if unknown

enum Season : uint8_t { SPRING, SUMMER, AUTUMN, WINTER };

// One thing he does, with everything the drawing needs to know.
struct Moment {
  Scene scene = SCENE_NONE;
  bool quick = false;      // the short trip on a busy day
  uint8_t look = 0;        // 0..5: which pebble, feather or blossom. New ones turn up over the weeks.
  Season season = SPRING;
  char top[10] = "";       // the words, such as "RAIN" over "16:00". Either can be empty.
  char bottom[10] = "";
};

// What the weather service said, always in Celsius and km/h.
struct Forecast {
  int64_t at = 0;           // Unix time of the answer, 0 = none yet
  float temp = 0, gust = 0;
  int code = -1;            // WMO weather code right now
  bool day = true, south = false, fahrenheit = false;  // the last one is only for the words
  int64_t rainFrom = 0, rainTo = 0;  // the next (or current) shower, 0 = none in sight
  int64_t sunset = 0;       // the next one, or the last one of today. 0 = not known.
  // Call it for each stretch of the forecast, in order of time.
  void stretch(int64_t from, int64_t to, bool rain);
};
bool isSnow(int code);

// Kept over a restart. Only add fields at the end, and raise FORMAT if one changes.
struct ScoutMemory {
  static const uint32_t FORMAT = 1;
  uint32_t version = FORMAT;
  int32_t firstDay = 0;                    // days since 1970, local
  uint32_t seen = 0;                       // which finds he has brought, 6 bits each
  int64_t lastTrip = 0;                    // Unix times from here on
  int64_t umbrellaAt = 0, umbrellaUntil = 0, rainUntil = 0;
  int64_t limitTold[2] = {0, 0};           // reset time of the window he brought the hourglass for
  int64_t snowSeen = 0, hotSeen = 0, coldSeen = 0, windSeen = 0;
  int32_t sunDay = 0, snailDay = 0, teaDay = 0, workDay = 0;
  int32_t workMinutes = 0;                 // Claude's work on workDay
  uint8_t snowTold = 0, hotTold = 0, coldTold = 0, windTold = 0;
};

class Scout {
 public:
  ScoutMemory memory;
  Forecast forecast;
  bool dirty = false;  // memory changed and should be saved

  // Counts Claude's work. Call it on every loop.
  void tick(const State& s, uint32_t now, int64_t unixNow, const struct tm& t);
  // What he should do now. calm is how long nothing has happened, in milliseconds.
  Moment pick(const State& s, uint32_t now, int64_t unixNow, const struct tm& t, uint32_t calm);
  // He came home. seen is false when work cut him off too early to understand it, so
  // important things are told again later.
  void finished(const Moment& m, uint32_t now, int64_t unixNow, const struct tm& t, bool seen);
  // Fills in example words, to try a moment.
  static Moment example(Scene s);

 private:
  uint32_t lastTick = 0, workMs = 0, lastEnd = 0, random = 0;
  bool ended = false;
  int64_t rainEnd = 0, limitReset = 0;
  int limitShown = 0;
  Scene lastFind = SCENE_NONE;
  uint8_t lastLook = 255;
  uint32_t roll(uint32_t n);
  void ordinary(Moment& m, int32_t day);
};
