// His secrets: very rare moments that nobody is told about. secret_plan.cpp decides when,
// secrets.cpp, secrets_glass.cpp and secrets_pocket.cpp draw them, and screens.cpp plays them.
// ../SECRETS.md has the list.
#pragma once
#include <stdint.h>
#include <time.h>
#include "extras.h"

enum Secret : uint8_t {
  SECRET_NONE,
  SECRET_TIDE,     // the full moon pulls at his juice
  SECRET_FIREFLY,  // four fireflies in the light of the full moon
  SECRET_BACK,     // Halloween: there is somebody else on the back of his head
  SECRET_POCKET,   // Halloween: a ghost lives in his peel
  SECRET_GLASS,    // any day: is there somebody behind the glass?
  SECRET_COUNT
};
const char* secretName(Secret s);
Secret secretFromName(const char* name);  // SECRET_NONE if unknown

namespace secrets {
// The time of the full moon nearest to this Unix time, right to about a quarter of an hour.
int64_t fullMoon(int64_t unixTime);

uint32_t length(Secret s);  // in milliseconds
inline bool forQuiet(Secret s) { return s == SECRET_FIREFLY; }  // the only one for quiet hours
// Call pose before face::draw and draw after it. t is in seconds. env is 1 all the way through and
// falls to 0 within 0.3 s when work cuts in.
extras::ScenePose pose(Secret s, float t, float env, bool quiet);
void draw(Secret s, float t, float fx, float fy, float env, bool quiet);

// Decides when. The date is enough for that, so nothing has to be saved.
class Plan {
 public:
  // sunset: the next one or the last one, 0 if it isn't known. calm: how long nothing has happened,
  // in milliseconds. unit: any number that is different on every Clawdmentine.
  Secret pick(uint32_t now, int64_t unixNow, const struct tm& t, int64_t sunset, bool asleep, bool quiet, uint32_t calm, int32_t unit);
  void finished(Secret s, uint32_t now, bool seen);

 private:
  int32_t day = -1;  // ends at six in the morning
  int64_t midnightKey = 0;  // changes with the local UTC offset too
  bool full = false;  // is this the night of the full moon?
  bool waits = false;
  uint32_t last = 0, pause = 0;
  uint8_t shown[SECRET_COUNT] = {}, cut[SECRET_COUNT] = {};
};
}  // namespace secrets
