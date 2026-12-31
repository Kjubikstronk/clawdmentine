#include "scout.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static const int64_t MIN = 60, HOUR = 3600;
static const char* const NAMES[SCENE_COUNT] = {"", "pebble", "cloud", "blossom", "umbrella", "hourglass", "snail", "tea",
                                               "rain-soon", "snowing", "hot", "cold", "windy", "first-sun"};
const char* sceneName(Scene s) { return NAMES[s]; }
Scene sceneFromName(const char* n) {
  for (int i = 1; i < SCENE_COUNT; i++) if (!strcmp(n, NAMES[i])) return (Scene)i;
  return SCENE_NONE;
}

bool isSnow(int c) { return (c >= 71 && c <= 77) || c == 85 || c == 86; }

void Forecast::stretch(int64_t from, int64_t to, bool rain) {
  if (!rain || to <= at) return;
  if (!rainFrom) rainFrom = from, rainTo = to;
  else if (from <= rainTo + HOUR && to > rainTo) rainTo = to;  // a short dry gap belongs to the same shower
}

// Days since 1970 on the owner's calendar.
static int32_t dayOf(const struct tm& t) {
  int y = t.tm_year + 1900, m = t.tm_mon + 1;
  if (m <= 2) y--, m += 12;
  return 365 * y + y / 4 - y / 100 + y / 400 + (153 * (m - 3) + 2) / 5 + t.tm_mday - 1 - 719468;
}

static Season seasonOf(const struct tm& t, bool south) { return (Season)(((t.tm_mon + 10) / 3 + (south ? 2 : 0)) % 4); }

static void clockText(char (&out)[10], int64_t when) {
  time_t w = when;
  struct tm t;
#ifdef _WIN32
  localtime_s(&t, &w);
#else
  localtime_r(&w, &t);
#endif
  snprintf(out, sizeof out, "%02u:%02u", t.tm_hour % 24u, t.tm_min % 60u);
}

static void tempText(char (&out)[10], const Forecast& f) {
  int d = (int)lroundf(f.fahrenheit ? f.temp * 1.8f + 32 : f.temp);
  snprintf(out, sizeof out, "%d\xC2\xB0", d < -99 ? -99 : d > 199 ? 199 : d);
}

static const char* skyWord(const Forecast& f) {
  int c = f.code;
  if (c <= 1) return f.day ? "SUN" : "CLEAR";
  if (c <= 3) return "CLOUDY";
  if (c == 45 || c == 48) return "FOG";
  return isSnow(c) ? "SNOW" : c >= 95 ? "STORM" : "RAIN";
}

// Weather that lasts for days is news only once. It counts as new again after a break.
static bool isNews(bool active, int64_t& seen, uint8_t& told, int64_t unixNow, int64_t pause, bool& dirty) {
  if (!active) return false;
  if (seen / HOUR != unixNow / HOUR) dirty = true;  // saved once an hour, to spare the flash
  if (unixNow - seen > pause) told = 0;
  seen = unixNow;
  return !told;
}

uint32_t Scout::roll(uint32_t n) {
  random ^= random << 13;
  random ^= random >> 17;
  random ^= random << 5;
  return random % n;
}

void Scout::tick(const State& s, uint32_t now, int64_t unixNow, const struct tm& t) {
  uint32_t dt = now - lastTick;
  lastTick = now;
  if (!unixNow) return;
  // The working day ends at four in the morning, not at midnight.
  int32_t day = dayOf(t) - (t.tm_hour < 4);
  if (memory.workDay != day) memory.workDay = day, memory.workMinutes = 0, workMs = 0, dirty = true;
  if ((s.status == ST_THINKING || s.status == ST_WORKING) && dt < 5000) workMs += dt;
  if (workMs >= 60000) {
    workMs -= 60000;
    if (++memory.workMinutes % 10 == 0) dirty = true;
  }
}

