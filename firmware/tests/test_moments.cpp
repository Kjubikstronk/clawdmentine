// Checks when the special moments show. Run in the firmware folder:
// g++ -std=c++17 tests/test_moments.cpp clawdmentine/{face,gfx,font_data,screens,extras,digits_data,nights,nights_sky,nights_close,night_plan,secrets,secrets_glass,secrets_pocket,secret_plan,scout,startup,state}.cpp qr.o -o t && ./t
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../clawdmentine/gfx.h"
#include "../clawdmentine/extras.h"
#include "../clawdmentine/screens.h"

static State st;
static NetInfo net;
static uint32_t now = 100000;
static int64_t clockMs;  // Unix time in milliseconds
static void run(int seconds) {
  for (int i = 0; i < seconds * 25; i++, now += 40, clockMs += 40) {
    st.tick(now);
    screens::draw(st, net, now, clockMs / 1000);
  }
}
static void at(int64_t unixTime) { clockMs = unixTime * 1000; }
// The ball turns violet for New Year. This spot near its lower edge is never drawn over.
static bool night() { uint16_t p = gfx::fb[226 * 240 + 120]; return (p & 31) > (p >> 11); }
static bool same() {  // is the big icing clock standing still in the lower half?
  static uint16_t old[240 * 36];
  memcpy(old, gfx::fb + 152 * 240, sizeof old);
  int64_t c = clockMs; run(1); clockMs = c;
  int diff = 0, cream = 0;
  for (int i = 0; i < 240 * 36; i++) {
    int x = i % 240;
    if (x <= 40 || x >= 200) continue;
    uint16_t p = gfx::fb[152 * 240 + i];
    diff += old[i] != p;
    cream += (p >> 11) >= 28 && ((p >> 5) & 63) >= 56 && (p & 31) >= 24;
  }
  return cream > 200 && diff < 20;
}

// Does he wear the scarf?
static bool scarf(Sky sky, float temp, bool fahrenheit = false) {
  Weather w; w.sky = sky; w.temp = temp; w.cold = temp < (fahrenheit ? 50 : 10); w.fahrenheit = fahrenheit;
  memset(gfx::fb, 0, 240 * 240 * sizeof gfx::fb[0]);
  extras::weatherWear(w, 120, 120, 0, 3000, 1);
  for (int i = 0; i < 240 * 240; i++) if (gfx::fb[i]) return true;
  return false;
}

int main() {
  assert(scarf(SKY_CLEAR, 8) && !scarf(SKY_CLEAR, 14) && scarf(SKY_SNOW, 12) && !scarf(SKY_UNKNOWN, 0));
  assert(scarf(SKY_CLEAR, 45, true) && !scarf(SKY_CLEAR, 60, true));
#ifdef _WIN32
  _putenv_s("TZ", "CET-1");
#else
  setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);
