// Checks that sending only the changed parts always gives the full picture.
#include <math.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../clawdmentine/panel.h"
#include "../clawdmentine/screens.h"

struct FakeDisplay {
  uint16_t px[gfx::W * gfx::H];
  int x, y, w, h, n;
  long sent = 0;
  void startWrite() {}
  void endWrite() { assert(n == w * h); }
  void setAddrWindow(int ax, int ay, int aw, int ah) {
    assert(ax >= 0 && ay >= 0 && aw > 0 && ah > 0 && ax + aw <= gfx::W && ay + ah <= gfx::H);
    x = ax; y = ay; w = aw; h = ah; n = 0;
  }
  void writePixels(uint16_t* p, uint32_t len) {
    sent += len;
    for (; len--; n++) { assert(n < w * h); px[(y + n / w) * gfx::W + x + n % w] = *p++; }
  }
};

int main() {
  static FakeDisplay d;
  memset(d.px, 0x5A, sizeof d.px);
  State st;
  NetInfo net;
  net.connected = true;
  st.linked = true;
  st.fiveHour.pct = 42;
  st.week.pct = 18;
  const char* ev[] = {"prompt", "read", "ask", "edit", "done", "search", "error", "run", "idle"};
  uint32_t now = 1000;
  int frames = 0;
  for (int i = 0; i < 27; i++) {
    st.event(ev[i % 9], now);
    if (i % 5 == 4) screens::next(now);
    for (int f = 0; f < 60; f++, now += 33, frames++) {
      screens::draw(st, net, now, 1798542000 + now / 1000);
      present(d, !frames);
      assert(!memcmp(d.px, gfx::fb, sizeof d.px));
    }
  }
  // Centering: every setting stays inside the picture (run with -fsanitize=address), and a
  // dot ends up where a real turn would put it.
  for (int t = -20; t <= 20; t++)
    for (int r = -8; r <= 8; r += 4)
      for (int d = -8; d <= 8; d += 4) {
        const int X = 200, Y = 70;
        for (auto& p : gfx::fb) p = 0;
        for (int y = Y - 2; y <= Y + 2; y++) for (int x = X - 2; x <= X + 2; x++) gfx::fb[y * gfx::W + x] = 0xFFFF;
        gfx::adjust(t, r, d);
        double a = t * 3.14159265 / 360, dx = X - 119.5, dy = Y - 119.5, n = 0, sx = 0, sy = 0;
        for (int i = 0; i < gfx::W * gfx::H; i++) { int l = gfx::fb[i] & 31; n += l; sx += l * (i % gfx::W); sy += l * (i / gfx::W); }
        double ex = sx / n - (119.5 + dx * cos(a) - dy * sin(a) + r), ey = sy / n - (119.5 + dx * sin(a) + dy * cos(a) + d);
        if (n < 700 || n > 850 || fabs(ex) > 1.8 || fabs(ey) > 1.8) { printf("adjust %d %d %d: off by %.1f %.1f\n", t, r, d, ex, ey); return 1; }
      }
  printf("Every frame reached the display, %ld%% of the pixels sent\n", d.sent * 100 / frames / (gfx::W * gfx::H));
}
