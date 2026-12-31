// When the Little Scout goes out and what he brings. Run in the firmware folder:
// g++ -std=c++17 tests/test_scout.cpp clawdmentine/{scout,state}.cpp -o t && ./t
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>
#include "../clawdmentine/scout.h"

static int failed = 0;
#define CHECK(x) do { if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); failed++; } } while (0)

static const int64_t NOON = 1780135200;  // Sat 30 May 2026, 12:00 in Vienna
static const int64_t H = 3600, DAY = 24 * H;

struct Sim {
  Scout s;
  State st;
  uint32_t ms = 1000000;
  int64_t at;
  uint32_t calm = 0;
  bool rains = false;
  int64_t from = 0, to = 0;
  float temp = 18, gust = 10;
  int code = 3;
  std::vector<Moment> said;
  explicit Sim(int64_t start = NOON) : at(start) { st.linked = true; st.lastEvent = ms; }
  struct tm local() { struct tm t; time_t x = at; localtime_r(&x, &t); return t; }
  void weather() {
    Forecast f;
    f.at = at; f.temp = temp; f.gust = gust; f.code = code; f.day = local().tm_hour > 6 && local().tm_hour < 20;
    if (rains) f.stretch(from, to, true);
    s.forecast = f;
  }
  // Lets time pass, with a new forecast every 15 minutes. watched false: work cuts him off at once.
  int run(int64_t seconds, bool watched = true) {
    size_t before = said.size();
    for (int64_t i = 0; i < seconds; i++) {
      if (at % 900 == 0) weather();
      at++; ms += 1000;
      struct tm t = local();
      s.tick(st, ms, at, t);
      bool quiet = st.status == ST_IDLE || st.status == ST_SLEEP;
      calm = quiet ? calm + 1000 : 0;
      Moment m = s.pick(st, ms, at, t, calm);
      if (!m.scene) continue;
      said.push_back(m);
      int len = watched ? 11 : 1;
      i += len; at += len; ms += len * 1000; calm = 0;
      s.finished(m, ms, at, local(), watched);
    }
    return said.size() - before;
  }
  int count(Scene x) { int n = 0; for (auto& m : said) n += m.scene == x; return n; }
  std::string words() { auto& m = said.back(); return std::string(m.top) + "|" + m.bottom; }
};

