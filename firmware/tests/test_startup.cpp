// The startup must end when it says so, stay inside the picture (run with -fsanitize=address),
// and never flash: people who are sensitive to flicker may be looking at it.
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "../clawdmentine/gfx.h"
#include "../clawdmentine/screens.h"
#include "../clawdmentine/startup.h"

static float light() {
  double sum = 0;
  for (uint16_t p : gfx::fb) sum += (p >> 11) * 2 + (p >> 5 & 63) * 3 + (p & 31);
  return sum / (gfx::W * gfx::H) / (62 + 189 + 31);
}

int main() {
  int bad = 0;
  uint32_t now = 5000;
  for (int again = 0; again < 2; again++)
    for (int big = 0; big < 2; big++) {
      uint32_t ms = 0;
      int turns = 0, dir = 0, most = 0;
      uint32_t at[64] = {};
      float from = 0;
      for (; startup(big, ms, now); ms += 33, now += 33) {
        float l = light();
        // One turn is a change of the whole picture by more than a tenth, then back again.
        if (dir <= 0 && l > from + .1f) at[turns++ & 63] = ms, dir = 1, from = l;
        else if (dir >= 0 && l < from - .1f) at[turns++ & 63] = ms, dir = -1, from = l;
        else if ((dir > 0 && l > from) || (dir < 0 && l < from) || (!dir && l < from)) from = l;
        int here = 0;
        for (int i = 0; i < turns && i < 64; i++) here += ms - at[i] < 1000;
        if (here > most) most = here;
      }
      uint32_t want = big ? 11800 : 3920;
      if (ms < want || ms > want + 33) printf("wrong length: %u\n", (unsigned)ms), bad++;
      if (most > 2) printf("it flashes\n"), bad++;
      printf("%s: %u ms, big changes of light: %d, at most %d in one second\n", big ? "long" : "short", (unsigned)ms, turns, most);
    }
  // Played by the screens: the big one before anybody gave him a WiFi, then the setup code.
  State st;
  NetInfo net;
  net.first = net.setup = true;
  strcpy(net.ssid, "Clawdmentine-TEST");
  strcpy(net.pass, "abcdefgh");
  auto code = [] {  // the setup screen is the only one with this much of one light colour in a corner of the code
    int n = 0;
    for (int y = 60; y < 130; y++)
      for (int x = 60; x < 180; x++) n += gfx::fb[y * gfx::W + x] == gfx::fb[8 * gfx::W + 120];
    return n > 2000;
  };
  screens::draw(st, net, now, 0);
  uint32_t from = now;
  while (now - from < 11700) {
    screens::draw(st, net, now += 33, 0);
    if (screens::startupOver()) { puts("the entrance counts as seen too early"), bad++; break; }
  }
  if (!screens::skipStartup()) puts("the big entrance was too short"), bad++;
  screens::draw(st, net, now += 33, 0);
  if (!screens::startupOver()) puts("the entrance is never done"), bad++;
  if (!code()) puts("no setup code after the entrance"), bad++;
  if (screens::skipStartup()) puts("the entrance came back"), bad++;
  // From the web page, it ends by itself, and "Needs you!" ends it at once.
  screens::playStartup(now);
  for (int i = 0; i < 365; i++) screens::draw(st, net, now += 33, 0);
  if (screens::skipStartup()) puts("the entrance never ends"), bad++;
  // Quiet hours don't dim it: it is dark enough already.
  screens::quiet = true;
  for (int i = 0; i < 200; i++) screens::draw(st, net, now += 33, 0);
  float night = light();
  screens::playStartup(now);
  for (int i = 0; i < 285; i++) screens::draw(st, net, now += 33, 0);  // "FREE!"
  if (light() < night * 1.5f) puts("the entrance is dimmed at night"), bad++;
  screens::quiet = false;
  screens::playStartup(now);
  screens::draw(st, net, now += 33, 0);
  st.status = ST_NEEDS;
  screens::draw(st, net, now += 33, 0);
  if (screens::skipStartup()) puts("Needs you! has to wait"), bad++;
  puts(bad ? "FAILED" : "startup ok");
  return bad;
}
