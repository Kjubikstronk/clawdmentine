// Drawings for the special moments: New Year, time and weather, sweating, a nearly
// used-up limit, the big dance, helpers and tidying up. These only draw. screens.cpp
// decides when each one shows and fades it with env (0 = gone, 1 = fully there).
#pragma once
#include <stdint.h>
#include <time.h>
#include "face.h"
#include "scout.h"

enum Sky : uint8_t { SKY_UNKNOWN, SKY_CLEAR, SKY_PARTLY, SKY_CLOUDY, SKY_FOG, SKY_RAIN, SKY_SNOW, SKY_STORM };

struct Weather {
  Sky sky = SKY_UNKNOWN;  // unknown until a city is set and the first answer is in
  bool night = false;
  float temp = 0;         // in the unit the owner chose
  bool cold = false;      // below 10 C (50 F): scarf
  bool warm = false;      // 18 C (64 F) or more: sunglasses, if the sun shines
  bool fahrenheit = false;  // the unit of temp
};

namespace extras {
struct ScenePose { float y, scale; Mood mood; };
// ms counts from midnight: -10000..0 is the countdown, 0..180000 the show.
void newYear(int32_t ms, int year, float fx, float fy, float env);
// Cold enough for the scarf? Whether he puts it on is up to screens.cpp.
bool chilly(const Weather& w);
// Where his face sits in the time and weather view, and what he does there. Call before face::draw.
// scarf: he wears it this time, so leave room for it.
ScenePose clockPose(const struct tm& t, const Weather& w, uint32_t now, float in, bool dusk, bool scarf);
// in glides slowly from 0 (only the face) to 1 (time and weather fully there) and back.
// dusk is true while it sleeps on the dark ball.
void timeAndWeather(const struct tm& t, const Weather& w, uint32_t now, float in, bool dusk, bool scarf);
// A cosy knitted collar below 10 C or in snow. Draw before timeAndWeather.
void weatherWear(const Weather& w, float fx, float fy, float roll, uint32_t now, float in);
// how: 0 = the chat is getting full, 1 = completely full.
void sweat(float fx, float fy, float roll, uint32_t age, float how, float env);
void limitLow(float fx, float fy, uint32_t age, float left, float env);
// shown glides towards the number of running helpers, so 1.5 is one helper and
// a second one halfway in.
void helpers(float shown, uint32_t now, float env);
// Sweeps the floor. tidyPose is his acting: call it before face::draw.
void tidyPose(uint32_t age, float env);
void tidy(uint32_t age, float env);

// ---- The Little Scout (see SCOUT.md) ----
// How long a moment takes, in milliseconds.
uint32_t sceneLength(const Moment& m);
// Where his face is and which mood it has, age milliseconds into the moment. y above
// about 330 is out of the picture, below the rim. It must begin and end at rest:
// {108, 1, M_NEUTRAL}.
ScenePose scenePose(const Moment& m, uint32_t age);
// Everything else: the big clock, what he carries, the words. Drawn on top of the face.
// env is 1 all the way through. It only falls to 0, within 0.3 s, when work cuts in.
void scene(const Moment& m, const struct tm& t, const Weather& w, float fx, float fy, float roll,
           uint32_t age, float env);
// The yellow moon of the weather pictures.
void yellowMoon(float x, float y, float r, uint32_t now, uint8_t a = 255);
}  // namespace extras
