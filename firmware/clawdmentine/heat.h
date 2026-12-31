// Watches how warm the chip is. When it gets too warm he saves heat: fewer pictures, and the radio
// naps while Claude is not working. The case (PLA) gets soft long before the chip minds, and the chip is a lot
// warmer than the case. The sensor is good to 1 degree up to 80 (Espressif's documentation).
#pragma once
#include <math.h>
#include <stdint.h>

struct Heat {
  // Degrees Celsius. A real one runs at 71 in a normal room. The gaps keep him from switching back and forth.
  static constexpr float HOT = 82, COOL = 77, TOO_HOT = 89;
  float now = NAN;   // smoothed over about 15 seconds
  bool hot = false;
  bool tooHot = false;  // saving heat was not enough. He asks to be unplugged, until he is below HOT again.
  // Once a second. True if he has just become too warm, or cool enough again.
  bool feel(float reading) {
    bool was = hot;
    if (!(reading > -40 && reading < 125)) {  // the sensor says nothing, or nonsense
      if (missed < 60 && ++missed == 60) now = NAN, hot = tooHot = false;  // for a minute: better no guard than a stuck one
      return hot != was;
    }
    missed = 0;
    now = isnan(now) ? fminf(reading, COOL) : now + (reading - now) / 16;  // one wrong first reading must not count
    hot = now > (was ? COOL : HOT);
    tooHot = now > (tooHot ? HOT : TOO_HOT);
    return hot != was;
  }

 private:
  uint8_t missed = 0;
};
