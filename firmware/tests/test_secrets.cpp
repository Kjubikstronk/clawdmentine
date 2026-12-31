// When his secrets come, and that work always wins. Run in the firmware folder:
// gcc -c clawdmentine/qrcodegen.c -o qr.o
// g++ -std=c++17 tests/test_secrets.cpp clawdmentine/{face,gfx,font_data,screens,extras,digits_data,nights,nights_sky,nights_close,days,party,night_plan,secrets,secrets_glass,secrets_pocket,secret_plan,scout,startup,state}.cpp qr.o -o t && ./t
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <initializer_list>
#include "../clawdmentine/gfx.h"
#include "../clawdmentine/screens.h"

static int failed = 0;
#define CHECK(x) do { if (!(x)) printf("line %d: %s\n", __LINE__, #x), failed++; } while (0)

static struct tm local(int64_t at) { time_t w = at; struct tm t; localtime_r(&w, &t); return t; }
static int64_t date(int y, int mon, int d, int h, int min = 0) {
  struct tm t = {}; t.tm_year = y - 1900; t.tm_mon = mon - 1; t.tm_mday = d; t.tm_hour = h; t.tm_min = min; t.tm_isdst = -1;
  return mktime(&t);
}

// Somebody looks at him every 10 minutes from one time to another. Returns what plays.
struct Count { int n[SECRET_COUNT] = {}; int64_t first[SECRET_COUNT] = {}; };
static Count watch(int64_t from, int64_t to, bool asleep = false, bool quiet = false, bool seen = true, int64_t sunset = 0, int unit = 20500) {
  secrets::Plan p;
  Count c;
  uint32_t now = 1000;
  for (int64_t at = from; at < to; at += 600, now += 600000) {
    Secret s = p.pick(now, at, local(at), sunset, asleep, quiet, 60000, unit);
    if (!s) continue;
    if (!c.n[s]++) c.first[s] = at;
    p.finished(s, now, seen);
  }
  return c;
}

static float light() {
  double sum = 0;
  for (uint16_t p : gfx::fb) sum += (p >> 11) * 2 + (p >> 5 & 63) * 3 + (p & 31);
  return (float)(sum / (240 * 240) / 282);
}
static int bluish() {  // the night sky, or a violet ball
  int n = 0;
  for (uint16_t p : gfx::fb) n += (p & 31) > (p >> 11) + 1 && (p & 31) > 7;
  return n;
}

