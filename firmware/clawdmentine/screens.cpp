#include "screens.h"
#include "startup.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "extras.h"
#include "gfx.h"
#include "nights.h"
#include "party.h"
#include "qrcodegen.h"
#include "secrets.h"
#include "fast_sin.h"
using namespace gfx;

namespace screens {
Screen current = SC_FACE;
Weather weather;
bool quiet = false;
Scout scout;

namespace {
const uint16_t INK = hex(0x1E1310), CREAM = hex(0xFFF6EC), ORANGE = hex(0xF08A62), BLUE = hex(0x8FB8F0),
               DIM = hex(0x3A2B26), GREY = hex(0xB8A69D), RED = hex(0xFF5A45), GREEN = hex(0x7FD66B),
               AMBER = hex(0xFFC044), GOLD = hex(0xFFE066), SKY = hex(0xD6F0FF);

float phase(uint32_t now, uint32_t period) { return (now % period) * 6.28319f / period; }
float clampf(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }
float smooth(float x) { x = clampf(x, 0, 1); return x * x * (3 - 2 * x); }

char message[121] = "";
uint32_t sayUntil = 0, moodUntil = 0;
Mood forced = M_NEUTRAL;
const char *noticeA = nullptr, *noticeB = nullptr;

// Smooth cross-transition envelopes so props & overlays glide out cleanly on transitions!
uint32_t lastEnvNow = 0;
float envThink = 0, envNeeds = 0, envDone = 0, envError = 0, envSleep = 0, envTidy = 0;
float envComet = 0, envGauge = 0, envYear = 0, envSweat = 0, envLow = 0, envCap = 1;
float glance = 0, helpersShown = 0;  // glance: 0 = face, 1 = time and weather
uint32_t chillAt = 0, sweatSince = 0, lowSince = 0;
bool chilling = false;
uint32_t yearDemo = 0;
float envDance = 0;
Moment moment;            // what the Scout is up to
bool momentOn = false, momentTry = false;
uint32_t momentAt = 0, momentEnd = 0;
float envMoment = 0;
Secret secret = SECRET_NONE;  // the one that plays, or that has just been cut off
bool secretOn = false, secretTry = false;
uint32_t secretAt = 0, secretAge = 0;
float envSecret = 0;
secrets::Plan secretPlan;
nights::Show night;       // his little scene in the night
bool nightTry = false, nightOut = false;
uint32_t nightAt = 0, nightAge = 0;
float envNight = 0, envZs = 1;
nights::Plan nightPlan;
nights::DayPlan dayPlan;
uint32_t bigAt = 0, bigAge = 0;  // the party after a huge task
bool bigTry = false;
float envBig = 0;
uint32_t lightUntil = 0;    // the button makes him bright for a while
uint8_t al(float a) { return (uint8_t)(255 * (a < 0 ? 0 : a > 1 ? 1 : a)); }
uint32_t thinkSince = 0, needsSince = 0, errorSince = 0, sleepSince = 0;
float cometSpeed = 0.1f;

Status lastCapStatus = ST_IDLE;
Activity lastCapAct = ACT_OTHER;
uint32_t capSince = 0;

void stepEnv(float& v, bool on, float dt, float riseSec = 0.22f, float fallSec = 0.26f) {
  if (on) v = fminf(1.0f, v + dt / riseSec);
  else    v = fmaxf(0.0f, v - dt / fallSec);
}

// Milliseconds from New Year at local midnight, from -10000 (countdown) to 180000.
bool newYear(uint32_t now, time_t unixNow, int32_t& ms, int& year) {
  static uint32_t midnight = 0;
  static bool running = false;
  if (yearDemo) {
    ms = (int32_t)(now - yearDemo) - 6000;
    if (ms > 24000) yearDemo = 0;
  }
  if (!yearDemo) {
    if (!unixNow) return running = false;
    time_t shifted = unixNow + 10;
    struct tm t;
#ifdef _WIN32
    localtime_s(&t, &shifted);
#else
    localtime_r(&shifted, &t);
#endif
    if (t.tm_yday || t.tm_hour || t.tm_min > 3) return running = false;
    int32_t sec = t.tm_min * 60 + t.tm_sec - 10;
    if (sec >= 180) return running = false;
    // The clock only gives whole seconds, so millis() fills in between them.
    uint32_t guess = now - sec * 1000;
    int32_t off = guess - midnight;
    if (!running || off < -1200 || off > 1200) midnight = guess;
    running = true;
    ms = now - midnight;
  }
  if (!unixNow) {  // the demo, before the clock is set
    year = 0;
    return true;
  }
  time_t later = unixNow + 40 * 86400;  // the coming year, also in the demo
  struct tm t;
#ifdef _WIN32
  localtime_s(&t, &later);
#else
  localtime_r(&later, &t);
#endif
  year = t.tm_year + 1900;
  return true;
}

// When nothing happens, the face slowly makes room for the time and weather and
// comes back, again and again.
const uint32_t CHILL_WAIT = 20000, GLANCE_EVERY = 62000, GLANCE_FOR = 17000;
const float GLIDE_SEC = 2.8f;
// In the cold he puts on his scarf for one clock, and not again for at least this long.
const uint32_t SCARF_EVERY = 30 * 60000;
bool scarfOn = false;
uint32_t scarfAt = 0;  // last seen in it, 0 = not yet
// At night he has better things to do (nights.cpp), so the clock comes up far less often.
const uint32_t GLANCE_NIGHT = 300000, GLANCE_ASLEEP = 900000;

const char* const THINK_WORDS[] = {"Pondering", "Scheming", "Musing", "Brewing", "Untangling", "Percolating"};

uint16_t limitColor(float pct, uint16_t normal) { return pct >= 90 ? RED : pct >= 75 ? AMBER : normal; }

void duration(char* out, size_t n, int64_t s) {
  if (s < 60) s = 60;
  int d = s / 86400, h = s / 3600 % 24, m = s / 60 % 60;
  if (d) snprintf(out, n, "%dd %dh", d, h);
  else if (h) snprintf(out, n, "%dh %02dm", h, m);
  else snprintf(out, n, "%dm", m);
}

void wrapped(const Font& f, const char* s, float cy, int maxW, float lineH, uint16_t c) {
  char line[4][64] = {{0}};
  int n = 0;
  while (*s && n < 4) {
    while (*s == ' ') s++;
    const char* e = s;
    while (*e && *e != ' ') e++;
    size_t len = e - s;
    char word[48];
    if (len > 40) len = 40;
    for (;;) {
      while (len > 1 && (s[len] & 0xC0) == 0x80) len--;
      snprintf(word, sizeof word, "%.*s", (int)len, s);
      if (len <= 1 || textWidth(f, word) <= maxW) break;
      len--;
    }
    if (!len) break;
    char tryLine[64];
    int k = snprintf(tryLine, sizeof tryLine, "%s%s%.*s", line[n], line[n][0] ? " " : "", (int)len, s);
    if (line[n][0] && (k >= (int)sizeof tryLine || textWidth(f, tryLine) > maxW)) {
      n++;
      continue;
    }
    strcpy(line[n], tryLine);
    s += len;
  }
  if (n < 4 && line[n][0]) n++;
  else if (n == 4 && *s) strcpy(line[3] + (strlen(line[3]) > 60 ? 60 : strlen(line[3])), "...");
  for (int i = 0; i < n; i++) text(f, 120, cy + (i - (n - 1) / 2.0f) * lineH, line[i], c);
}

// Delicate fruit-rind rim gauges (5-hour left, weekly right) blended over the 3D shaded sphere!
// The numbers only arrive while Claude Code runs on the linked computer.
bool oldUsage(const State& st, uint32_t now) { return now - st.usageAt > 60 * 60000u; }

void rimGauges(const State& st, uint32_t now, time_t unixNow, float env) {
  if (env <= 0.02f) return;
  if (oldUsage(st, now)) env *= .45f;  // pale means that they are old
  float v[2] = {st.fiveHour.now(unixNow), st.week.now(unixNow)};
  uint8_t trkA = (uint8_t)(72 * env);
  uint8_t fillA = (uint8_t)(235 * env);
  for (int i = 0; i < 2; i++) {
    if (v[i] < 0) continue;
    float pct = v[i] > 100 ? 100 : v[i], from = i ? 36 : 210, len = 114;
    arc(120, 120, 112.5f, 116.8f, from, from + len, INK, trkA);
    if (pct < 1) continue;
    float fill = len * pct / 100;
    uint16_t c = pct >= 90 ? hex(0xFF4742) : CREAM;
    if (i) arc(120, 120, 112.5f, 116.8f, from + len - fill, from + len, c, fillA);
    else arc(120, 120, 112.5f, 116.8f, from, from + fill, c, fillA);
  }
}

const float USED_UP = 99.5f;
float limitUsed(const State& st, time_t unixNow) { return fmaxf(st.fiveHour.now(unixNow), st.week.now(unixNow)); }

// A limit that is used up stops Claude until it resets. Of two, the later one counts.
const Limit& fullest(const State& st, time_t unixNow) {
  float five = st.fiveHour.now(unixNow), week = st.week.now(unixNow);
  if (five >= USED_UP && week >= USED_UP) return st.week.resetsAt > st.fiveHour.resetsAt ? st.week : st.fiveHour;
  return week > five ? st.week : st.fiveHour;
}

// "Fresh limit in 1h 20m", or nothing if the time is not known.
bool freshIn(char* b, size_t size, const State& st, time_t unixNow, const char* words = "Fresh limit in") {
  const Limit& l = fullest(st, unixNow);
  if (!unixNow || l.resetsAt <= unixNow) return false;
  char d[20];
  duration(d, sizeof d, l.resetsAt - unixNow);
  snprintf(b, size, "%s %s", words, d);
  return true;
}

// A question from more than an hour ago, which no longer takes over his face.
bool stillWaits(char* b, size_t size, const State& st, uint32_t now) {
  if (!st.waiting) return false;
  unsigned h = (now - st.waitSince) / 3600000;  // whole hours, so that it stays inside the lines on the rim
  if (st.waiting > 1) snprintf(b, size, "%d need you \u00b7 %uh", st.waiting, h);
  else snprintf(b, size, "Still needs you \u00b7 %uh", h);
  return true;
}

bool freshLimit(const State& st, time_t unixNow) {
  int64_t ago = unixNow - st.fiveHour.resetsAt;
  return unixNow && st.fiveHour.resetsAt && st.fiveHour.pct >= 50 && ago >= 0 && ago < 60;
}

Mood moodFor(const State& st, time_t unixNow, uint32_t now) {
  switch (st.status) {
    case ST_THINKING: return M_THINKING;
    case ST_WORKING: return M_FOCUSED;
    case ST_NEEDS: return M_ALERT;
    case ST_DONE: return M_HAPPY;
    case ST_ERROR: return M_DIZZY;
    case ST_SLEEP: return M_SLEEPY;
    case ST_TIDY: return M_NEUTRAL;
    case ST_IDLE: break;
  }
  if (freshLimit(st, unixNow)) return M_LOVE;
  if (limitUsed(st, unixNow) >= 90) return M_DROWSY;
  if (quiet) return M_DROWSY;        // up late with you
  if (glance > 0) return M_NEUTRAL;  // it is busy looking at the time
  static uint32_t due = 0, began = 0;
  static Mood gag = M_NEUTRAL;
  if (!due) due = (now + 24000) | 1;
  if ((int32_t)(now - due) >= 0) {
    static const Mood fun[] = {M_WINK, M_SMUG, M_SQUISH, M_SURPRISED, M_LOVE};
    static unsigned i = 0;
    i = (i + 1 + rand() % 4) % 5;
    gag = fun[i];
    began = now;
    due = (now + 30000 + rand() % 45000) | 1;
  }
  return now - began < 1700 ? gag : M_NEUTRAL;
}

bool partyTime(uint32_t now, time_t unixNow) {
  int32_t ms;
  int year;
  return newYear(now, unixNow, ms, year) && ms < 60000;
}

Mood partyMood(int32_t ms) {
  if (ms < -3000) return M_NEUTRAL;
  if (ms < 0) return M_SURPRISED;
  // Dances, then looks up at the show for a while, and so on.
  return ms < 9000 || (ms < 60000 && ms / 1000 % 14 >= 6) ? M_HAPPY : M_NEUTRAL;
}

void rimComet(float headDeg, float headLen, uint16_t c, float env) {
  if (env <= 0.02f) return;
  // It passes behind the leaves, which cover the top 22 degrees on each side.
  auto part = [c](float from, float to, uint8_t a) {
    float turn = floorf(from / 360) * 360;
    from -= turn;
    to -= turn;
    for (int i = 0; i < 2; i++) {
      float f = fmaxf(from, 22 + i * 360), t = fminf(to, 338 + i * 360);
      if (f < t) arc(120, 120, 111.5f, 117.5f, f, t, c, a);
    }
  };
  part(headDeg - headLen * 1.45f, headDeg - headLen * 0.7f, (uint8_t)(65 * env));
  part(headDeg - headLen * 0.7f, headDeg, (uint8_t)(145 * env));
  part(headDeg, headDeg + headLen, (uint8_t)(245 * env));
}

// Single-polygon glowing crescent moon (seamless over any 3D shaded background — zero flat cutout!).
void drawCrescent(float cx, float cy, float r, float rot, uint16_t c, uint8_t alpha) {
  if (r < 2.0f || alpha < 4) return;
  constexpr int N = 13;
  Pt p[N * 2];
  float cs = cosf(rot), sn = sinf(rot);
  auto xf = [&](float lx, float ly) -> Pt { return {cx + lx * cs - ly * sn, cy + lx * sn + ly * cs}; };
  // Outer arc sweeps from -122 deg to +122 deg (244 deg C-shape); inner arc returns smoothly inside!
  for (int i = 0; i < N; i++) {
    float a = (-2.13f) + i * (4.26f / (N - 1));
    p[i] = xf(-r * cosf(a), r * sinf(a));
  }
  for (int i = 0; i < N; i++) {
    float u = 1.0f - (float)i / (N - 1);
    float a = (-2.13f) + u * 4.26f;
    float ir = r * 0.80f;
    // Offset inner circle slightly toward open side (+x) to form a crisp tapered crescent!
    float lx = 0.44f * r - ir * cosf(a * 0.78f);
    float ly = ir * sinf(a * 0.78f) * 1.08f;
    p[N + i] = xf(lx, ly);
  }
  poly(p, N * 2, c, alpha);
}

// Well-spaced glossy thought bubbles + unmistakable radiant "AHA!" golden starburst!
void thinkingProps(uint32_t age, float env) {
  if (env <= 0.02f) return;
  float liftOut = 16.0f * (1.0f - env);
  uint32_t u = age % 5200;

  if (u < 2920) {
    float side = u < 1400 ? -1 : 1;
    float edgeFade = fminf(1.0f, fminf(u < 1400 ? 1400.0f - u : u - 1400.0f, 2920.0f - u) / 260.0f);
    float fade = edgeFade * env;
    // Three distinct ascending bubbles pushed cleanly outward clear of his small eye!
    static const float BX[3] = {50.0f, 64.0f, 77.0f};
    static const float BY[3] = {75.0f, 60.0f, 46.0f};
    static const float BR[3] = {3.2f,  4.8f,  6.8f};
    for (int i = 0; i < 3; i++) {
      float wave = sinf(phase(age, 1800) - i * 1.15f);
      float pop = smooth(clampf((fade - i * 0.12f) / 0.52f, 0.0f, 1.0f));
      if (pop < 0.05f) continue;
      float r = BR[i] * pop * (0.94f + 0.08f * wave);
      float x = 120.0f + side * (BX[i] + 2.2f * wave);
      float y = BY[i] + (side > 0 ? 5.0f : 2.0f) - 2.6f * wave - liftOut;
      uint8_t a = (uint8_t)(242 * pop * env);
      circle(x + 0.8f, y + 1.8f, r + 1.2f, hex(0x702610), (uint8_t)(a * 2 / 5));
      circle(x, y, r, CREAM, a);
      if (r > 4.0f) circle(x - r * 0.30f, y - r * 0.30f, r * 0.28f, hex(0xFFFFFF), a);
    }
  }

  if (u >= 2850 && u < 4350) {
    float f = (u - 2850) / 1500.0f;
    float pop = f < 0.18f ? smooth(f / 0.18f) : f > 0.72f ? smooth((1.0f - f) / 0.28f) : 1.0f;
    float burst = pop * env;
    if (burst > 0.04f) {
      float ix = 188, iy = 68 - liftOut * 0.6f;
      float pulse = 1.0f + 0.14f * sinf(f * 12.566f);
      circle(ix, iy, 20.0f * burst, GOLD, (uint8_t)(96 * burst));
      for (int i = 0; i < 3; i++) {
        float ang = (-1.15f + i * 0.58f);
        float r0 = (13.0f + 4.0f * f) * burst, r1 = (21.5f + 5.0f * f) * burst;
        line(ix + r0 * cosf(ang), iy + r0 * sinf(ang),
             ix + r1 * cosf(ang), iy + r1 * sinf(ang), 3.2f * burst, GOLD, (uint8_t)(240 * burst));
      }
      sparkle(ix, iy, 18.0f * burst * pulse, GOLD, f * 1.1f, (uint8_t)(245 * burst));
      sparkle(ix, iy, 10.8f * burst * pulse, CREAM, f * 1.1f, (uint8_t)(255 * burst));
    }
  }
}

void celebration(float fx, float fy, uint32_t age, float env) {
  if (env <= 0.02f) return;
  static const uint16_t PAL[5] = {CREAM, GOLD, hex(0xFF7B54), hex(0x74C6FF), hex(0xFF86B4)};
  float t = age >= 3600000 ? 10 : age / 1000.0f;
  if (t >= .14f && t < .58f) {
    float u = (t - .14f) / .44f, r = 26 + 82 * (1 - (1 - u) * (1 - u));
    arc(fx, fy - 4, r - 6.0f, r, 0, 360, CREAM, (uint8_t)((1 - u) * (1 - u) * 175 * env));
  }
  if (t >= .24f && t < .66f) {
    float u = (t - .24f) / .42f, r = 20 + 72 * (1 - (1 - u) * (1 - u));
    arc(fx, fy - 4, r - 3.5f, r, 0, 360, GOLD, (uint8_t)((1 - u) * (1 - u) * 140 * env));
  }
  for (int i = 0; i < 24; i++) {
    int ms = (int)age - (i < 14 ? 170 : 880) - i % 6 * 32;
    if (ms <= 0 || ms >= 1750) continue;
    float b = ms * .001f;
    float y = 132 - (238 + i * 37 % 96) * b + 206 * b * b;
    float size = fminf(1, fminf(ms / 85.0f, (162 - y) / 30)) * env;
    if (size <= 0.05f) continue;
    float x = 120 + (i % 2 ? 1 : -1) * (80 - (10 + i % 5 * 11) * b + 35 * b * b);
    uint16_t c = PAL[i % 5];
    uint8_t a = (uint8_t)(255 * env);
    if (i % 5 == 0) sparkle(x, y, 8.8f * size, c, b * 3 + i, a);
    else if (i % 3 == 0) circle(x, y, 4.4f * size, c, a);
    else roundRect(x, y, 11.0f * size, (2 + 5.2f * fabsf(cosf(b * 6.5f + i))) * size, 1.8f, c, b * 4.5f + i, -999, 0, a);
  }
  if (t < .28f) return;
  float stay = fminf(1.0f, (t - .28f) / .28f) * env;
  static const int8_t SX[4] = {-90, 90, -82, 84}, SY[4] = {-22, -24, 46, 44};
  for (int i = 0; i < 4; i++) {
    float pulse = .5f + .5f * sinf(phase(age, 1280 + i * 190) + i * 1.9f);
    sparkle(fx + SX[i], fy + SY[i], (4.2f + 6.2f * pulse) * stay, i % 2 ? GOLD : CREAM,
            phase(age, 7000) + i, (uint8_t)((140 + 115 * pulse) * env));
  }
  for (int i = 0; i < 4; i++) {
    float p = ((age + i * 700) % 2800) / 2800.0f;
    float a = (p < .2f ? p / .2f : (1 - p) / .8f) * stay;
    float side = (i & 1) ? 1.0f : -1.0f;
    float mx = 120 + side * (86 - 10 * (i / 2)) + 5 * sinf(p * 6.283f + i);
    float my = 152 - 96 * p;
    if (i < 2) sparkle(mx, my, 6.0f * a, i ? CREAM : GOLD, p * 3.0f, (uint8_t)(235 * a));
    else circle(mx, my, 3.0f * a, i % 2 ? CREAM : GOLD, (uint8_t)(215 * a));
  }
}

void errorProps(float fx, float fy, float roll, uint32_t age, float env) {
  if (env <= 0.02f) return;
  if (age < 240) {
    float u = age / 240.0f, a = sinf(u * 3.14159f) * env;
    for (int i = 0; i < 6; i++) {
      float ang = -2.45f + i * 0.98f;
      float r0 = 68 + 14 * u, r1 = 84 + 16 * u;
      line(fx + r0 * cosf(ang), fy + r0 * sinf(ang),
           fx + r1 * cosf(ang), fy + r1 * sinf(ang), 4.0f * a, GOLD, (uint8_t)(240 * a));
    }
  }
  if (age < 120) return;
  float fade = fminf(1.0f, (age - 120) / 220.0f) * env;
  float expand = 1.0f + 0.25f * (1.0f - env);
  float cs = cosf(roll), sn = sinf(roll);
  auto at = [&](float x, float y) -> Pt { return {fx + x * cs - y * sn, fy + x * sn + y * cs}; };
  for (int i = 0; i < 10; i++) {
    float a = phase(age, 4200) + i * .6283f;
    Pt p = at(46 * expand * cosf(a), -47 + 8.8f * sinf(a));
    circle(p.x, p.y, 1.8f, GOLD, (uint8_t)(fade * 120));
  }
  for (int i = 0; i < 2; i++) {
    float a = phase(age, 1920) + i * 3.14159f, z = sinf(a);
    Pt p = at(46 * expand * cosf(a), -47 + 8.8f * z);
    sparkle(p.x, p.y, 12.5f * fade * (.82f + .28f * z), i ? CREAM : GOLD,
            phase(age, 2500) + i, (uint8_t)(fade * (220 + 35 * z)));
  }
  float d = (age % 2200) / 2200.0f;
  float fall = d * d * 0.65f + d * 0.35f;
  float sc = d < .16f ? d / .16f : d > .82f ? (1 - d) / .18f : 1.0f;
  uint8_t a = (uint8_t)(sc * 245 * env);
  Pt p = at(83, -22 + fall * 34);
  Pt dropS[9], drop[9];
  drop[0] = {p.x, p.y - 9.4f * sc};
  for (int i = 0; i < 8; i++) {
    float b = -.55f + i * .606f;
    drop[i + 1] = {p.x + 5.8f * sc * cosf(b), p.y + 3 * sc + 5.8f * sc * sinf(b)};
  }
  for (int i = 0; i < 9; i++) dropS[i] = {drop[i].x + 1.2f * sc, drop[i].y + 2.0f * sc};
  poly(dropS, 9, hex(0x6E160B), (uint8_t)(a / 3));
  poly(drop, 9, SKY, a);
  circle(p.x - 1.6f * sc, p.y + 3 * sc, 2.0f * sc, hex(0xFFFFFF), a);
}

// "Needs you!": a round badge with a "!", which turns into a "?" after 20 minutes, and a ring that
// closes on both sides of his leaf. dim is 1 in quiet hours: then the mark is light, and nothing pulses.
void needsProps(float fx, uint32_t age, float env, float dim) {
  float t = age * .001f, launch = smooth(t / .23f);
  float soft = (age < 3000 ? 1 - smooth((t - 2.2f) / .8f) : 0) * (1 - dim), beat = age < 2900 ? fabsf(sinf(phase(age, 1350))) : 0;
  float tilt = age < 3000 ? .17f * sinf(t * 8) * soft : .08f * sinf(phase(age, 6400));
  float s = env * launch * (1 + .15f * beat * soft);
  if (s < .01f) return;
  float x = 120 + (fx - 120) * .24f, y = 71 - 5 * beat * soft;
  const uint16_t coral = hex(0xE9372F), plate = mix(CREAM, hex(0xDC5A42), al(dim)), mark = mix(coral, CREAM, al(dim));
  const uint16_t shd = mix(hex(0xAA5218), hex(0x2D140C), al(dim));
  float sweep = 150 * smooth(t / .52f);
  for (int side = -1; side <= 1; side += 2) {
    float a = side < 0 ? 338 - sweep : 22;
    arc(120, 120, 112 - soft * 5, 118, a, a + sweep, CREAM, (uint8_t)(env * (139 + 86 * soft)));
    if (t < 2.6f && dim < .5f) {
      float pop = sinf(3.14159f * smooth((age % 1200) * .001f / .86f));
      for (int j = 0; j < 3; j++) {
        float h = 19 + j * 8;
        line(x + side * (25 + j * 2), y - h + 15, x + side * (25 + j * 2 + 11 * pop), y - h + 15 - 6 * pop, 3.8f * pop, coral, (uint8_t)(220 * pop));
      }
    }
  }
  circle(x, y + 2, 23 * s, shd);
  Pt tipShd[] = {{x + 4 * s, y + 19 * s}, {x + 15 * s, y + 28 * s}, {x + 16 * s, y + 14 * s}};
  poly(tipShd, 3, shd);
  if (dim > .05f) circle(x, y, 24.4f * s, hex(0xF0C8B0), al(dim * .45f));
  circle(x, y, 23 * s, plate);
  Pt tip[] = {{x + 4 * s, y + 17 * s}, {x + 15 * s, y + 26 * s}, {x + 16 * s, y + 12 * s}};
  poly(tip, 3, plate);
  // Crisp pop-swap at 20 minutes (shrink "!" out, then grow "?" in — never overlapping!)
  float q = smooth((t - 1198) / 2);
  if (q >= .5f) {
    float g = smooth((q - .5f) * 2), qs = s * (.25f + .75f * g);
    arc(x, y - 6 * qs, 5 * qs, 11 * qs, -85, 158, mark, al(g));
    line(x + 3 * qs, y + qs, x, y + 5 * qs, 6 * qs, mark, al(g));
  } else {
    float g = smooth(1 - q * 2), es = s * (.25f + .75f * g);
    line(x + 12 * tilt * es, y - 13 * es, x, y + 3 * es, 8 * es, mark, al(g));
  }
  circle(x, y + 13 * s, 3.8f * s, mark);
}

// A small task gets a small badge: a tick, a heart or a star.
void medal(float t, int which, float amount) {
  float s = smooth(t / .32f) * amount;
  if (s < .01f) return;
  float x = 120 + 5 * sinf(t * 5), y = 66 + 6 * cosf(t * 9) * smooth(1 - t);
  const uint16_t c = hex(0x197145), red = hex(0xE5484D);
  circle(x, y + 2, 21 * s, c);
  circle(x, y, 21 * s, CREAM);
  if (which == 0) {
    line(x - 11 * s, y, x - 3 * s, y + 8 * s, 6 * s, c);
    line(x - 3 * s, y + 8 * s, x + 12 * s, y - 9 * s, 6 * s, c);
  } else if (which == 1) {
    for (int i = -1; i <= 1; i += 2) circle(x + 6 * i * s, y - 4 * s, 7 * s, red);
    Pt p[] = {{x - 12 * s, y}, {x + 12 * s, y}, {x, y + 13 * s}};
    poly(p, 3, red);
  } else {
    sparkle(x, y, 17.5f * s, hex(0xD96012), .45f * sinf(t * 5));
    sparkle(x, y, 10.5f * s, hex(0xFFE46B), .45f * sinf(t * 5));
  }
}

// Sleep: real single-polygon glowing crescent moon + 2 twinkling dusk stars + warm peach z/Z!
// zs: the z's alone, which stop when he wakes up under his moon.
void sleepProps(float fx, float fy, uint32_t age, float env, float zs = 1) {
  if (env <= 0.02f) return;
  float liftOut = 14.0f * (1.0f - env);
  float rockY = 2.0f * sinf(phase(age, 4200));
  float rockA = 0.08f * sinf(phase(age, 6400));
  drawCrescent(64, 62 + rockY - liftOut, 15.0f * env, rockA, CREAM, (uint8_t)(235 * env));

  float tw1 = 0.5f + 0.5f * sinf(phase(age, 2800));
  float tw2 = 0.5f + 0.5f * sinf(phase(age, 3500) + 2.2f);
  sparkle(89, 74 - liftOut, env * (4.0f + 2.6f * tw1), CREAM, phase(age, 8000), (uint8_t)(230 * env));
  sparkle(42, 85 - liftOut, env * (2.6f + 2.2f * tw2), GOLD, -phase(age, 9500), (uint8_t)(215 * env));

  for (int i = 0; i < 3; i++) {
    float f = ((age + i * 1200) % 3600) / 3600.0f;
    float a = (f < .12f ? f / .12f : f > .72f ? (1 - f) / .28f : 1.0f) * env * zs;
    if (a <= 0.18f) continue;
    text(f > .45f ? FONT_M : FONT_S,
         fx + 33 + 27 * f + 8.0f * sinf(f * 6.283f),
         fy - 20 - 46 * f - liftOut,
         f > .62f ? "Z" : "z",
         hex(0xFFD2C4), CENTER, (uint8_t)(255 * a));
  }
}

void smallMoodProps(Mood m, float fx, float fy, uint32_t now) {
  if (m == M_LOVE) {
    float p = phase(now, 1400);
    sparkle(fx - 88, fy - 28, 5.8f + 2.8f * sinf(p), CREAM, .3f);
    sparkle(fx + 88, fy - 24, 5.8f + 2.8f * cosf(p), CREAM, -.3f);
    for (int i = 0; i < 2; i++) {
      float f = ((now + i * 1300) % 2600) / 2600.0f;
      float a = f < .2f ? f / .2f : (1 - f) / .8f;
      float hx = fx + (i ? 74.0f : -74.0f) + 6 * sinf(f * 6.283f);
      float hy = fy + 26 - 64 * f;
      float r = 4.2f * (0.7f + 0.3f * sinf(f * 3.14159f));
      uint16_t hc = hex(0xD92B56);
      uint8_t ha = (uint8_t)(220 * a);
      circle(hx - r * 0.55f, hy, r * 0.72f, hc, ha);
      circle(hx + r * 0.55f, hy, r * 0.72f, hc, ha);
      Pt tri[3] = {{hx - r * 1.15f, hy + r * 0.2f}, {hx + r * 1.15f, hy + r * 0.2f}, {hx, hy + r * 1.55f}};
      poly(tri, 3, hc, ha);
    }
  } else if (m == M_SURPRISED) {
    float p = 0.65f + 0.35f * sinf(phase(now, 900));
    for (int i = 0; i < 4; i++) {
      float side = (i & 1) ? 1.0f : -1.0f;
      float yOff = i < 2 ? -52.0f : -26.0f;
      float x0 = fx + side * 74.0f, y0 = fy + yOff;
      line(x0, y0, x0 + side * (11 * p), y0 - 8 * p, 3.6f, CREAM, 225);
    }
  } else if (m == M_SAD) {
    // A tear wells up under one eye, hangs there, and rolls down his cheek after the sniff.
    float f = (face::moodAge(now) % 2800) / 2800.0f;
    float grow = smooth((f - .06f) / .30f), fall = clampf((f - .46f) / .38f, 0, 1);
    fall *= fall;
    float s = grow * (1 - smooth((f - .80f) / .08f));
    if (s > .08f) {
      float tx = fx + 50 + 9 * fall, ty = fy + 33 + 46 * fall, r = 6.2f * s;
      auto drop = [&](float r, float tall, uint16_t c) {
        Pt p[9] = {{tx, ty - tall}};
        for (int i = 0; i < 8; i++) {
          float b = -.55f + i * .606f;
          p[i + 1] = {tx + r * cosf(b), ty + 2.6f * s + r * sinf(b)};
        }
        poly(p, 9, c);
      };
      drop(r + 1.6f, 11.5f * s, hex(0x2F62A0));
      drop(r, 9.0f * s, hex(0xD4F1FF));
      circle(tx - 1.8f * s, ty + 1.6f * s, 1.9f * s, hex(0xFFFFFF));
    }
  } else if (m == M_SMUG) {
    // A glint off his cocky side, each time the brow goes up.
    float f = (face::moodAge(now) % 1700) / 1700.0f, p = f > .30f && f < .72f ? sinf((f - .30f) / .42f * 3.14159f) : 0;
    if (p > .1f) sparkle(fx + 82, fy - 30, 12.0f * p, CREAM, .6f * f);
  } else if (m == M_ANGRY) {
    // Plump outlined Sunlit Plush kettle-steam clouds curling UP inside the circle on every huff!
    float t = (face::moodAge(now) % 1900) / 1000.0f - 1.00f;
    const uint16_t RIM_ST = hex(0x8C2218), BEL_ST = hex(0xFFD6C8);
    for (int i = 0; i < 4; i++) {
      float f = (t - (i / 2) * .14f) / .62f, side = i % 2 ? 1.0f : -1.0f;
      if (f <= 0 || f >= 1) continue;
      float out = 1.0f - (1.0f - f) * (1.0f - f);
      float sc = sinf(powf(f, 0.72f) * 3.14159f);
      if (sc < 0.14f) continue;
      // Curves smoothly outward then UPWARD so the whole plush cloud stays well inside the bezel!
      float cx = fx + side * (63.0f + 22.0f * out);
      float cy = fy - 24.0f - 10.0f * out - 30.0f * f * f;
      float r0 = (6.8f + 3.4f * out) * sc, r1 = r0 * 0.76f;
      float ox = -side * r0 * 0.68f, oy = r0 * 0.24f;
      // Layered Sunlit Plush steam puff: warm crimson-terracotta rim -> peach belly -> bright cream top!
      circle(cx + 0.5f, cy + 1.3f, r0 + 2.0f, RIM_ST);
      circle(cx + ox + 0.5f, cy + oy + 1.3f, r1 + 1.9f, RIM_ST);
      circle(cx, cy + 0.6f, r0, BEL_ST);
      circle(cx + ox, cy + oy + 0.5f, r1, BEL_ST);
      circle(cx - 0.6f, cy - 1.2f, r0 * 0.86f, CREAM);
      circle(cx + ox - 0.5f, cy + oy - 1.0f, r1 * 0.84f, CREAM);
    }
  }
}

// Plays his scenes in the night. True if one was drawn: then the picture is finished.
bool playedNight(const State& st, uint32_t now, time_t unixNow, const struct tm& local, bool calmNow, uint32_t calm, float dt, bool jump) {
  bool asleep = st.status == ST_SLEEP;
  if (!night.night) {
    if (!calmNow) return false;
    if (!nightTry) night = nightPlan.pick(now, unixNow, local, asleep, quiet, calm);
    // There is no sunset to look at in the rain or in the fog.
    bool sun = weather.sky == SKY_CLEAR || weather.sky == SKY_PARTLY || weather.sky == SKY_CLOUDY;
    if (!nightTry && !night.night) night = dayPlan.pick(unixNow, local, sun ? scout.forecast.sunset : 0, asleep, quiet, calm);
    if (!night.night) return false;
    nightAt = now;
    nightOut = false;
  }
  // The quiet window may open during a scene selected before it.
  if (!calmNow || jump || (quiet && !nights::dark(night.night))) nightOut = true;
  if (!nightOut) nightAge = now - nightAt, envNight = 1;
  else envNight = st.status == ST_NEEDS || jump ? 0 : envNight - dt / .22f;
  bool over = !nightOut && nightAge >= nights::length(night.night);
  if (over || envNight <= 0) {
    bool seen = over || nightAge > nights::length(night.night) * 7 / 10;
    if (nightTry) {}
    else if (night.night < NIGHT_COUNT) nightPlan.finished(night.night, now, seen);
    else dayPlan.finished(night.night, seen);
    night = nights::Show();
    nightTry = false;
    chillAt = now;
    capSince = now;
    return false;
  }
  static const State* on;
  static uint32_t clock;
  static time_t unixClock;
  on = &st; clock = now; unixClock = unixNow;
  // The lines on his rim fade before the camera moves, and in most scenes the moon on his forehead too.
  stepEnv(envSleep, !nightOut && nights::moon(night, nightAge), dt, 0.3f, 0.3f);
  stepEnv(envZs, nights::snores(night, nightAge), dt, 0.5f, 0.3f);
  stepEnv(envGauge, false, dt, 0.28f, 0.3f);
  envThink = envNeeds = envDone = envError = envTidy = envComet = envSweat = envLow = envCap = 0;
  nights::draw(night, nightAge, now, envNight, nightOut, [] {
    float fx, fy, roll;
    face::anchor(fx, fy, roll);
    if (envSleep > 0.02f) sleepProps(fx, fy, clock - sleepSince, envSleep, envZs);
    if (envGauge > 0.02f) rimGauges(*on, clock, unixClock, envGauge);
  });
  return true;
}

// The party after a huge task. True if it was drawn: then the picture is finished.
bool playedParty(const State& st, uint32_t now, bool may, float dt, bool jump) {
  bool on = may && (bigTry ? st.status == ST_IDLE || st.status == ST_SLEEP : st.status == ST_DONE && st.bigDone);
  if (!on) bigTry = false;
  if (on && !bigTry) bigAt = st.since;
  if (on && now - bigAt < party::LENGTH) bigAge = now - bigAt, envBig = 1;
  else if (on) envBig = 0, bigTry = false;
  else envBig = st.status == ST_NEEDS || jump ? 0 : fmaxf(0, envBig - dt / .22f);  // his face hurries back
  if (envBig <= 0) return false;
  envThink = envNeeds = envDone = envError = envSleep = envTidy = envComet = envSweat = envLow = envCap = envGauge = 0;
  party::draw(bigAge, now, envBig, !on);
  capSince = chillAt = now;
  return true;
}

// Starts and stops his secrets. Work cuts in at any point.
void secretMoments(const State& st, uint32_t now, time_t unixNow, const struct tm& local, bool free, float dt, bool jump) {
  static bool wasFree = false;
  static uint32_t freeAt = 0;
  if (free && !wasFree) freeAt = now;
  wasFree = free;
  bool asleep = st.status == ST_SLEEP;
  // Reject a blocked demo now. It must not be queued until morning.
  if (!secretOn && quiet && !secrets::forQuiet(secret)) secretTry = false;
  if (!secretOn && free && !momentOn && !momentTry && envMoment <= 0 && glance <= 0 && !night.night) {
    Secret s = secretTry ? secret : st.waiting || envSecret > 0 ? SECRET_NONE
             : secretPlan.pick(now, unixNow, local, scout.forecast.sunset, asleep, quiet, now - freeAt, scout.memory.firstDay);
    if (s && (!quiet || secrets::forQuiet(s))) secret = s, secretOn = true, secretAt = now, jump = false;
  }
  if (secretOn) {
    secretAge = now - secretAt;
    envSecret = 1;
    bool over = secretAge >= secrets::length(secret);
    bool stop = (quiet && !secrets::forQuiet(secret)) || (!secretTry && !unixNow);
    if (over || !free || jump || stop) {
      secretOn = false;
      // After a jump, a message or another screen has hidden it.
      if (!secretTry) secretPlan.finished(secret, now, !jump && secretAge > secrets::length(secret) * 7 / 10);
      secretTry = false;
      if (over || jump || stop) envSecret = 0;
      chillAt = now;
    }
  }
  if (!free) secretTry = false;
  if (!secretOn) stepEnv(envSecret, false, dt, .3f, .3f);
  // dt is capped to protect the springs. A stalled frame must not
  // stretch the exit. secretAge freezes at the first interrupted frame.
  if (envSecret > 0 && !secretOn && (st.status == ST_NEEDS || now - secretAt - secretAge >= 300 ||
      (quiet && !secrets::forQuiet(secret)))) envSecret = 0;
}

void drawFace(const State& st, const NetInfo& net, uint32_t now, time_t unixNow) {
  if (sayUntil && (int32_t)(sayUntil - now) <= 0) sayUntil = 0;
  if (moodUntil && (int32_t)(moodUntil - now) <= 0) moodUntil = 0;
  if (st.status == ST_NEEDS) sayUntil = moodUntil = 0;

  float dt = lastEnvNow ? (now - lastEnvNow) / 1000.0f : 0.04f;
  bool bigJump = lastEnvNow && (now - lastEnvNow > 1000);
  lastEnvNow = now;
  if (dt < 0.001f) dt = 0.001f;
  if (dt > 0.08f) dt = 0.08f;

  int32_t yearMs = 0;
  int year = 0;
  bool party = st.status != ST_NEEDS && newYear(now, unixNow, yearMs, year);
  // The first minute belongs to the fireworks. After that, work comes first again.
  if (party && yearMs > 60000 && st.status != ST_IDLE && st.status != ST_SLEEP) party = false;
  if (party) sayUntil = moodUntil = 0;
  if (st.status == ST_NEEDS) yearDemo = 0;

  face::activity(st.activity, now);
  bool saying = sayUntil, trying = moodUntil;
  Mood targetMood = trying ? forced : party ? partyMood(yearMs) : moodFor(st, unixNow, now);
  // He finishes the clock before he falls asleep. Asleep he wears no scarf, and it would vanish at once.
  static bool dozing = false;
  if (targetMood != M_SLEEPY) dozing = false;
  else if (!dozing && glance > 0) targetMood = M_NEUTRAL;
  else dozing = true;
  struct tm local = {};
  if (unixNow) {
#ifdef _WIN32
    localtime_s(&local, &unixNow);
#else
    localtime_r(&unixNow, &local);
#endif
  }
  bool atNight = unixNow && nights::isNight(local);
  bool resting = !saying && !trying && !party && (st.status == ST_IDLE || st.status == ST_SLEEP);
  secretMoments(st, now, unixNow, local, resting && !nightTry && !bigTry && (st.linked || st.cloud || !net.connected), dt, bigJump);
  if (playedParty(st, now, !saying && !trying && !party && !momentOn, dt, bigJump)) return;
  bool canPlay = !saying && !trying && !party && envSecret <= 0 && (nightTry || (unixNow && !net.lost && !momentOn && envMoment <= 0 && glance <= 0)) &&
                 (st.status == ST_IDLE || st.status == ST_SLEEP);
  if (night.night || nightTry || unixNow) {
    if (playedNight(st, now, unixNow, local, canPlay, chilling ? now - chillAt : 0, dt, bigJump)) return;
  }
  // "All done!" and "Needs you!"
  bool done = st.status == ST_DONE && !trying && !saying && !party, tiny = done && st.shortDone && !st.bigDone;
  float doneT = (now - st.since) * .001f, doneIn = done ? smooth(((tiny ? 2.6f : 8.f) - doneT - .28f) / .46f) : 0;
  if (done && doneIn < .22f) targetMood = M_NEUTRAL;  // back to his normal face, before the words are gone
  face::cheer(tiny ? st.since % 3 : -1);
  static float dimAsk = 0;  // in quiet hours he asks in the colours he sleeps in, with light letters
  bool dimNow = quiet && st.status == ST_NEEDS && !lightUntil;
  if (dimNow && envNeeds < .05f) dimAsk = 1;  // from the first picture
  else stepEnv(dimAsk, dimNow, dt, .6f, .4f);
  face::dusk(dimAsk);
  Status show = trying || saying || party ? ST_IDLE : st.status;
  // No news for long: he stops pretending to work and looks puzzled.
  bool hush = st.silent && (show == ST_THINKING || show == ST_WORKING);
  if (hush) show = ST_IDLE, targetMood = M_THINKING;
  face::setMood(targetMood, now);
  if (!trying && st.status == ST_DONE) face::celebrate(st.since, now);
  stepEnv(envDance, party && targetMood == M_HAPPY && yearMs < 60000, dt, 0.6f, 0.5f);
  face::dance(envDance);

  if (show != lastCapStatus || (show == ST_WORKING && st.activity != lastCapAct)) {
    bool same = lastCapStatus == ST_DONE && show == ST_IDLE && st.unread;  // "All done!" stays where it is
    lastCapStatus = show;
    lastCapAct = st.activity;
    if (!same) capSince = now;
  }

  // Big expressive eyes peeking eagerly right over the GIANT foreground props!
  bool desk = (show == ST_WORKING && st.activity != ACT_SEARCH) || show == ST_TIDY;
  bool chill = !saying && !trying && !party && !quiet && unixNow && (st.status == ST_IDLE || st.status == ST_SLEEP) &&
               (st.linked || st.cloud || !net.connected);
  if (chill && !chilling) chillAt = now;
  chilling = chill;
  uint32_t calm = now - chillAt;

  // The Little Scout: trips and weather news. Work cuts in at any point.
  scout.tick(st, now, unixNow, local);
  if (momentOn) {
    uint32_t t = now - momentAt, length = extras::sceneLength(moment);
    if (!chill || bigJump || t >= length) {
      momentOn = false;
      momentEnd = t < length ? t : length;
      if (!momentTry) scout.finished(moment, now, unixNow, local, !bigJump && t >= length * (isTrip(moment.scene) && !moment.quick ? 72 : 60) / 100);  // the words have been there for a while
      momentTry = false;
      if (t >= length) envMoment = 0;
      chillAt = now;
      calm = 0;
    }
  } else if (envSecret <= 0 && (momentTry || (chill && glance <= 0 && envMoment <= 0))) {
    if (!momentTry) moment = scout.pick(st, now, unixNow, local, calm);
    if (!momentTry && atNight && moment.scene <= TRIP_BLOSSOM) moment.scene = SCENE_NONE;  // trips are for the day
    if (moment.scene && chill && glance <= 0) momentOn = true, momentAt = now, envMoment = 1;
  }
  // A question owns the very first frame, even halfway through a clock or Scout exit.
  if (show == ST_NEEDS) glance = envMoment = 0;
  if (!momentOn) stepEnv(envMoment, false, dt, 0.3f, 0.3f);
  uint32_t momentAge = momentOn ? now - momentAt : momentEnd;
  uint32_t every = !atNight ? GLANCE_EVERY : st.status == ST_SLEEP ? GLANCE_ASLEEP : GLANCE_NIGHT;
  bool look = chill && !momentOn && envSecret <= 0 && calm >= CHILL_WAIT && (calm - CHILL_WAIT) % every < GLANCE_FOR;
  // Decided before the clock comes, and kept until it is gone, so nothing jumps.
  if (glance <= 0) scarfOn = look && st.status != ST_SLEEP && extras::chilly(weather) && (!scarfAt || now - scarfAt >= SCARF_EVERY);
  // Slow when nothing is going on, quick when something needs the face back.
  stepEnv(glance, look, dt, GLIDE_SEC, chill ? GLIDE_SEC : 0.35f);
  if (scarfOn && glance >= 1) scarfAt = now | 1;
  stepEnv(envYear, party, dt, 1.2f, 1.2f);
  face::night(envYear);
  face::lookAt(yearMs < 0 && party ? 0 : 6 * sinf(phase(now, 5200)), -13, party ? envYear : 0);
  float cy = saying ? 72.0f : desk ? 88.0f : party ? (targetMood == M_SURPRISED ? 173.0f : 162.0f) : (108.0f - 18.0f * smooth(envLow));
  float scale = saying ? .62f : desk ? .88f : party ? .66f : 1.0f;
  if (glance > 0 && !saying && !desk && !party && envMoment <= 0) {
    extras::ScenePose p = extras::clockPose(local, weather, now, glance, targetMood == M_SLEEPY, scarfOn);
    cy += p.y - 108.0f;
    scale *= p.scale;
  }
  if (envMoment > 0) {
    extras::ScenePose p = extras::scenePose(moment, momentAge);
    float e = smooth(envMoment);
    cy += (p.y - cy) * e;
    scale += (p.scale - scale) * e;
    if (momentOn) targetMood = p.mood, face::setMood(p.mood, now);
  }
  if (envSecret > 0) {
    extras::ScenePose p = secrets::pose(secret, secretAge * .001f, envSecret, quiet);
    float e = smooth(envSecret);
    cy += (p.y - cy) * e;
    scale += (p.scale - scale) * e;
    if (secretOn) targetMood = p.mood, face::setMood(p.mood, now);
  }
  // Leaving, the broom stops where it is and drops out while his pose fades. A question clears it
  // at once, because his growing eyes would touch it.
  static uint32_t tidyAge = 0;
  if (show == ST_TIDY) tidyAge = now - st.since;
  if (show == ST_NEEDS) envTidy = 0;
  if (show == ST_TIDY || envTidy > 0) extras::tidyPose(tidyAge, show == ST_TIDY ? 1 : smooth(envTidy));
  face::draw(now, cy, scale);
  uint32_t age = now - st.since;
  float fx, fy, roll;
  face::anchor(fx, fy, roll);

  if (bigJump) {
    envThink = envNeeds = envDone = envError = envSleep = envTidy = envComet = 0;
    envSweat = envLow = 0;
    envGauge = show != ST_NEEDS ? 1.0f : 0.0f;
  }

  if (saying) {
    envThink = envNeeds = envDone = envError = envSleep = envTidy = envComet = envSweat = envLow = 0;
    bool dusky = targetMood == M_SLEEPY || targetMood == M_DROWSY || quiet;
    bool lots = textWidth(FONT_M, message) > 400;  // small letters, so that the last line stays inside the round edge
    wrapped(lots ? FONT_S : FONT_M, message, 156, lots ? 160 : 190, lots ? 21 : 27, dusky ? CREAM : INK);
    return;
  }

  if (show == ST_THINKING) thinkSince = st.since;
  if (show == ST_NEEDS)    needsSince = st.since;
  if (show == ST_ERROR)    errorSince = st.since;
  if (show == ST_SLEEP)    sleepSince = st.since;
  if (show == ST_WORKING)  cometSpeed = 0.2f;
  else if (show == ST_THINKING) cometSpeed = 0.1f;

  stepEnv(envThink, show == ST_THINKING, dt, 0.22f, 0.24f);
  stepEnv(envNeeds, show == ST_NEEDS,    dt, 0.16f, 0.17f);
  stepEnv(envDone,  show == ST_DONE,     dt, 0.18f, 0.26f);
  stepEnv(envError, show == ST_ERROR,    dt, 0.18f, 0.24f);
  stepEnv(envZs, true, dt, 0.5f, 0.3f);
  stepEnv(envSleep, show == ST_SLEEP && glance <= 0.05f && !momentOn && !secretOn, dt, 0.30f, 0.26f);
  stepEnv(envTidy,  show == ST_TIDY,     dt, 0.24f, 0.18f);
  stepEnv(envComet, show == ST_THINKING || show == ST_WORKING || show == ST_TIDY, dt, 0.22f, 0.24f);
  stepEnv(envGauge, show != ST_NEEDS && !party,    dt, 0.28f, 0.20f);

  bool busy = show == ST_THINKING || show == ST_WORKING;
  bool full = !party && !trying && st.context >= 85 && (busy || show == ST_IDLE) && !look && !momentOn && !secretOn;
  bool low = show == ST_IDLE && !party && !trying && !momentOn && !secretOn && glance <= 0.05f && targetMood == M_DROWSY && limitUsed(st, unixNow) >= 90;
  if (full && envSweat <= 0) sweatSince = now;
  if (low && envLow <= 0) lowSince = now;
  stepEnv(envSweat, full, dt, 0.5f, 0.4f);
  stepEnv(envLow, low, dt, 0.5f, 0.4f);
  stepEnv(envCap, glance <= 0 && !party && !momentOn && envSecret <= 0, dt, 0.4f, 0.4f);
  float want = party || show == ST_NEEDS ? 0 : fminf(4, st.helpers);
  helpersShown += clampf(want - helpersShown, -dt / .5f, dt / .5f);

  if (envThink > 0.02f) thinkingProps(now - thinkSince, envThink);
  if (envNeeds > 0.02f) needsProps(fx, now - needsSince, envNeeds, dimAsk);
  if (tiny) medal(doneT, st.since % 3, doneIn);
  else if (done && doneT < 2.8f) celebration(fx, fy, now - st.since, envDone * smooth((2.8f - doneT) / .55f));
  if (envError > 0.02f) errorProps(fx, fy, roll, now - errorSince, envError);
  if (envSleep > 0.02f) sleepProps(fx, fy, now - sleepSince, envSleep, envZs);
  if (envTidy  > 0.02f) extras::tidy(tidyAge, envTidy);
  extras::sweat(fx, fy, roll, now - sweatSince, (st.context - 85) / 15, envSweat);
  extras::limitLow(fx, fy, now - lowSince, 100 - limitUsed(st, unixNow), envLow);
  extras::helpers(helpersShown, now, 1);
  if (glance > 0) {
    if (scarfOn && targetMood != M_SLEEPY) extras::weatherWear(weather, fx, fy, roll, now, glance);
    extras::timeAndWeather(local, weather, now, glance, targetMood == M_SLEEPY, scarfOn);
  }
  if (envMoment > 0) extras::scene(moment, local, weather, fx, fy, roll, momentAge, envMoment);
  if (envSecret > 0) secrets::draw(secret, secretAge * .001f, fx, fy, envSecret, quiet);
  if (party) extras::newYear(yearMs, year, fx, fy, envYear);

  uint32_t capAge = now - capSince;
  float reveal = smooth(capAge / 260.0f) * (show == ST_IDLE || show == ST_SLEEP ? envCap : 1);
  float rise = 8.5f * (1.0f - reveal);
  uint8_t labA = (uint8_t)(255 * reveal);

  char still[32];
  switch (show) {
    case ST_THINKING: {
      text(FONT_M, 120, 180 + rise, THINK_WORDS[age / 6000 % 6], INK, CENTER, labA);
      for (int i = 0; i < 3; i++) {
        float wave = fmaxf(0, sinf(phase(now, 960) - i * .95f));
        circle(104 + i * 16, 205 - 5.5f * wave, (3.6f + wave) * reveal, INK, labA);
      }
      break;
    }
    case ST_WORKING: {
      // Crisp across-the-desk timer (FONT_M) gently softened in prominence so Clawdmentine stays the hero!
      char b[16];
      snprintf(b, sizeof b, "%u:%02u", (unsigned)(age / 60000), (unsigned)(age / 1000 % 60));
      float ty = (st.activity == ACT_SEARCH ? 208.5f : 213.5f) + rise * 0.5f;
      text(FONT_M, 120, ty + 1.4f, b, hex(0x521808), CENTER, (uint8_t)(112 * reveal));
      text(FONT_M, 120, ty, b, hex(0xFFEBD6), CENTER, (uint8_t)(204 * reveal));
      break;
    }
    case ST_TIDY:
      text(FONT_M, 120, 200 + rise, "Tidying up", INK, CENTER, labA);
      break;
    case ST_NEEDS: {
      // Below it: how many chats wait, and from a minute on, for how long.
      char b[32] = "", d[20] = "";
      if (age >= 60000) duration(d, sizeof d, age / 1000);
      if (st.waiting > 1) snprintf(b, sizeof b, *d ? "%d waiting \u00b7 %s" : "%d waiting", st.waiting, d);
      else if (*d) snprintf(b, sizeof b, "for %s", d);
      static float up = 0;  // the words glide up to make room
      if (capAge < 100) up = *b ? 1 : 0;
      stepEnv(up, *b, dt, .4f, .4f);
      text(FONT_M, 120, 193 - 10 * smooth(up) + rise, "Needs you!", mix(INK, CREAM, al(dimAsk)), CENTER, (uint8_t)(160 + 95 * reveal));
      if (*b) text(FONT_S, 120, 207 + rise, b, mix(INK, CREAM, al(dimAsk)), CENTER, (uint8_t)(255 * reveal * smooth(up)));
      break;
    }
    case ST_DONE:
      text(FONT_M, 120, 189 + rise, "All done!", INK, CENTER, labA);
      break;
    case ST_ERROR:
      if (limitUsed(st, unixNow) >= USED_UP) {
        char b[40];
        text(FONT_M, 120, 178 + rise, "Limit used up", INK, CENTER, labA);
        if (freshIn(b, sizeof b, st, unixNow, "Fresh in")) text(FONT_S, 120, 203 + rise, b, INK, CENTER, labA);
      } else {
        text(FONT_M, 120, 188 + rise, "Hit a snag", INK, CENTER, labA);
      }
      break;
    case ST_SLEEP:
      if (net.lost) {
        text(FONT_S, 120, 175 + rise, "Looking for WiFi", CREAM, CENTER, labA);
      } else if (limitUsed(st, unixNow) >= 90) {  // he can't be "ready for you" then
        char b[40];
        bool out = limitUsed(st, unixNow) >= USED_UP;
        if (out) text(FONT_S, 120, 175 + rise, "Limit used up", CREAM, CENTER, labA);
        if (freshIn(b, sizeof b, st, unixNow, out ? "Fresh in" : "Fresh limit in")) text(FONT_S, 120, (out ? 196 : 175) + rise, b, CREAM, CENTER, labA);
      } else if (stillWaits(still, sizeof still, st, now)) {
        text(FONT_S, 120, 175 + rise, still, CREAM, CENTER, labA);
      } else if (st.unread) {
        text(FONT_S, 120, 175 + rise, "Finished, ready for you", CREAM, CENTER, labA);
      }
      break;
    case ST_IDLE:
      if (targetMood != M_NEUTRAL && targetMood != M_SLEEPY && targetMood != M_DROWSY && !party && glance <= 0 && envMoment <= 0 && envSecret <= 0) smallMoodProps(targetMood, fx, fy, now);
      if (trying || party) {
      } else if (hush) {
        char b[32], d[20];
        duration(d, sizeof d, (now - st.heard) / 1000);
        snprintf(b, sizeof b, "for %s", d);
        text(FONT_M, 120, 183 + rise, "No news", INK, CENTER, labA);
        text(FONT_S, 120, 207 + rise, net.lost ? "Looking for WiFi" : b, INK, CENTER, labA);
      } else if (net.lost) {
        text(FONT_S, 120, 188 + rise, "Looking for WiFi", INK, CENTER, labA);
      } else if (freshLimit(st, unixNow)) {
        text(FONT_M, 120, 186 + rise, "Fresh limits!", INK, CENTER, labA);
      } else if (!st.linked && !st.cloud && net.connected) {
        text(FONT_S, 120, 178, now / 4000 % 2 ? "To link Claude Code," : "On your computer", INK);
        char b[32];
        snprintf(b, sizeof b, "open %s", net.ip);
        text(FONT_S, 120, 200, b, INK);
      } else if (low) {
        const Limit& l = fullest(st, unixNow);
        if (unixNow && l.resetsAt > unixNow) {
          char d[20];
          duration(d, sizeof d, l.resetsAt - unixNow);
          const Font& tf = textWidth(FONT_B, d) <= 148 ? FONT_B : FONT_M;
          text(FONT_S, 120, 179 + rise, "Fresh in", hex(0xFFE0C8), CENTER, (uint8_t)(labA * 4 / 5));
          text(tf, 121, 203 + rise, d, hex(0x521808), CENTER, (uint8_t)(labA * 3 / 5));
          text(tf, 120, 201 + rise, d, CREAM, CENTER, labA);
        }
      } else if (stillWaits(still, sizeof still, st, now)) {
        text(FONT_S, 120, 184 + rise, still, INK, CENTER, labA);
      } else if (st.unread) {
        text(FONT_M, 120, 189 + rise, "All done!", INK, CENTER, labA);
      }
      break;
  }

  float quietFade = 1.0f - fmaxf(smooth(clampf(glance * 2.2f, 0, 1)), smooth(clampf(fmaxf(envMoment, envSecret) * 2.2f, 0, 1)));
  float gauges = envGauge * quietFade;
  if (gauges > 0.02f) rimGauges(st, now, unixNow, gauges);
  if (envComet > 0.02f) {
    float a = cometSpeed > 0.15f ? (now % 1800) * .2f : (now % 3600) * .1f;
    rimComet(a, cometSpeed > 0.15f ? 32 : 26, CREAM, envComet);
  }
}

void drawUsage(const State& st, uint32_t now, time_t unixNow) {
  clear(INK);
  float five = st.fiveHour.now(unixNow), week = st.week.now(unixNow);
  if (five < 0 && week < 0) {
    text(FONT_M, 120, 92, "No usage yet", CREAM);
    wrapped(FONT_S, "Send Claude Code a message and your limits show up here", 140, 170, 21, GREY);
    return;
  }
  // With the chat line below it, everything else moves up a little.
  bool old = oldUsage(st, now), chat = st.context >= 0 || old;
  int up = chat;
  float mx = 120, my = 120;
  const float in = onGlass(mx, my, 118);
  auto ring = [&](float r, float pct, uint16_t c) {
    r -= in;
    arc(mx, my, r - 12, r, 0, 360, DIM);
    if (pct < .5f) return;
    if (pct > 100) pct = 100;
    float end = pct * 3.6f;
    arc(mx, my, r - 12, r, 0, end, c);
    circle(mx, my - r + 6, 6, c);
    float a = end * .0174533f;
    circle(mx + (r - 6) * sinf(a), my - (r - 6) * cosf(a), 6, c);
  };
  uint16_t c5 = old ? hex(0x8A7A72) : limitColor(five, ORANGE), c7 = old ? hex(0x6F6660) : limitColor(week, BLUE);
  ring(118, five, c5);
  ring(101, week, c7);

  char b[40], d[20];
  auto num = [&](float v) { v < 0 ? snprintf(b, sizeof b, "?") : snprintf(b, sizeof b, "%d%%", (int)(v + .5f)); };
  text(FONT_S, mx, 62 - 15 * up, "5 hours", c5);
  num(five);
  text(FONT_L, mx, 97 - 14 * up, b, CREAM);
  if (unixNow && st.fiveHour.resetsAt > unixNow) {
    duration(d, sizeof d, st.fiveHour.resetsAt - unixNow);
    snprintf(b, sizeof b, "resets in %s", d);
    text(FONT_S, mx, 131 - 18 * up, b, GREY);
  }
  num(week);
  char wk[48];
  snprintf(wk, sizeof wk, "Week %s", b);
  text(FONT_M, mx, 160 - 21 * up, wk, c7);
  if (unixNow && st.week.resetsAt > unixNow) {
    duration(d, sizeof d, st.week.resetsAt - unixNow);
    text(FONT_S, mx, 184 - 23 * up, d, GREY);
  }
  if (old) {
    duration(d, sizeof d, (now - st.usageAt) / 1000);
    snprintf(b, sizeof b, "from %s ago", d);
    text(FONT_S, mx, 184, b, AMBER);
  } else if (chat) {
    snprintf(b, sizeof b, "Chat %d%% full", (int)(st.context + .5f));
    text(FONT_S, mx, 184, b, st.context >= 80 ? GOLD : CREAM);
  }
}

void drawClock(const State& st, uint32_t now, time_t unixNow) {
  clear(INK);
  if (!unixNow) {
    text(FONT_M, 120, 105, "No time yet", CREAM);
    text(FONT_S, 120, 138, "needs your WiFi", GREY);
    return;
  }
  struct tm t;
#ifdef _WIN32
  localtime_s(&t, &unixNow);
#else
  localtime_r(&unixNow, &t);
#endif
  arc(120, 120, 112, 117, 0, 360, DIM);
  arc(120, 120, 112, 117, 0, (t.tm_sec + 1) * 6, ORANGE);
  char b[24];
  snprintf(b, sizeof b, "%02d:%02d", t.tm_hour, t.tm_min);
  text(FONT_XL, 120, 110, b, CREAM);
  static const char* const DAY[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
  static const char* const MON[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                    "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
  snprintf(b, sizeof b, "%s %d %s", DAY[t.tm_wday], t.tm_mday, MON[t.tm_mon]);
  text(FONT_M, 120, 164, b, ORANGE);
  const char* s = nullptr;
  uint16_t c = GREY;
  if (st.status == ST_NEEDS) s = "Needs you!", c = AMBER;
  else if (st.silent) s = "No news from Claude";
  else if (st.status == ST_WORKING || st.status == ST_THINKING || st.status == ST_TIDY) s = "Claude is busy";
  else if (st.waiting) s = "Still needs you", c = AMBER;
  else if (st.status != ST_DONE && limitUsed(st, unixNow) >= USED_UP) s = "Limit used up", c = AMBER;
  else if (st.status == ST_DONE || st.unread) s = "Claude is done", c = GREEN;
  if (s && (st.status != ST_NEEDS || now / 400 % 2)) text(FONT_S, 120, 62, s, c);
}

void drawQr(const char* content, int cx, int cy, int size) {
  static uint8_t qr[qrcodegen_BUFFER_LEN_FOR_VERSION(6)], tmp[qrcodegen_BUFFER_LEN_FOR_VERSION(6)];
  static char made[96] = "";
  if (strcmp(made, content)) {
    if (!qrcodegen_encodeText(content, tmp, qr, qrcodegen_Ecc_LOW, 1, 6, qrcodegen_Mask_AUTO, true)) return;
    strncpy(made, content, sizeof made - 1);
  }
  int n = qrcodegen_getSize(qr), px = size / n, x0 = cx - n * px / 2, y0 = cy - n * px / 2;
  for (int y = 0; y < n * px; y++)
    for (int x = 0; x < n * px; x++)
      if (qrcodegen_getModule(qr, x / px, y / px)) fb[(y0 + y) * W + x0 + x] = 0;
}

const uint16_t BROWN = hex(0x8A6F63), RUST = hex(0xC4552F);

void drawSetup(const NetInfo& net, uint32_t now) {
  clear(CREAM);
  if (net.stuck) {  // no QR code for a WiFi that isn't there
    text(FONT_M, 120, 88, "WiFi trouble", RUST);
    wrapped(FONT_S, "Trying again. If this stays, unplug me and plug me in again.", 134, 180, 21, INK);
    return;
  }
  char s[96];
  if (net.guest) {
    drawQr("http://192.168.4.1/", 120, 104, 126);
    text(FONT_S, 120, 184, "Now open", BROWN);
    text(FONT_M, 120, 207, net.ip, INK);
    return;
  }
  int page = now / 6000 % (net.failed ? 3 : 2);
  if (page == 0) {
    snprintf(s, sizeof s, "WIFI:T:WPA;S:%s;P:%s;;", net.ssid, net.pass);
    drawQr(s, 120, 110, 140);
    text(FONT_S, 120, 203, "Scan to set up", INK);
  } else if (page == 1) {
    text(FONT_S, 120, 48, "Join this WiFi", BROWN);
    text(FONT_S, 120, 72, net.ssid, INK);
    text(FONT_S, 120, 104, "password", BROWN);
    text(FONT_M, 120, 130, net.pass, RUST);
    text(FONT_S, 120, 164, "then open", BROWN);
    text(FONT_M, 120, 190, net.ip, INK);
  } else {
    text(FONT_M, 120, 58, "Can't join", RUST);
    bool lots = textWidth(FONT_M, net.home) > 360;  // more than two lines
    wrapped(lots ? FONT_S : FONT_M, net.home, 105, 200, lots ? 21 : 27, INK);
    wrapped(FONT_S, "Wrong password, or the router is off?", 162, 170, 21, BROWN);
  }
}

// Soft double-feathered rosy cheek flush painted behind his face when he is too warm.
float warmPant = 0;
static void warmBackdrop() {
  for (int side = -1; side <= 1; side += 2) {
    float bx = 120.0f + side * 42.0f;
    ellipse(bx, 113.0f, 24.0f, 13.5f, hex(0xFF4230), 0, (uint8_t)(20 + 12 * warmPant));
    ellipse(bx, 113.0f, 16.0f,  9.0f, hex(0xFF4838), 0, (uint8_t)(30 + 16 * warmPant));
  }
}

// Clear at first sight that he is too warm: flushed heat glow, wilted leaf, panting tongue,
// chunky red thermometer, temple sweat drop, rising S-wave heat shimmers, and a crisp cream badge.
static __attribute__((noinline)) void drawWarm(uint32_t now) {
  float pant = 0.5f + 0.5f * sinf(phase(now, 1600));
  warmPant = pant;
  uint32_t u = now % 9000;
  bool sigh = u > 6450 && u < 7500;  // synced to the peak of M_DROWSY's open-mouth gasp

  face::setMood(M_DROWSY, now);
  face::Act a;
  a.amount = 1;
  a.warmGlow = 0.90f;
  a.glossDim = 0.42f;
  a.stretch = 0.86f - 0.045f * pant - (sigh ? 0.03f : 0);
  a.bounceY = 3.0f + 2.6f * pant + (sigh ? 1.5f : 0);
  a.roll = 0.065f * sinf(phase(now, 4500));
  a.wScale = 1.08f;
  a.hScale = 0.74f;
  a.lidL = a.lidR = 0.36f;
  a.botL = a.botR = 0.24f;
  if (sigh) a.shape = 4;
  a.gy = 4.0f;
  a.blush = 1.0f;
  a.smile = 0.44f;
  a.tongue = sigh ? 0 : 0.94f;
  a.leafExtra = sigh ? -0.74f : -0.66f;
  a.leafWag = 0.06f * sinf(phase(now, 3200));
  face::act(a);
  face::backdrop(warmBackdrop);
  face::draw(now, 83, .8f);

  // Two rising S-wave heat shimmers flanking his wilted leaf (clear of leaf & eyes).
  for (int i = 0; i < 2; i++) {
    float f = ((now + i * 1150) % 2300) / 2300.0f;
    uint8_t wa = al(sinf(f * 3.14159f) * 0.82f);
    if (wa < 10) continue;
    float bx = i ? 178.0f : 62.0f, by = 60.0f - 24.0f * f;
    float px = bx, py = by;
    for (int s = 1; s <= 4; s++) {
      float nx = bx + 3.2f * sinf(f * 6.283f + s * 1.55f + i);
      float ny = by - s * 4.8f;
      line(px, py, nx, ny, 2.6f, hex(0xFFF3D4), wa);
      px = nx; py = ny;
    }
  }

  // Chunky plush red thermometer on the left (33 px clear of eyes, 22 px inside bezel).
  const float tx = 36.0f, by = 100.0f, top = 64.0f;
  float merc = 69.0f - 3.8f * pant;
  static const struct { int8_t dx, dy; uint8_t lw, br, a; uint16_t col; } TH[3] = {
    {2, 2, 13, 11,  88, hex(0x78200D)},
    {0, 0, 13, 11, 255, hex(0x1E1310)},
    {0, 0,  9,  9, 255, hex(0xFFF6EC)},
  };
  for (const auto& t : TH) {
    line(tx + t.dx, top + t.dy, tx + t.dx, by + t.dy, t.lw, t.col, t.a);
    circle(tx + t.dx, by + t.dy, t.br, t.col, t.a);
  }
  line(tx, top + 1, tx, by - 4, 4.4f, hex(0xE8D2C0));
  circle(tx, merc, 8.0f, hex(0xFF5430), (uint8_t)(60 + 48 * pant));
  line(tx, merc, tx, by, 4.6f, hex(0xFF2E22));
  circle(tx, by, 6.4f, hex(0xFF2E22));
  circle(tx - 2.2f, by - 2.2f, 1.9f, hex(0xFFFFFF));
  for (int i = 0; i < 3; i++) line(tx + 3.8f, 70.0f + i * 7.0f, tx + 6.6f, 70.0f + i * 7.0f, 1.5f, INK, 165);

  // Single chunky gleaming comic sweat bead rolling down his right temple.
  float sf = (now % 2400) / 2400.0f;
  float grow = smooth(sf / 0.18f), run = sf < 0.30f ? 0 : (sf - 0.30f) / 0.70f;
  uint8_t sa = al(sf > 0.88f ? (1.0f - sf) / 0.12f : 1.0f);
  float sx = 191.0f + 4.0f * run, sy = 65.0f + 35.0f * run * run, sr = 6.2f * grow;
  if (sr > 1.2f && sa > 8) {
    for (int k = 0; k < 2; k++) {
      float sc = k ? 0.88f : 1.14f, tipH = k ? 1.60f : 1.95f;
      uint16_t c = hex(k ? 0x4CB8FF : 0x164E7E);
      Pt tp[3] = {{sx, sy - sr * tipH}, {sx - sr * sc, sy - sr * 0.10f}, {sx + sr * sc, sy - sr * 0.10f}};
      poly(tp, 3, c, sa);
      circle(sx, sy, sr * sc, c, sa);
    }
    circle(sx - sr * 0.28f, sy - sr * 0.18f, sr * 0.30f, hex(0xFFFFFF), sa);
  }

  // Soft cream pill badge so both lines read effortlessly at 123x123 real size.
  roundRect(120, 177.5f, 170, 48, 15, hex(0x78200D), 0, -999, 0, 82);
  roundRect(120, 175.0f, 170, 48, 15, CREAM, 0, -999, 0, 232);
  text(FONT_M, 120, 163, "Too warm!", INK);
  text(FONT_S, 120, 187, "Unplug me for a bit", INK);
}

void drawInfo(const NetInfo& net) {
  clear(CREAM);
  if (!net.connected) {
    text(FONT_M, 120, 105, "No WiFi", INK);
    text(FONT_S, 120, 138, "Trying again", BROWN);
    return;
  }
  char s[32];
  snprintf(s, sizeof s, "http://%s/", net.ip);
  drawQr(s, 120, 88, 116);
  text(FONT_M, 120, 168, net.ip, INK);
  const char* dash = strchr(net.host, '-');
  if (dash) {
    snprintf(s, sizeof s, "%.*s", (int)(dash - net.host + 1), net.host);
    text(FONT_S, 120, 192, s, BROWN);
    text(FONT_S, 120, 211, dash + 1, BROWN);
  }
}
}  // namespace

void next(uint32_t now) { show((Screen)((current + 1) % SC_COUNT), now); }
void show(Screen s, uint32_t) { current = s; sayUntil = moodUntil = 0; }
void say(const char* s, uint32_t now) {
  strncpy(message, s, sizeof message - 1);
  size_t n = strlen(message);
  if (n == sizeof message - 1 && (s[n] & 0xC0) == 0x80) {
    while (n && (message[n - 1] & 0xC0) == 0x80) n--;
    if (n) n--;
    message[n] = 0;
  }
  sayUntil = (now + 10000) | 1;
  current = SC_FACE;
}
void tryMood(Mood m, uint32_t now) {
  forced = m;
  moodUntil = (now + 5000) | 1;
  sayUntil = 0;
  current = SC_FACE;
}
void playScene(Scene s, uint32_t now, bool quick) {
  current = SC_FACE;
  sayUntil = moodUntil = 0;
  momentOn = secretOn = secretTry = false;
  moment = Scout::example(s);
  momentTry = s != SCENE_NONE;
  chilling = false;
  glance = envMoment = envSecret = 0;
  moment.quick = quick;
  chillAt = now;
}

void playSecret(Secret s, uint32_t now) {
  current = SC_FACE;
  sayUntil = moodUntil = 0;
  momentOn = momentTry = nightTry = secretOn = false;
  night = nights::Show();
  glance = envMoment = envSecret = envNight = 0;
  secret = s;
  secretTry = s != SECRET_NONE;
  chillAt = now;
}

void playNight(Night n, uint32_t now, bool asleep) {
  current = SC_FACE;
  sayUntil = moodUntil = 0;
  momentOn = momentTry = chilling = secretOn = secretTry = false;
  glance = envMoment = envSecret = 0;
  night = nights::Show();
  night.night = n;
  night.asleep = asleep;
  nightTry = n != NIGHT_NONE;
  nightOut = false;
  nightAt = now;
}

void playNewYear(uint32_t now) {
  yearDemo = now | 1;
  sayUntil = moodUntil = 0;
}
void notice(const char* a, const char* b) { noticeA = a; noticeB = b; }

enum : uint8_t { START_NEW, START_SHORT, START_BIG, START_OVER };
static uint8_t starting = START_NEW;
static uint32_t startedAt = 0;
void playParty(uint32_t now) {
  show(SC_FACE, now);
  bigTry = true;
  bigAt = now;
}
void playStartup(uint32_t now) {
  starting = START_BIG;
  startedAt = now;
  sayUntil = moodUntil = 0;
}
bool skipStartup() {
  if (starting == START_OVER) return false;
  starting = START_OVER;
  return true;
}
bool startupOver() { return starting == START_OVER; }

static void drawBright(const State& st, const NetInfo& net, uint32_t now, time_t unixNow) {
  static bool started = false;
  if (!started) {
    starting = net.first ? START_BIG : START_SHORT;
    startedAt = now;
  }
  started = true;
  // "Needs you!" can't wait for a show, and no work has to wait for the short one.
  bool busy = st.status == ST_NEEDS || (starting == START_SHORT && st.status != ST_IDLE && st.status != ST_SLEEP);
  bool show = starting != START_OVER && !noticeA && !busy && startup(starting == START_BIG, now - startedAt, now);
  if (!show && !noticeA) starting = START_OVER;
  if (noticeA) {
    clear(INK);
    text(FONT_M, 120, 105, noticeA, CREAM);
    if (noticeB) text(FONT_S, 120, 138, noticeB, GREY);
  } else if (show) {
    lastEnvNow = now;
    envGauge = 0;  // the lines on the rim glide in afterwards
  } else if (net.setup) {
    drawSetup(net, now);
  } else if (st.status == ST_NEEDS || partyTime(now, unixNow)) {
    drawFace(st, net, now, unixNow);
  } else if (net.tooHot) {
    drawWarm(now);
  } else if (net.joining) {
    face::setMood(M_NEUTRAL, now);
    face::draw(now, 82, .8f);
    for (int i = 0; i < 3; i++) {
      bool on = now / 350 % 4 > (uint32_t)i;
      arc(120, 154, 9 + i * 8, 13 + i * 8, -42, 42, on ? CREAM : INK, on ? 255 : 60);
    }
    circle(120, 152, 4, CREAM);
    bool lots = textWidth(FONT_S, net.home) > 270;  // needs the room of "Joining" too
    if (!lots) text(FONT_S, 120, 176, "Joining", INK);
    if (textWidth(FONT_M, net.home) <= 150) text(FONT_M, 120, 198, net.home, INK);
    else wrapped(FONT_S, net.home, lots ? 194 : 203, lots ? 165 : 150, 18, INK);
  } else if (net.connected && now - net.connectedAt < 8000 && (st.status == ST_IDLE || st.status == ST_SLEEP)) {
    face::setMood(M_HAPPY, now);
    face::draw(now, 82, .8f);
    text(FONT_S, 120, 146, "I'm online at", INK);
    text(FONT_M, 120, 172, net.ip, INK);
  // Only when he has nothing else to show, so that Claude's work and the button still get through.
  } else if (net.connected && net.moved && current == SC_FACE && (st.status == ST_IDLE || st.status == ST_SLEEP)) {
    face::setMood(M_SURPRISED, now);
    face::draw(now, 72, .62f);
    wrapped(FONT_S, "My address changed. On your computer, link me again from", 146, 180, 21, INK);
    text(FONT_M, 120, 198, net.ip, INK);
  } else {
    static Screen shown = SC_FACE;
    static uint32_t start = 0;
    static bool moving = false;
    if (shown != current && !moving) { moving = true; start = now; }
    uint32_t elapsed = now - start;
    if (moving && elapsed >= 130) shown = current;
    if (moving && elapsed >= 330) moving = false;
    if (shown == SC_INFO) {
      drawInfo(net);
    } else if (shown == SC_USAGE) {
      drawUsage(st, now, unixNow);
    } else if (shown == SC_CLOCK) {
      drawClock(st, now, unixNow);
    } else {
      drawFace(st, net, now, unixNow);
    }
    if (moving) {
      float u = elapsed < 130 ? elapsed / 130.f : (330 - elapsed) / 200.f;
      int rows = int(120 * u * u * (3 - 2 * u));
      for (int i = 0; i < rows * W; ++i) fb[i] = fb[W * H - 1 - i] = INK;
    }
  }
}

bool quietAt(int m, int from, int to) { return from <= to ? m >= from && m < to : m >= from || m < to; }

static float shine = 1;  // glides, so he never flashes at night
void light(uint32_t now) { lightUntil = (now + 10000) | 1; }
// The backlight takes over part of the dimming if it can. The picture alone is dark enough too.
float backlight() { return .3f + .7f * shine; }

// A cross and a ring just inside the edge. They turn and move with the picture: he sits
// right when the ring keeps the same distance to the case everywhere and the cross is level.
static uint32_t guideUntil = 0;
void guide(uint32_t now) { guideUntil = (now + 8000) | 1; }
static void drawGuide() {
  arc(119.5f, 119.5f, 108, 113, 0, 360, INK, 255);
  for (int i = 8; i < W - 8; i++)
    for (int k = -2; k < 4; k++) {
      uint16_t c = k == 0 || k == 1 ? CREAM : INK;
      if (k < 0 || k > 1 || i < 118 || i > 121) fb[(119 + k) * W + i] = c;
      if (i < 117 || i > 122) fb[i * W + 119 + k] = c;
    }
  arc(119.5f, 119.5f, 109.5f, 111.5f, 0, 360, CREAM, 255);
  Pt up[3] = {{120, 14}, {109, 32}, {131, 32}};
  poly(up, 3, CREAM, 255);
}

void draw(const State& st, const NetInfo& net, uint32_t now, time_t unixNow) {
  drawBright(st, net, now, unixNow);
  if (guideUntil && (int32_t)(guideUntil - now) <= 0) guideUntil = 0;
  if (guideUntil) drawGuide();
  if (lightUntil && (int32_t)(lightUntil - now) <= 0) lightUntil = 0;
  float want = 1;
  bool dark = false;  // asleep in quiet hours
  if (quiet && !lightUntil && !guideUntil && !noticeA && !net.tooHot && starting == START_OVER && !partyTime(now, unixNow)) {
    bool asleep = st.status == ST_SLEEP && current == SC_FACE && !sayUntil && !moodUntil && !net.setup && !net.joining && envSecret <= 0;
    int32_t ms;
    int year;  // the whole New Year show stays bright, not only its first minute
    bool show = (st.status == ST_IDLE || st.status == ST_SLEEP) && current == SC_FACE && newYear(now, unixNow, ms, year);
    want = show ? 1 : st.status == ST_NEEDS ? .6f : envSecret > 0 && current == SC_FACE ? .5f : asleep ? .2f : .38f;
    dark = asleep && !show;
  }
  static uint32_t last = 0;
  float dt = last && now - last < 200 ? (now - last) / 1000.f : .04f;
  last = now;
  // Brighter within a second, darker over about four.
  shine += clampf(want - shine, -dt / 4, dt);
  static float moon = 0;  // for the next picture
  moon += clampf(dark - moon, -dt * 2, dt / 1.5f);
  face::moonlit(moon);
  dim((int)(shine * 256 + .5f));
}
}  // namespace screens
