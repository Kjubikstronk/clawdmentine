// Which secret comes when. Plain C++ without drawing, covered by tests/test_secrets.cpp.
#include "secrets.h"
#include <math.h>
#include <string.h>
#include "fast_sin.h"

static const char* const NAMES[SECRET_COUNT] = {"", "high-tide", "moon-firefly", "back-of-head", "pocket", "glass-check"};
const char* secretName(Secret s) { return NAMES[s]; }
Secret secretFromName(const char* n) {
  for (int i = 1; i < SECRET_COUNT; i++) if (!strcmp(n, NAMES[i])) return (Secret)i;
  return SECRET_NONE;
}

namespace secrets {
// The moon doesn't keep an even pace: counted in average months it can be off by more than half a
// day. These are the biggest corrections from Jean Meeus, Astronomical Algorithms, chapter 49.
int64_t fullMoon(int64_t unixTime) {
  const double MONTH = 29.530588861, FIRST = 10962.59766;  // new moon of 6 January 2000, in days since 1970
  double k = (int)((unixTime / 86400.0 - FIRST) / MONTH) + .5;  // the middle of the month we are in
  auto angle = [k](double start, double step) { double a = (start + step * k) / 360; return (float)((a - (int)a) * 6.283185307); };
  float sun = angle(2.5534, 29.1053567), moon = angle(201.5643, 385.81693528), height = angle(160.7108, 390.67050284);
  float shift = -.40614f * sinf(moon) + .17302f * sinf(sun) + .01614f * sinf(2 * moon) + .01043f * sinf(2 * height)
              + .00734f * sinf(moon - sun) - .00515f * sinf(moon + sun) + .00209f * sinf(2 * sun);
  return (int64_t)((FIRST + MONTH * k + shift) * 86400);
}

Secret Plan::pick(uint32_t now, int64_t unixNow, const struct tm& t, int64_t sunset, bool asleep, bool quiet, uint32_t calm, int32_t unit) {
  if (!unixNow || calm < 45000) return SECRET_NONE;
  int h = t.tm_hour, y = t.tm_year + 1899;
  int32_t today = y * 365 + y / 4 - y / 100 + y / 400 + t.tm_yday - (h < 6);
  if (today != day) {
    day = today;
    memset(shown, 0, sizeof shown);
    memset(cut, 0, sizeof cut);
  }
  // An owner can change zones without changing the date. Resolve local
  // midnight once per offset, including on nights the clocks change.
  int64_t key = unixNow - (h * 60 + t.tm_min) * 60 - t.tm_sec + (h < 6 ? 0 : 86400);
  if (key != midnightKey) {
    midnightKey = key;
    struct tm start = t;
    start.tm_mday += h >= 6;
    start.tm_hour = start.tm_min = start.tm_sec = 0;
    start.tm_isdst = -1;
    int64_t midnight = mktime(&start);
    if (midnight == -1) midnight = key;
    int64_t off = midnight - fullMoon(midnight);
    full = off >= -12 * 3600 && off < 12 * 3600;
  }
  if (waits && now - last < pause) return SECRET_NONE;
  waits = false;
  bool awake = !asleep && !quiet;

  // Halloween, from three in the afternoon: the ghost and the other face take turns, twice each.
  if (t.tm_mon == 9 && t.tm_mday == 31 && h >= 15 && awake) {
    Secret s = shown[SECRET_POCKET] > shown[SECRET_BACK] ? SECRET_BACK : SECRET_POCKET;
    // Leave room for the whole scene before November starts.
    if (shown[s] < 2 && !(h == 23 && t.tm_min == 59 && t.tm_sec >= 44)) return s;
  }

  // A full moon rises when the sun goes down. First it's the tide, and later the fireflies come.
  int64_t light = sunset - unixNow;
  if (full && (h < 6 || (h >= 18 && (light <= 0 || light > 12 * 3600)))) {
    if (h >= 18 && awake && !shown[SECRET_TIDE]) return SECRET_TIDE;
    if ((h >= 22 || h < 6 || quiet || shown[SECRET_TIDE]) && shown[SECRET_FIREFLY] < 3) return SECRET_FIREFLY;
  }

  // One day in 45, from a different hour each time. On some of them nobody is there.
  uint32_t dice = (uint32_t(today) * 31u + uint32_t(unit)) * 2654435761u;
  dice ^= dice >> 15;
  if (dice % 45 == 0 && h >= 9 + (int)(dice >> 16) % 9 && h < 21 && awake && !shown[SECRET_GLASS]) return SECRET_GLASS;
  return SECRET_NONE;
}

void Plan::finished(Secret s, uint32_t now, bool seen) {
  waits = true;
  last = now;
  pause = (seen ? 45 : 5) * 60000;
  if (seen) shown[s]++;
  else if (++cut[s] > 2) shown[s] = 9;  // work cut it off three times, so not today
}
}  // namespace secrets
