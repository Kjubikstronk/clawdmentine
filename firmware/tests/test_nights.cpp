// His scenes in the night: when they come, that work cuts in, and that nothing flashes.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../clawdmentine/gfx.h"
#include "../clawdmentine/screens.h"

static int failed = 0;
#define CHECK(x) do { if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); failed++; } } while (0)
static struct tm local(int64_t at) { struct tm t; time_t x = at; localtime_r(&x, &t); return t; }

// A night from 21:00 to 9:00. The owner works in the evening until workEnd, then nobody comes.
static void night(int64_t start, bool quiet, int64_t workEnd, int (&n)[NIGHT_COUNT], nights::Plan& plan, uint32_t& ms, bool print = false) {
  uint32_t calm = 0;
  for (int64_t at = start; at < start + 12 * 3600; at++, ms += 1000, calm += 1000) {
    struct tm t = local(at);
    if (at < workEnd && (at - start) % 1200 < 300) { calm = 0; plan.pick(ms, at, t, false, false, 0); continue; }
    bool asleep = calm > 600000, q = quiet && (t.tm_hour >= 1 && t.tm_hour < 7);
    Night x = plan.pick(ms, at, t, asleep, q, calm).night;
    if (!x) continue;
    CHECK(t.tm_hour >= 22 || t.tm_hour < (x == NIGHT_DAWN ? 9 : 6));
    CHECK(!q || nights::dark(x));
    if (print) printf("  %02d:%02d %s\n", t.tm_hour, t.tm_min, nightName(x));
    n[x]++;
    uint32_t len = nights::length(x);
    at += len / 1000; ms += len;
    plan.finished(x, ms, true);
  }
}
static float light() {
  double sum = 0;
  for (uint16_t p : gfx::fb) sum += (p >> 11) * 2 + (p >> 5 & 63) * 3 + (p & 31);
  return sum / (gfx::W * gfx::H) / (62 + 189 + 31);
}