void Scout::ordinary(Moment& m, int32_t day) {
  // Chances out of 10 for pebble, feather and blossom in each season.
  static const uint8_t ODDS[4][3] = {{2, 2, 6}, {3, 3, 4}, {4, 6, 0}, {7, 3, 0}};
  const uint8_t* odds = ODDS[m.season];
  int r = roll(10), kind = r < odds[0] ? 0 : r < odds[0] + odds[1] ? 1 : 2;
  // He starts with two of each and discovers another one every five days.
  int known = 2 + (day - memory.firstDay) / 5;
  if (known > 6 || known < 2) known = known < 2 ? 2 : 6;
  uint32_t all = ((1u << known) - 1) << kind * 6;
  if ((memory.seen & all) == all) memory.seen &= ~all;
  int look = roll(known);
  for (int i = 0; i < known; i++, look = (look + 1) % known) {
    bool same = lastFind == TRIP_PEBBLE + kind && lastLook == look;
    if (!same && !(memory.seen >> (kind * 6 + look) & 1)) break;
  }
  m.scene = (Scene)(TRIP_PEBBLE + kind);
  m.look = look;
}

Moment Scout::pick(const State& s, uint32_t now, int64_t unixNow, const struct tm& t, uint32_t calm) {
  Moment m;
  if (!unixNow || calm < 5000 || (ended && now - lastEnd < 120000)) return m;
  if (!random) random = now * 2654435761u ^ (uint32_t)unixNow ^ 0x5EED;
  if (!random) random = 1;
  ScoutMemory& k = memory;
  int32_t day = dayOf(t);
  if (!k.firstDay) k.firstDay = k.snailDay = day, dirty = true;
  bool asleep = s.status == ST_SLEEP, daytime = t.tm_hour >= 7 && t.tm_hour < 23;
  if (asleep && !daytime) return m;
  const Forecast& f = forecast;
  m.season = seasonOf(t, f.south);
  bool fresh = f.at && unixNow - f.at < 45 * MIN && f.at - unixNow < 5 * MIN;

  if (fresh) {
    int64_t lead = f.rainFrom ? f.rainFrom - unixNow : 0;
    if (f.rainFrom && lead <= 0 && f.rainTo > unixNow) {  // it rains already, so it is no news
      k.umbrellaUntil = k.rainUntil = f.rainTo + HOUR;
    }
    rainEnd = f.rainTo;
    // Far enough from the umbrella, so that he doesn't nag.
    if (lead > 0 && lead <= HOUR && f.rainFrom > k.rainUntil && unixNow - k.umbrellaAt > 2 * HOUR) {
      int minutes = (int)((lead + 150) / 300) * 5;
      m.scene = NEWS_RAIN;
      strcpy(m.top, "RAIN IN");
      snprintf(m.bottom, sizeof m.bottom, "%u MIN!", (unsigned)(minutes < 5 ? 5 : minutes) % 100);
      return m;
    }
    if (isNews(isSnow(f.code), k.snowSeen, k.snowTold, unixNow, 12 * HOUR, dirty)) {
      m.scene = NEWS_SNOW;
      strcpy(m.top, "SNOW!");
      return m;
    }
    if (isNews(f.temp >= 30, k.hotSeen, k.hotTold, unixNow, 72 * HOUR, dirty)) {
      m.scene = NEWS_HOT;
      tempText(m.top, f);
      strcpy(m.bottom, "HOT!");
      return m;
    }
    if (isNews(f.temp <= -5, k.coldSeen, k.coldTold, unixNow, 72 * HOUR, dirty)) {
      m.scene = NEWS_COLD;
      strcpy(m.top, "BRRR");
      tempText(m.bottom, f);
      return m;
    }
    if (isNews(f.gust >= 60, k.windSeen, k.windTold, unixNow, 12 * HOUR, dirty)) {
      m.scene = NEWS_WIND;
      strcpy(m.top, "WINDY!");
      return m;
    }
    if (f.day && f.code >= 0 && f.code <= 1) {
      if (k.sunDay && day - k.sunDay >= 3) {  // at least two days without sun in between
        m.scene = NEWS_SUN;
        strcpy(m.top, "SUN!");
        return m;
      }
      if (k.sunDay != day) k.sunDay = day, dirty = true;
    }
    time_t start = f.rainFrom;
    if (lead > HOUR && lead < 16 * HOUR && f.rainFrom > k.umbrellaUntil && f.rainFrom > k.rainUntil && daytime) {
      struct tm r;
#ifdef _WIN32
      localtime_s(&r, &start);
#else
      localtime_r(&start, &r);
#endif
      if (dayOf(r) == day) {
        m.scene = TRIP_UMBRELLA;
        strcpy(m.top, "RAIN");
        clockText(m.bottom, f.rainFrom);
        return m;
      }
    }
  }

  const Limit* limits[2] = {&s.fiveHour, &s.week};
  for (int i = 0; i < 2; i++) {
    int64_t reset = limits[i]->resetsAt, apart = reset - k.limitTold[i];
    if (limits[i]->now(unixNow) < 90 || reset <= unixNow || (apart < 10 * MIN && apart > -10 * MIN)) continue;
    limitShown = i;
    limitReset = reset;
    m.scene = TRIP_HOURGLASS;
    strcpy(m.top, "RESET");
    if (reset - unixNow < 20 * HOUR) {
      clockText(m.bottom, reset);
    } else {
      static const char* const DAY[] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
      time_t then = reset;
      struct tm r;
#ifdef _WIN32
      localtime_s(&r, &then);
#else
      localtime_r(&then, &r);
#endif
      strcpy(m.bottom, DAY[r.tm_wday % 7]);
    }
    return m;
  }

  if (asleep) return m;
  int64_t since = unixNow - k.lastTrip;
  m.quick = calm < 45000;
  if (m.quick && !k.lastTrip) return m;
  if (since < (m.quick ? HOUR : 10 * MIN) && since >= 0) return m;
  if (!m.quick) {
    if (k.workDay != k.teaDay && k.workMinutes >= 180 && (t.tm_hour >= 16 || t.tm_hour < 4)) {
      m.scene = TRIP_TEA;
      return m;
    }
    int days = day - k.snailDay;
    if (daytime && (days >= 9 || (days >= 6 && !roll(12)))) {
      m.scene = TRIP_SNAIL;
      return m;
    }
  }
  ordinary(m, day);
  if (fresh) {
    strcpy(m.top, skyWord(f));
    tempText(m.bottom, f);
  } else {  // no city yet: the date is worth knowing too
    static const char* const DAY[] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
    strcpy(m.top, DAY[t.tm_wday % 7]);
    snprintf(m.bottom, sizeof m.bottom, "%u", t.tm_mday % 100u);
  }
  return m;
}

