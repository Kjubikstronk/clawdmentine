// Which scene comes when.
#include <string.h>
#include "nights.h"

namespace {
struct Info { const char* name; uint16_t length; bool dark, awake; };
const Info INFO[SHOW_COUNT] = {
  {"", 0, false, false},
  {"candle", 9600, true, false}, {"sheep", 14000, false, false}, {"flock", 12200, false, false}, {"tuckin", 10000, true, false},
  {"wish", 14000, false, true}, {"stargaze", 11500, false, true}, {"starfall", 11700, false, true}, {"boat", 6400, false, true},
  {"stayup", 12000, false, true}, {"cookie", 13000, false, true},
  {"fridge", 14500, false, false}, {"moonswing", 20000, true, false}, {"dream", 13000, true, false}, {"bubble", 6400, true, false},
  {"roll", 5400, true, false}, {"dawn", 11500, false, false},
  {"phone", 13600, false, true}, {"dandelion", 14800, false, true}, {"bath", 13800, false, true},
  {"toast", 11800, false, true}, {"cola", 12600, false, true}, {"loop", 13200, false, true},
};
// Four nights, then it starts again. He never counts the same kind of sheep, wishes or eats twice in one night.
struct Programme { Night bed[2], awake[3], deep[4]; };
const Programme NIGHTS[4] = {
  {{NIGHT_CANDLE, NIGHT_TUCKIN}, {NIGHT_WISH, NIGHT_BOAT, NIGHT_STAYUP},       {NIGHT_FRIDGE, NIGHT_MOON, NIGHT_BUBBLE, NIGHT_NONE}},
  {{NIGHT_FLOCK, NIGHT_CANDLE},  {NIGHT_COOKIE, NIGHT_STARGAZE, NIGHT_STAYUP}, {NIGHT_STARFALL, NIGHT_DREAM, NIGHT_MOON, NIGHT_NONE}},
  {{NIGHT_TUCKIN, NIGHT_SHEEP},  {NIGHT_STARFALL, NIGHT_WISH, NIGHT_BOAT},     {NIGHT_FRIDGE, NIGHT_BUBBLE, NIGHT_DREAM, NIGHT_NONE}},
  {{NIGHT_SHEEP, NIGHT_CANDLE},  {NIGHT_STARGAZE, NIGHT_COOKIE, NIGHT_BOAT},   {NIGHT_STARFALL, NIGHT_MOON, NIGHT_DREAM, NIGHT_NONE}},
};
const uint32_t MINUTE = 60000;
}  // namespace

const char* nightName(Night n) { return INFO[n].name; }
Night nightFromName(const char* n) {
  for (int i = 1; i < SHOW_COUNT; i++) if (!strcmp(n, INFO[i].name)) return (Night)i;
  return NIGHT_NONE;
}