int main() {
  setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);
  tzset();
  {  // ordinary trips, about every ten minutes, with the weather
    Sim x; x.weather(); x.run(44); CHECK(x.said.empty());
    x.run(3600); CHECK(x.said.size() == 6);
    CHECK(x.words() == "CLOUDY|18\xC2\xB0" && x.said[0].season == SPRING && !x.said[0].quick);
    x.code = 0; x.run(1800); CHECK(x.words() == "SUN|18\xC2\xB0");
    for (size_t i = 1; i < x.said.size(); i++) CHECK(x.said[i].scene != x.said[i - 1].scene || x.said[i].look != x.said[i - 1].look);
  }
  {  // no city: the date. No clock: nothing.
    Sim x; x.s.pick(x.st, 1, 0, x.local(), 99999); CHECK(!x.s.pick(x.st, 1, 0, x.local(), 99999).scene);
    struct tm t = x.local(); Moment m = x.s.pick(x.st, x.ms, x.at, t, 60000); CHECK(!strcmp(m.top, "SAT") && !strcmp(m.bottom, "30"));
  }
  {  // work: never. A busy day: one quick trip an hour, a few seconds into a gap.
    Sim x; x.weather(); x.run(60); CHECK(x.said.size() == 1);
    for (int i = 0; i < 24; i++) {
      x.st.status = ST_WORKING; CHECK(x.run(280) == 0);
      x.st.status = ST_NEEDS; CHECK(x.run(10) == 0);
      x.st.status = ST_IDLE; x.run(10);
    }
    CHECK(x.said.size() == 3 && x.said[1].quick && x.said[2].quick);
  }
  {  // rain this afternoon: the umbrella once, then again when it is close, and no more
    Sim x; x.rains = true; x.from = NOON + 4 * H; x.to = NOON + 6 * H; x.weather();
    x.run(10); CHECK(x.said.size() == 1 && x.said[0].scene == TRIP_UMBRELLA && x.words() == "RAIN|16:00");
    x.run(2 * H); x.from += 900; x.run(1200); CHECK(x.count(TRIP_UMBRELLA) == 1 && !x.count(NEWS_RAIN));
    x.run(H); CHECK(x.count(NEWS_RAIN) == 1);
    x.run(5 * H); CHECK(x.count(TRIP_UMBRELLA) == 1 && x.count(NEWS_RAIN) == 1);
    x.from = x.at + 3 * H; x.to = x.from + 1800; x.run(900 + 200); CHECK(x.count(TRIP_UMBRELLA) == 2);  // the next shower
  }
  {  // both would be close together: only one of them
    Sim x; x.rains = true; x.from = NOON + 2 * H; x.to = NOON + 4 * H; x.weather(); x.run(3 * H);
    CHECK(x.count(TRIP_UMBRELLA) == 1 && !x.count(NEWS_RAIN));
  }
  {  // rain soon, in steps of five minutes
    Sim x; x.rains = true; x.from = NOON + 41 * 60; x.to = NOON + 2 * H; x.weather(); x.run(20);
    CHECK(x.said.size() == 1 && x.words() == "RAIN IN|40 MIN!");
    Sim y; y.rains = true; y.from = NOON - H; y.to = NOON + H; y.weather(); y.run(2 * H);  // it rains already
    CHECK(!y.count(TRIP_UMBRELLA) && !y.count(NEWS_RAIN));
    Sim z; z.rains = true; z.from = NOON + 20 * H; z.to = z.from + H; z.weather(); z.run(H); CHECK(!z.count(TRIP_UMBRELLA));  // tomorrow
  }
  {  // cut off too early: told again. Asleep by day he gets up for it, at night he doesn't.
    Sim x; x.rains = true; x.from = NOON + 4 * H; x.to = NOON + 6 * H; x.weather(); x.run(10, false); x.run(300); CHECK(x.count(TRIP_UMBRELLA) == 2);
    Sim y; y.st.status = ST_SLEEP; y.weather(); y.run(3 * H); CHECK(y.said.empty());
    y.rains = true; y.from = y.at + 3 * H; y.to = y.from + H; y.run(1000); CHECK(y.count(TRIP_UMBRELLA) == 1 && y.said.size() == 1);
    Sim z(NOON - 10 * H); z.st.status = ST_SLEEP; z.code = 73; z.run(4 * H); CHECK(z.said.empty());
    z.run(2 * H); CHECK(z.count(NEWS_SNOW) == 1 && z.said.size() == 1);  // at seven in the morning
  }
  {  // each kind of news once, until it has been away
    Sim x; x.code = 73; x.temp = -6.4f; x.gust = 70; x.weather(); x.run(600);
    CHECK(x.count(NEWS_SNOW) == 1 && x.count(NEWS_COLD) == 1 && x.count(NEWS_WIND) == 1);
    x.run(10 * H); CHECK(x.count(NEWS_SNOW) == 1 && x.count(NEWS_COLD) == 1 && x.count(NEWS_WIND) == 1);
    x.code = 3; x.temp = 2; x.gust = 5; x.run(20 * H); x.code = 73; x.gust = 65; x.temp = -5; x.run(H);
    CHECK(x.count(NEWS_SNOW) == 2 && x.count(NEWS_WIND) == 2 && x.count(NEWS_COLD) == 1);
    Sim y; y.temp = 32; y.s.forecast.fahrenheit = false; y.weather(); y.run(10); CHECK(y.said[0].scene == NEWS_HOT && y.words() == "32\xC2\xB0|HOT!");
  }
  {  // the first sun after two grey days
    Sim x; x.code = 0; x.weather(); x.run(H); CHECK(!x.count(NEWS_SUN));
    x.code = 3; x.run(20 * H); x.code = 0; x.run(4 * H); CHECK(!x.count(NEWS_SUN));  // only one night
    x.code = 3; x.run(3 * DAY - 3 * H); CHECK(!x.count(NEWS_SUN)); x.code = 0; x.run(12 * H); CHECK(x.count(NEWS_SUN) == 1);
  }
  {  // the hourglass, once per window, also when the reset time wobbles a little
    Sim x; x.weather(); x.st.fiveHour.pct = 91; x.st.fiveHour.resetsAt = NOON + 3 * H + 2400; x.run(10);
    CHECK(x.said[0].scene == TRIP_HOURGLASS && x.words() == "RESET|15:40");
    x.st.fiveHour.resetsAt += 60; x.run(2 * H); CHECK(x.count(TRIP_HOURGLASS) == 1);
    x.st.week.pct = 95; x.st.week.resetsAt = NOON + 3 * DAY; x.run(300); CHECK(x.count(TRIP_HOURGLASS) == 2);
    bool tue = false; for (auto& m : x.said) tue |= !strcmp(m.bottom, "TUE"); CHECK(tue);
    x.run(2 * H); x.st.fiveHour.resetsAt = x.at + 4 * H; x.run(300); CHECK(x.count(TRIP_HOURGLASS) == 3);
  }
  {  // tea after a long day, once
    Sim x; x.weather(); x.st.status = ST_WORKING; x.run(3 * H + 300); x.st.status = ST_IDLE; x.run(H - 400); CHECK(!x.count(TRIP_TEA));
    x.run(2 * H); CHECK(x.count(TRIP_TEA) == 1);
    x.run(20 * H); CHECK(x.count(TRIP_TEA) == 1);
  }
  {  // a month: snails are rare, new finds keep turning up, and nothing is lost over a restart
    Sim x; x.weather(); uint32_t early = 0, late = 0;
    for (int d = 0; d < 35; d++) {
      size_t n = x.said.size(); x.run(4 * H);
      for (size_t i = n; i < x.said.size(); i++) if (x.said[i].scene <= TRIP_BLOSSOM) (d < 5 ? early : late) |= 1u << x.said[i].look;
      Scout s; s.memory = x.s.memory; s.forecast = x.s.forecast; x.s = s;
      x.st.status = ST_SLEEP; x.run(20 * H); x.st.status = ST_IDLE;
    }
    CHECK(early == 3 && late == 63);
    int n = x.count(TRIP_SNAIL); printf("snails in 35 days: %d, trips: %d\n", n, (int)x.said.size()); CHECK(n >= 3 && n <= 6);
  }
  {  // the day of a reset is the day it has on the calendar, also a minute after midnight
    for (int late = 0; late < 2; late++) {
      Sim x(NOON + 45); x.st.week.pct = 95; x.st.week.resetsAt = NOON + 36 * H - 1 + late;
      Moment m = x.s.pick(x.st, x.ms, x.at, x.local(), 60000);
      CHECK(m.scene == TRIP_HOURGLASS && !strcmp(m.bottom, late ? "MON" : "SUN"));
    }
  }
  for (int i = 1; i < SCENE_COUNT; i++) CHECK(sceneFromName(sceneName((Scene)i)) == i);
  CHECK(sizeof(ScoutMemory) < 200);
  if (!failed) puts("The Little Scout keeps his schedule");
  return failed;
}