void Scout::finished(const Moment& m, uint32_t now, int64_t unixNow, const struct tm& t, bool seen) {
  ScoutMemory& k = memory;
  lastEnd = now;
  ended = true;
  dirty = true;
  if (isTrip(m.scene) && (seen || m.scene <= TRIP_BLOSSOM)) k.lastTrip = unixNow;
  if (!seen) return;
  switch (m.scene) {
    case TRIP_PEBBLE: case TRIP_FEATHER: case TRIP_BLOSSOM:
      k.seen |= 1u << ((m.scene - TRIP_PEBBLE) * 6 + m.look);
      lastFind = m.scene;
      lastLook = m.look;
      break;
    case TRIP_UMBRELLA: k.umbrellaAt = unixNow; k.umbrellaUntil = rainEnd + HOUR; break;
    case TRIP_HOURGLASS: k.limitTold[limitShown] = limitReset; break;
    case TRIP_SNAIL: k.snailDay = dayOf(t); break;
    case TRIP_TEA: k.teaDay = k.workDay; break;
    case NEWS_RAIN: k.rainUntil = k.umbrellaUntil = rainEnd + HOUR; break;
    case NEWS_SNOW: k.snowTold = 1; break;
    case NEWS_HOT: k.hotTold = 1; break;
    case NEWS_COLD: k.coldTold = 1; break;
    case NEWS_WIND: k.windTold = 1; break;
    case NEWS_SUN: k.sunDay = dayOf(t); break;
    default: break;
  }
}

Moment Scout::example(Scene s) {
  static const char* const WORDS[SCENE_COUNT][2] = {{"", ""}, {"SUN", "21\xC2\xB0"}, {"CLOUDY", "14\xC2\xB0"}, {"SUN", "24\xC2\xB0"},
    {"RAIN", "16:00"}, {"RESET", "15:40"}, {"", ""}, {"", ""}, {"RAIN IN", "40 MIN!"}, {"SNOW!", ""}, {"32\xC2\xB0", "HOT!"},
    {"BRRR", "-5\xC2\xB0"}, {"WINDY!", ""}, {"SUN!", ""}};
  Moment m;
  m.scene = s;
  m.season = s == TRIP_FEATHER ? AUTUMN : s == NEWS_HOT ? SUMMER : s == NEWS_COLD || s == NEWS_SNOW ? WINTER : SPRING;
  strcpy(m.top, WORDS[s][0]);
  strcpy(m.bottom, WORDS[s][1]);
  return m;
}
