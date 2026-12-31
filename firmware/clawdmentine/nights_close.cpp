// The nights where he stays close: a wish, a fight against sleep, a dream, a paper boat, a bubble,
// his quilt and a cookie. None of them needs hands. He has a mouth, and he can roll.
#include "night_scenes.h"
#include <math.h>
#include "extras.h"
#include "face.h"
#include "gfx.h"
#include "fast_sin.h"
using namespace gfx;

namespace {
const uint16_t INK = hex(0x1E1310), CREAM = hex(0xFFF6EC), GOLD = hex(0xFFE066), HONEY = hex(0xFFCA49);
const uint16_t LEAF_L = hex(0x6EC249), LEAF_H = hex(0xB4F478);

float clampf(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }
float lerpf(float a, float b, float t) { return a + (b - a) * t; }
float smooth(float x) { x = clampf(x, 0, 1); return x * x * (3 - 2 * x); }
float glide(float t, float a, float b) { return smooth((t - a) / (b - a)); }
float easeOutCubic(float x) { x = clampf(x, 0, 1); float u = 1 - x; return 1 - u * u * u; }
float phase(uint32_t now, uint32_t period) { return (now % period) * 6.28319f / period; }
float beat(float t, float a, float b, float c, float d) {
  return t <= a || t >= d ? 0 : t < b ? smooth((t - a) / (b - a)) : t <= c ? 1 : 1 - smooth((t - c) / (d - c));
}
uint8_t al(float a) { return (uint8_t)(255 * clampf(a, 0, 1)); }

struct NightSkyState {
  float in = 0;
  float starT = 0;
  uint32_t age = 0;
} nightSky;

// Full-screen twilight sky painted BEHIND his real round ball via face::body() so his head
// and green crown leaf sit naturally under open night sky instead of a forehead stripe.
void drawNightSkyBehind() {
  float in = nightSky.in;
  if (in < 0.02f) return;
  float t = nightSky.starT;

  // Deep indigo-to-plum night gradient matching nights.cpp & nights_sky.cpp (dithered for RGB565).
  static const int8_t D[2][2] = {{-3, 1}, {3, -1}};
  const uint16_t TOP_COL = hex(0x0B1030), LOW_COL = hex(0x2F2B62);
  for (int y = 0; y < H; y++) {
    float v = y * (255.0f / 215.0f);
    uint16_t c0 = mix(TOP_COL, LOW_COL, (uint8_t)clampf(v + D[y & 1][0], 0, 255));
    uint16_t c1 = mix(TOP_COL, LOW_COL, (uint8_t)clampf(v + D[y & 1][1], 0, 255));
    uint32_t two = c0 | (uint32_t)c1 << 16;
    uint32_t* row = (uint32_t*)(fb + y * W);
    for (int x = 0; x < W / 2; x++) row[x] = two;
  }

  // Soft warm cream crescent moon matching every other night scene (zero harsh neon yellow).
  float mx = 56.0f, my = 46.0f - 10.0f * (1.0f - in), mr = 13.0f * in;
  if (mr > 1.5f) {
    uint16_t bg = mix(TOP_COL, LOW_COL, (uint8_t)clampf(my * 255.0f / 215.0f, 0, 255));
    circle(mx, my, mr, hex(0xFFF0C9), al(in));
    circle(mx + mr * 0.42f, my - mr * 0.28f, mr * 0.85f, bg);
  }

  // Five twinkling stars at independent phases across the open night sky
  static const uint8_t SX[5] = {100, 146, 186, 36, 204};
  static const uint8_t SY[5] = {24,  20,  38,  72, 74};
  static const uint16_t SP[5] = {1900, 2400, 1700, 2600, 2100};
  for (int i = 0; i < 5; i++) {
    float tw = 0.55f + 0.45f * sinf(phase(nightSky.age + i * 430, SP[i]));
    float sy = SY[i] - 8.0f * (1.0f - in);
    if (i < 3) {
      sparkle(SX[i], sy, (3.2f + 2.8f * tw) * in, i == 1 ? GOLD : CREAM, phase(nightSky.age, 7000) * (i & 1 ? -1 : 1), al(in * (0.68f + 0.32f * tw)));
    } else {
      circle(SX[i], sy, (1.5f + 1.1f * tw) * in, CREAM, al(in * (0.65f + 0.35f * tw)));
    }
  }

  // Bright curved golden shooting star arching cleanly through the open sky above his leaf (3.70..5.35 s)
  if (t > 3.70f && t < 5.35f) {
    float u = (t - 3.70f) / 1.65f;
    float envS = sinf(u * 3.14159f);
    auto starPos = [](float s) -> Pt {
      return {lerpf(202.0f, 44.0f, s), lerpf(48.0f, 50.0f, s) - 24.0f * sinf(s * 3.14159f)};
    };
    Pt head = starPos(u);
    Pt t1   = starPos(fmaxf(0.0f, u - 0.11f));
    Pt t2   = starPos(fmaxf(0.0f, u - 0.24f));
    Pt t3   = starPos(fmaxf(0.0f, u - 0.38f));
    line(t3.x, t3.y, t2.x, t2.y, 2.6f, hex(0xFFE066), al(envS * 0.48f));
    line(t2.x, t2.y, t1.x, t1.y, 4.4f, GOLD,          al(envS * 0.84f));
    line(t1.x, t1.y, head.x, head.y, 5.8f, CREAM,     al(envS));
    sparkle(head.x, head.y, 10.0f * envS + 2.2f, hex(0xFFFDF0), t * 7.5f, al(envS));
  }
}

// ---- A wish close up, 11.5 s ----
// Real curved orange ball glides gently beneath an open starry sky; tracks shooting star & wishes.
extras::ScenePose poseStargaze(float t, uint32_t age, float env) {
  float in = beat(t, 0.0f, 1.35f, 9.75f, 11.20f);
  float watchStar = beat(t, 3.65f, 3.90f, 5.20f, 5.50f);
  float wish = beat(t, 5.55f, 6.05f, 8.65f, 9.15f);
  float afterGlow = beat(t, 9.05f, 9.45f, 10.25f, 10.95f);

  float skyIn = in * env;
  nightSky.in = skyIn;
  nightSky.starT = t;
  nightSky.age = age;

  face::Body b;
  b.r = lerpf(122.0f, 86.0f, skyIn);
  b.y = lerpf(120.0f, 152.0f, skyIn);
  b.around = drawNightSkyBehind;
  if (b.r < 121.5f) face::body(b);

  face::Act a;
  a.amount = beat(t, 0.0f, 0.70f, 10.50f, 11.45f);
  a.allowBlink = (watchStar < 0.2f && wish < 0.2f);
  a.glossDim = 0.28f * in;

  if (wish > 0.05f) {
    // Earnest sweet wish: happy curved eyes, rosy blush, warm smile, tender tilt!
    a.shape = wish > 0.35f ? 1 : -1;
    a.gx = 0.0f;
    a.gy = -4.0f * wish;
    a.roll = 0.08f * wish + 0.02f * sinf(t * 2.5f) * wish;
    a.smile = 0.84f;
    a.blush = 0.86f;
    a.stretch = 1.0f - 0.03f * sinf(t * 2.4f) * wish;
    a.leafExtra = 0.22f * wish;
    a.leafWag = 0.08f * sinf(t * 4.5f) * wish;
  } else if (watchStar > 0.05f) {
    // Eyes track the curved golden shooting star from upper-right to upper-left in awe!
    float su = clampf((t - 3.70f) / 1.65f, 0.0f, 1.0f);
    a.gx = lerpf(13.5f, -13.5f, su);
    a.gy = -13.5f + 3.0f * su;
    a.roll = lerpf(0.08f, -0.09f, su);
    a.hScale = 1.0f + 0.14f * watchStar;
    a.wScale = 1.0f + 0.07f * watchStar;
    a.glintBoost = 1.0f + 0.35f * watchStar;
    a.mouthO = watchStar > 0.26f ? 6.8f * watchStar : 0.0f;
    a.smile = 0.45f;
    a.blush = 0.45f + 0.25f * watchStar;
    a.leafExtra = 0.34f * watchStar;
  } else {
    float scan = sinf(t * 1.15f - 0.8f);
    a.gx = 9.5f * scan * in * (1.0f - afterGlow);
    a.gy = -12.5f * in;
    a.roll = 0.06f * scan * in;
    a.smile = 0.50f + 0.38f * afterGlow;
    a.blush = 0.34f + 0.38f * afterGlow;
    a.leafExtra = 0.10f * in + 0.16f * afterGlow;
  }
  a.amount *= env;
  face::act(a);
  return {108.0f, 1.0f, M_NEUTRAL};
}

void drawStargaze(float t, float env) {
  float cutU = 1.0f - smooth(env);
  if (cutU > 0.85f) return;

  // Tiny glowing golden wish-sparkle rises from above his crown leaf into the open stars (6.35..8.55 s)
  if (t > 6.35f && t < 8.55f) {
    float wu = (t - 6.35f) / 2.20f;
    float wa = sinf(wu * 3.14159f) * (1.0f - cutU);
    float wx = 120.0f + 8.0f * sinf(wu * 6.283f);
    float wy = lerpf(56.0f, 16.0f, easeOutCubic(wu));
    sparkle(wx, wy, 8.2f * wa + 1.5f, GOLD, t * 4.5f, al(wa));
    circle(wx, wy + 7.5f, 2.2f * wa, CREAM, al(wa * 0.78f));
  }
}

// ---- He isn't tired, 12 s ----
// fights off sleep -> startled jolt -> squeezes his eyes -> head shake -> giant yawn!
extras::ScenePose poseStayUp(float t, float env) {
  face::Act a;
  a.amount = beat(t, 0.0f, 0.45f, 11.20f, 11.95f);
  a.allowBlink = false;

  if (t < 3.65f) {
    float d1 = smooth(t / 1.55f);
    float fight = beat(t, 1.50f, 1.80f, 2.00f, 2.35f);
    float d2 = smooth((t - 2.15f) / 1.35f);
    float droop = clampf(0.54f * d1 - 0.24f * fight + 0.62f * d2, 0.0f, 0.94f);
    // Soft heavy round eyes instead of hard flat-chopped lids (straight lids look grumpy).
    a.lidL = a.lidR = 0.0f;
    a.hScale = 1.0f - 0.66f * droop;
    a.wScale = 1.0f + 0.06f * droop;
    a.shape = droop > 0.72f ? 5 : -1;
    a.gy = 8.0f * droop;
    a.roll = 0.21f * droop;
    a.bounceY = 10.0f * droop;
    a.stretch = 1.0f - 0.08f * droop;
    a.smile = 0.26f * (1.0f - droop) + 0.14f * droop;
    a.blush = 0.24f + 0.22f * droop;
    a.leafExtra = -0.36f * droop;
  } else if (t < 4.75f) {
    float jolt = beat(t, 3.65f, 3.77f, 3.92f, 4.25f);
    float peekL = beat(t, 4.02f, 4.14f, 4.26f, 4.38f);
    float peekR = beat(t, 4.34f, 4.46f, 4.58f, 4.72f);
    a.lidL = a.lidR = 0.0f;
    a.hScale = 1.0f + 0.18f * jolt;
    a.wScale = 1.0f + 0.10f * jolt;
    a.glintBoost = 1.0f + 0.35f * jolt;
    a.bounceY = -13.0f * jolt;
    a.stretch = 1.0f + 0.19f * jolt;
    a.gx = -12.0f * peekL + 12.0f * peekR;
    a.roll = -0.05f * peekL + 0.05f * peekR;
    a.mouthO = 6.8f * jolt;
    a.smile = 0.36f;
    a.blush = 0.52f;
    a.leafExtra = 0.50f * jolt;
  } else if (t < 7.45f) {
    float rub = beat(t, 4.75f, 5.05f, 6.05f, 6.35f);
    float shake = beat(t, 6.35f, 6.52f, 7.05f, 7.40f);
    if (rub > 0.05f) {  // eyes squeezed tight, then one opens, then the other
      float u = t - 4.75f;
      a.shape = u < .75f ? 4 : u < 1.2f ? 5 : 0;
      a.shapeR = u >= .75f ? 0 : -1;
      a.hScale = u < .75f ? 1 : u < 1.2f ? .8f : .9f;
      a.stretch = 1.0f - 0.07f * rub * (u < .75f);
      a.roll = -0.06f * rub * (u >= .75f && u < 1.2f) + 0.03f * sinf(u * 17.0f) * rub * (u < .75f);
      a.smile = 0.30f;
      a.blush = 0.50f;
      a.leafExtra = -0.20f * rub;
    } else {
      float w = sinf((t - 6.35f) * 24.0f);
      a.shape = shake > 0.35f ? 4 : -1;
      a.roll = 0.14f * w * shake;
      a.offsetX = 4.5f * w * shake;
      a.leafWag = 0.38f * w * shake;
      a.smile = 0.55f;
      a.blush = 0.55f;
    }
  } else if (t < 10.25f) {
    float grin = beat(t, 7.45f, 7.68f, 8.10f, 8.35f);
    float yawn = beat(t, 8.25f, 8.85f, 9.45f, 10.05f);
    // Softly closed sleepy eyes during the giant yawn (matches dawn's yawn, never flat angry lids).
    a.lidL = a.lidR = 0.0f;
    a.shape = yawn > 0.28f ? 5 : -1;
    a.hScale = 1.0f - 0.50f * yawn;
    a.botL = a.botR = 0.22f * yawn;
    a.mouthO = yawn > 0.30f ? 11.4f * yawn : 0.0f;  // crisp cross-fade to smile without 1px speck!
    a.bounceY = -4.0f * grin - 5.5f * yawn;
    a.stretch = 1.0f + 0.06f * grin + 0.10f * yawn;
    a.roll = -0.07f * yawn;
    a.smile = 0.86f * grin + 0.44f * (1.0f - grin);
    a.blush = 0.68f * grin + 0.72f * yawn;
    a.leafExtra = 0.32f * grin - 0.14f * yawn;
  } else {
    float sheep = beat(t, 10.25f, 10.55f, 11.20f, 11.90f);
    a.smile = 0.58f * sheep + 0.28f * (1.0f - sheep);
    a.blush = 0.66f * sheep + 0.22f * (1.0f - sheep);
    a.roll = 0.05f * sheep;
    a.leafExtra = 0.12f * sheep;
  }
  a.amount *= env;
  face::act(a);
  return {108.0f, 1.0f, M_NEUTRAL};
}

void drawStayUp(float fx, float fy, float t, float env) {
  float cutU = 1.0f - smooth(env);
  if (cutU > 0.85f) return;

  // Tiny drifting sleepy "z" right before the startled jolt (2.55..3.62 s)
  if (t > 2.55f && t < 3.62f) {
    float zu = (t - 2.55f) / 1.07f;
    float za = sinf(zu * 3.14159f) * (1.0f - cutU);
    text(FONT_S, fx + 54.0f + 12.0f * zu, fy - 24.0f - 26.0f * zu, "z", CREAM, CENTER, al(za * 0.88f));
  }

  // Crisp comic shock-ticks popping strictly clear of eyes on the startled jolt (3.65..4.15 s)
  float shock = beat(t, 3.65f, 3.74f, 3.88f, 4.15f) * (1.0f - cutU);
  if (shock > 0.05f) {
    for (int side = -1; side <= 1; side += 2) {
      float x0 = 120.0f + side * 74.0f, y0 = 52.0f;
      line(x0, y0, x0 + side * (12.0f * shock), y0 - 9.0f * shock, 3.8f, CREAM, al(shock));
      line(x0 + side * 6.0f, y0 + 18.0f, x0 + side * (17.0f * shock + 6.0f), y0 + 14.0f, 3.2f, GOLD, al(shock));
    }
  }
}

// ---- A dream, 13 s ----
// scalloped dream-cloud blooms above his sleeping dusk head,
// showing a tiny mini-Clawd chasing a golden star while real sleeping Clawdmentine smiles & wiggles in his sleep!
extras::ScenePose poseDream(float t, float env) {
  float in = beat(t, 0.0f, 1.85f, 10.95f, 12.75f);
  float react1 = beat(t, 3.25f, 3.85f, 4.55f, 5.25f);
  float react2 = beat(t, 6.45f, 7.05f, 7.80f, 8.55f);
  float happySleep = fmaxf(react1, react2);

  face::Act a;
  a.amount = beat(t, 0.0f, 0.75f, 12.00f, 12.95f);
  a.allowBlink = false;
  a.shape = 5;  // peacefully closed eyes the entire time!
  a.glossDim = 0.65f * in;
  // Glide his crown leaf cleanly DOWN with his sleeping head so it NEVER touches the dream cloud above!
  a.leafYOffset = 28.0f * in;
  a.smile = 0.74f * happySleep;
  a.blush = 0.30f + 0.46f * happySleep;
  a.roll = 0.11f + 0.025f * sinf(t * 1.4f) - 0.05f * happySleep;
  a.stretch = 1.0f + 0.024f * sinf(t * 1.8f) + 0.03f * happySleep;
  a.leafExtra = 0.18f * happySleep;
  a.leafWag = 0.18f * happySleep * sinf(t * 9.5f);
  a.amount *= env;
  face::act(a);

  return {lerpf(108.0f, 142.0f, in), lerpf(1.0f, 0.80f, in), M_SLEEPY};
}

void drawDream(float t, float env) {
  float cutU = 1.0f - smooth(env);
  if (cutU > 0.85f) return;
  float alpha = 1.0f - cutU;

  // Two crisp opaque trailing dream-puffs popping by scale well to the right of his tucked leaf (zero overlap!)
  float p1 = beat(t, 0.90f, 1.38f, 10.35f, 10.85f) * alpha;
  float p2 = beat(t, 1.18f, 1.66f, 10.15f, 10.65f) * alpha;
  float cl = beat(t, 1.48f, 2.12f, 9.85f,  10.50f) * alpha;
  const uint16_t CLOUD_RIM = hex(0x4A261B);
  const uint16_t CLOUD_OUT = hex(0xFFF6EC);
  const uint16_t CLOUD_IN  = hex(0xFFEBD0);

  if (p1 > 0.12f) {
    float s = easeOutCubic(p1);
    float y = 94.0f + 1.8f * sinf(t * 2.2f) - 55.0f * cutU * cutU;
    circle(181.0f, y + 12, 5.2f * s, CLOUD_RIM, 255);
    circle(181.0f, y + 11.5f, 3.5f * s, CLOUD_OUT, 255);
  }
  if (p2 > 0.12f) {
    float s = easeOutCubic(p2);
    float y = 80.0f + 2.0f * sinf(t * 2.2f + 0.8f) - 62.0f * cutU * cutU;
    circle(174.0f, y + 6, 7.6f * s, CLOUD_RIM, 255);
    circle(174.0f, y + 5.3f, 5.5f * s, CLOUD_OUT, 255);
  }

  // Scalloped marshmallow dream-cloud floating high at (120, 48), 100% OPAQUE scaling -> zero circle-seam artifacts!
  if (cl > 0.10f) {
    float cs = easeOutCubic(cl);
    float cx = 120.0f;
    float cy = 48.0f + 2.0f * sinf(t * 1.9f) - 10.0f * (1.0f - cs) - 70.0f * cutU * cutU;

    static const int8_t PX[5] = {-29, -15, 3, 21, 31};
    static const int8_t PY[5] = {  4, -10, -13, -7,  4};
    static const uint8_t PR[5] = {15,  18,  19, 17, 15};
    for (int i = 0; i < 5; i++) circle(cx + PX[i] * cs, cy + PY[i] * cs + 1.4f, (PR[i] + 2.6f) * cs, CLOUD_RIM, 255);
    roundRect(cx, cy + 7.5f * cs + 1.4f, 64.0f * cs, 27.0f * cs, 12.0f * cs, CLOUD_RIM, 0, -999, 0, 255);
    for (int i = 0; i < 5; i++) circle(cx + PX[i] * cs, cy + PY[i] * cs, PR[i] * cs, CLOUD_OUT, 255);
    roundRect(cx, cy + 7.0f * cs, 60.0f * cs, 24.0f * cs, 11.0f * cs, CLOUD_OUT, 0, -999, 0, 255);
    ellipse(cx, cy + 2.0f * cs, 34.0f * cs, 17.5f * cs, CLOUD_IN, 0, 255);

    // Inside the dream cloud: a tiny joyful mini-Clawdmentine bounces after a bobbing golden star!
    float dreamIn = beat(t, 2.05f, 2.55f, 9.40f, 9.85f) * alpha;
    if (dreamIn > 0.12f) {
      float ds = easeOutCubic(dreamIn);
      float du = clampf((t - 2.15f) / 7.30f, 0.0f, 1.0f);
      float hopPhase = fmodf((t - 2.15f) * 0.62f, 1.0f);
      float hop = sinf(hopPhase * 3.14159f);
      float mx = cx - 21.0f + 30.0f * (0.5f - 0.5f * cosf(du * 6.283f));
      float my = cy + 6.5f - 10.0f * hop;

      float starX = cx + 22.0f - 8.0f * sinf(du * 6.283f);
      float starY = cy - 4.0f - 4.2f * sinf(t * 4.2f);
      sparkle(starX, starY, 8.2f * ds, hex(0xFFB81C), t * 3.4f, 255);
      sparkle(starX, starY, 4.8f * ds, hex(0xFFFBE0), t * 3.4f, 255);

      circle(mx, my + 0.8f, 10.8f * ds, hex(0x8C3216), 255);
      circle(mx, my, 9.4f * ds, hex(0xF0824C), 255);
      circle(mx - 2.2f * ds, my - 2.4f * ds, 4.6f * ds, hex(0xFFB878), 255);
      ellipse(mx - 2.8f * ds, my - 10.5f * ds, 3.6f * ds, 2.0f * ds, LEAF_L, -0.45f, 255);
      ellipse(mx + 2.8f * ds, my - 10.5f * ds, 3.6f * ds, 2.0f * ds, LEAF_H,  0.45f, 255);
      curve(mx - 3.4f * ds, my - 0.6f * ds, 4.4f * ds, -2.2f * ds, 1.8f * ds, INK, 0, 255);
      curve(mx + 3.4f * ds, my - 0.6f * ds, 4.4f * ds, -2.2f * ds, 1.8f * ds, INK, 0, 255);
      curve(mx, my + 3.0f * ds, 4.6f * ds, 1.8f * ds, 1.5f * ds, INK, 0, 255);
    }
  }
}

// ---- A paper boat, 6.4 s: it sails past, and he helps with the wind ----
void boatPose(float t, face::Act& a) {
  float puff = beat(t, 2.4f, 2.72f, 3.18f, 3.68f);
  a.amount = beat(t, 0, .7f, 5.55f, 6.4f);
  a.blush = .8f;
  a.smile = .92f;
  a.gx = 26 * smooth(t / 5.6f) - 13;
  a.shape = t > 4.35f && t < 5.5f ? 1 : -1;
  a.gy = 10;
  a.roll = .11f * sinf(3.2f * t);
  a.bounceY = -12 + 4 * sinf(3.2f * t + .5f);
  a.stretch = 1 + .08f * beat(t, 1.7f, 2.2f, 2.3f, 2.7f) - .09f * puff;
  a.mouthO = 7 * puff;
  a.leafWag = .28f * puff;
  a.jaw = 5 * beat(t, 3.8f, 4.2f, 5, 5.5f);
}
void boat(float t, float away) {
  float h = 74*beat(t,0,1.1f,5.1f,6.4f)*(1-away);
  float x = -24+130*smooth(t/2.65f)+178*smooth((t-3)/2.95f);
  float y = 269-h+5*sinf(t*3.2f);
  float roll = .18f*cosf(t*3.2f);
  auto point = [=](float u,float v) -> Pt { return {x+u-v*roll,y+v+u*roll}; };
  auto fold = [&](Pt a,Pt b,Pt c,uint16_t col) { Pt tri[]={a,b,c}; poly(tri,3,col); };
  for (int layer=0;layer<2;layer++) {
    if (layer) {
      Pt l=point(-43,-21), r=point(43,-21), b=point(0,-7);
      Pt bl=point(-24,4), br=point(24,4);
      fold(point(-26,-6),point(0,-42),point(26,-6),HONEY);
      fold(l,bl,b,CREAM);
      fold(r,br,b,hex(0xFFB590));
      fold(bl,br,b,hex(0xFF865F));
      sparkle(x+1,y-25,5,CREAM,t);
    }
    for (int i=0;i<8;i++) {
      float u=i*36-6, v=264-h+15*layer+5*sinf(t*3.2f+u*.06f+layer);
      circle(u,v+21,31,layer ? hex(0x41508B) : hex(0x659BDC));
      if (layer && i%2) curve(u,v,19,3,3,hex(0xA8DDFE));
    }
  }
  for (int i=0;i<3;i++) {
    float u=(t-2.56f-.17f*i)/.76f;
    if (u>0 && u<1) sparkle(119+49*u,133+19*u,5*sinf(u*3.14f),CREAM,u);
  }
}


// ---- A bubble, 6.4 s: he breathes it out, there is a star in it, and it pops ----
void bubblePose(float t, face::Act& a) {
  float sigh = beat(t, .25f, 1, 2.4f, 3.1f);
  a.amount = beat(t, 0, .7f, 5.55f, 6.4f);
  a.blush = .8f;
  a.smile = .92f;
  a.mouthO = 5 * sigh;
  a.roll = -.12f * sigh;
  a.bounceY = -7 * sigh + 5 * beat(t, 4, 4.25f, 4.3f, 4.8f);
  a.leafWag = .16f * sinf(t * 7) * beat(t, 4, 4.2f, 4.3f, 5.2f);
}
void bubble(float t, float env) {
  float up=smooth((t-2.2f)/2.1f);
  float x=123+64*up+5*sinf(t*3), y=141+41*smooth((t-.55f)/1.6f)-19*up;
  float r=(26+3*sinf(t*5))*smooth((t-.55f)/1.65f)*(1-smooth((t-4)/.22f))*env;
  if (r>2) {
    circle(x,y,r,hex(0x826DDF),93);
    arc(x,y,r-2,r,0,360,hex(0xE2B8FC));
    arc(x,y,.76f*r,.88f*r,284,334,CREAM);
    sparkle(x,y,.59f*r,HONEY,.4f*sinf(t*3));
    sparkle(x,y,.35f*r,CREAM,.4f*sinf(t*3));
  }
  for (int i=0;i<6;i++) {
    float u=smooth((t-4.05f)/(1+.15f*i)), a=i*1.0472f;
    if (u>0 && u<1) sparkle(x+38*u*cosf(a),y+41*u*sinf(a)+34*u*u,
        (8-i*.66f)*sinf(3.14f*u)*env,i%2 ? HONEY : CREAM,a+u);
  }
}


// ---- His quilt, 10 s ----
//  0.3 it comes up, but only halfway    1.7 one eye opens. Brr.    2.6 he takes the edge in his
//  mouth and tugs, once, twice    4.3 up to his cheeks, and he wriggles in    5.6 warm. Good night.
const float TUG1 = 2.95f, TUG2 = 3.65f;
float quiltTop(float t) {
  return 274 - 62 * glide(t, .3f, 1.4f) - 15 * glide(t, TUG1, TUG1 + .16f) + 5 * glide(t, TUG1 + .16f, TUG1 + .5f)
       - 45 * glide(t, TUG2, TUG2 + .2f) + 4 * glide(t, TUG2 + .2f, TUG2 + .5f) + 113 * glide(t, 8.3f, 9.6f);
}
Mood quiltPose(float t, face::Act& a) {
  float bite = beat(t, 2.45f, 2.75f, 4.15f, 4.35f), peek = beat(t, 1.6f, 1.75f, 2.35f, 2.5f);
  float pull = beat(t, TUG1 - .12f, TUG1 + .1f, TUG1 + .2f, TUG1 + .45f) + 1.4f * beat(t, TUG2 - .15f, TUG2 + .12f, TUG2 + .25f, TUG2 + .55f);
  float snug = beat(t, 4.3f, 4.6f, 8.0f, 9.2f), wriggle = beat(t, 4.35f, 4.6f, 5.2f, 5.6f);
  a.amount = beat(t, .1f, .6f, 9.2f, 9.9f);
  a.allowBlink = false;
  a.shape = 5;
  a.smile = .3f + .6f * snug;
  a.blush = .3f + .6f * snug;
  a.gy = 9 + 8 * peek + 13 * bite - 13 * pull;
  a.bounceY = 7 * bite - 5 * pull + 5 * snug;
  a.stretch = 1 - .06f * bite + .07f * pull - .07f * snug + .02f * sinf(t * 1.6f) * snug;
  a.roll = .05f * bite * sinf(t * 23) * (pull > .2f) + .07f * peek + .10f * wriggle * sinf((t - 4.35f) * 13) + .05f * snug;
  a.offsetX = 6 * wriggle * sinf((t - 4.35f) * 13);
  a.leafExtra = -.2f * snug + .5f * pull;
  a.leafWag = .22f * wriggle * sinf((t - 4.45f) * 13);
  a.shiver = beat(t, 1.15f, 1.25f, 1.5f, 1.6f) * .34f;
  if (peek > .1f) a.shapeR = 0, a.hScale = 2.3f, a.wScale = .86f, a.lidR = 0;
  if (bite > .1f) a.shape = pull > .15f ? 4 : 5, a.smile = 0, a.shapeR = -1;
  if (a.shape == 4) a.hScale = 2.7f;
  return M_SLEEPY;
}
void quilt(float fx, float fy, float t, float env) {
  float y = quiltTop(t) + 150 * (1 - env);
  if (y > 262) return;
  float bite = beat(t, 2.6f, 2.8f, 4.1f, 4.35f), sway = 4 * beat(t, 4.35f, 4.6f, 5.2f, 5.6f) * sinf((t - 4.2f) * 13);
  float flap = 5 * (beat(t, TUG2, TUG2 + .1f, TUG2 + .12f, TUG2 + .6f)) * sinf((t - TUG2) * 20);
  float mx = fx, peak = bite * clampf(y + 7 - (fy + 35), 0, 60);  // how far the edge is lifted to his mouth
  // The edge hangs a little in the middle, as cloth does on something round, and goes up to a point where he holds it.
  auto edge = [&](float x) {
    float u = (x - 120) / 120, d = (x - mx) / 50;
    return y + 7 * (1 - u * u) + flap * sinf(x * .06f) - peak * (d > -1 && d < 1 ? (1 - d * d) * (1 - d * d) : 0) + sway * u;
  };
  constexpr int N = 21;
  auto cloth = [&](float down, uint16_t c) {  // everything below the edge, down lower
    Pt p[N + 2];
    for (int i = 0; i < N; i++) { float x = i * 12.f; p[i] = {x, edge(x) + down}; }
    p[N] = {240, 246}; p[N + 1] = {0, 246};
    poly(p, N + 2, c);
  };
  cloth(-3, hex(0x3A1D22));        // its shadow on him
  cloth(0, hex(0xD6C9FF));
  cloth(5, hex(0xA298DE));
  cloth(22, hex(0x453A78));
  cloth(25, hex(0x665699));
  static const int8_t PATCH[7][2] = {{-66, 40}, {-22, 44}, {22, 44}, {66, 40}, {-44, 66}, {0, 68}, {44, 66}};
  for (int i = 0; i < 4; i++) {  // seams
    float x = 54 + i * 44 + sway * .5f;
    line(x, edge(x) + 30, x, 240, 2, hex(0x54478A));
  }
  for (int i = 0; i < 7; i++) {
    float x = 120 + PATCH[i][0] + sway * .5f, yy = edge(x) + PATCH[i][1];
    if (yy > 236) continue;
    sparkle(x, yy, 9, HONEY, i * .31f);
    sparkle(x, yy, 4.5f, CREAM, i * .31f);
  }
  for (int i = 0; i < 9; i++) {  // stitches on the fold
    float x = 24 + i * 24.f, yy = edge(x) + 14, yb = edge(x + 9) + 14;
    line(x, yy, x + 9, yb, 1.8f, hex(0xD6C9FF));
  }
  if (bite > .3f) {  // his lips over the cloth
    float my = edge(mx);
    curve(mx - 7, my + 1, 15, 3, 5, INK);
    curve(mx + 7, my + 1, 15, 3, 5, INK);
    line(mx - 5, my + 9, mx - 8, my + 20, 1.8f, hex(0x7A70B8));  // folds that run to his mouth
    line(mx + 5, my + 9, mx + 9, my + 21, 1.8f, hex(0x7A70B8));
  }
}

// ---- A cookie in the middle of the night, 13 s ----
//  0.3 is the coast clear?    1.6 a cookie rolls in, along the edge of the glass, and rocks to a stop
//  3.6 CHOMP, and he chews with both cheeks    5.3 again    6.9 and all the rest at once
//  7.7 oh. You're here.    8.8 the last bit disappears, slowly    10.2 a gulp, and a very innocent tune
const float CHOMP[3] = {3.6f, 5.25f, 6.85f}, SEEN = 7.75f, SLURP = 8.9f, GULP = 10.15f, COOKIE_R = 29;
float rolled(float t) {  // the angle from the lowest point: it swings in the round edge like in a bowl
  float u = t - 1.5f;
  if (u < 0) return 2;
  return 1.45f * expf(-1.45f * u) * cosf(u * 5.2f);
}
float chewing(float t) {  // 0 to 1: how much he chews
  return beat(t, CHOMP[0] + .2f, CHOMP[0] + .3f, 4.75f, 4.9f) + beat(t, CHOMP[1] + .2f, CHOMP[1] + .3f, 6.35f, 6.5f) + .8f * beat(t, 9.35f, 9.45f, 9.95f, 10.05f);
}
float full(float t) {  // his cheeks
  return beat(t, CHOMP[0] + .02f, CHOMP[0] + .14f, 4.72f, 4.92f) * .8f + beat(t, CHOMP[1] + .02f, CHOMP[1] + .14f, 6.3f, 6.5f) * .85f
       + beat(t, CHOMP[2] + .08f, CHOMP[2] + .2f, GULP - .1f, GULP + .08f) * 1.25f;
}
void cookiePose(float t, face::Act& a) {
  a.amount = beat(t, 0, .4f, 12.3f, 12.9f);
  a.allowBlink = false;
  a.smile = .3f;
  a.blush = .35f;
  float open = 0, down = 0;
  for (float at : CHOMP) open += beat(t, at - .42f, at - .12f, at - .06f, at + .02f), down += beat(t, at - .36f, at - .04f, at + .03f, at + .26f);
  float chew = chewing(t), c = sinf((t - .1f) * 19);
  if (t < 1.55f) {  // is the coast clear?
    a.gx = -20 * beat(t, .2f, .4f, .75f, .9f) + 20 * beat(t, .85f, 1.0f, 3, 3.1f);
    a.gy = 2;
    a.roll = a.gx * .004f;
    a.smile = .1f;
  } else if (t < CHOMP[0] - .4f) {  // his eyes roll with it
    a.gx = clampf(20 * sinf(rolled(t)), -15, 20);
    a.gy = 13 - 11 * fabsf(sinf(rolled(t) * .5f));
    a.roll = a.gx * .006f;
    a.hScale = 1.08f;
    a.glintBoost = 1.3f;
    a.tongue = beat(t, 2.55f, 2.7f, 3.0f, 3.15f);
    a.smile = .8f;
    a.blush = .6f;
  } else if (t < SEEN) {
    a.gy = 5 + 8 * down;
    a.bounceY = 21 * down - 3 * chew * fabsf(c) - 5 * open * (1 - down);
    a.stretch = 1 + .07f * open - .10f * beat(t, CHOMP[2], CHOMP[2] + .06f, CHOMP[2] + .1f, CHOMP[2] + .3f) + .04f * chew * c;
    a.roll = .06f * chew * sinf((t - .1f) * 9.5f);
    a.leafWag = .22f * chew * sinf((t - .1f) * 9.5f + .8f);
    a.leafExtra = .3f * open;
    a.shape = chew > .35f ? 1 : -1;
    a.hScale = 1 + .12f * open;
    if (t > CHOMP[2]) a.hScale = .92f, a.gy = -4;
    for (float at : CHOMP) if (t > at - .06f && t < at + .22f) a.shape = 4;
    a.smile = 0;
    a.blush = .5f + .5f * chew;
  } else if (t < GULP + .15f) {  // caught, with his mouth full
    float j = t - SEEN;
    a.gx = 0;
    a.gy = -9 - 4 * beat(j, 0, .07f, .14f, .4f);
    a.hScale = 1.08f;
    a.wScale = 1.10f;
    a.stretch = 1 + .13f * beat(j, 0, .07f, .13f, .45f) + .03f * chew * c - .11f * beat(t, GULP - .12f, GULP - .02f, GULP, GULP + .15f);
    a.leafExtra = .7f * beat(j, 0, .08f, .5f, 1.4f);
    a.smile = 0;
    a.blush = .3f + .6f * glide(t, SLURP, SLURP + .8f);
    if (t > 8.55f && t < 8.67f) a.shape = 5;
    if (t > GULP - .12f) a.shape = 4;
  } else {  // who, me?
    float j = t - GULP - .15f, away = beat(j, .1f, .35f, 1.35f, 1.6f);
    a.gx = 17 * away;
    a.gy = -11 * away;
    a.bounceY = -7 * beat(j, 0, .12f, .16f, .35f);
    a.roll = .1f * away;
    a.mouthO = 5.5f * beat(j, .3f, .4f, 1.25f, 1.4f);
    a.tongue = beat(j, 1.5f, 1.65f, 1.9f, 2.05f);
    a.smile = .75f;
    a.blush = .9f;
    a.leafWag = .08f * sinf(t * 9);
  }
}
uint16_t skinAt(float x, float y) { return fb[(int)clampf(y, 0, H - 1) * W + (int)clampf(x, 0, W - 1)]; }
void cheek(float x, float y, float s, int side) {
  // Soft Sunlit Plush puffed cheeks: warm blush swell with no hard circular outline or eye overlap.
  uint8_t v = al(s * 1.35f);
  s = .55f + .45f * clampf(s, 0.0f, 1.15f);
  float rx = 18.5f * s, ry = 13.0f * s;
  uint16_t skin = skinAt(x + side * 4, y + 14);
  ellipse(x, y + 2.0f, rx * .92f, ry * .86f, mix(skin, hex(0xA4421C), 52), 0, (uint8_t)(v * 0.45f));
  ellipse(x, y, rx, ry, mix(skin, hex(0xFFA064), 85), 0, (uint8_t)(v * 0.78f));
  ellipse(x + side * 2, y + 1, rx * .74f, ry * .62f, hex(0xFF7B76), 0, (uint8_t)(v * 0.48f));
  ellipse(x - 3 * s, y - 5.5f * s, 7.5f * s, 3.0f * s, hex(0xFFD6AC), -.20f, (uint8_t)(v * 0.42f));
}
// bites: how many are missing. ang turns the whole thing.
void cookie(float x, float y, float ang, int bites, float s = 1) {
  static const float MIDDLE[2][2] = {{-.42f, 17}, {.52f, 16}};  // where, seen from the top, and how big
  static const float RIM[7] = {0, .5f, 1.1f, .3f, -.4f, .8f, .1f};
  Pt p[44], q[44];
  float cs = cosf(ang), sn = sinf(ang), r = COOKIE_R * s;
  for (int i = 0; i < 44; i++) {
    float an = i * .142800f, d = r + RIM[i % 7] * s;
    for (int k = 0; k < bites; k++) {
      float off = an - MIDDLE[k][0];
      if (off > 3.14159f) off -= 6.28319f;
      float n = sinf(off) * r, rb = (MIDDLE[k][1] + 1.1f * cosf(an * 24)) * s;  // toothmarks
      if (fabsf(off) < 1 && fabsf(n) < rb) d = fminf(d, r * cosf(off) - sqrtf(rb * rb - n * n));
    }
    float px = d * sinf(an), py = -d * cosf(an);
    p[i] = {x + px * cs - py * sn, y + px * sn + py * cs};
    q[i] = {p[i].x + .8f, p[i].y + 3};
  }
  poly(q, 44, hex(0x5A2C12));
  poly(p, 44, hex(0xD08E48));
  auto at = [&](float u, float v) -> Pt { return {x + (u * cs - v * sn) * s, y + (u * sn + v * cs) * s}; };
  Pt shine = at(-6, 7);
  ellipse(shine.x, shine.y, 21 * s, 17 * s, hex(0xDFA25C), ang);
  static const int8_t CHIP[7][3] = {{-17, 10, 5}, {2, 3, 5}, {17, 12, 5}, {-2, 22, 4}, {-26, -4, 3}, {25, -3, 4}, {0, -21, 5}};
  for (int i = 0; i < 7 - (bites > 0); i++) {
    auto& c = CHIP[i];
    Pt m = at(c[0], c[1]);
    circle(m.x, m.y, c[2] * s, hex(0x4A2413));
    circle(m.x - 1.3f, m.y - 1.5f, c[2] * .34f * s, hex(0x9A6238));
  }
}
void cookieDraw(float t, float fx, float fy, float env) {
  float mx = fx, my = fy + 33, open = 0, close = 0;
  int bites = (t >= CHOMP[0]) + (t >= CHOMP[1]);
  for (float at : CHOMP) open += beat(t, at - .42f, at - .12f, at - .05f, at + .03f), close += beat(t, at, at + .03f, at + .08f, at + .22f);
  float fill = full(t) * env, chew = chewing(t), c = sinf((t - .1f) * 19), turn = sinf((t - .1f) * 9.5f);
  // First his puffed cheeks, cleanly below his eyes.
  if (fill > .05f)
    for (int i = -1; i <= 1; i += 2) cheek(mx + i * (37 + 4 * fill), my + 14 + 1.5f * chew * c * i, fill * (1 + .18f * chew * turn * i), i);
  // Then his cute toothless open mouth + pink tongue.
  if (open > .05f && env > .5f) {
    float w = 22 * open + 6, h = 19 * open + 2;
    ellipse(mx, my + h * .5f, w + 2, h + 2, INK);
    ellipse(mx, my + h * .55f, w - 1.5f, h - 1.5f, hex(0x7A1F2C));
    ellipse(mx, my + h * 1.08f, w * .66f, h * .48f, hex(0xFF7D96));
  }
  // The cookie lies in the round edge of the glass, staying clear of his eyes.
  float a = rolled(t), kick = 0, up = 0, gone = glide(t, CHOMP[2] - .16f, CHOMP[2] + .02f);
  for (int i = 0; i < 2; i++) {
    float j = t - CHOMP[i];
    up += beat(j, -.34f, -.05f, .02f, .2f);
    if (j > 0) kick += .16f * (i ? -1 : 1) * expf(-4 * j) * cosf(j * 15);
  }
  if (t > 1.5f && gone < 1) {
    float room = 117 - COOKIE_R - 11 * up + 80 * (1 - glide(t, 1.5f, 1.85f)) + 130 * (1 - env), x = 120 + room * sinf(a + kick), y = 120 + room * cosf(a + kick);
    cookie(lerpf(x, mx, gone), lerpf(y, my + 16, gone), -(a * 2.45f) - kick * 2.4f, bites, 1 - .45f * gone);
  }
  float shut = fmaxf(chew, close);
  bool holds = t > CHOMP[2] && t < SLURP + .62f && env > .5f;
  if (holds) {  // a crisp cookie corner pokes sideways out of his pursed lips, then slides in
    float in = glide(t, SLURP, SLURP + .55f);
    float cx = mx + 7.5f * (1 - in), cy = my + 6.5f - 6.5f * in, sz = 1.0f - .72f * in;
    Pt tri[4] = {{cx - 10 * sz, cy - 3 * sz}, {cx + 12 * sz, cy - 1 * sz}, {cx + 8 * sz, cy + 10 * sz}, {cx - 6 * sz, cy + 8 * sz}};
    Pt sh[4];
    for (int i = 0; i < 4; i++) sh[i] = {tri[i].x + .8f, tri[i].y + 2.0f};
    poly(sh, 4, hex(0x5A2C12));
    poly(tri, 4, hex(0xD08E48));
    circle(cx + 3 * sz, cy + 3 * sz, 2.5f * sz, hex(0x4A2413));
    curve(mx, my + 1, 22, -3, 4.8f, INK);
  } else if ((shut > .05f || (fill > .2f && open < .05f)) && env > .5f) {
    float m = chew * c;
    curve(mx + 3 * chew * turn, my + 2 + 1.5f * m, 16 - 3 * fabsf(m), 2.5f + 4 * m, 5, INK);
  }
  for (float at : CHOMP) {  // crumbs
    float d = t - at;
    if (d < 0 || d > .85f || env < .5f) continue;
    for (int i = 0; i < 9; i++) {
      float vx = (i - 4) * 27 + 6 * sinf(i * 5.f), vy = -58 - 23 * (i % 3);
      float x = mx + (i - 4) * 5 + vx * d, y = my + 14 + vy * d + 260 * d * d;
      circle(x, y, 3.4f - (i % 3) * .8f, i & 1 ? hex(0xE0A560) : hex(0xA8662E), al((.85f - d) * 5));
    }
  }
  if (t > CHOMP[1] && t < GULP + 2.0f && env > .5f) {  // the proof, until he licks it off
    circle(mx + 19, my - 3, 2.7f, hex(0xE8B06C));
    circle(mx + 23, my + 3, 1.9f, hex(0xC07B3A));
  }
  float j = t - GULP - .5f;
  if (j > 0 && j < 1.5f)  // la la la
    for (int i = 0; i < 2; i++) {
      float d = (j - i * .38f) / 1.0f;
      if (d <= 0 || d >= 1) continue;
      float x = 158 + 30 * d + 4 * sinf(d * 9 + i), y = 190 - 24 * d;
      uint8_t v = al(beat(d, 0, .15f, .7f, 1) * env);
      ellipse(x, y, 4.6f, 3.5f, CREAM, -.4f, v);
      line(x + 3.8f, y - 1, x + 3.8f, y - 15, 1.8f, CREAM, v);
      line(x + 3.8f, y - 15, x + 9, y - 11, 2.4f, CREAM, v);
    }
}
}  // namespace

