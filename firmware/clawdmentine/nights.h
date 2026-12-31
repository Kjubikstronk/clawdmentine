// What he does at night, and three scenes by day: little scenes, and the plan that says when. In some the camera
// moves back and you see all of him, a small mandarin in a big, quiet night. All of them end with
// his normal face. nights.cpp, nights_sky.cpp and nights_close.cpp draw them, night_plan.cpp picks
// them, and screens.cpp plays them.
#pragma once
#include <stdint.h>
#include <time.h>

enum Night : uint8_t {
  NIGHT_NONE,
  // He falls asleep.
  NIGHT_CANDLE,     // he blows out the candle, at the second try
  NIGHT_SHEEP,      // he counts sheep, and the third one stays
  NIGHT_FLOCK,      // asleep already: they jump over him, and one lies down on his head
  NIGHT_TUCKIN,     // he pulls up his quilt and wriggles in
  // He is awake.
  NIGHT_WISH,       // a shooting star, a wish and an answer
  NIGHT_STARGAZE,   // a shooting star over his forehead, and he wishes for something
  NIGHT_STARFALL,   // one falls on his leaf, and he flicks it back up. Also when he sleeps.
  NIGHT_BOAT,       // a paper boat sails past, and he helps with the wind
  NIGHT_STAYUP,     // he isn't tired. Not at all.
  NIGHT_COOKIE,     // a cookie, and nobody saw it
  // He sleeps.
  NIGHT_FRIDGE,     // caught in the light of the fridge
  NIGHT_MOON,       // he swings in the moon and finds a blanket
  NIGHT_DREAM,      // a small cloud with him in it
  NIGHT_BUBBLE,     // he breathes out a bubble with a star in it
  NIGHT_ROLL,       // he turns over, all the way round
  NIGHT_DAWN,       // the stars go out, and it's morning
  NIGHT_COUNT,
  // By day (days.cpp). Each one at most once a day.
  DAY_PHONE = NIGHT_COUNT,  // bored with the phone, until something is funny
  DAY_DANDELION,            // the sun goes down and he blows on a dandelion. Only at the real sunset.
  DAY_BATH,                 // beware of the leaf
  SHOW_COUNT
};
const char* nightName(Night n);
Night nightFromName(const char* name);  // NIGHT_NONE if unknown

namespace nights {
struct Show {
  Night night = NIGHT_NONE;
  bool asleep = false;  // he slept when it began, and goes on sleeping afterwards
  uint8_t stars = 4;    // how many are up in his own sky: one more every hour
};
bool isNight(const struct tm& t);  // 22:00 to 6:00
uint32_t length(Night n);          // in milliseconds
// Scenes for a dark room, the only ones in quiet hours.
bool dark(Night n);
bool startsAwake(Night n);
// Draws one whole picture. env is 1 all the way through and falls to 0 when work cuts in: then
// his face hurries back, and work is true (he acts no more). onFace draws what sits on his skin.
void draw(const Show& s, uint32_t age, uint32_t now, float env, bool work, void (*onFace)());
// If the moon and the z's of his normal sleep are out too.
bool moon(const Show& s, uint32_t age);
bool snores(const Show& s, uint32_t age);

// Decides what happens next. Every night has its own programme, made from the date, and it takes
// four nights until one comes back. So nothing has to be saved.
class Plan {
 public:
  // asleep: he sleeps now. calm: how long nothing has happened, in milliseconds.
  Show pick(uint32_t now, int64_t unixNow, const struct tm& t, bool asleep, bool quiet, uint32_t calm);
  void finished(Night n, uint32_t now, bool seen);

 private:
  int32_t night = -1;    // which night this is
  uint32_t shown = 0;    // one bit for each scene of this night
  bool slept = false;    // was he asleep a moment ago?
  uint32_t last = 0, bedAt = 0, dozedAt = 0;
};

// The same for the day.
class DayPlan {
 public:
  // sunset: the next one or the last one, Unix time from the weather service. 0 if it isn't known.
  // calm: how long nothing has happened, in milliseconds.
  Show pick(int64_t unixNow, const struct tm& t, int64_t sunset, bool asleep, bool quiet, uint32_t calm);
  void finished(Night n, bool seen);

 private:
  int32_t day = -1;
  uint8_t shown = 0, tries[3] = {};
};
}  // namespace nights
