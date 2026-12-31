// The big icing digits of the clock at rest, as finished pixels in flash. Drawing them
// from their shapes takes far longer, so extras.cpp only does that while they move.
#pragma once
#include <stdint.h>
struct DigitPixels { const uint16_t* runs; uint16_t count; };  // each run: colour << 8 | cover << 5 | length
const int DIGIT_HALF = 27, DIGIT_TALL = 66, DIGIT_UP = 60;     // the box around a digit, UP is above its foot
extern const DigitPixels DIGIT_PIXELS[2][10];                  // [asleep][digit]
extern const uint16_t DIGIT_COLORS[2][256];
