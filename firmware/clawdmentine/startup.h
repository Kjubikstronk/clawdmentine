// How he starts: his big entrance the very first time, a short one every other time. Only draws,
// remembers nothing, and needs neither WiFi nor the clock.
#pragma once
#include <stdint.h>

// Draws one whole picture, ms milliseconds after he was switched on. big is the long
// show (11.8 s), otherwise the short one for every normal start (3.92 s).
// now is the same clock (millis) that his face gets afterwards, or he freezes when it is
// played again later. false when it is over: then nothing was drawn, and his normal face can take over.
bool startup(bool big, uint32_t ms, uint32_t now);
