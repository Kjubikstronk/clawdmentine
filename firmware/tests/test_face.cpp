// Host-only smoke test. Run in the firmware folder:
// gcc -c clawdmentine/qrcodegen.c -o qr.o
// g++ -std=c++17 -fsanitize=address,undefined tests/test_face.cpp clawdmentine/{face,gfx,font_data,screens,extras,digits_data,nights,nights_sky,nights_close,night_plan,secrets,secrets_glass,secrets_pocket,secret_plan,scout,state}.cpp qr.o -o t && ./t
#include <assert.h>
#include <stdio.h>
#include "../clawdmentine/gfx.h"
#include "../clawdmentine/screens.h"

int main() {
  uint32_t now = UINT32_MAX - 900;
  // Both regular frames and stalls, across the millis() rollover.
  for (int a=0; a<M_COUNT; ++a) {
    for (int b=0; b<M_COUNT; ++b) {
      if (a == b) continue;
      for (int step=0; step<2; ++step) {
        Mood m = Mood(step ? b : a);
        face::setMood(m, now);
        for (int frame=0; frame<17; ++frame) {
          uint16_t bg = face::draw(now);
          int pixels = 0;
          for (int y=42; y<165; ++y)
            for (int x=20; x<220; ++x)
              pixels += gfx::fb[y*gfx::W+x] != bg;
          assert(pixels > 150);
          now += frame == 7 ? 105 : frame%2 ? 33 : 48;
        }
        assert(face::mood() == m);
      }
    }
  }
  State st;
  NetInfo net;
  // A normal start is the short one, and nobody has to wait for it.
  for (int i = 0; i < 115; i++, now += 33) {
    screens::draw(st, net, now, 0);
    assert(!screens::startupOver());
  }
  now += 500;
  screens::draw(st, net, now, 0);
  assert(screens::startupOver() && !screens::skipStartup());
  st.event("ask", now);
  for (int s=0; s<SC_COUNT; ++s) {
    screens::show(Screen(s), now);
    net.joining = s == 1;
    net.connected = s == 2;
    net.connectedAt = now;
    if (s == 0) screens::say("hello", now);
    if (s == 1) screens::tryMood(M_LOVE, now);
    face::setMood(M_SAD, now);
    screens::draw(st, net, now, 0);
    assert(face::mood() == M_ALERT);
    now += 40;
  }
  // WiFi setup and the button warning must stay visible even then.
  uint16_t cream = gfx::hex(0xFFF6EC), ink = gfx::hex(0x1E1310);
  net.setup = true;
  screens::draw(st, net, now, 0);
  assert(gfx::fb[120] == cream);
  screens::notice("Forget WiFi?", nullptr);
  screens::draw(st, net, now, 0);
  assert(gfx::fb[120] == ink);
  screens::notice(nullptr, nullptr);
  net = NetInfo();
  // A reconnect banner must give way to actual work on its first frame.
  screens::show(SC_FACE, now);
  st.put(ST_WORKING, ACT_READ, now);
  net.connected = true;
  net.connectedAt = now;
  screens::draw(st, net, now, 0);
  bool workVisible = face::mood() == M_FOCUSED;
  net = NetInfo();
  st.silent = true;
  for (int i=0; i<20; ++i) screens::draw(st, net, now+=33, 0);
  printf("work visible %d, silent mood age %u\n", workVisible, unsigned(face::moodAge(now)));
  assert(face::mood() == M_THINKING && face::moodAge(now) >= 600);
  assert(workVisible);
  st.silent = false;
  // Every kind of work, switched at awkward moments.
  const char* work[] = {"read", "edit", "run", "search", "tool", "prompt", "done", "error", "compact", "compacted"};
  for (int i=0; i<400; ++i) {
    st.event(work[i*7%10], now);
    for (int f=0; f<1+i%23; ++f, now+=33) screens::draw(st, net, now, 0);
  }
  puts("All mood paths, work props and screen priorities passed");
}