#endif
  tzset();
  const int64_t MIDNIGHT = 1798758000;  // 31 Dec 2026, 23:00 UTC, which is midnight in Vienna
  st.linked = true;
  st.lastEvent = now;
  at(MIDNIGHT - 60); run(5); assert(!night());
  st.event("idle", now); at(MIDNIGHT - 14); run(3); assert(!night());
  run(6); assert(night());                             // counting down
  run(20); assert(night());                            // fireworks
  st.event("ask", now); run(3); assert(!night());      // "Needs you!" wins
  st.event("run", now); run(3); assert(night());       // the first minute beats work
  screens::show(SC_CLOCK, now); run(2); assert(night());  // and every other screen
  screens::show(SC_FACE, now);
  at(MIDNIGHT + 65); run(4); assert(!night());         // later, work wins
  st.event("idle", now); run(3); assert(night());
  at(MIDNIGHT + 181); run(4); assert(!night());        // over
  at(MIDNIGHT + 3600 * 24 + 5); run(3); assert(!night());
  st.status = ST_SLEEP; at(MIDNIGHT + 365 * 86400 + 5); run(3); assert(night());  // next year, from sleep

  at(MIDNIGHT + 43200); st.event("idle", now); run(10); st.event("idle", now);
  screens::tryMood(M_NEUTRAL, now); run(1); screens::show(SC_FACE, now);
  run(19); assert(!same());                            // just the face
  run(6); assert(same());                              // time and date
  st.event("question", now);
  screens::draw(st, net, now, clockMs / 1000);
  // No white clock digits left across the question on its first frame.
  int icing = 0;
  for (int y=152; y<188; ++y) for (int x=41; x<200; ++x) {
    uint16_t p = gfx::fb[y*240+x];
    icing += (p >> 11) >= 28 && ((p >> 5) & 63) >= 56 && (p & 31) >= 24;
  }
  assert(icing < 200);
  st.event("prompt", now); run(1); assert(!same());    // back at once

  // Quiet hours. How bright is the picture, from 0 to 100?
  auto shine = [] { long n = 0; for (uint16_t p : gfx::fb) n += p >> 11; return (int)(n * 100 / (240 * 240 * 31L)); };
  assert(screens::quietAt(23 * 60, 23 * 60, 7 * 60) && screens::quietAt(6 * 60 + 59, 23 * 60, 7 * 60));
  assert(!screens::quietAt(7 * 60, 23 * 60, 7 * 60) && !screens::quietAt(12 * 60, 23 * 60, 7 * 60));
  assert(screens::quietAt(60, 30, 90) && !screens::quietAt(90, 30, 90) && !screens::quietAt(60, 60, 60));
  st.event("idle", now); run(3); int day = shine();
  screens::quiet = true; run(5); int late = shine(); assert(late < day / 2 && late > day / 5);
  run(40); assert(!same());                            // no time and weather
  screens::scout.memory.lastTrip = 1; screens::scout.forecast.at = clockMs / 1000; screens::scout.forecast.code = 73;
  run(150); assert(screens::scout.memory.lastTrip == 1 && !screens::scout.memory.snowTold);  // no trips, no news
  st.event("run", now); run(3); assert(shine() < day / 2 && shine() > day / 5);
  st.event("ask", now); run(3); assert(shine() > late);  // a question is brighter
  {  // and its words can be read: light letters that stand out clearly from his dark skin
    int hi = 0, lo = 99;
    for (int y = 180; y < 206; y++) for (int x = 70; x < 170; x++) { int g = gfx::fb[y * 240 + x] >> 5 & 63; if (g > hi) hi = g; if (g < lo) lo = g; }
    assert(hi > 3 * lo + 15);
  }
  st.event("idle", now); st.status = ST_SLEEP; run(8); assert(shine() < day / 7);
  screens::light(now); run(3); assert(shine() > day / 3);  // the button
  run(14); assert(shine() < day / 7);
  st.event("idle", now); at(MIDNIGHT + 2 * 365 * 86400LL + 86400 + 5); run(3); assert(night() && shine() > day / 5);  // the New Year show is not dimmed
  at(MIDNIGHT + 43200); screens::quiet = false; run(5); assert(shine() > day / 2);
  st.event("idle", now); screens::scout.forecast.at = clockMs / 1000; run(60); assert(screens::scout.memory.snowTold);  // by day he tells the news
  screens::scout.forecast = Forecast(); st.event("idle", now); run(240); assert(screens::scout.memory.lastTrip > 1);   // and goes out
  // An umbrella trip that another page covered was not seen, and the usual one was.
  auto umbrella = [&](int covered) {
    screens::scout = Scout(); screens::scout.memory.lastTrip = clockMs / 1000;
    screens::scout.forecast.at = clockMs / 1000; screens::scout.forecast.code = 3; screens::scout.forecast.temp = 12;
    screens::scout.forecast.stretch(clockMs / 1000 + 3 * 3600, clockMs / 1000 + 4 * 3600, true);
    st.event("prompt", now); run(1); st.event("idle", now); run(9);
    if (covered) { screens::show(SC_USAGE, now); run(covered); screens::show(SC_FACE, now); }
    run(covered ? 1 : 10);
    return screens::scout.memory.umbrellaAt != 0;
  };
  assert(!umbrella(20) && umbrella(0));

  // He falls asleep during the clock in cold rain: the scarf must not vanish between two frames.
  auto teal = [] { int n = 0; for (int y = 60; y < 200; y++) for (int x = 0; x < 240; x++) { uint16_t p = gfx::fb[y * 240 + x]; n += (p & 31) > (p >> 11) + 6; } return n; };
  screens::scout = Scout(); screens::scout.memory.lastTrip = clockMs / 1000;
  screens::weather.sky = SKY_RAIN; screens::weather.temp = 4; screens::weather.cold = true;
  st.event("prompt", now); run(1); st.event("idle", now); run(28);
  int was = teal(), drop = 0; assert(was > 1000);
  st.status = ST_SLEEP; st.since = now;
  for (int i = 0; i < 400; i++) {
    screens::draw(st, net, now, clockMs / 1000); now += 40; clockMs += 40;
    int n = teal(); if (was - n > drop) drop = was - n; was = n;
  }
  assert(drop < 1000 && was < 300);

  // On a cold morning the scarf is a rare moment, and the clock comes without it too. At ten past
  // six he has no day scenes yet, and their teal things would count as scarves.
  { time_t at = clockMs / 1000; struct tm t; localtime_r(&at, &t); clockMs += ((30 - t.tm_hour) * 60 + 10 - t.tm_min) * 60000LL; }
  screens::weather.sky = SKY_CLOUDY;
  st.event("prompt", now); run(1); st.event("idle", now);
  uint32_t lastScarf = now; int scarves = 0, bare = 0; bool on = false;
  for (int i = 0; i < 40 * 60 * 5; i++, now += 200, clockMs += 200) {  // 40 minutes in big steps
    if (i % 500 == 0) st.event("idle", now);  // keeps him awake
    screens::scout.memory.lastTrip = clockMs / 1000;
    screens::draw(st, net, now, clockMs / 1000);
    bool scarfNow = teal() > 1000;
    if (scarfNow && !on) scarves++;
    if (scarfNow) lastScarf = now;
    int cream = 0;
    for (int p = 152 * 240; p < 188 * 240; p++) if (p % 240 > 40 && p % 240 < 200) cream += gfx::fb[p] >> 11 >= 28 && (gfx::fb[p] >> 5 & 63) >= 56 && (gfx::fb[p] & 31) >= 24;
    bare += cream > 1000 && !scarfNow;
    on = scarfNow;
  }
  printf("%d scarf in 40 minutes, %d s of clock without it\n", scarves, bare / 5);
  assert(scarves == 1 && now - lastScarf < 40 * 60000 && bare / 5 > 200);

  // Asleep in quiet hours his closed eyes stand out from his skin, and nothing gets bright.
  auto stand = [] {  // how much lighter than the skin between his eyes are the lightest spots there?
    int top = 0, skin = gfx::fb[110 * 240 + 120] >> 5 & 63;
    for (int y = 90; y < 135; y++) for (int x = 45; x < 100; x++) { int g = gfx::fb[y * 240 + x] >> 5 & 63; if (g > top) top = g; }
    return top - skin;
  };
  screens::weather = Weather(); screens::quiet = true;
  st.event("idle", now); run(5); st.status = ST_SLEEP; st.since = now;
  int before = shine(), up = 0;
  for (int i = 0; i < 200; i++) { run(0); screens::draw(st, net, now, clockMs / 1000); now += 40; clockMs += 40; int l = shine(); if (l > before + 1) up++; before = l; }
  printf("asleep at night: eyes %d steps lighter than his skin, picture %d%%\n", stand(), shine());
  assert(!up && stand() >= 7 && shine() < day / 5);
  screens::quiet = false; run(4); assert(stand() < 4);  // normal sleep has dark lines
  screens::weather = Weather();

  // The last two minutes of the New Year show are bright too, awake or asleep.
  st.event("idle", now); screens::quiet = true; at(MIDNIGHT + 100); run(4); assert(night() && shine() > day / 3);
  st.status = ST_SLEEP; st.since = now; run(4); assert(night() && shine() > day / 3);
  at(MIDNIGHT + 43200); run(8); assert(shine() < day / 5);  // and then it is dark again

  // Messages: light letters while he is dark, and all of them inside the round edge.
  auto letters = [](bool light, int from, int to) {
    int n = 0;
    for (int i = from * 240; i < to * 240; i++) {
      int r = gfx::fb[i] >> 11, g = gfx::fb[i] >> 5 & 63, b = gfx::fb[i] & 31;
      n += light ? r >= 28 && g >= 52 && b >= 22 : r <= 5 && g <= 9 && b <= 5;
    }
    return n;
  };
  auto nearEdge = [] {  // dark letters in the outer 8 pixels of the lower half
    int n = 0;
    for (int y = 140; y < 240; y++) for (int x = 0; x < 240; x++) {
      int d = (x - 120) * (x - 120) + (y - 120) * (y - 120);
      uint16_t p = gfx::fb[y * 240 + x];
      n += d > 108 * 108 && d < 116 * 116 && p >> 11 <= 5 && (p >> 5 & 63) <= 9;
    }
    return n;
  };
  screens::quiet = false; run(4);
  screens::say("Coffee break in 5?", now); run(3);
  assert(letters(true, 140, 220) > 300);
  st.event("idle", now); run(12);
  screens::say("Coffee break in 5?", now); run(3); assert(letters(false, 140, 220) > 300);
  screens::say("Dinner is ready, please come down to the kitchen before everything gets cold", now);
  run(3); assert(letters(false, 140, 230) > 300 && nearEdge() == 0);
  run(12);

  // A long WiFi name stays inside too.
  strcpy(net.home, "FRITZ!Box 7590 Cable QX"); net.joining = true;
  run(3); assert(letters(false, 180, 230) > 100 && nearEdge() == 0);
  // And the longest one leaves the words around it free when he can't join.
  strcpy(net.home, "WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW"); net.joining = false; net.setup = net.failed = true;
  int seen = 0;
  for (int i = 0; i < 100; i++) {  // the pages take turns, and this one has a red title
    run(1);
    int red = 0;
    for (int p = 45 * 240; p < 70 * 240; p++) red += gfx::fb[p] >> 11 >= 20 && (gfx::fb[p] >> 5 & 63) <= 24;
    if (red < 300) continue;
    seen++; assert(letters(false, 70, 76) == 0 && letters(false, 143, 150) == 0 && letters(false, 80, 140) > 300);
  }
  assert(seen > 3);
  net.setup = net.failed = false; net.home[0] = 0;

  // A new address shows on his idle face only. Work and the button get through.
  strcpy(net.ip, "192.168.1.50"); net.connected = net.moved = true; net.connectedAt = now - 20000;
  static uint16_t moved[240 * 240];
  auto differs = [&] { int n = 0; for (int i = 130 * 240; i < 200 * 240; i++) n += moved[i] != gfx::fb[i]; return n; };
  st.event("idle", now); screens::scout.memory.lastTrip = clockMs / 1000; run(3);
  memcpy(moved, gfx::fb, sizeof moved); assert(letters(false, 135, 215) > 300);
  screens::show(SC_USAGE, now); run(3); assert(differs() > 3000);
  screens::show(SC_FACE, now); run(3); assert(differs() < 3000);
  st.event("run", now); run(3); assert(differs() > 3000);
  net = NetInfo();

  // Too warm: he says so whatever else is on, but a question comes first.
  screens::show(SC_USAGE, now); st.event("run", now); net.tooHot = true; run(3);
  assert(face::mood() == M_DROWSY && letters(false, 145, 200) > 500);
  st.event("ask", now); run(3); assert(face::mood() == M_ALERT);
  screens::show(SC_FACE, now); net = NetInfo(); st.event("idle", now); run(1);

  // "6d 22h" needs a d in the big letters, not the ? for missing ones.
  assert(gfx::textWidth(FONT_B, "dd") != gfx::textWidth(FONT_B, "??"));

  // A second chat finishing while he celebrates doesn't change his colour at once.
  st.event("prompt", now); run(2); st.since = now - 90000; st.event("done", now); run(3);
  assert(st.status == ST_DONE);
  auto skin = [] { uint16_t p = gfx::fb[226 * 240 + 120]; return p >> 11; };
  int red = skin(); st.since = now;
  for (int i = 0; i < 25; i++) {
    screens::draw(st, net, now, clockMs / 1000); now += 40; clockMs += 40;
    int r = skin(); assert(abs(r - red) < 5);
  }

  puts("All special moments show at the right time");
}