namespace nights {
bool isNight(const struct tm& t) { return t.tm_hour >= 22 || t.tm_hour < 6; }
uint32_t length(Night n) { return INFO[n].length; }
bool dark(Night n) { return INFO[n].dark; }
bool startsAwake(Night n) { return INFO[n].awake; }

Show Plan::pick(uint32_t now, int64_t unixNow, const struct tm& t, bool asleep, bool quiet, uint32_t calm) {
  Show s;
  bool morning = t.tm_hour >= 6 && t.tm_hour < 9;
  if (!unixNow || (!isNight(t) && !morning)) return s;
  // Days since 1970 at noon, so one night has one number although it has two dates.
  int y = t.tm_year + 1899;
  int32_t today = y * 365 + y / 4 - y / 100 + y / 400 + t.tm_yday - (t.tm_hour < 12);
  // There may be no picks during the day, even when he has slept all day.
  if (today != night) {
    night = today;
    shown = last = bedAt = 0;
    slept = false;
  }
  bool dozed = asleep && !slept;
  slept = asleep;
  s.asleep = asleep;
  s.stars = morning ? 8 : (t.tm_hour + 2) % 24;
  auto play = [&](Night n) { s.night = n; return s; };
  auto free = [&](Night n) { return n && !(shown >> n & 1) && (!quiet || dark(n)); };
  const Programme& p = NIGHTS[today & 3];
  if (dozed) dozedAt = now;
  if (morning)
    return !quiet && calm > 30000 && (t.tm_hour < 8 || asleep) && free(NIGHT_DAWN) ? play(NIGHT_DAWN) : s;
  if (dozed) {  // falling asleep is the best moment of all
    if (!bedAt || now - bedAt > 45 * MINUTE)
      for (Night n : p.bed) if (free(n)) return play(n);
    return s;
  }
  if (last && now - last < 4 * MINUTE) return s;
  if (!asleep) {
    if (quiet || calm < 90000 || (last && now - last < 15 * MINUTE)) return s;
    // Often there is only time for one, so another one comes first every fourth night.
    for (int i = 0; i < 3; i++)
      if (Night n = p.awake[(i + (today >> 2)) % 3]; free(n) && (n != NIGHT_STAYUP || t.tm_hour == 23 || t.tm_hour < 4)) return play(n);
    return s;
  }
  // The first time soon after he fell asleep, and then less often, and least of all in quiet hours.
  uint32_t bed = now - dozedAt, since = last ? now - last : bed;
  if (bed < 8 * MINUTE || since < (quiet ? 30 : bed < 60 * MINUTE ? 12 : 20) * MINUTE) return s;
  for (Night n : p.deep) if (free(n)) return play(n);
  // Tonight's programme is through: from now on everything he does in his sleep takes turns.
  static const Night SLEEP[6] = {NIGHT_ROLL, NIGHT_BUBBLE, NIGHT_FRIDGE, NIGHT_DREAM, NIGHT_STARFALL, NIGHT_MOON};
  for (int i = 0; i < 6; i++) {
    Night n = SLEEP[(turn + i) % 6];
    if (n == was || (quiet && !dark(n)) || (n == NIGHT_FRIDGE && shown >> NIGHT_COOKIE & 1)) continue;  // he has eaten already
    turn = (turn + i + 1) % 6;
    return play(n);
  }
  return s;
}

void Plan::finished(Night n, uint32_t now, bool seen) {
  last = now ? now : 1;
  was = n;
  // Sunrise is a one-off, even if a prompt interrupted it.
  if (!seen && n != NIGHT_DAWN) return;
  shown |= 1u << n;
  for (const Programme& p : NIGHTS) for (Night b : p.bed) if (b == n) bedAt = last;
}

Show DayPlan::pick(int64_t unixNow, const struct tm& t, int64_t sunset, bool asleep, bool quiet, uint32_t calm) {
  Show s;
  if (!unixNow) return s;
  uint32_t now = (uint32_t)unixNow;
  if (!asleep) dozedAt = 0;
  else if (!dozedAt) dozedAt = now;
  if (isNight(t)) return s;
  s.byDay = true;
  s.asleep = asleep;
  if (t.tm_yday != day) day = t.tm_yday, suns = 0;
  auto play = [&](Night n) { s.night = n; return s; };
  // The sun waits for nobody: from 12 minutes before it's gone until 3 minutes after, even if he sleeps.
  if (!quiet && sunset > 1600000000 && unixNow >= sunset - 12 * 60 && unixNow <= sunset + 3 * 60 && suns < 3)
    return calm > 20000 ? play(DAY_DANDELION) : s;
  auto past = [&](uint32_t then, int minutes) { return now - then >= minutes * 60u; };
  // Most of the time he only sleeps, and the words for you are there.
  if (asleep && !(past(dozedAt, 8) && past(last, quiet ? 30 : 10))) return s;
  if (!asleep && !past(last, 12)) return s;
  if (!quiet && calm > 60000 && !(asleep && woke)) {
    // From when to when, in minutes after midnight.
    static const struct { Night n; uint16_t from, to; } HOURS[] = {
      {DAY_TOAST, 7 * 60, 11 * 60}, {DAY_LOOP, 7 * 60, 19 * 60}, {DAY_COLA, 11 * 60, 22 * 60}, {DAY_PHONE, 13 * 60, 18 * 60}, {DAY_BATH, 19 * 60, 22 * 60}};
    int minute = t.tm_hour * 60 + t.tm_min;
    Night best = NIGHT_NONE;  // the one that has been away for longest
    for (auto& h : HOURS)
      if (minute >= h.from && minute < h.to && past(at[h.n - NIGHT_COUNT], 45) && (!best || at[h.n - NIGHT_COUNT] < at[best - NIGHT_COUNT])) best = h.n;
    if (best) return play(best);
  }
  // He goes on sleeping, and something happens in his sleep.
  static const Night SLEEP[6] = {NIGHT_BUBBLE, NIGHT_FRIDGE, NIGHT_DREAM, NIGHT_ROLL, NIGHT_FLOCK, NIGHT_MOON};
  while (asleep && quiet && !dark(SLEEP[dreams % 6])) dreams++;
  return asleep ? play(SLEEP[dreams % 6]) : s;
}
void DayPlan::finished(Night n, int64_t unixNow, bool seen) {
  last = (uint32_t)unixNow;
  woke = n >= NIGHT_COUNT;
  if (!woke) { dreams = (dreams + 1) % 6; return; }
  if (n == DAY_DANDELION) suns += seen ? 3 : 1;  // three times cut off is enough for today
  at[n - NIGHT_COUNT] = last - (seen ? 0 : 30 * 60);  // work cut it off: it may come again sooner
}

bool moon(const Show& s, uint32_t age) {
  if (s.night >= NIGHT_COUNT) return s.asleep && (age < 300 || length(s.night) - age < 700);
  uint32_t left = length(s.night) - age;
  switch (s.night) {
    case NIGHT_TUCKIN: case NIGHT_BUBBLE: case NIGHT_FLOCK: return true;
    case NIGHT_DREAM: return age < 1300 || left < 2200;
    case NIGHT_ROLL: return age < 1200 || age > 3300;  // he would roll over it
    case NIGHT_STARFALL: return s.asleep || (age > 900 && left > 1500);
    case NIGHT_DAWN: return age < 5000 && (s.asleep || age > 900);
    default: return false;
  }
}
bool snores(const Show& s, uint32_t age) {
  if (!s.asleep || s.night >= NIGHT_COUNT) return false;
  switch (s.night) {
    case NIGHT_STARFALL: return age < 1500 || age > 9900;
    case NIGHT_FLOCK: return age < 1500 || age > 10800;
    case NIGHT_ROLL: return age < 500 || age > 4400;
    case NIGHT_DAWN: return age < 1200 || age > 10000;
    case NIGHT_TUCKIN: return age < 1000 || age > 5700;
    case NIGHT_BUBBLE: return age < 300 || age > 5000;
    default: return true;
  }
}
}  // namespace nights
