// Only for the files that draw his nights. t is in seconds, the rest is as in nights::draw.
#pragma once
#include "nights.h"

namespace nights {
void drawSky(const Show& s, float t, uint32_t now, float env, bool work, void (*onFace)());    // nights_sky.cpp
void drawClose(const Show& s, float t, uint32_t now, float env, bool work, void (*onFace)());  // nights_close.cpp
void drawDay(const Show& s, float t, uint32_t now, float env, bool work, void (*onFace)());    // days.cpp
void drawPlay(const Show& s, float t, uint32_t now, float env, bool work, void (*onFace)());   // days_play.cpp
}  // namespace nights
