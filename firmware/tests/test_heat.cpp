// When he gets too warm, he saves heat until he has really cooled down.
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include "../clawdmentine/heat.h"

int main() {
  Heat h;
  assert(!h.feel(NAN) && !h.hot && isnan(h.now));      // no sensor, no guard
  for (int i = 0; i < 60; i++) assert(!h.feel(55) && !h.hot);
  assert(!h.feel(120) && !h.hot);                      // one wrong reading
  for (int i = 0; i < 100; i++) h.feel(55);
  int changes = 0;
  for (int i = 0; i < 100; i++) changes += h.feel(85);
  assert(changes == 1 && h.hot);
  for (int i = 0; i < 600; i++) changes += h.feel(i / 60 & 1 ? 81 : 78);  // between the two limits
  assert(changes == 1 && h.hot);
  assert(!h.feel(NAN) && h.hot);
  for (int i = 0; i < 100; i++) changes += h.feel(71);  // his normal temperature
  assert(changes == 2 && !h.hot && !h.tooHot);
  for (int i = 0; i < 200; i++) h.feel(87), assert(!h.tooHot);  // the normal warm stage says nothing
  for (int i = 0; i < 200; i++) h.feel(91);                     // the most the sensor can show
  assert(h.tooHot && h.hot);
  for (int i = 0; i < 200; i++) h.feel(84), assert(h.tooHot);
  for (int i = 0; i < 200; i++) h.feel(79);
  assert(!h.tooHot && h.hot);
  h = Heat();  // a wrong first reading
  h.feel(124); assert(!h.hot && !h.tooHot);
  for (int i = 0; i < 60; i++) h.feel(55), assert(!h.hot);
  for (int i = 0; i < 200; i++) h.feel(91);
  assert(h.tooHot);
  changes = 0;
  for (int i = 0; i < 59; i++) changes += h.feel(i & 1 ? NAN : 900);
  assert(!changes && h.tooHot);
  for (int i = 0; i < 600; i++) changes += h.feel(NAN);  // the sensor is gone: he doesn't ask forever
  assert(changes == 1 && !h.hot && !h.tooHot && isnan(h.now));
  for (int i = 0; i < 100; i++) h.feel(55);
  assert(h.now > 50 && !h.hot);
  puts("He notices when he gets too warm");
}
