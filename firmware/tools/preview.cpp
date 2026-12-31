// Renders the real firmware graphics on a PC. Writes raw 240x240 RGB888 frames
// to stdout, for tools/preview.py.
#ifdef _WIN32
#include <io.h>
#include <fcntl.h>
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../clawdmentine/gfx.h"
#include "../clawdmentine/startup.h"
#include "../clawdmentine/screens.h"

static State st;
static NetInfo net;
static uint32_t now = 100000;
static const time_t T0 = 1798542000;  // 29 Dec 2026

static uint32_t starting = 0;  // shows him being switched on
static bool big = false;       // for the first time

static void frame(bool out) {
  st.tick(now);
  if (starting && !startup(big, now - starting, now)) starting = 0;
  if (!starting) screens::draw(st, net, now, T0 + now / 1000);
  if (out) {
    static uint8_t rgb[240 * 240 * 3];
    size_t i = 0;
    for (uint16_t p : gfx::fb) {
      uint8_t c[3] = {(uint8_t)((p >> 11) * 255 / 31), (uint8_t)((p >> 5 & 63) * 255 / 63), (uint8_t)((p & 31) * 255 / 31)};
      memcpy(rgb + i, c, 3);
      i += 3;
    }
    fwrite(rgb, 1, i, stdout);
  }
  now += 40;
}

static void setup(uint32_t at, uint32_t cycle) {
  net.setup = true;
  now = now / cycle * cycle + cycle + at;
  strcpy(net.ip, "192.168.4.1");
}

// Sky for a mode name, plus 10 at night. 0 means it is not a weather mode.
static int sky(const char* m) {
  static const struct { const char* n; int s; } T[] = {{"sun", SKY_CLEAR}, {"moon", SKY_CLEAR + 10}, {"partly", SKY_PARTLY},
    {"partly-night", SKY_PARTLY + 10}, {"cloudy", SKY_CLOUDY}, {"fog", SKY_FOG}, {"rain", SKY_RAIN}, {"snow", SKY_SNOW}, {"storm", SKY_STORM},
    {"chill", SKY_PARTLY}, {"chillsleep", SKY_CLEAR + 10}};
  for (auto& t : T) if (!strcmp(m, t.n)) return t.s;
  return 0;
}

// Usage: preview MODE:FRAMES[:SKIP] ...
int main(int argc, char** argv) {
#ifdef _WIN32
  _setmode(_fileno(stdout), _O_BINARY);
  _putenv_s("TZ", "CET-1");
#else
  setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);