int main() {
  setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);
  tzset();
  const int64_t NINE = 1768420800;  // 14 Jan 2026, 21:00 in Vienna
  {
    nights::Plan plan;
    uint32_t ms = 1000000;
    int all[NIGHT_COUNT] = {};
    for (int d = 0; d < 12; d++) {  // later with quiet hours from 1:00 to 7:00
      int n[NIGHT_COUNT] = {};
      printf("night %d%s\n", d + 1, d > 3 ? ", quiet from 1:00" : "");
      night(NINE + d * 86400, d > 3, NINE + d * 86400 + 5400 + d % 3 * 3600, n, plan, ms, true);
      ms += 12 * 3600000;
      int total = 0;
      for (int i = 1; i < NIGHT_COUNT; i++) { CHECK(i == NIGHT_ROLL || n[i] <= 1); all[i] += n[i]; total += n[i]; }
      CHECK(!(n[NIGHT_SHEEP] && n[NIGHT_FLOCK]) && !(n[NIGHT_WISH] && n[NIGHT_STARGAZE]) && !(n[NIGHT_FRIDGE] && n[NIGHT_COOKIE]));
      CHECK(total >= 6 && total <= 16 && n[NIGHT_DAWN] == 1);
    }
    for (int i = 1; i < NIGHT_COUNT; i++) { printf("%s: %d in 12 nights\n", nightName((Night)i), all[i]); CHECK(all[i]); CHECK(nightFromName(nightName((Night)i)) == i); }
    CHECK(!plan.pick(ms, 0, local(NINE), true, false, 999999).night);  // no clock: nothing
  }
  // An interrupted sunrise must not start over in every gap between prompts.
  {
    nights::Plan plan;
    time_t sunrise = NINE + 10 * 3600;
    CHECK(plan.pick(40000, sunrise, local(sunrise), false, false, 40000).night == NIGHT_DAWN);
    plan.finished(NIGHT_DAWN, 46000, false);
    CHECK(!plan.pick(90000, sunrise+50, local(sunrise+50), false, false, 44000).night);
    CHECK(!plan.pick(1100000, sunrise+1060, local(sunrise+1060), false, false, 60000).night);
  }
  // Two consecutive nights asleep, with no eligible picks during the day.
  {
    nights::Plan plan;
    for (int d=0; d<2; ++d) {
      time_t bedtime=NINE+3600+d*86400;
      uint32_t m=100000+d*86400000u;
      Night bed=plan.pick(m,bedtime,local(bedtime),true,false,0).night;
      CHECK(bed==NIGHT_SHEEP || bed==NIGHT_CANDLE || bed==NIGHT_FLOCK || bed==NIGHT_TUCKIN);
      plan.finished(bed,m+14000,true);
      CHECK(plan.pick(m+1600000,bedtime+1600,local(bedtime+1600),true,false,1500000).night);
    }
  }
  // By day: each scene once, and the dandelion only around the sunset that the weather service named.
  for (int known = 0; known < 2; known++) {
    nights::DayPlan plan;
    const int64_t MIDNIGHT = NINE - 21 * 3600, SUNSET = MIDNIGHT + 16 * 3600 + 25 * 60;
    int n[SHOW_COUNT] = {};
    for (int64_t at = MIDNIGHT; at < MIDNIGHT + 86400; at += 5) {
      struct tm t = local(at);
      Night x = plan.pick(at, t, known ? SUNSET : 0, false, false, 600000).night;
      if (!x) continue;
      printf("  %02d:%02d %s%s\n", t.tm_hour, t.tm_min, nightName(x), known ? "" : " (sunset not known)");
      if (x == DAY_DANDELION) CHECK(known && at >= SUNSET - 720 && at <= SUNSET + 180);
      if (x == DAY_PHONE) CHECK(t.tm_hour >= 13 && t.tm_hour < 18);
      if (x == DAY_BATH) CHECK(t.tm_hour >= 19 && t.tm_hour < 22);
      n[x]++;
      plan.finished(x, true);
    }
    CHECK(n[DAY_PHONE] == 1 && n[DAY_BATH] == 1 && n[DAY_DANDELION] == known);
    CHECK(!plan.pick(MIDNIGHT + 86400 * 2, local(MIDNIGHT + 86400 * 2), 0, false, false, 600000).night);
    int64_t next = SUNSET + 86400;
    CHECK(plan.pick(next, local(next), next, true, false, 60000).night == DAY_DANDELION);  // he wakes up for it
    CHECK(!plan.pick(next, local(next), next, true, true, 60000).night);                    // not in quiet hours
    CHECK(!plan.pick(next, local(next), next, false, false, 5000).night);                   // and not in your way
    for (int i = 0; i < 3; i++) plan.finished(DAY_DANDELION, false);                       // cut off three times: that's it
    CHECK(!plan.pick(next, local(next), next, false, false, 60000).night);
    for (int i = NIGHT_COUNT; i < SHOW_COUNT; i++) CHECK(nightFromName(nightName((Night)i)) == i);
  }
  State st;
  NetInfo net;
  st.linked = true;
  uint32_t now = 100000;
  auto step = [&](time_t unixNow = 0) { st.tick(now); screens::draw(st, net, now, unixNow); now += 33; };
  st.lastEvent = now;
  while (now < 110000) step();
  for (int i = 1; i < SHOW_COUNT; i++) {
    st.event("idle", now);
    if (!nights::startsAwake((Night)i)) st.status = ST_SLEEP, st.since = now;
    for (int k = 0; k < 60; k++) step();
    screens::playNight((Night)i, now, !nights::startsAwake((Night)i));
    uint32_t from = now;
    float last = light(), big = 0;
    int turns = 0, dir = 0;
    float ref = last;
    uint32_t at[64] = {};
    int most = 0;
    while (now - from < nights::length((Night)i) + 500) {
      step();
      float l = light();
      big = fmaxf(big, fabsf(l - last));
      last = l;
      if (dir <= 0 && l > ref + .1f) at[turns++ & 63] = now, dir = 1, ref = l;
      else if (dir >= 0 && l < ref - .1f) at[turns++ & 63] = now, dir = -1, ref = l;
      else if ((dir > 0 && l > ref) || (dir < 0 && l < ref) || (!dir && l < ref)) ref = l;
      int here = 0;
      for (int k = 0; k < turns && k < 64; k++) here += now - at[k] < 1000;
      if (here > most) most = here;
    }
    printf("%s: biggest step of light %.3f, big changes in one second %d\n", nightName((Night)i), big, most);
    CHECK(most <= 2);
    CHECK(big < .12f);
  }
  // Work brings his face back within a third of a second, wherever he is. "Needs you!" at once.
  auto ball = [] { return gfx::fb[120 * 240 + 3] && (gfx::fb[120 * 240 + 3] >> 11) > (gfx::fb[120 * 240 + 3] & 31); };  // his skin at the very edge
  for (int i = 1; i < SHOW_COUNT; i++)
    for (uint32_t cut = 200; cut < nights::length((Night)i); cut += 2300)
      for (int ask = 0; ask < 2; ask++) {
        st.event("idle", now);
        st.status = ST_SLEEP;
        for (int k = 0; k < 10; k++) step();
        screens::playNight((Night)i, now, !nights::startsAwake((Night)i));
        uint32_t from = now;
        while (now - from < cut) step();
        st.event(ask ? "ask" : "run", now);
        for (int k = 0; k < (ask ? 1 : 10); k++) step();
        if (!ball()) printf("%s cut at %u, ask %d\n", nightName((Night)i), (unsigned)cut, ask), failed++;
      }
  // The party after a huge task: no flashes, it ends by itself, and work or a question ends it at once.
  for (uint32_t cut = 1100; cut < 15500; cut += 700)
    for (int ask = 0; ask < 2; ask++) {
      st.event("idle", now);
      for (int k = 0; k < 20; k++) step();
      st.event("done", now);
      st.bigDone = true;
      uint32_t from = now;
      float last = light(), big = 0;
      while (now - from < cut) { step(); float l = light(); big = fmaxf(big, fabsf(l - last)); last = l; }
      CHECK(big < .12f);
      if (cut > 14600) { CHECK(ball()); CHECK(st.status == ST_IDLE); continue; }
      st.event(ask ? "ask" : "run", now);
      for (int k = 0; k < (ask ? 2 : 10); k++) step();
      if (!ball()) printf("party cut at %u, ask %d\n", (unsigned)cut, ask), failed++;
    }
  // At the peak of the wish jump the last moving frame of a cut must
  // already cover the bottom of the display with peel, not leave a sky gap.
  nights::Show jumping;
  jumping.night = NIGHT_WISH;
  nights::draw(jumping, 10000, now, .11f, true, nullptr);
  uint16_t chin = gfx::fb[225*240+120];
  CHECK((chin >> 11) > (chin & 31));
  // Quiet hours can begin while he is in a bright scene. Compare with
  // the normal face rather than just checking that the backlight is dim.
  st.event("idle",now);
  screens::playNight(NIGHT_WISH,now,false);
  for(int k=0;k<110;k++) step();
  screens::quiet=true;
  for(int k=0;k<10;k++) step();
  CHECK(ball());
  screens::quiet=false;
  if (!failed) puts("good night");
  return failed;
}