namespace nights {
void drawClose(const Show& s, float t, uint32_t now, float env, bool work, void (*onFace)()) {
  env = smooth(env);
  face::Act a;
  Mood mood = s.asleep ? M_SLEEPY : M_NEUTRAL;
  float cy = 108, k = 1;
  auto place = [&](const extras::ScenePose& p) { cy = lerpf(108, p.y, env); k = lerpf(1, p.scale, env); mood = p.mood; };
  bool act = true;
  // The three with a pose of their own set his face themselves.
  switch (s.night) {
    case NIGHT_STARGAZE: place(poseStargaze(t, now, env)); act = false; break;
    case NIGHT_STAYUP: place(poseStayUp(t, env)); act = false; break;
    case NIGHT_DREAM: place(poseDream(t, env)); act = false; break;
    case NIGHT_BOAT: boatPose(t, a); break;
    case NIGHT_BUBBLE: bubblePose(t, a); break;
    case NIGHT_TUCKIN: mood = quiltPose(t, a); break;
    default: cookiePose(t, a); break;
  }
  if (act) a.amount *= env, face::act(a);
  face::setMood(work ? M_NEUTRAL : mood, now);
  face::draw(now, cy, k);
  if (onFace) onFace();
  if (env < .02f) return;
  float fx, fy, roll;
  face::anchor(fx, fy, roll);
  switch (s.night) {
    case NIGHT_STARGAZE: drawStargaze(t, env); break;
    case NIGHT_STAYUP: drawStayUp(fx, fy, t, env); break;
    case NIGHT_DREAM: drawDream(t, env); break;
    case NIGHT_BOAT: boat(t, 1 - env); break;
    case NIGHT_BUBBLE: bubble(t, env); break;
    case NIGHT_TUCKIN: quilt(fx, fy, t, env); break;
    default: cookieDraw(t, fx, fy, env); break;
  }
}
}  // namespace nights