#endif
  tzset();
  st.lastEvent = now;
  st.linked = true;
  strcpy(net.home, "My home WiFi"); strcpy(net.host, "clawdmentine-7f3a.local");
  st.fiveHour.pct = 42; st.fiveHour.resetsAt = T0 + 100 + 8040;
  st.week.pct = 18; st.week.resetsAt = T0 + 100 + 4 * 86400 + 11000;
  strcpy(net.ssid, "Clawdmentine-7F3A"); strcpy(net.pass, "DEMOONLY");
  screens::draw(st, net, now, T0);  // uses up the short start
  now += 5000;
  st.lastEvent = now;
  for (int i = 1; i < argc; i++) {
    screens::quiet = !strncmp(argv[i], "night-", 6);  // the same thing in quiet hours
    if (screens::quiet) argv[i] += 6;
    char m[64]; int n = 1, skip = 0;
    sscanf(argv[i], "%63[^:]:%d:%d", m, &n, &skip);
    net.setup = net.connected = net.guest = net.failed = net.joining = net.moved = net.lost = net.tooHot = false;
    st.linked = true;
    st.context = -1;
    st.helpers = st.waiting = 0;
    st.silent = false;
    screens::weather = Weather();
    strcpy(net.ip, "192.168.1.50");
    st.usageAt = !strcmp(m, "old") ? now - 2 * 3600000u - 600000 : now;
    int mood = moodFromName(m);
    screens::notice(nullptr, nullptr);
    if (!strcmp(m, "update")) screens::notice("Code 482716", "Type it on my page");
    else if (!strcmp(m, "updatefailed")) screens::notice("Update failed", "I'm still the old me");
    else if (!strcmp(m, "freed")) { screens::show(SC_FACE, now); st.event("idle", now); starting = now; big = true; }
    else if (!strcmp(m, "start")) { screens::show(SC_FACE, now); st.event("idle", now); starting = now; big = false; }
    else if (!strcmp(m, "newyear")) { screens::show(SC_FACE, now); st.event("idle", now); screens::playNewYear(now); }
    else if (Night n = nightFromName(m)) {
      screens::show(SC_FACE, now); st.event("idle", now);
      bool sleeps = !nights::startsAwake(n);
      if (sleeps) { st.status = ST_SLEEP; st.since = now; }
      if (sleeps && n != NIGHT_CANDLE && n != NIGHT_SHEEP) for (int k = 0; k < 60; k++) frame(false);  // he sleeps already
      frame(false);
      screens::playNight(n, now, sleeps);
    }
    else if (Secret s = secretFromName(m)) { screens::show(SC_FACE, now); st.event("idle", now); screens::playSecret(s, now); }
    else if (Scene s = sceneFromName(m + (strncmp(m, "quick-", 6) ? 0 : 6))) {
      screens::show(SC_FACE, now); st.event("idle", now);
      screens::playScene(s, now, m[0] == 'q' && m[1] == 'u');
    }
    else if (int s = sky(m)) {
      // Any other screen first, so that the quiet time starts from zero.
      screens::tryMood(M_NEUTRAL, now); frame(false); screens::show(SC_FACE, now); st.event("idle", now);
      screens::scout.memory.lastTrip = T0 + now / 1000;  // keep a Scout trip from shifting the weather view
      screens::weather.sky = (Sky)(s > 9 ? s - 10 : s); screens::weather.night = s > 9; screens::weather.temp = s == SKY_SNOW ? -3 : s < 3 ? 21 : 4;
      screens::weather.cold = screens::weather.temp < 10;
      screens::weather.warm = screens::weather.temp >= 18;
      if (!strcmp(m, "chillsleep")) { st.status = ST_SLEEP; st.since = now; }
    }
    else if (!strcmp(m, "sweat")) { screens::show(SC_FACE, now); st.event("run", now); st.context = 96; }
    else if (!strcmp(m, "low")) { screens::show(SC_FACE, now); st.event("idle", now); st.fiveHour.pct = 94; st.fiveHour.resetsAt = T0 + now / 1000 + 4800; }
    else if (!strcmp(m, "usedup") || !strcmp(m, "usederror") || !strcmp(m, "usedidle") || !strcmp(m, "usedclock")) {  // the 5-hour limit is used up
      screens::show(!strcmp(m, "usedclock") ? SC_CLOCK : SC_FACE, now); st.event("done", now); st.event(!strcmp(m, "usederror") ? "error" : "idle", now);
      st.unread = true; st.fiveHour.pct = 100; st.fiveHour.resetsAt = T0 + now / 1000 + 4800;
      if (!strcmp(m, "usedup")) { st.status = ST_SLEEP; st.since = now; }
    }
    else if (!strcmp(m, "nowifi") || !strcmp(m, "nowifisleep")) {
      screens::show(SC_FACE, now); st.event("idle", now); net.lost = true;
      if (!strcmp(m, "nowifisleep")) { st.status = ST_SLEEP; st.since = now; }
    }
    else if (!strncmp(m, "tiny", 4) || !strcmp(m, "regular")) {  // a small and a normal task
      screens::show(SC_FACE, now); st.event("idle", now);
      if (*m == 't') while (now % 3 != unsigned(m[4] - '0')) now++;
      st.event("prompt", now); st.since = now - (*m == 't' ? 10000 : 90000); st.event("done", now);
    }
    else if (!strncmp(m, "wait-", 5)) { screens::show(SC_FACE, now); st.event("ask", now); st.since = now - atoi(m + 5) * 1000u; }
    else if (!strcmp(m, "big")) { screens::show(SC_FACE, now); st.event("done", now); st.bigDone = true; }
    else if (!strcmp(m, "helpers")) { screens::show(SC_FACE, now); st.event("run", now); st.helpers = 4; }
    else if (!strcmp(m, "waited") || !strcmp(m, "waited2")) {  // "Needs you!" for a while, from one chat or two
      screens::show(SC_FACE, now); st.event("ask", now); st.since = now - (m[6] ? 724000 : 58000); st.waiting = m[6] ? 2 : 1;
    }
    else if (!strcmp(m, "still") || !strcmp(m, "stillsleep")) {  // a question from two hours ago
      screens::show(SC_FACE, now); st.event("idle", now); st.waiting = 1; st.waitSince = now - 7500000;
      if (m[5]) { st.status = ST_SLEEP; st.since = now; }
    }
    else if (!strcmp(m, "silent")) { screens::show(SC_FACE, now); st.event("read", now); st.silent = true; st.heard = now - 540000; }
    else if (!strcmp(m, "old")) screens::show(SC_USAGE, now);
    else if (!strcmp(m, "usage")) screens::show(SC_USAGE, now);
    else if (!strcmp(m, "nousage")) { st.fiveHour.pct = st.week.pct = -1; screens::show(SC_USAGE, now); }
    else if (!strcmp(m, "high")) { st.fiveHour.pct = 93; st.week.pct = 78; screens::show(SC_USAGE, now); }
    else if (!strcmp(m, "chat")) { st.fiveHour.pct = 42; st.week.pct = 18; st.context = 62; screens::show(SC_USAGE, now); }
    else if (!strcmp(m, "clock")) screens::show(SC_CLOCK, now);
    else if (!strcmp(m, "say")) screens::say("Hello! Coffee break in five minutes?", now);
    else if (!strcmp(m, "qr")) { setup(0, 12000); }
    else if (!strcmp(m, "creds")) { setup(6000, 12000); }
    else if (!strcmp(m, "failed")) { setup(12000, 18000); net.failed = true; }
    else if (!strcmp(m, "guest")) { setup(0, 12000); net.guest = true; }
    else if (!strcmp(m, "joining")) net.joining = true;
    else if (!strcmp(m, "warm")) { net.connected = net.tooHot = true; screens::show(SC_FACE, now); }
    else if (!strcmp(m, "address")) { net.connected = true; screens::show(SC_INFO, now); }
    else if (!strcmp(m, "moved")) net.connected = net.moved = true;
    else if (!strcmp(m, "unlinked")) { net.connected = true; st.linked = false; screens::show(SC_FACE, now); }
    else if (!strcmp(m, "online")) { net.connected = true; net.connectedAt = now; }
    else if (!strcmp(m, "sleep")) { screens::show(SC_FACE, now); st.status = ST_SLEEP; st.since = now; }
    else if (mood >= 0 && mood != M_NEUTRAL) screens::tryMood((Mood)mood, now);
    else { screens::show(SC_FACE, now); if (!st.event(m, now)) { fprintf(stderr, "unknown %s\n", m); return 1; } }
    for (int k = 0; k < skip; k++) frame(false);
    for (int k = 0; k < n; k++) frame(true);
  }
}
