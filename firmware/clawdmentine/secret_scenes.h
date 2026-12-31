// What the drawings of his secrets share. Only the secrets*.cpp files use it.
#pragma once
#include <math.h>
#include "face.h"
#include "gfx.h"
#include "secrets.h"
#include "fast_sin.h"

namespace secrets {
using namespace gfx;
using extras::ScenePose;
float clampf(float x, float lo, float hi);
float smooth(float x);
float ramp(float t, float a, float b);                        // 0 before a, 1 after b
float beat(float t, float a, float b, float c, float d);      // up from a to b, down from c to d
uint8_t al(float a);

ScenePose poseGlass(float t, float env);
void drawGlass(float t, float env);
ScenePose poseFirefly(float t, float env, bool quiet);
void drawFirefly(float t, float env, bool quiet);
ScenePose posePocket(float t, float env);
void drawPocket(float t, float env);
}  // namespace secrets