int main() {
  setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);
  tzset();
  for (int i = 1; i < SECRET_COUNT; i++) CHECK(secretFromName(secretName((Secret)i)) == i);

  // Real full moons in UTC. An average month would miss some of these by more than half a day.
  const int64_t FULL[] = {1767434580, 1798075680, 1800620220, 1803165840, 1805712240};
  for (int64_t f : FULL) for (int d = -9; d <= 9; d += 3) CHECK(llabs(secrets::fullMoon(f + d * 86400) - f) < 1200);

  // US Naval Observatory, UTC full moons in 2027 (aa.usno.navy.mil).
  const int64_t year[] = {1800620220, 1803165780, 1805712240, 1808260020, 1810810740, 1813365840, 1815925500, 1818487740, 1821049380, 1823608020, 1826162760, 1828714140};
  for (int64_t f : year) CHECK(llabs(secrets::fullMoon(f) - f) < 900);
  // Jan 22 at 12:17 UTC belongs to the previous evening at UTC-5,
  // but to Jan 22 at UTC. Switch zones without changing the local date.
  {
    secrets::Plan p;
    int64_t at = 1800658800;  // 23:00 UTC
    setenv("TZ", "UTC5", 1); tzset();
    CHECK(p.pick(1, at, local(at), 0, false, false, 60000, 0) != SECRET_TIDE);
    setenv("TZ", "UTC0", 1); tzset();
    CHECK(p.pick(2, at, local(at), 0, false, false, 60000, 0) == SECRET_TIDE);
    setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1); tzset();
  }

  // Over 12 years: the moon ones only in the night whose midnight is within 12 hours of the full moon.
  int moons = 0;
  for (int64_t at = date(2027, 1, 1, 12); at < date(2039, 1, 1, 12); at += 86400) {
    struct tm t = local(at);
    int64_t noon = at - (t.tm_hour - 12) * 3600, midnight = noon + 12 * 3600;
    if (t.tm_mon == 9 && t.tm_mday == 31) continue;
    Count c = watch(noon, noon + 18 * 3600);
    int64_t off = llabs(secrets::fullMoon(midnight) - midnight);
    if (off > 11 * 3600 && off < 13 * 3600) continue;  // summer time moves the edge
    CHECK(c.n[SECRET_TIDE] == (off < 12 * 3600) && c.n[SECRET_FIREFLY] == (off < 12 * 3600 ? 3 : 0));
    CHECK(!c.n[SECRET_BACK] && !c.n[SECRET_POCKET]);
    if (!c.n[SECRET_TIDE]) continue;
    moons++;
    CHECK(c.first[SECRET_TIDE] + 2700 <= c.first[SECRET_FIREFLY]);
  }
  CHECK(moons > 120 && moons < 149);

  int64_t eve = date(2027, 2, 20, 12);  // full on 21 February at 0:24
  Count c = watch(eve, eve + 18 * 3600, false, true);
  CHECK(!c.n[SECRET_TIDE] && c.n[SECRET_FIREFLY] == 3 && local(c.first[SECRET_FIREFLY]).tm_hour == 18);  // quiet hours
  c = watch(eve, eve + 18 * 3600, true);
  CHECK(!c.n[SECRET_TIDE] && c.n[SECRET_FIREFLY] == 3 && local(c.first[SECRET_FIREFLY]).tm_hour == 22);  // asleep
  c = watch(eve, eve + 18 * 3600, false, false, true, eve + 8 * 3600);
  CHECK(local(c.first[SECRET_TIDE]).tm_hour == 20);  // not before the moon is up
  c = watch(eve, eve + 18 * 3600, false, false, false);
  CHECK(c.n[SECRET_TIDE] == 3 && c.n[SECRET_FIREFLY] == 3);  // cut off by work each time: three tries

  // Halloween, and nothing of it on the days around it.
  for (int y = 2027; y < 2035; y++) {
    c = watch(date(y, 10, 31, 6), date(y, 10, 31, 23, 59));
    CHECK(c.n[SECRET_POCKET] == 2 && c.n[SECRET_BACK] == 2);
    CHECK(local(c.first[SECRET_POCKET]).tm_hour == 15 && c.first[SECRET_POCKET] < c.first[SECRET_BACK]);
    c = watch(date(y, 10, 31, 6), date(y, 10, 31, 23, 59), false, true);
    CHECK(!c.n[SECRET_POCKET] && !c.n[SECRET_BACK]);
    c = watch(date(y, 11, 1, 0), date(y, 11, 3, 0));
    CHECK(!c.n[SECRET_POCKET] && !c.n[SECRET_BACK]);
  }

  {  // A third interruption of one Halloween secret must not disable the other.
    secrets::Plan p;
    int64_t at = date(2027, 10, 31, 15);
    auto pick = [&](int min) {
      auto t = at + min * 60;
      return p.pick(min * 60000, t, local(t), 0, false, false, 60000, 0);
    };
    CHECK(pick(0) == SECRET_POCKET);
    p.finished(SECRET_POCKET, 0, true);
    for (int min : {45, 50, 55}) {
      CHECK(pick(min) == SECRET_BACK);
      p.finished(SECRET_BACK, min * 60000, false);
    }
    CHECK(pick(60) == SECRET_POCKET);
    p.finished(SECRET_POCKET, 60 * 60000, true);
    CHECK(pick(105) != SECRET_BACK && pick(105) != SECRET_POCKET);
    secrets::Plan late;
    int64_t end = date(2027, 11, 1, 0) - 5;
    CHECK(late.pick(1, end, local(end), 0, false, false, 60000, 0) != SECRET_POCKET);
  }
  // The glass check: about eight days a year, by day, never twice, and not on the same days everywhere.
  int glass = 0;
  for (int unit = 0; unit < 20; unit++) {
    c = watch(date(2027, 1, 1, 0), date(2028, 1, 1, 0), false, false, true, 0, 20500 + unit * 7);
    glass += c.n[SECRET_GLASS];
    int h = local(c.first[SECRET_GLASS]).tm_hour;
    CHECK(h >= 9 && h < 21);
  }
  printf("glass checks in a year: %.1f\n", glass / 20.f);
  CHECK(glass > 110 && glass < 220);
  secrets::Plan none;
  CHECK(!none.pick(1000, 0, local(0), 0, false, false, 60000, 1));  // no clock yet
  CHECK(!none.pick(1000, eve + 7 * 3600, local(eve + 7 * 3600), 0, false, false, 30000, 1));  // not calm yet

  CHECK(!screens::quietAt(1379, 1380, 420));
  CHECK(screens::quietAt(1380, 1380, 420));
  CHECK(screens::quietAt(419, 1380, 420));
  CHECK(!screens::quietAt(420, 1380, 420));
  // ---- Playing them ----
  State st;
  NetInfo net;
  st.linked = true;
  uint32_t now = 200000;
  const time_t DAY = date(2027, 6, 8, 14);  // nothing special
  auto run = [&](int frames) { while (frames--) st.tick(now), screens::draw(st, net, now += 40, DAY); };
  run(1); now += 5000; st.event("idle", now); run(15);
  for (int i = 1; i < SECRET_COUNT; i++) {
    Secret s = (Secret)i;
    for (int quiet = 0; quiet < 2; quiet++) {
      if (quiet && !secrets::forQuiet(s)) continue;
      screens::quiet = quiet;
      st.event("idle", now); run(120);
      screens::playSecret(s, now);
      float from = light(), most = 0;
      int turns = 0, dir = 0, worst = 0;
      uint32_t at[64] = {};
      for (uint32_t ms = 0; ms < secrets::length(s) + 400; ms += 40) {
        run(1);
        float l = light();
        most = fmaxf(most, l);
        if (dir <= 0 && l > from + .1f) at[turns++ & 63] = ms, dir = 1, from = l;
        else if (dir >= 0 && l < from - .1f) at[turns++ & 63] = ms, dir = -1, from = l;
        else if ((dir > 0 && l > from) || (dir < 0 && l < from) || (!dir && l < from)) from = l;
        int n = 0;
        for (int k = 0; k < turns && k < 64; k++) n += ms - at[k] < 1000;
        worst = n > worst ? n : worst;
      }
      if (worst > 2 || (quiet && most > .42f)) printf("%s: flashes %d, light %.2f\n", secretName(s), worst, most), failed++;
      CHECK(bluish() < 200);  // it is over, and it doesn't start again
    }
    screens::quiet = false;
    // Work after every second of it: gone after 0.32 s. A question: gone in the first picture.
    for (uint32_t ms = 300; ms < secrets::length(s); ms += 1000) {
      for (const char* e : {"prompt", "ask"}) {
        st.event("idle", now); run(10);
        screens::playSecret(s, now); run(1);
        run(ms / 40);
        st.event(e, now);
        run(*e == 'a' ? 1 : 8);
        if (bluish() > 200 || light() < .3f) printf("%s at %u: %s, blue %d, light %.2f\n", secretName(s), (unsigned)ms, e, bluish(), light()), failed++;
      }
    }
  }
  // Asked for from another screen, after a long time away from his face.
  st.event("idle", now); screens::show(SC_CLOCK, now); run(100);
  screens::playSecret(SECRET_TIDE, now); run(150);
  if (bluish() < 8000) printf("from the clock: blue %d\n", bluish()), failed++;
  // Only the fireflies in quiet hours, also when somebody asks for another one.
  screens::quiet = true;
  st.event("idle", now); run(200);
  screens::playSecret(SECRET_TIDE, now); run(150);
  CHECK(bluish() < 200);

  // A rejected demo must not wait for quiet hours to end.
  screens::quiet = false; run(140);
  CHECK(bluish() < 200);
  run(300);
  screens::playSecret(SECRET_TIDE, now); run(140);
  CHECK(bluish() > 8000);
  screens::quiet = true; run(1);
  CHECK(bluish() < 200);
  screens::quiet = false; run(30);
  // Slow frames must not extend the exit beyond 300 ms.
  screens::playSecret(SECRET_TIDE, now); run(140);
  st.event("run", now);
  for (int i = 0; i < 3; i++) screens::draw(st, net, now += 110, DAY);
  CHECK(bluish() < 200);
  // Two demo requests in the same frame: only the last one may play.
  st.event("idle", now); run(30);
  screens::playSecret(SECRET_TIDE, now);
  screens::playSecret(SECRET_FIREFLY, now);
  run(140);
  st.event("ask", now); run(1);
  CHECK(bluish() < 200);
  st.event("idle", now); run(400);
  CHECK(bluish() < 200);
  // By itself, through the real screens: the tide on a full moon evening, not two days later.
  screens::quiet = false;
  for (int d = 0; d < 3; d += 2) {
    st.event("idle", now);
    int64_t start = eve + d * 86400 + 7 * 3600;
    uint32_t t0 = now;
    int blue = 0;
    for (int i = 0; i < 25 * 75; i++) now += 40, st.lastEvent = now, screens::draw(st, net, now, start + (now - t0) / 1000), blue += bluish() > 8000;
    if ((blue > 100) != !d) printf("day %d: %d blue pictures\n", d, blue), failed++;
  }
  // "Too warm!" hides the tide halfway. Nobody saw it, so it comes again.
  {
    st.event("idle", now);
    int64_t start = date(2027, 3, 21, 19);  // full at 11:44 the next morning
    uint32_t t0 = now;
    int blue[2] = {};
    auto step = [&](int ms) { now += ms; st.lastEvent = now; screens::draw(st, net, now, start + (now - t0) / 1000); };
    step(46 * 60000);  // the pause after the tide above
    for (int part = 0; part < 2; part++) {
      for (int i = 0; i < 25 * 75 && blue[part] < 50; i++) step(40), blue[part] += bluish() > 8000;
      net.tooHot = true;
      for (int i = 0; i < 10; i++) step(2000);
      net.tooHot = false;
      step(40);
      step(301000);
    }
    if (blue[0] < 50 || blue[1] < 50) printf("too warm: %d and %d blue pictures\n", blue[0], blue[1]), failed++;
  }
  puts(failed ? "FAILED" : "His secrets come at the right time");
  return failed;
}
