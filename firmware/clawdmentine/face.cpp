#include "face.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "gfx.h"
#include "fast_sin.h"
using namespace gfx;

namespace {
enum Shape : uint8_t { EYE, HAPPY, CROSS, HEART, SQUISH, CLOSED };

struct Pose {
  Shape left, right;
  float w, h, gap;       // eye size, and distance from the centre line
  float lidL, lidR;      // upper lid 0..1 (independent per eye)
  float tiltL, tiltR;    // upper lid slope (kept 0 on thinking/working — never cross!)
  float botL, botR;      // soft curved lower-eyelid lift 0..0.36
  float x, y;            // base gaze offset
  float roll;            // base head tilt in radians
  float blush;           // rosy cheek intensity 0..1
  float smile;           // >0 cute smile arc, <0 tiny worried/wavy mouth, 0 none
  uint32_t bg;           // 0 = owner colour, 1 = dusk owner colour
};

struct SpherePal {
  uint16_t hi, mid, shd, bounce, dimple;
  uint8_t glossA;  // upper-left glossy peel highlight alpha
  bool onGreen;    // deeper forest-green leaves on green background
};

const Pose POSES[M_COUNT] = {
  /* neutral   */ {EYE,    EYE,    38, 72, 45, .00f, .00f,  .00f,  .00f, .00f, .00f,  0,   3,  .00f, .22f,  .28f, 0},
  /* thinking  */ {EYE,    EYE,    38, 66, 45, .00f, .00f,  .00f,  .00f, .00f, .00f,  0,  -4,  .00f, .18f,  .20f, 0},
  /* focused   */ {EYE,    EYE,    40, 62, 46, .00f, .00f,  .00f,  .00f, .00f, .00f,  0,   4,  .00f, .35f,  .52f, 0},
  /* alert     */ {EYE,    EYE,    43, 73, 50, .00f, .00f,  .00f,  .00f, .00f, .00f,  0,  14,  .00f, .52f,  .42f, 0xFFC82E},
  /* happy     */ {HAPPY,  HAPPY,  52, 41, 47, .00f, .00f,  .00f,  .00f, .00f, .00f,  0,   0,  .04f, .96f,  .96f, 0x69D459},
  /* dizzy     */ {CROSS,  CROSS,  41, 41, 45, .00f, .00f,  .00f,  .00f, .00f, .00f, -4,   2, -.15f, .00f, -.85f, 0xE8523A},
  /* sleepy    */ {CLOSED, CLOSED, 45, 18, 45, .00f, .00f,  .00f,  .00f, .00f, .00f,  0,  12,  .11f, .30f,  .00f, 1},
  /* love      */ {HEART,  HEART,  56, 52, 47, .00f, .00f,  .00f,  .00f, .00f, .00f,  0,   0,  .05f, .96f,  .78f, 0xF48AA6},
  /* wink      */ {EYE,    HAPPY,  40, 68, 45, .00f, .00f,  .00f,  .00f, .12f, .00f, -2,   2,  .13f, .78f,  .72f, 0},
  /* angry     */ {EYE,    EYE,    42, 62, 43, .30f, .30f,  .42f,  .42f, .14f, .14f,  0,   6, -.04f, .00f, -.52f, 0xE5533D},
  /* surprised */ {EYE,    EYE,    50, 82, 50, .00f, .00f,  .00f,  .00f, .00f, .00f,  0,  -2,  .00f, .38f,  .00f, 0},
  /* squish    */ {SQUISH, SQUISH, 44, 46, 46, .00f, .00f,  .00f,  .00f, .00f, .00f,  0,   4,  .00f, .76f,  .70f, 0},
  /* sad       */ {EYE,    EYE,    38, 60, 44, .24f, .24f, -.40f, -.40f, .06f, .06f,  0,  12, -.10f, .00f, -.58f, 0x7A9ECA},
  /* smug      */ {EYE,    EYE,    41, 62, 45, .42f, .24f,  .08f, -.06f, .16f, .08f, 10,   4,  .12f, .32f,  .56f, 0},
  /* drowsy    */ {EYE,    EYE,    41, 60, 45, .45f, .45f, -.10f, -.10f, .05f, .05f,  0,   8,  .05f, .30f,  .30f, 0},
};
const char* const NAMES[M_COUNT] = {
  "neutral", "thinking", "focused", "alert", "happy", "dizzy", "sleepy",
  "love", "wink", "angry", "surprised", "squish", "sad", "smug", "drowsy"
};

struct Spring {
  float v, vel = 0;
  explicit Spring(float s) : v(s) {}
  void to(float target, float dt, float k = 190, float d = 16) {
    vel += ((target - v) * k - vel * d) * dt;
    v += vel * dt;
  }
};

// Independent eye & face springs for organic follow-through, anticipation, and overshoot.
Spring wL(38), wR(38), hL(72), hR(72), gapS(45);
Spring lidL(0), lidR(0), tiltL(0), tiltR(0), botL(0), botR(0);
Spring gxL(0), gyL(3), gxR(0), gyR(3);
Spring rollS(0), stretchS(1), bounceY(0), blushS(0.22f), smileS(0.28f), smirkS(0);

Mood cur = M_NEUTRAL;
Shape shapeL = EYE, shapeR = EYE;
uint32_t moodAt = 0, lastDraw = 0;
SpherePal palCur = {hex(0xFFB878), hex(0xE97848), hex(0xAA4020), hex(0xF8A86E), hex(0x8C3216), 72, false};
SpherePal palFrom = palCur;

// Idle life state (non-looping organic PRNG, varied blinks, double-takes, rich surprises).
uint32_t rngState = 0xC1A0D5E1u;
uint32_t nextBlink = 1600, blinkAt = 0;
uint8_t blinkKind = 0;   // 0 normal, 1 double, 2 dreamy slow, 3 asymmetric
uint8_t blinkStage = 0;  // 0 none, 1 anticipation, 2 closing, 3 opening, 4 gap-before-2nd
bool blinking = false;

uint32_t nextLook = 1100;
float lookX = 0, lookY = 0, lookRoll = 0;
uint8_t lookStep = 0;
float doubleTakeX = 0, doubleTakeY = 0;

// 8 distinct idle surprises with a shuffle-bag so long desk sessions stay fresh.
enum Quirk : uint8_t {
  Q_NONE, Q_FIREFLY, Q_WINK, Q_TILT, Q_YAWN, Q_HOP, Q_SQUISH, Q_PEEK, Q_SIGH, Q_COUNT
};
Quirk quirk = Q_NONE, lastQuirk = Q_NONE;
uint8_t quirkBagMask = 0;
uint16_t quirksShown = 0;
uint32_t quirkAt = 0, quirkDur = 0, nextQuirk = 2650;
int8_t quirkDir = 1;

// Active hand prop. The previous prop smoothly tucks away before the next pops in.
Activity job = ACT_OTHER;
int8_t shownJob = -1;
uint32_t jobAt = 0, propAt = 0;
Spring propS(0), jawS(0);
Spring centerS(108), zoomS(1);
float moonAmt = 0;
const uint16_t MOONLIT = hex(0xFFEBD8);

// Trauma-based smooth shake (game-feel: trauma^2 * summed incommensurate sines).
float trauma = 0;
float shakePhase = 0;

// Live anchor reported to screens.cpp for secondary props.
float liveX = 120, liveY = 108, liveRoll = 0;

float nightAmt = 0, aimX = 0, aimY = 0, aimAmt = 0, danceAmt = 0;
face::Act liveAct;
bool hasAct = false;
face::Body frameBody;
bool hasBody = false;
float duskAmt = 0, leafBend = 0, tipX = 120, tipY = 30;

uint32_t rngNext() {
  uint32_t x = rngState;
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  return rngState = x ? x : 0xA511E9B3u;
}
float rnd(float a, float b) { return a + (b - a) * (rngNext() & 0xFFFF) / 65535.0f; }
float clampf(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }
float phase(uint32_t now, uint32_t period) { return (now % period) * 6.28319f / period; }
float ease(float x) { x = clampf(x, 0, 1); return x * x * (3 - 2 * x); }
float beat(float t, float start, float peak, float end) {
  return ease((t - start) / (peak - start)) * ease((end - t) / (end - peak));
}
float easeOutCubic(float u) { float r = 1.0f - clampf(u, 0, 1); return 1.0f - r * r * r; }

// Derive a luscious 3D Sunlit Plush sphere palette for each mood.
SpherePal blendPal(const SpherePal& a, const SpherePal& b, float u);

SpherePal moodPalette(Mood m) {
  if (m == M_DROWSY)    return blendPal(moodPalette(M_NEUTRAL), moodPalette(M_SLEEPY), 0.42f);
  if (m == M_ALERT)     return {hex(0xFFF9AE), hex(0xFFC82E), hex(0xD47D0C), hex(0xFFEE88), hex(0xB86808), 55, false};
  if (m == M_HAPPY)     return {hex(0xC8FF9C), hex(0x69D459), hex(0x2F8A36), hex(0xA4EE78), hex(0x1E6324), 62, true};
  if (m == M_DIZZY || m == M_ANGRY)
                        return {hex(0xFF9C7A), hex(0xE8523A), hex(0x9A2218), hex(0xFF8D6B), hex(0x7D1B12), 45, false};
  if (m == M_LOVE)      return {hex(0xFFD2E2), hex(0xF48AA6), hex(0xB24066), hex(0xFFB4CB), hex(0x963254), 68, false};
  if (m == M_SAD)       return {hex(0xB6D4F6), hex(0x7A9ECA), hex(0x3D5A82), hex(0x98B8DF), hex(0x314A6B), 40, false};

  // Default sunlit terracotta clementine (tuned for juicy 3D citrus warmth!)
  if (m == M_SLEEPY)    return {hex(0xB26B4A), hex(0x7A422B), hex(0x3C1D13), hex(0x8F5237), hex(0x2D140C), 24, false};
  return                       {hex(0xFFB878), hex(0xE97848), hex(0xAA4020), hex(0xF8A86E), hex(0x8C3216), 72, false};
}

// Sunlit color blend: lifts opposite hues through warm golden-cream so transitions never go muddy!
uint16_t blendCol(uint16_t from, uint16_t to, float u) {
  if (from == to) return to;
  uint16_t base = mix(from, to, (uint8_t)(u * 255.0f));
  int dr = (int)((from >> 11) & 31) - (int)((to >> 11) & 31);
  int dg = (int)((from >> 5) & 63) - (int)((to >> 5) & 63);
  if ((dr > 5 && dg < -8) || (dr < -5 && dg > 8)) {
    float lift = sinf(u * 3.14159f);
    return mix(base, hex(0xFFE07D), (uint8_t)(lift * 125.0f));
  }
  return base;
}

SpherePal blendPal(const SpherePal& a, const SpherePal& b, float u) {
  return {
    blendCol(a.hi, b.hi, u),
    blendCol(a.mid, b.mid, u),
    blendCol(a.shd, b.shd, u),
    blendCol(a.bounce, b.bounce, u),
    blendCol(a.dimple, b.dimple, u),
    (uint8_t)(a.glossA + (int)((b.glossA - a.glossA) * u)),
    u > 0.5f ? b.onGreen : a.onGreen
  };
}

void startBlink(uint32_t now, uint8_t kind) {
  blinking = true;
  blinkAt = now;
  blinkKind = kind;
  blinkStage = 1;
}

Quirk pickQuirk() {
  if (quirksShown == 0) {
    quirkBagMask = 1u << (Q_FIREFLY - 1);
    return Q_FIREFLY;
  }
  if (quirksShown == 1) {
    Quirk q = (rngNext() & 1) ? Q_WINK : Q_HOP;
    quirkBagMask |= 1u << (q - 1);
    return q;
  }
  constexpr uint8_t ALL = (1u << (Q_COUNT - 1)) - 1;
  if (quirkBagMask == ALL) quirkBagMask = 0;
  uint8_t avail[Q_COUNT];
  int n = 0;
  for (uint8_t q = 1; q < Q_COUNT; q++) {
    if (!(quirkBagMask & (1u << (q - 1))) && q != lastQuirk) avail[n++] = q;
  }
  if (!n) {
    quirkBagMask = 0;
    for (uint8_t q = 1; q < Q_COUNT; q++) if (q != lastQuirk) avail[n++] = q;
  }
  Quirk picked = (Quirk)avail[rngNext() % n];
  quirkBagMask |= 1u << (picked - 1);
  return picked;
}

void drawWavyMouth(float cx, float cy, float w, float amp, float thick, uint16_t c, float rot, float ph, uint8_t alpha) {
  if (!alpha) return;
  constexpr int N = 15;
  Pt top[N], bot[N];
  float hw = w * 0.5f;
  float cs = cosf(rot), sn = sinf(rot);
  auto xf = [&](float lx, float ly) -> Pt { return {cx + lx * cs - ly * sn, cy + lx * sn + ly * cs}; };
  float r = thick * 0.5f;
  for (int i = 0; i < N; i++) {
    float u = -1.0f + 2.0f * i / (N - 1);
    float lx = u * hw;
    float ang = u * 3.14159f + ph;
    float ly = amp * sinf(ang);
    float tx = hw, ty = amp * 3.14159f * cosf(ang);
    float tl = sqrtf(tx * tx + ty * ty);
    float nx = -ty / tl, ny = tx / tl;
    top[i] = xf(lx - nx * r, ly - ny * r);
    bot[i] = xf(lx + nx * r, ly + ny * r);
  }
  Pt p[N * 2 + 2];
  int k = 0;
  for (int i = 0; i < N; i++) p[k++] = top[i];
  for (int i = N - 1; i >= 0; i--) p[k++] = bot[i];
  poly(p, k, c, alpha);
  circle((top[0].x + bot[0].x) * 0.5f, (top[0].y + bot[0].y) * 0.5f, r, c, alpha);
  circle((top[N - 1].x + bot[N - 1].x) * 0.5f, (top[N - 1].y + bot[N - 1].y) * 0.5f, r, c, alpha);
}

// Soft airbrushed multi-ring blush cheek!
void drawSoftBlush(float x, float y, float rx, float ry, uint16_t c, float rot, uint8_t maxA) {
  if (maxA < 8) return;
  ellipse(x, y, rx * 1.38f, ry * 1.40f, c, rot, maxA / 3);
  ellipse(x, y, rx, ry, c, rot, maxA);
}

// Soft matte-plush tangerine mitten paw with a subtle inward thumb and height-aware contact shadow.
void drawPlushPaw(float x, float y, float rx, float ry, float rot, float s, bool rightSide,
                  uint8_t alpha = 255, float contact = 1.0f) {
  if (s < 0.15f || alpha < 8) return;
  uint8_t a = (uint8_t)((uint16_t)(clampf((s - 0.10f) / 0.55f, 0, 1) * 255.0f) * alpha / 255);
  float c = clampf(contact, 0.0f, 1.0f);
  float cs = cosf(rot), sn = sinf(rot);
  float w = rx * 2.0f * s, h = ry * 2.0f * s;
  float r = fminf(rx, ry) * 0.84f * s;
  float thDir = rightSide ? -1.0f : 1.0f;
  float tlx = thDir * rx * 0.78f * s, tly = -ry * 0.22f * s;
  float tx = x + tlx * cs - tly * sn, ty = y + tlx * sn + tly * cs;
  float thRot = rot - thDir * 0.52f;
  float trx = rx * 0.44f * s, try_ = ry * 0.36f * s;

  uint16_t rim = hex(0x9E3818);
  uint16_t shd = rightSide ? hex(0xC6542B) : hex(0xD66235);
  uint16_t lit = rightSide ? hex(0xEE804D) : hex(0xF68E5B);

  float shDy = (2.0f + 5.5f * (1.0f - c)) * s;
  float shSc = 1.0f + 0.08f * (1.0f - c);
  uint8_t shA = (uint8_t)(a * (36 + (int)(54 * c)) / 255);
  roundRect(x + 1.2f * s, y + shDy, w * shSc, h * shSc, r, hex(0x5E1D0C), rot, -999, 0, shA);

  ellipse(tx, ty, trx + 0.8f * s, try_ + 0.8f * s, rim, thRot, (uint8_t)(a * 170 / 255));
  roundRect(x, y, w + 1.8f * s, h + 1.8f * s, r + 0.8f * s, rim, rot, -999, 0, (uint8_t)(a * 175 / 255));
  ellipse(tx, ty, trx, try_, lit, thRot, a);
  roundRect(x, y, w, h, r, shd, rot, -999, 0, a);
  roundRect(x - (rightSide ? -0.6f : 0.8f) * s, y - 1.2f * s, w * 0.84f, h * 0.80f, r * 0.80f, lit, rot, -999, 0, a);
  float hlx = -rx * 0.14f * s, hly = -ry * 0.40f * s;
  ellipse(x + hlx * cs - hly * sn, y + hlx * sn + hly * cs,
          rx * 0.42f * s, ry * 0.20f * s, hex(0xFFCCA0), rot, (uint8_t)(a * 88 / 255));
}

void drawEye(Shape s, float cx, float cy, float ew, float eh, float open,
             float lid, float tilt, float bot, float rot, float px, float py,
             int side, float k, uint32_t age, float glintBoost = 1.0f) {
  const uint16_t ink = hex(0x1E1310);
  const uint16_t cream = hex(0xFFF9F2);
  float hh = eh * open;
  float blinkWide = 1.0f + (1.0f - clampf(open, 0, 1)) * 0.16f;
  float ww = ew * blinkWide;
  if (s != EYE && hh > ew * 1.15f * open) hh = ew * 1.15f * open;
  if (s != EYE && hh < 5 * k) hh = 5 * k;
  float thick = 11.4f * k;

  switch (s) {
    case EYE: {
      // Gentle lower-cheek lift shortens & nudges the rounded eye upward smoothly —
      // zero flat-colour mask patches over the 3D shaded sphere or soft blush!
      float botLift = clampf(bot, 0, 0.36f);
      float cs = rot ? cosf(rot) : 1, sn = rot ? sinf(rot) : 0;
      float ehh = hh * (1.0f - botLift * 0.42f);
      if (ehh < 6.5f * k) ehh = 6.5f * k;
      float shiftY = -hh * botLift * 0.16f;
      float ecx = cx - shiftY * sn, ecy = cy + shiftY * cs;
      float topClip = lid > 0.01f ? -ehh * 0.5f + ehh * lid : -999;
      float topSlope = side * -tilt;
      roundRect(ecx, ecy, ww, ehh, 15.8f * k, ink, rot, topClip, topSlope);

      // Subtle warm chestnut-amber inner lower-iris glow (signature Sunlit Plush depth!).
      if (open > 0.55f && lid < 0.25f && botLift < 0.15f && ehh > 28.0f * k) {
        float iy = ehh * 0.23f;
        ellipse(ecx - iy * sn, ecy + iy * cs, ww * 0.29f, ehh * 0.15f, hex(0x4F2A1C), rot, 170);
      }

      // Glossy specular catchlights with parallax!
      float visTop = lid > 0.01f ? (-ehh * 0.5f + ehh * lid + fabsf(tilt) * ww * 0.22f) : -ehh * 0.5f;
      float visBot = ehh * 0.5f;
      float visH = visBot - visTop;
      if (open > 0.42f && visH > 10.0f * k) {
        float lx = ww * 0.16f + clampf(px * 0.08f, -3.5f, 3.5f) * k;
        float ly = visTop + visH * 0.33f + clampf(py * 0.05f, -2.0f, 2.0f) * k;
        float grx = clampf(ww * 0.17f * glintBoost, 3.0f * k, 8.4f * k);
        float gry = clampf(visH * 0.165f * glintBoost, 2.6f * k, 8.0f * k);
        ellipse(ecx + lx * cs - ly * sn, ecy + lx * sn + ly * cs, grx, gry, cream, rot - 0.22f);
        if (botLift < 0.10f && visH > 26.0f * k && open > 0.65f) {
          float lx2 = -ww * 0.17f + clampf(px * 0.06f, -3.0f, 3.0f) * k;
          float ly2 = visBot - visH * 0.22f + clampf(py * 0.04f, -2.0f, 2.0f) * k;
          circle(ecx + lx2 * cs - ly2 * sn, ecy + lx2 * sn + ly2 * cs, clampf(ww * 0.072f * glintBoost, 1.8f * k, 3.6f * k), cream, 215);
        }
      }
      break;
    }
    case HAPPY: {
      float arch = -clampf(hh * 0.68f, 8 * k, 28 * k);
      curve(cx, cy + 2 * k, ww * 1.04f, arch, thick * 1.06f, ink, rot);
      break;
    }
    case CROSS: {
      float wob = rot + (side < 0 ? 0.28f * sinf(phase(age, 1309)) : -0.30f * sinf(phase(age, 1461) + 0.8f));
      float sc = side < 0 ? (1.08f + 0.07f * sinf(phase(age, 1653))) : (0.91f - 0.07f * sinf(phase(age, 1653)));
      float rx = ww * 0.47f * sc, ry = hh * 0.47f * sc;
      float cs = cosf(wob), sn = sinf(wob);
      auto xf = [&](float x, float y) -> Pt { return {cx + x * cs - y * sn, cy + x * sn + y * cs}; };
      Pt a1 = xf(-rx, -ry), a2 = xf(rx, ry), b1 = xf(-rx, ry), b2 = xf(rx, -ry);
      line(a1.x, a1.y, a2.x, a2.y, thick * 0.94f, ink);
      line(b1.x, b1.y, b2.x, b2.y, thick * 0.94f, ink);
      break;
    }
    case SQUISH: {
      float cs = rot ? cosf(rot) : 1, sn = rot ? sinf(rot) : 0;
      auto xf = [&](float x, float y) -> Pt { return {cx + x * cs - y * sn, cy + x * sn + y * cs}; };
      float in = side * -ww * 0.46f;
      Pt p0 = xf(-in, -hh * 0.46f), p1 = xf(in * 0.85f, 0), p2 = xf(-in, hh * 0.46f);
      line(p0.x, p0.y, p1.x, p1.y, thick * 0.96f, ink);
      line(p2.x, p2.y, p1.x, p1.y, thick * 0.96f, ink);
      break;
    }
    case HEART: {
      Pt p[36];
      float cs = rot ? cosf(rot) : 1, sn = rot ? sinf(rot) : 0;
      for (int i = 0; i < 36; i++) {
        float a = i * 6.28319f / 36, s1 = sinf(a);
        float lx = ww * 0.5f * s1 * s1 * s1;
        float ly = -hh / 32.0f * (13 * cosf(a) - 5 * cosf(2 * a) - 2 * cosf(3 * a) - cosf(4 * a)) - hh * 0.06f;
        p[i] = {cx + lx * cs - ly * sn, cy + lx * sn + ly * cs};
      }
      poly(p, 36, hex(0xC91C47));
      float lx = -ww * 0.16f, ly = -hh * 0.15f;
      ellipse(cx + lx * cs - ly * sn, cy + lx * sn + ly * cs, ww * 0.10f, hh * 0.065f, cream, rot - 0.5f, 210);
      break;
    }
    case CLOSED: {
      float arch = clampf(hh * 0.48f, 5.5f * k, 13.0f * k);
      curve(cx, cy, ww * 0.98f, arch, 8.8f * k, ink, rot);
      if (moonAmt > .1f) curve(cx, cy, ww * 0.98f, arch, 8.8f * k * moonAmt, MOONLIT, rot);
      break;
    }
  }
}

void laugh(float x, float y, float depth, float k, float rot) {
  Pt p[22];
  float span = 12.0f + depth * .27f, cs = cosf(rot), sn = sinf(rot);
  auto at = [&](float lx, float ly) -> Pt { return {x + (lx * cs - ly * sn) * k, y + (lx * sn + ly * cs) * k}; };
  for (int i = 0; i <= 10; i++) {
    float u = (i - 5) * .2f, arch = 1 - u * u;
    p[i] = at(span * u, arch * 4 - 2);
    p[21 - i] = at(span * u, arch * (4 + depth) + 1);
  }
  poly(p, 22, hex(0x261513));
  if (depth > 6.5f) {
    Pt m = at(0, depth * .72f + 1);
    ellipse(m.x, m.y, span * .52f * k, depth * .29f * k, hex(0xFF8392), rot);
  }
}

// Hero Nested Sunlit Plush Crown (dimple + calyx + stem + twin shaded leaves + cast shadow).
// Lives cleanly INSIDE the round bezel (y = 14..42) — never cut off at the top!
// Draws the signature 3D Sunlit Plush dual-leaf crown + calyx at any position/scale/wind/rotation.
float leafSpin = 0;
void drawCrownLeaf(float cx, float cy, float sc, float perk, bool onGreen, float wind = 0, float rot = 0,
                   uint16_t dimpleCol = 0, bool withDimple = false, uint32_t now = 0) {
  if (sc < 0.05f) return;
  if (withDimple) {
    ellipse(cx, cy + 2.0f * sc, 21 * sc, 7.2f * sc, dimpleCol, rot, 118);
    ellipse(cx, cy + 1.0f * sc, 12.5f * sc, 4.2f * sc, dimpleCol, rot, 145);
  }
  const uint16_t dG = onGreen ? hex(0x246024) : hex(0x43852F);
  const uint16_t lG = onGreen ? hex(0x3D9436) : hex(0x6EC249);
  const uint16_t hG = onGreen ? hex(0xC6FF84) : hex(0xB4F478);
  const uint16_t vG = onGreen ? hex(0x184718) : hex(0x356424);

  const float spinC = leafSpin ? cosf(leafSpin) : 1, spinS = leafSpin ? .32f * sinf(leafSpin) : 0;
  float w = clampf(wind, 0, 1);
  float flut = w > 0.01f ? w * (0.14f * sinf(phase(now, 190)) + 0.07f * sinf(phase(now, 113))) : 0;

  auto drawLeafShape = [&](float ox, float oy, float len, float wid, float ang) {
    float c = cosf(ang), s = sinf(ang);
    auto pt = [&](float lx, float ly) -> Pt {
      float x = ox + lx * c - ly * s - cx, y = oy + lx * s + ly * c;
      return {cx + x * spinC, y + x * spinS};
    };
    Pt full[16], topH[10], sh[16];
    for (int i = 0; i < 16; i++) {
      float u = i < 8 ? i / 7.0f : (15 - i) / 7.0f;
      float lx = u * len;
      float ly = (i < 8 ? -1 : 1) * wid * sinf(u * 3.14159f) * (1.28f - 0.50f * u);
      full[i] = pt(lx, ly);
      sh[i] = {full[i].x + 2.0f * sc, full[i].y + 5.2f * sc};
    }
    poly(sh, 16, hex(0x1E1310), onGreen ? 65 : 46);
    poly(full, 16, dG);
    for (int i = 0; i < 8; i++) topH[i] = full[i];
    topH[8] = pt(len * 0.56f, 0);
    topH[9] = pt(0, 0);
    poly(topH, 10, lG);
    Pt gl0 = pt(len * 0.18f, -wid * 0.42f), gl1 = pt(len * 0.58f, -wid * 0.48f);
    line(gl0.x, gl0.y, gl1.x, gl1.y, 2.2f * sc, hG, 195);
    Pt v0 = pt(len * 0.08f, 0), v1 = pt(len * 0.78f, 0);
    line(v0.x, v0.y, v1.x, v1.y, 1.8f * sc, vG, 215);
  };

  float rcs = cosf(rot), rsn = sinf(rot);
  auto rpt = [&](float lx, float ly) -> Pt {
    return {cx + (lx * rcs - ly * rsn) * sc, cy + (lx * rsn + ly * rcs) * sc};
  };

  // When wind > 0, BOTH leaves whip flat to the right and flutter briskly!
  float angL = rot + (-2.66f + perk * 0.34f) * (1.0f - w) + (0.28f + flut * 1.25f) * w;
  float angR = rot + (-0.22f - perk * 0.36f) * (1.0f - w) + (0.12f + flut) * w + leafBend;
  Pt pL = rpt(-2.0f + 4.0f * w, -4.0f + 1.5f * w);
  Pt pR = rpt( 1.0f + 4.0f * w, -5.0f + 2.0f * w);
  drawLeafShape(pL.x, pL.y, 27 * sc * (1.0f + 0.12f * w), 8.4f * sc * (1.0f - 0.18f * w), angL);
  drawLeafShape(pR.x, pR.y, 48 * sc * (1.0f + 0.10f * w), 13.5f * sc * (1.0f - 0.22f * w), angR);
  tipX = pR.x + 40 * sc * cosf(angR);
  tipY = pR.y + 40 * sc * sinf(angR);

  for (int i = 0; i < 4; i++) {
    float a = rot - 0.35f + i * 1.15f;
    line(cx, cy, cx + 9.0f * sc * cosf(a), cy + 4.2f * sc * sinf(a), 3.4f * sc, dG);
  }
  Pt s1 = rpt(-3.0f + 11.0f * w, -11.5f + 5.0f * w);
  Pt s2 = rpt(-6.8f + 19.0f * w, -16.5f + 9.5f * w);
  line(cx, cy, s1.x, s1.y, 5.0f * sc, onGreen ? hex(0x2B5E22) : hex(0x4C7C30));
  line(s1.x, s1.y, s2.x, s2.y, 4.2f * sc, onGreen ? hex(0x3B7A2C) : hex(0x5E933B));
  circle(s2.x, s2.y, 2.4f * sc, hG);
}

void leaf(uint32_t now, const SpherePal& pal, float extraLift = 0, float wag = 0, float wind = 0,
          float yOff = 0, float headDy = 0, float xOff = 0) {
  static Spring lift(0), cyS(33.5f), cxS(120.0f);
  static uint32_t last = 0;
  float want = cur == M_SAD || cur == M_SLEEPY || cur == M_DIZZY ? -.42f
             : cur == M_HAPPY || cur == M_ALERT || cur == M_SURPRISED || cur == M_LOVE ? .46f
             : cur == M_FOCUSED ? .16f : 0;
  float baseY = (cur == M_ALERT ? 28.0f : (cur == M_FOCUSED && job != ACT_SEARCH) ? 31.0f : 33.5f);
  // Follow the face closely when he hops/climbs full-size over the bottom rim (not small timeAndWeather glide).
  float follow = (centerS.v > 118.0f && zoomS.v > 0.74f && aimAmt < 0.02f) ? (centerS.v - 108.0f + headDy) : 0.0f;
  float wantY = baseY + follow + yOff;
  float dt = (now - last) / 1000.0f;
  last = now;
  if (dt > .05f || dt < 0) dt = .05f;

  float shiver = cur == M_DIZZY ? .07f * sinf(phase(now, 310)) : 0;
  float breathe = cur == M_SLEEPY ? .075f * sinf(phase(now, 4200)) : .05f * sinf(phase(now, 2600));
  lift.to(want + extraLift + .50f * (stretchS.v - 1) - bounceY.vel * .0008f, dt, 130, 8.8f);
  if (hasBody) {
    const face::Body& b = frameBody;
    float s = b.r / 122, up = 86.5f * s * b.squash;
    cyS.v = 33.5f; cxS.v = 120; cyS.vel = cxS.vel = 0;
    leafBend = b.leafBend;
    drawCrownLeaf(b.x + up * sinf(b.turn), b.y - up * cosf(b.turn), .96f * s, clampf(lift.v + wag + breathe, -.7f, .85f),
                  pal.onGreen, wind, b.turn, pal.dimple, true, now);
    leafBend = 0;
    return;
  }
  cyS.to(wantY, dt, follow > 10.0f ? 340.0f : 220.0f, 24.0f);
  cxS.to(120.0f + xOff, dt, 220.0f, 24.0f);

  float cx = cxS.v;
  float cy = cyS.v;
  if (cy > 258.0f) return;  // hopped completely out below the rim
  float sc = cur == M_ALERT ? 0.86f : 0.96f;
  float perk = clampf(lift.v + wag + shiver + breathe - gxL.v * 0.004f - rollS.v * 0.25f, -0.7f, 0.85f);
  drawCrownLeaf(cx, cy, sc, perk, pal.onGreen, wind, 0, pal.dimple, fabsf(yOff) < 8.0f && follow < 8.0f && fabsf(xOff) < 4.0f, now);
}

// Magnifying glass slides smoothly in from the lower outer edge (never pops out of an eye!)
// and sweeps between the eyes with an inquisitive pause on each eye.
Pt lens(uint32_t a, float eLx, float eRx, float eLy, float eRy, float s) {
  float g = clampf(cosf(phase(a, 3600)) * 1.55f, -1, 1), m = .5f + .5f * g;
  float tx = eLx + (eRx - eLx) * m;
  float ty = eLy + (eRy - eLy) * m + 4 * (1 - g * g) - 3;
  float u = 1.0f - clampf(s, 0, 1);
  float side = tx < 120.0f ? -1.0f : 1.0f;
  // Curved entry/exit off the lower outer bezel so it enters like a prop held up to his eye.
  return {tx + side * 86.0f * u, ty + 114.0f * u * (0.45f + 0.55f * u) + 8.0f * (1.0f - s)};
}

// GIANT Sunlit Plush hero props with physical weight, arc transitions, and grounded paws!
void drawProp(Activity j, uint32_t a, float s, float eLx, float eRx, float eLy, float eRy) {
  const uint16_t ink = hex(0x1E1310), paper = hex(0xFFF9F2), amber = hex(0xFFC83D),
                 soft = hex(0xD8C2B4), gold = hex(0xFFE066), shdCol = hex(0x68200D);
  const float slide = s;
  const float uSlide = 1.0f - clampf(slide, 0.0f, 1.0f);
  const float fade = clampf((slide - 0.02f) / 0.14f, 0, 1);
  const uint8_t pa = (uint8_t)(255.0f * fade);
  if (pa < 8) return;
  // Physical lift/settle arc with subtle handedness tilt so props feel lifted & placed, not UI panels!
  const float hand = j == ACT_READ ? -1.0f : j == ACT_EDIT ? 1.0f : j == ACT_RUN ? -0.55f : 0.85f;
  const float drop = 118.0f * uSlide * uSlide + 12.0f * (1.0f - slide);
  const float sway = hand * 16.0f * uSlide * uSlide;
  const float tilt = hand * (0.17f * uSlide * uSlide - 0.035f * (slide - 1.0f));
  const float X = 120.0f + sway, Y = 157.0f + drop;
  s = 0.92f + 0.08f * clampf(slide, 0.0f, 1.12f);
  const float ct = cosf(tilt), st = sinf(tilt);
  auto at = [&](float x, float y) -> Pt {
    float sx = x * s, sy = y * s;
    return {X + sx * ct - sy * st, Y + sx * st + sy * ct};
  };
  auto quad = [&](Pt q0, Pt q1, Pt q2, Pt q3, uint16_t c, uint8_t al = 255) {
    Pt q[4] = {q0, q1, q2, q3};
    poly(q, 4, c, (uint8_t)((uint16_t)al * pa / 255));
  };
  auto stroke = [&](float x0, float y0, float x1, float y1, float w, uint16_t c, uint8_t al = 255) {
    Pt p = at(x0, y0), q = at(x1, y1);
    line(p.x, p.y, q.x, q.y, w * s, c, (uint8_t)((uint16_t)al * pa / 255));
  };

  if (j == ACT_READ) {
    // OPEN HARDCOVER BOOK SEEN FROM THE OUTSIDE (facing Clawdmentine so he actually reads the pages!)
    // Muted deep teal covers, visible cylindrical spine with gold bands, cream page tops, embossed gold
    // clementine on front cover, curved turning page arc, and adorable curious eyes-only book lift!
    uint32_t cyc = a % 9600;
    float liftBook = beat(cyc, 4200, 4820, 6500);
    float turn1 = (cyc >= 2350 && cyc < 3120) ? (cyc - 2350) / 770.0f : -1.0f;
    float turn2 = (cyc >= 7450 && cyc < 8220) ? (cyc - 7450) / 770.0f : -1.0f;
    float turn = turn1 >= 0.0f ? turn1 : turn2;
    // Book rises cleanly right under his wide eyes (covering his mouth cleanly during the curious peek!)
    float by = -16.5f * liftBook;

    // 1) Soft cast shadow behind & below the open hardcover
    quad(at(-69, -20 + by), at(69, -20 + by), at(68, 36 + by), at(-68, 36 + by), shdCol, 76);

    // 2) Thick curved cream page-edges peeking above BOTH open covers (higher center arch hides mouth on lift!)
    Pt pgL[6] = {at(-3, -26 + by), at(-24, -34 + by), at(-50, -35 + by), at(-66, -30 + by), at(-66, -21 + by), at(-3, -18 + by)};
    Pt pgR[6] = {at( 3, -26 + by), at( 24, -34 + by), at( 50, -35 + by), at( 66, -30 + by), at( 66, -21 + by), at( 3, -18 + by)};
    poly(pgL, 6, paper, pa);
    poly(pgR, 6, hex(0xF5E7D6), pa);
    stroke(-62, -29 + by, -10, -27.5f + by, 1.5f, hex(0xDCC6B2), 185);
    stroke( 10, -27.5f + by,  62, -29 + by, 1.5f, hex(0xCEB6A0), 185);

    // 3) Gracefully curved cream paper arc rising cleanly ABOVE the covers (soft rounded sheet!)
    if (turn >= 0.0f) {
      float f = ease(turn);
      float w = -cosf(f * 3.14159f);  // sweeps -1 (his right) -> +1 (his left)
      float up = 19.5f * sinf(f * 3.14159f);
      uint16_t shCol = w < 0 ? hex(0xFFFDF8) : hex(0xEED9C4);
      Pt sh[8] = {
        at(0, -26 + by),
        at(w * 14, -33 - up * 0.58f + by),
        at(w * 32, -35 - up * 0.96f + by),
        at(w * 48, -33 - up * 0.92f + by),
        at(w * 56, -28 - up * 0.62f + by),
        at(w * 50, -23 - up * 0.30f + by),
        at(w * 24, -22 - up * 0.16f + by),
        at(0, -20 + by)
      };
      poly(sh, 8, shCol, pa);
      stroke(w * 14, -33 - up * 0.58f + by, w * 48, -33 - up * 0.92f + by, 1.5f, hex(0xD6BFA8), 175);
    }

    // 4) Notched golden silk ribbon bookmark peeking neatly from the bottom of the spine
    Pt bmSh[5] = {at(5, 32 + by), at(14, 32 + by), at(15, 44 + by), at(10, 40 + by), at(5, 44 + by)};
    Pt bm[5]   = {at(4, 31 + by), at(13, 31 + by), at(14, 43 + by), at(9, 39 + by),  at(4, 43 + by)};
    poly(bmSh, 5, shdCol, (uint8_t)(85 * fade));
    poly(bm, 5, hex(0xF0BE4E), pa);

    // 5) Muted deep-teal open hardcover boards (gently V-angled with softly rounded outer corners!)
    Pt covL[6] = {at(-5, -24 + by), at(-65, -27 + by), at(-70, -22 + by), at(-70, 23 + by), at(-65, 28 + by), at(-5, 33 + by)};
    Pt covR[6] = {at( 5, -24 + by), at( 65, -27 + by), at( 70, -22 + by), at( 70, 23 + by), at( 65, 28 + by), at( 5, 33 + by)};
    poly(covL, 6, hex(0x265C60), pa);
    poly(covR, 6, hex(0x2F6D72), pa);
    stroke(-64, -25.5f + by, -9, -23.0f + by, 1.8f, hex(0x4E8E93), 170);
    stroke(  9, -23.0f + by, 64, -25.5f + by, 1.8f, hex(0x55989D), 175);

    // 6) Visible cylindrical central spine + embossed antique-gold spine bands!
    quad(at(-7, -25 + by), at(7, -25 + by), at(7, 34 + by), at(-7, 34 + by), hex(0x1B4649));
    stroke(-2.5f, -23 + by, -2.5f, 32 + by, 3.0f, hex(0x39797E), 135);
    stroke(-6.5f, -13 + by, 6.5f, -13 + by, 2.3f, hex(0xE4B54E), 230);
    stroke(-6.5f,  19 + by, 6.5f,  19 + by, 2.3f, hex(0xE4B54E), 230);

    // 7) Tiny embossed antique-gold clementine emblem on the right (front) cover!
    Pt emSh = at(39.0f, 3.2f + by), em = at(38.0f, 2.0f + by), emHi = at(36.4f, 0.4f + by);
    ellipse(emSh.x, emSh.y, 8.6f * s, 7.2f * s, hex(0x173B3E), tilt, (uint8_t)(185 * fade));
    ellipse(em.x,   em.y,   8.4f * s, 7.0f * s, hex(0xE5B44A), tilt, pa);
    ellipse(emHi.x, emHi.y, 3.6f * s, 2.4f * s, hex(0xFFE68A), tilt - 0.2f, (uint8_t)(185 * fade));
    stroke(38.0f, -4.6f + by, 36.6f, -8.8f + by, 1.8f, hex(0xD9A63D), 240);
    Pt gl[5] = {at(38.4f, -5.6f + by), at(41.8f, -9.8f + by), at(46.8f, -9.8f + by), at(48.2f, -7.2f + by), at(42.2f, -4.8f + by)};
    poly(gl, 5, hex(0xE8B952), pa);

    // 8) Two soft matte-plush mitten paws naturally gripping the bottom-left and bottom-right corners!
    float pawTurnL = turn >= 0.0f ? -4.8f * sinf(turn * 3.14159f) : 0.0f;
    Pt pL_paw = at(-63, 21 + by + pawTurnL), pR_paw = at(63, 21 + by);
    drawPlushPaw(pL_paw.x, pL_paw.y, 10.6f, 11.4f, -0.30f + tilt, s, false, pa, turn >= 0.0f ? 0.65f : 1.0f);
    drawPlushPaw(pR_paw.x, pR_paw.y, 10.6f, 11.4f,  0.30f + tilt, s, true,  pa, 1.0f);
  } else if (j == ACT_EDIT) {
    // ANGLED DESK-PERSPECTIVE SPIRAL NOTEPAD ORIENTED RIGHT-SIDE UP FOR CLAWDMENTINE!
    // Spiral binding & coral top rule sit along the front (bottom) edge closest to us; he writes from
    // HIS left (screen-right) to HIS right (screen-left) with his right mitten holding the long yellow pencil!
    uint32_t u = a % 7200;
    bool onLine1 = u < 4100;
    float thinkLift = beat(u, 1750, 2120, 2950);
    float back = onLine1 ? (u < 3600 ? 0.0f : ease((u - 3600) / 500.0f))
                         : (u < 6550 ? 0.0f : ease((u - 6550) / 650.0f));

    // Perspective-foreshortened, gently clockwise-canted (+3.5 deg) desk notepad for his right hand!
    auto padPt = [&](float lx, float ly, float zLift = 0.0f) -> Pt {
      float persp = 1.0f + (ly + 24.0f) * 0.0028f;
      float x1 = lx * persp, y1 = ly;
      const float ca = 0.998f, sa = 0.062f;
      return at(x1 * ca - y1 * sa, y1 * ca + x1 * sa + 3.0f - zLift);
    };
    auto padStroke = [&](float x0, float y0, float x1, float y1, float w, uint16_t col, uint8_t al = 255) {
      Pt p0 = padPt(x0, y0), p1 = padPt(x1, y1);
      line(p0.x, p0.y, p1.x, p1.y, w * s, col, (uint8_t)((uint16_t)al * pa / 255));
    };

    // 1) Soft cast shadow + thick front stacked paper edge + warm cream notepad sheet!
    quad(padPt(-64, -22, -6), padPt(64, -22, -6), padPt(65, 25, -7), padPt(-65, 25, -7), shdCol, 78);
    quad(padPt(-64, 21), padPt(64, 21), padPt(64, 27), padPt(-64, 27), hex(0xDFC9B4));
    quad(padPt(-64, -23), padPt(64, -23), padPt(64, 23), padPt(-64, 23), paper);
    // Coral top-of-page margin rule + warm guide lines + crisp wire spiral binding along OUR front edge!
    padStroke(-58, 16.0f, 58, 16.0f, 2.5f, hex(0xF0A08A));
    padStroke(-56,  9.5f, 56,  9.5f, 1.3f, hex(0xEFE2D6), 190);
    padStroke(-56, -2.5f, 56, -2.5f, 1.3f, hex(0xEFE2D6), 190);
    for (int i = -2; i <= 2; i++) {
      float rx = i * 23.0f;
      Pt hole = padPt(rx, 20.0f);
      circle(hole.x, hole.y, 2.3f * s, hex(0x7A4838), pa);
      padStroke(rx, 20.2f, rx, 27.6f, 3.2f, hex(0xA68A7B));
      padStroke(rx - 0.8f, 21.8f, rx - 0.8f, 27.2f, 1.2f, hex(0xFFF3E6), 210);
    }

    // Natural varied handwriting stroke (real ascenders/loops oriented for Clawdmentine!)
    auto handY = [](float x, float seed) -> float {
      float t = -x * 0.19f + seed;
      float asc = fmaxf(0.0f, sinf(-x * 0.14f + seed * 1.9f) - 0.45f) * 4.8f;
      return 1.7f * sinf(t * 1.4f) + 1.1f * cosf(t * 2.7f + seed) + asc;
    };
    // Draws a handwritten word progressing right-to-left on screen (left-to-right from Clawdmentine's POV!)
    auto drawWord = [&](float xStart, float xEnd, float tipPos, float baseY, float seed, uint16_t col) {
      if (tipPos >= xStart - 1.0f) return;
      float stop = fmaxf(xEnd, tipPos);
      Pt prev = padPt(xStart, baseY + handY(xStart, seed));
      for (float x = xStart - 4.0f;; x -= 4.0f) {
        float ex = fmaxf(x, stop);
        Pt curP = padPt(ex, baseY + handY(ex, seed));
        line(prev.x, prev.y, curP.x, curP.y, 3.2f * s, col, pa);
        prev = curP;
        if (ex <= stop + 0.1f) break;
      }
    };

    // Previous completed line near the top-of-page (front spiral edge), fading gently on line advance
    float prevSeed = onLine1 ? 2.6f : 0.8f;
    float prevEnd1 = onLine1 ?  24.0f :  12.0f;
    float prevS2   = onLine1 ?  14.0f :   2.0f;
    float prevEnd2 = onLine1 ? -28.0f : -38.0f;
    if (1.0f - back > 0.08f) {
      float pyOld = 9.0f + 5.0f * back;
      uint16_t pCol = mix(paper, soft, (uint8_t)(255 * (1.0f - back)));
      drawWord(48.0f, prevEnd1, prevEnd1, pyOld, prevSeed, pCol);
      drawWord(prevS2, prevEnd2, prevEnd2, pyOld, prevSeed + 1.2f, pCol);
    }

    // Active line progress (HIS left +48 -> HIS right -38/-28, with thoughtful mid-note pencil lift!)
    float curSeed = onLine1 ? 0.8f : 2.6f;
    float w1End   = onLine1 ?  12.0f :  24.0f;
    float w2Start = onLine1 ?   2.0f :  14.0f;
    float w2End   = onLine1 ? -38.0f : -28.0f;
    float tipX = 48.0f, liftGap = 0.0f;
    if (onLine1) {
      if (u < 1050) {
        float g = u / 1050.0f;
        tipX = 48.0f + (w1End - 48.0f) * clampf(g + 0.03f * sinf(g * 9.42f), 0, 1);
      } else if (u < 1260) {
        float g = (u - 1050) / 210.0f;
        tipX = w1End + (w2Start - w1End) * ease(g);
        liftGap = 4.2f * sinf(g * 3.14159f);
      } else if (u < 1750) {
        float g = (u - 1260) / 490.0f;
        tipX = w2Start + (-16.0f - w2Start) * ease(g);
      } else if (u < 2950) {
        tipX = -16.0f;
      } else if (u < 3600) {
        float g = (u - 2950) / 650.0f;
        tipX = -16.0f + (w2End - (-16.0f)) * ease(g);
      } else {
        tipX = w2End;
      }
    } else {
      uint32_t v = u - 4100;
      float w = v < 2450 ? v / 2450.0f : 1.0f;
      if (w < 0.36f) {
        tipX = 48.0f + (w1End - 48.0f) * (w / 0.36f);
      } else if (w < 0.46f) {
        float g = (w - 0.36f) / 0.10f;
        tipX = w1End + (w2Start - w1End) * ease(g);
        liftGap = 4.2f * sinf(g * 3.14159f);
      } else {
        float g = (w - 0.46f) / 0.54f;
        tipX = w2Start + (w2End - w2Start) * clampf(g + 0.025f * sinf(g * 12.566f), 0, 1);
      }
    }

    // Active line scrolls smoothly forward toward the spiral top-of-page (+9.0) when finished!
    float yLine = -2.5f + 11.5f * back;
    uint16_t inkCol = back > 0.45f ? mix(ink, soft, (uint8_t)(clampf((back - 0.45f) / 0.55f, 0, 1) * 255)) : ink;
    drawWord(48.0f, w1End, tipX, yLine, curSeed, inkCol);
    drawWord(w2Start, w2End, tipX, yLine, curSeed + 1.2f, inkCol);

    // Pencil tip glued 1-to-1 to the angled paper mark, lifting smoothly on spaces, thought-pause & return!
    float padX = back > 0.0f ? (w2End + (48.0f - w2End) * back) : tipX;
    float onInk = (back > 0.0f || liftGap > 0.1f || thinkLift > 0.05f) ? 0.0f : 1.0f;
    float padY = -2.5f + handY(padX, curSeed + (padX <= w2Start ? 1.2f : 0.0f)) * onInk;
    float penLift = liftGap + 9.5f * thinkLift + 8.5f * sinf(back * 3.14159f);
    Pt tipP = padPt(padX, padY, penLift);
    Pt shTip = padPt(padX - 2.5f, padY + 3.0f, 0.0f);

    // Long, saturated yellow pencil (62 px!) held in his right paw (screen-left), angled cleanly up-left!
    float penAng = -2.57f + 0.16f * thinkLift + tilt;
    float ux = cosf(penAng), uy = sinf(penAng);
    auto penPt = [&](float dist, float perp = 0.0f) -> Pt {
      return {tipP.x + (ux * dist - uy * perp) * s, tipP.y + (uy * dist + ux * perp) * s};
    };
    auto penSeg = [&](float d0, float d1, float w, uint16_t col, float perp = 0.0f, uint8_t al = 255) {
      Pt a0 = penPt(d0, perp), a1 = penPt(d1, perp);
      line(a0.x, a0.y, a1.x, a1.y, w * s, col, (uint8_t)((uint16_t)al * pa / 255));
    };

    // 1) Grounded pencil shadow resting on the angled notepad surface!
    Pt shEnd = {shTip.x + ux * 56.0f * s, shTip.y + (uy * 56.0f + 5.0f + penLift * 0.45f) * s};
    line(shTip.x, shTip.y, shEnd.x, shEnd.y, 10.0f * s, hex(0xC9B0A0), (uint8_t)((76 - 24 * thinkLift) * fade));
    // 2) Sharpened beige wood cone + dark graphite tip
    penSeg(5.0f, 15.5f, 8.8f, hex(0xF6D5A2));
    penSeg(0.0f, 5.2f,  4.0f, ink);
    // 3) Long richly saturated yellow barrel (amber outline + vivid yellow core + sunlit upper ridge!)
    penSeg(15.5f, 50.0f, 11.8f, hex(0xD47E00));
    penSeg(15.5f, 50.0f,  9.4f, hex(0xFFBE18));
    penSeg(16.5f, 49.0f,  2.6f, hex(0xFFF37A), 2.2f, 220);
    // 4) Metallic ferrule + coral-pink eraser projecting cleanly above his right mitten!
    penSeg(49.8f, 54.4f, 11.4f, hex(0xD6CFCB));
    penSeg(51.4f, 52.8f, 11.4f, hex(0xA39A95));
    penSeg(54.4f, 61.5f, 11.4f, hex(0xFF7B96));
    // 5) Soft cozy right mitten (screen-left!) cupping beneath mid-barrel, thumb wrapping onto yellow barrel!
    Pt grip = penPt(33.5f, -4.6f);
    float penContact = clampf(1.0f - penLift / 11.0f, 0.15f, 1.0f);
    drawPlushPaw(grip.x, grip.y, 10.4f, 7.6f, penAng + 3.14159f, s, false, pa, penContact);
    // 6) Matte-plush left mitten (screen-right!) pressing firmly to steady the angled notepad!
    Pt rp = padPt(62.0f, 6.0f);
    drawPlushPaw(rp.x, rp.y, 10.2f, 12.6f, 0.26f + tilt, s, true, pa, 1.0f);
  } else if (j == ACT_RUN) {
    // GIANT foreground cozy terminal + travelling progress light + grounded paws (no fake completion!).
    uint32_t u = a % 2800;
    float w = u < 2000 ? ease(u / 2000.0f) : 1 - ease((u - 2000) / 800.0f);
    Pt c = at(0, 2);
    const uint16_t green = hex(0x8CF078);
    roundRect(c.x + 2 * s, c.y + 5 * s, 148 * s, 60 * s, 12 * s, shdCol, tilt, -999, 0, (uint8_t)(82 * fade));
    roundRect(c.x, c.y, 148 * s, 60 * s, 11.5f * s, hex(0x281E1A), tilt, -999, 0, pa);
    // Subtle lighter warm-espresso titlebar stripe + 3 vibrant dots
    Pt tb = at(0, -18);
    roundRect(tb.x, tb.y, 140 * s, 14 * s, 5 * s, hex(0x3A2C26), tilt, -999, 0, pa);
    const uint32_t D[3] = {0xFF6B57, 0xFFC93C, 0x7CD96C};
    for (int i = 0; i < 3; i++) { Pt d = at(-56 + i * 11.5f, -18); circle(d.x, d.y, 3.6f * s, hex(D[i]), pa); }
    // Bold glowing green prompt chevron
    stroke(-56, -2, -46, 6, 5.2f, green);
    stroke(-46, 6, -56, 14, 5.2f, green);
    float x0 = -31 + 60 * w;
    stroke(-31, 6, 57, 6, 12.0f, hex(0x4A3A33));
    stroke(x0, 6, x0 + 28, 6, 12.0f, green);
    Pt tip = at(u < 2000 ? x0 + 28 : x0, 6);
    circle(tip.x, tip.y, 4.4f * s, hex(0xE2FFD6), (uint8_t)(235 * fade));
    // Two matte-plush mitten paws steadily gripping the terminal edges!
    float pawBreath = 0.8f * sinf(phase(a, 3400));
    Pt lp = at(-74, 10 + pawBreath), rp = at(74, 10 + pawBreath);
    drawPlushPaw(lp.x, lp.y, 10.0f, 13.0f, -0.20f + tilt, s, false, pa, 1.0f);
    drawPlushPaw(rp.x, rp.y, 10.0f, 13.0f,  0.20f + tilt, s, true,  pa, 1.0f);
  } else if (j == ACT_SEARCH) {
    // GIANT sunlit brass-and-cream detective magnifying glass + smooth pivoting handle held by a plush mitten!
    Pt c = lens(a, eLx, eRx, eLy, eRy, slide);
    float r = 42 * s;
    float hTilt = clampf((c.x - 120.0f) / 36.0f, -1.0f, 1.0f);
    float hAng = 1.5708f - hTilt * 0.62f;  // swings smoothly between down-left & down-right (never snaps!)
    float ux = cosf(hAng), uy = sinf(hAng);
    float hx0 = c.x + ux * r * 1.02f, hy0 = c.y + uy * r * 1.02f;
    float hx1 = c.x + ux * r * 1.62f, hy1 = c.y + uy * r * 1.62f;
    float px = c.x + ux * r * 1.44f,  py = c.y + uy * r * 1.44f;
    float gripRot = hAng - 1.5708f;
    // Soft cast shadow under handle & rim on the plush fruit peel!
    line(hx0 + 2 * s, hy0 + 5 * s, hx1 + 2 * s, hy1 + 5 * s, 13.5f * s, shdCol, (uint8_t)(70 * fade));
    arc(c.x + 2 * s, c.y + 4 * s, r - 1.5f * s, r + 7.0f * s, 0, 360, shdCol, (uint8_t)(62 * fade));
    // Rich two-tone wood handle + golden ferrule collar
    line(hx0, hy0, hx1, hy1, 13.5f * s, hex(0x5A2E1A), pa);
    line(hx0 + ux * 3 * s, hy0 + uy * 3 * s, hx1 - ux * 3 * s, hy1 - uy * 3 * s, 8.2f * s, hex(0x8C4E2C), pa);
    line(hx0 - ux * 1.5f * s, hy0 - uy * 1.5f * s, hx0 + ux * 5.5f * s, hy0 + uy * 5.5f * s, 12.8f * s, amber, pa);
    // Matte-plush mitten paw firmly wrapping the lower wooden grip (with subtle inward thumb!)
    drawPlushPaw(px, py, 11.4f, 7.4f, gripRot, s, hTilt >= 0.0f, pa, 1.0f);
    // Warm sunlit brass + bright cream rim + crisp double glass reflections!
    arc(c.x, c.y, r - 2.2f * s, r + 7.2f * s, 0, 360, hex(0xC9986E), pa);
    arc(c.x, c.y, r - 0.5f * s, r + 5.2f * s, 0, 360, paper, pa);
    arc(c.x, c.y, r - 10.5f * s, r - 5.2f * s, 286, 336, hex(0xFFFFFF), (uint8_t)(225 * fade));
    arc(c.x, c.y, r - 10.5f * s, r - 6.2f * s, 344, 357, hex(0xFFFFFF), (uint8_t)(180 * fade));
    float dwell = fabsf(cosf(phase(a, 3600)));
    if (dwell > 0.76f) {
      float f = (dwell - 0.76f) / 0.24f;
      float dir = hTilt < 0.0f ? -1.0f : 1.0f;
      sparkle(c.x - dir * r * 0.68f, c.y - r * 0.68f, 11.5f * s * f, gold, phase(a, 2200), (uint8_t)(248 * f * fade));
    }
  } else {
    // CHUNKY RETRO MECHANICAL KEYBOARD (seen from slightly above, oriented toward Clawdmentine!)
    // Smooth 11.52s cycle: rhythmic alternating typing -> thoughtful pause -> brief fast burst ->
    // confident big ENTER press -> long calm concentration. Zero sparkles, zero fake UI, zero snaps!
    uint32_t cyc = a % 11520;
    float pause1     = beat(cyc, 1750, 2150, 2950);
    float pause2     = beat(cyc, 8150, 8500, 9200);
    float pause      = fmaxf(pause1, pause2);
    float burstEnv   = beat(cyc, 2920, 3380, 4050);
    float enterEnv   = beat(cyc, 4050, 4240, 4880);
    float enterAntic = beat(cyc, 4060, 4240, 4410);
    float enterHit   = beat(cyc, 4340, 4470, 4760);

    // 100% C1-continuous alternating tap phase (wraps by an exact integer 26*2*pi at 11520 ms!)
    float tapCycles = cyc / 480.0f + 2.0f * ease((cyc - 2920.0f) / 1130.0f);
    float wave = sinf(tapCycles * 6.28319f);
    float tapActive = (1.0f - pause) * (1.0f - enterEnv);
    float liftL  = fmaxf(0.0f,  wave) * tapActive * (1.0f + 0.18f * burstEnv) + 1.18f * enterAntic;
    float liftR  = fmaxf(0.0f, -wave) * tapActive * (1.0f + 0.18f * burstEnv) + 0.44f * pause1;
    float rawPL  = clampf(-wave * 1.55f, 0.0f, 1.0f);
    float rawPR  = clampf( wave * 1.55f, 0.0f, 1.0f);
    float pressL = rawPL * rawPL * tapActive + enterHit;
    float pressR = rawPR * rawPR * tapActive;

    // Smooth roaming target coordinates on the keycaps (exact integer harmonics -> seamless wrap!)
    float xLt = -22.0f + 11.5f * sinf(cyc * 6.28319f * 3.0f / 11520.0f);
    float yLt =  -0.5f +  6.5f * cosf(cyc * 6.28319f * 4.0f / 11520.0f);
    float xRt =  22.0f + 12.0f * cosf(cyc * 6.28319f * 3.0f / 11520.0f);
    float yRt =  -0.5f +  6.5f * sinf(cyc * 6.28319f * 5.0f / 11520.0f);

    float xL = xLt * (1.0f - pause) + (-28.0f) * pause;
    xL = xL * (1.0f - enterEnv) + (-38.5f) * enterEnv;
    float yLBase = yLt * (1.0f - pause) + (-8.5f) * pause;
    yLBase = yLBase * (1.0f - enterEnv) + (-2.0f) * enterEnv;
    float xR = xRt * (1.0f - pause) + (30.0f) * pause;
    float yRBase = yRt * (1.0f - pause) + (-8.5f) * pause;

    float kbDip = 1.8f * enterHit;

    // 1) Grounded cast shadow + chunky slightly-tapered retro-cream keyboard chassis!
    quad(at(-66, -15 + kbDip), at(66, -15 + kbDip), at(76, 34 + kbDip), at(-76, 34 + kbDip), shdCol, 80);
    Pt shell[8] = {
      at(-60, -20 + kbDip), at(60, -20 + kbDip), at(66, -15 + kbDip), at(73, 19 + kbDip),
      at(70, 24 + kbDip),   at(-70, 24 + kbDip), at(-73, 19 + kbDip), at(-66, -15 + kbDip)
    };
    poly(shell, 8, hex(0xEFE5DA), pa);
    quad(at(-70, 23 + kbDip), at(70, 23 + kbDip), at(68, 31 + kbDip), at(-68, 31 + kbDip), hex(0xBDAC9C));
    stroke(-59, -19.2f + kbDip, 59, -19.2f + kbDip, 1.8f, hex(0xFFFBF5), 215);
    // Deep recessed espresso switch well so tall 3D keycap skirts & plunging keys pop dramatically!
    quad(at(-58, -15.5f + kbDip), at(58, -15.5f + kbDip), at(63, 19.5f + kbDip), at(-63, 19.5f + kbDip), hex(0x322420));

    // Define all 15 chunky mechanical keycaps so we can pick the SINGLE nearest key under each striking paw!
    struct KeyDef { float x, y, w, h; uint16_t top, skirt; };
    const uint16_t kCream = hex(0xFFF8F0), kSkirt = hex(0xCBB49E);
    const KeyDef KEYS[15] = {
      {-44.5f, -10.2f, 19.0f, 8.2f, hex(0xE4D5C6), hex(0xAC9784)},
      {  0.0f, -10.2f, 60.0f, 8.2f, hex(0x98DDB8), hex(0x5A9978)},
      { 44.5f, -10.2f, 19.0f, 8.2f, hex(0xE4D5C6), hex(0xAC9784)},
      {-43.0f,   0.5f, 27.0f, 9.2f, hex(0xFFC02A), hex(0xC47B0A)},  // idx 3: BIG sunny golden ENTER!
      {-18.0f,   0.5f, 14.5f, 9.2f, kCream, kSkirt},
      { -1.5f,   0.5f, 14.5f, 9.2f, kCream, kSkirt},
      { 15.0f,   0.5f, 14.5f, 9.2f, kCream, kSkirt},
      { 31.5f,   0.5f, 14.5f, 9.2f, kCream, kSkirt},
      { 48.0f,   0.5f, 14.5f, 9.2f, kCream, kSkirt},
      {-50.0f,  11.6f, 16.5f, 9.4f, kCream, kSkirt},
      {-31.2f,  11.6f, 16.5f, 9.4f, kCream, kSkirt},
      {-12.4f,  11.6f, 16.5f, 9.4f, kCream, kSkirt},
      {  6.4f,  11.6f, 16.5f, 9.4f, kCream, kSkirt},
      { 25.2f,  11.6f, 16.5f, 9.4f, kCream, kSkirt},
      { 47.0f,  11.6f, 23.0f, 9.4f, hex(0xF0684C), hex(0xAD3922)},  // idx 14: coral ESC!
    };
    // Latch each pressed key at touch-down and release when the mitten lifts,
    // so a keycap never switches midway through a keystroke (and saves per-frame search work!).
    static int8_t lockL = -1, lockR = -1;
    static uint32_t lastKbA = 0;
    if (a < lastKbA || a - lastKbA > 400) lockL = lockR = -1;
    lastKbA = a;
    auto nearestKey = [&](float px, float py) -> int8_t {
      int8_t best = 0;
      float bestD = 1e9f;
      for (int i = 0; i < 15; i++) {
        float dx = fmaxf(0.0f, fabsf(px - KEYS[i].x) - KEYS[i].w * 0.35f);
        float dy = (py - KEYS[i].y) * 1.4f;
        float d = dx * dx + dy * dy;
        if (d < bestD) { bestD = d; best = (int8_t)i; }
      }
      return best;
    };
    if (enterHit > 0.05f) {
      lockL = 3;
    } else if (pressL > 0.04f) {
      if (lockL < 0) lockL = nearestKey(xL, yLBase);
    } else {
      lockL = -1;
    }
    if (pressR > 0.04f) {
      if (lockR < 0) lockR = nearestKey(xR, yRBase);
    } else {
      lockR = -1;
    }
    int hitL = lockL, hitR = lockR;

    // Draw all 15 tall 3D keycaps — ONLY the exact struck key plunges deeply (+3.5 px) into the switch well!
    for (int i = 0; i < 15; i++) {
      const KeyDef& K = KEYS[i];
      float p = 0.0f;
      if (i == hitL) p = fmaxf(p, pressL);
      if (i == hitR) p = fmaxf(p, pressR);
      if (i == 3)    p = fmaxf(p, enterHit);
      p = clampf(p, 0.0f, 1.0f);
      float dip = 3.5f * p;
      // Dark recess shadow under keycap + proud 3D keycap skirt (+2.8 px) + sculpted top cap!
      Pt pBot = at(K.x, K.y + 2.6f + kbDip);
      Pt pTop = at(K.x, K.y - 1.2f + dip + kbDip);
      uint16_t litTop = p > 0.05f ? mix(K.top, hex(0xC9AC8E), (uint8_t)(p * 140)) : K.top;
      uint16_t skCol  = p > 0.05f ? mix(K.skirt, hex(0x4A3830), (uint8_t)(p * 120)) : K.skirt;
      roundRect(pBot.x, pBot.y, K.w * s, (K.h + 1.2f) * s, 3.2f * s, skCol, tilt, -999, 0, pa);
      roundRect(pTop.x, pTop.y, (K.w - 1.4f) * s, (K.h - 1.6f) * s, 2.8f * s, litTop, tilt, -999, 0, pa);
    }

    // 2) Both soft matte-plush mittens lifting crisply between strokes & pressing slightly behind the key front bevel!
    float yL = yLBase - 2.2f - 12.2f * liftL + 3.2f * clampf(pressL, 0.0f, 1.0f) + kbDip;
    float yR = yRBase - 2.2f - 12.2f * liftR + 3.2f * clampf(pressR, 0.0f, 1.0f) + kbDip;
    float sqL = 1.0f + 0.18f * clampf(pressL, 0.0f, 1.0f) - 0.07f * clampf(liftL, 0.0f, 1.0f);
    float sqR = 1.0f + 0.18f * clampf(pressR, 0.0f, 1.0f) - 0.07f * clampf(liftR, 0.0f, 1.0f);
    float cL = clampf(1.0f - liftL * 0.90f, 0.0f, 1.0f);
    float cR = clampf(1.0f - liftR * 0.90f, 0.0f, 1.0f);
    Pt pL = at(xL, yL), pR = at(xR, yR);
    drawPlushPaw(pL.x, pL.y, 10.4f * sqL, 7.6f / sqL, -0.14f - 0.12f * liftL + tilt, s, false, pa, cL);
    drawPlushPaw(pR.x, pR.y, 10.4f * sqR, 7.6f / sqR,  0.14f + 0.12f * liftR + tilt, s, true,  pa, cR);
  }
}
}  // namespace

const char* moodName(Mood m) { return NAMES[m]; }
int moodFromName(const char* n) {
  for (int i = 0; i < M_COUNT; i++) if (!strcmp(n, NAMES[i])) return i;
  return -1;
}

namespace face {
Mood mood() { return cur; }
uint32_t moodAge(uint32_t now) { return now - moodAt; }
void night(float amount) { nightAmt = clampf(amount, 0, 1); }
static int cheerNow = -1;
void cheer(int which) { cheerNow = which; }
void moonlit(float amount) { moonAmt = clampf(amount, 0, 1); }
void dance(float amount) { danceAmt = clampf(amount, 0, 1); }
static void (*behind)() = nullptr;
void backdrop(void (*paint)()) { behind = paint; }
void body(const Body& b) { frameBody = b; hasBody = true; }
void dusk(float amount) { duskAmt = clampf(amount, 0, 1); }
void leafTip(float& x, float& y) { x = tipX; y = tipY; }
void act(const Act& a) { liveAct = a; hasAct = a.amount > 0.005f; }
void paw(float x, float y, float rx, float ry, float rot, float s, bool rightSide,
         uint8_t alpha, float contact) {
  drawPlushPaw(x, y, rx, ry, rot, s, rightSide, alpha, contact);
}
void leafAt(float cx, float cy, float sc, float perk, float wind, float rot) {
  drawCrownLeaf(cx, cy, sc, perk, false, wind, rot, 0, false, lastDraw);
}
void lookAt(float x, float y, float amount) { aimX = x; aimY = y; aimAmt = clampf(amount, 0, 1); }
void anchor(float& x, float& y, float& roll) { x = liveX; y = liveY; roll = liveRoll; }

void activity(Activity a, uint32_t now) {
  if (job != a) { job = a; jobAt = now; }
}
void celebrate(uint32_t since, uint32_t now) {
  static uint32_t last = 0;
  if (last == since) return;
  last = since;
  if (cur == M_HAPPY && now - moodAt > 300) { palFrom = palCur; moodAt = now; stretchS.vel -= 2.6f; bounceY.vel += 72; }
}

void setMood(Mood m, uint32_t now) {
  if (m == cur) return;
  Mood prev = cur;
  cur = m;
  moodAt = now;
  palFrom = palCur;
  quirk = Q_NONE;
  lookX = lookY = lookRoll = 0;
  lookStep = 0;
  nextLook = now + 1900;
  nextBlink = now + 1400;

  switch (m) {
    case M_HAPPY:     stretchS.vel = -2.8f; bounceY.vel = 76.0f; break;
    case M_ALERT:     stretchS.vel = 3.2f;  bounceY.vel = -88.0f; rollS.vel += 1.2f; break;
    case M_DIZZY:     stretchS.vel = 3.8f;  trauma = 1.0f; shakePhase = 0; rollS.vel = -2.8f; break;
    case M_ANGRY:     stretchS.vel = -2.0f; trauma = 0.65f; shakePhase = 0; break;
    case M_SURPRISED: stretchS.vel = 4.6f;  bounceY.vel = -112.0f; break;
    case M_FOCUSED:   stretchS.vel = 1.2f;  jobAt = now; break;
    case M_THINKING:  stretchS.vel = 1.3f;  break;
    case M_SLEEPY:    stretchS.vel = -0.9f; bounceY.vel = 22.0f; break;
    case M_LOVE:      stretchS.vel = 3.0f;  bounceY.vel = -64.0f; break;
    case M_WINK:      stretchS.vel = 1.6f;  rollS.vel += 1.1f; break;
    case M_SQUISH:    stretchS.vel = -2.6f; bounceY.vel = 40.0f; break;
    case M_NEUTRAL:
      if (prev == M_SLEEPY) { stretchS.vel = 2.6f; bounceY.vel = -55.0f; startBlink(now, 0); }
      else stretchS.vel += 0.9f;
      quirksShown = 0;
      nextQuirk = now + (uint32_t)rnd(2600, 4200);
      break;
    default: stretchS.vel += 1.2f; break;
  }
}

uint16_t draw(uint32_t now, float cy, float k) {
  if (!lastDraw || (now - lastDraw > 1000)) {
    lastDraw = now;
    rngState ^= now * 2654435761u;
    quirk = Q_NONE;
    quirksShown = 0;
    lookX = lookY = lookRoll = 0;
    lookStep = 0;
    nextBlink = now + 1100;
    nextLook = now + 680;
    nextQuirk = now + 2650;
  }
  float dt = (now - lastDraw) / 1000.0f;
  if (dt > 0.1f) dt = 0.1f;
  if (dt < 0.001f) dt = 0.001f;
  lastDraw = now;

  const Pose& p = POSES[cur];
  uint32_t age = now - moodAt;
  if (age >= 3600000) age = 1800000 + age % 1800000;
  float t = age / 1000.0f;

  Act a = hasAct ? liveAct : Act();
  hasAct = false;  // one-frame latch: returning to work immediately lets springs recover!
  // Never let a lingering idle/scout act override active work, alert, done or error moods!
  bool idleOk = (cur == M_NEUTRAL || cur == M_DROWSY || cur == M_SLEEPY);
  float aa = idleOk ? clampf(a.amount, 0, 1) : 0.0f;

  // Smooth 3D Sunlit Plush palette transition (360 ms, golden sunlit lift, never muddy!).
  SpherePal palTarget = moodPalette(cur);
  palCur = age >= 360 ? palTarget : blendPal(palFrom, palTarget, easeOutCubic(age / 360.0f));
  SpherePal pal = palCur;
  if (aa > 0.01f) {
    if (a.greyFade > 0.01f) {
      const SpherePal grey = {hex(0xD6C0B4), hex(0xB48E7E), hex(0x74584E), hex(0xC2A496), hex(0x5E473E), 42, false};
      pal = blendPal(pal, grey, clampf(a.greyFade * aa, 0, 1));
    }
    if (a.warmGlow > 0.01f) {
      const SpherePal sunp = {hex(0xFFE69A), hex(0xF89844), hex(0xB84A1A), hex(0xFFD07A), hex(0x943812), 92, false};
      pal = blendPal(pal, sunp, clampf(a.warmGlow * aa, 0, 1));
    }
    if (a.coolTint > 0.01f) {
      const SpherePal frost = {hex(0xF2D4CA), hex(0xC6887A), hex(0x6E4C5E), hex(0xD2A8B4), hex(0x583C4C), 64, false};
      pal = blendPal(pal, frost, clampf(a.coolTint * aa, 0, 1));
    }
  }
  if (duskAmt > 0) pal = blendPal(pal, moodPalette(M_SLEEPY), duskAmt);
  if (nightAmt > 0) {
    const SpherePal violet = {hex(0x8B6ABB), hex(0x523C86), hex(0x21164A), hex(0x6C50A0), hex(0x1C1238), 30, false};
    pal = blendPal(palCur, violet, nightAmt);
  }
  int lx = cur == M_ALERT || cur == M_HAPPY ? 104 : 82;
  int ly = cur == M_ALERT || cur == M_HAPPY ? 66 : 64;

  if (hasBody) {
    const Body& b = frameBody;
    float s = b.r / 122, wide = b.r / sqrtf(b.squash);
    if (b.around) b.around();
    else clear(0);
    ball(b.x, b.y, wide, b.r * b.squash, pal.hi, pal.mid, pal.shd, pal.bounce);
    if (pal.glossA > 12) {
      arc(b.x - 2 * s, b.y, 89 * s, 98 * s, 294, 332, hex(0xFFE6C8), pal.glossA);
      circle(b.x - 69 * s, b.y - 28 * s, 4.4f * s, hex(0xFFE6C8), pal.glossA * 3 / 4);
      circle(b.x - 56 * s, b.y - 49 * s, 2.7f * s, hex(0xFFE6C8), pal.glossA * 2 / 3);
    }
    k = s;
    cy = b.y - 12 * s;
    centerS.v = cy; zoomS.v = k;
    centerS.vel = zoomS.vel = 0;
  } else {
    clearSphere(pal.hi, pal.mid, pal.shd, pal.bounce, lx, ly, 122);
    // Signature glossy citrus peel highlight crescent + soft peel glint dots!
    // Smoothly fades away when a cloud/sky icon or thinking bubbles occupy the upper-left corner.
    float glossKeep = 1.0f - clampf(a.glossDim * aa, 0.0f, 1.0f);
    if (cur == M_THINKING) glossKeep *= 0.25f;
    uint8_t ga = (uint8_t)(pal.glossA * glossKeep);
    if (ga > 12 && cur != M_ALERT && cur != M_HAPPY) {
      arc(118, 120, 89, 98, 294, 332, hex(0xFFE6C8), ga);
      circle(51, 92, 4.4f, hex(0xFFE6C8), (uint8_t)(ga * 3 / 4));
      circle(64, 71, 2.7f, hex(0xFFE6C8), (uint8_t)(ga * 2 / 3));
    }
  }
  if (aa > 0.5f && a.hideFace) { behind = nullptr; hasBody = false; return pal.mid; }

  Shape wantL = p.left, wantR = p.right;
  float twL = p.w, twR = p.w, thL = p.h, thR = p.h, tGap = p.gap;
  float tLidL = p.lidL, tLidR = p.lidR, tTiltL = p.tiltL, tTiltR = p.tiltR;
  float tBotL = p.botL, tBotR = p.botR;
  float tx = p.x, ty = p.y, tRoll = p.roll;
  float tBlush = p.blush, tSmile = p.smile;
  float tStretch = 1.0f, tBounceY = 0.0f;
  float tJaw = 0;
  float mouthO = 0;
  float leafExtra = 0, leafWag = 0;
  float glintBoost = 1.0f;
  float editTongue = 1.0f;
  bool allowAutoBlink = true;
  int raisedBrowSide = 0;

  bool drawFirefly = false;
  float ffX = 120, ffY = 64, ffPrevX = 120, ffPrevY = 64, ffAlpha = 0, ffWing = 0;
  float winkSpark = 0, winkFly = 0, browLift = 0;

  switch (cur) {
    case M_NEUTRAL: {
      float bPhase = phase(now, 3900);
      float breath = sinf(bPhase) + 0.25f * sinf(bPhase * 2.0f - 0.7f);
      ty += -2.5f * breath;
      tStretch += 0.038f * breath;
      tRoll += 0.022f * sinf(phase(now, 8300));
      leafWag = 0.05f * sinf(phase(now, 3900) - 0.5f);

      if (aa > 0.02f) {
        quirk = Q_NONE;
        lookX = lookY = lookRoll = 0;
        nextLook = now + 2600;
        nextQuirk = now + 3200;
      }
      if (quirk == Q_NONE && (int32_t)(now - nextLook) > 0) {
        if (lookStep == 1) {
          lookX = doubleTakeX; lookY = doubleTakeY;
          lookRoll = lookX * 0.0062f;
          stretchS.vel += 1.05f;
          lookStep = 0;
          nextLook = now + (uint32_t)rnd(950, 1750);
        } else {
          float oldX = lookX;
          int pick = rngNext() % 10;
          if (pick < 2) {
            lookX = rnd(-2, 2); lookY = rnd(-1.5f, 1.5f); lookRoll = rnd(-0.02f, 0.02f);
            nextLook = now + (uint32_t)rnd(950, 1850);
          } else if (pick < 5) {
            float dir = (rngNext() & 1) ? 1.0f : -1.0f;
            lookX = dir * rnd(11, 19); lookY = rnd(-10, -2);
            lookRoll = dir * rnd(0.05f, 0.095f);
            nextLook = now + (uint32_t)rnd(950, 1800);
          } else if (pick < 8) {
            float dir = (rngNext() & 1) ? 1.0f : -1.0f;
            lookX = dir * rnd(8, 12); lookY = rnd(-3, 4);
            lookRoll = dir * 0.035f;
            doubleTakeX = dir * rnd(18, 23); doubleTakeY = lookY + rnd(-5, 3);
            lookStep = 1;
            nextLook = now + 330;
          } else {
            float dir = (rngNext() & 1) ? 1.0f : -1.0f;
            lookX = dir * rnd(7, 15); lookY = rnd(5, 10);
            lookRoll = -dir * 0.048f;
            nextLook = now + (uint32_t)rnd(900, 1700);
          }
          if (!blinking && fabsf(lookX - oldX) > 14.0f && (rngNext() % 3) != 0) startBlink(now, 0);
        }
      }

      if (quirk == Q_NONE && k > 0.90f && (int32_t)(now - nextQuirk) > 0) {
        Quirk q = pickQuirk();
        quirk = lastQuirk = q;
        quirksShown++;
        quirkAt = now;
        quirkDir = (rngNext() & 1) ? 1 : -1;
        switch (q) {
          case Q_FIREFLY: quirkDur = 2350; stretchS.vel += 2.0f; break;
          case Q_WINK:    quirkDur = 1400; stretchS.vel += 1.2f; break;
          case Q_TILT:    quirkDur = 1550; stretchS.vel += 1.2f; break;
          case Q_YAWN:    quirkDur = 1850; stretchS.vel += 1.4f; break;
          case Q_HOP:     quirkDur = 1250; stretchS.vel -= 1.8f; bounceY.vel += 48.0f; break;
          case Q_SQUISH:  quirkDur = 1150; stretchS.vel -= 2.2f; break;
          case Q_PEEK:    quirkDur = 1450; stretchS.vel -= 1.4f; bounceY.vel += 34.0f; break;
          case Q_SIGH:    quirkDur = 1650; stretchS.vel += 0.9f; break;
          default:        quirkDur = 1100; break;
        }
        uint32_t gap = quirksShown == 1 ? 1550u : quirksShown == 2 ? 1500u : (uint32_t)rnd(4800, 10200);
        nextQuirk = now + quirkDur + gap;
      }

      if (quirk != Q_NONE) {
        float qt = (now - quirkAt) / 1000.0f;
        float qdur = quirkDur / 1000.0f;
        float qu = clampf(qt / qdur, 0, 1);
        if (now - quirkAt >= quirkDur) {
          quirk = Q_NONE;
          lookX = lookY = lookRoll = 0;
          if (!blinking) startBlink(now, 0);
        } else if (quirk == Q_FIREFLY) {
          // Firefly glides smoothly beneath the nested crown leaf!
          auto ffPos = [&](float u) -> Pt {
            float s = 0.5f - 0.5f * cosf(u * 3.14159f);
            float ax = quirkDir * (-74.0f + 148.0f * s);
            float ay = 64.0f - 14.0f * sinf(u * 3.14159f) + 6.0f * sinf(u * 12.566f);
            return {120.0f + ax, ay};
          };
          Pt curF = ffPos(qu), prvF = ffPos(clampf(qu - 0.08f, 0, 1));
          drawFirefly = true;
          ffX = curF.x; ffY = curF.y;
          ffPrevX = prvF.x; ffPrevY = prvF.y;
          ffAlpha = qu < 0.12f ? qu / 0.12f : qu > 0.85f ? (1.0f - qu) / 0.15f : 1.0f;
          ffWing = sinf(phase(now, 130));
          tx = clampf((curF.x - 120.0f) * 0.28f, -21.0f, 21.0f);
          ty = -9.0f - 4.0f * sinf(qu * 3.14159f);
          tRoll = tx * 0.0068f;
          thL = thR = 77; twL = twR = 40;
          tSmile = 0.55f; tBlush = 0.40f;
          glintBoost = 1.18f;
          leafExtra = 0.26f;
          leafWag = 0.10f * sinf(qu * 9.42f);
          allowAutoBlink = false;
        } else if (quirk == Q_WINK) {
          tRoll = quirkDir * 0.14f;
          if (quirkDir > 0) wantR = HAPPY; else wantL = HAPPY;
          tBotL = quirkDir > 0 ? 0.14f : 0;
          tBotR = quirkDir > 0 ? 0 : 0.14f;
          tBlush = 0.82f; tSmile = 0.74f;
          leafExtra = 0.22f; leafWag = 0.12f * sinf(qu * 6.283f);
          winkSpark = sinf(clampf((qu - 0.12f) / 0.72f, 0, 1) * 3.14159f);
          allowAutoBlink = false;
        } else if (quirk == Q_TILT) {
          tRoll = quirkDir * 0.18f;
          tx = quirkDir * 5.5f; ty -= 3.0f;
          if (quirkDir > 0) { thR += 8; thL -= 5; tBotL = 0.16f; raisedBrowSide = 1; }
          else              { thL += 8; thR -= 5; tBotR = 0.16f; raisedBrowSide = -1; }
          tSmile = 0.38f;
          allowAutoBlink = false;
        } else if (quirk == Q_YAWN) {
          float yawn = beat(qu, 0.08f, 0.48f, 0.84f);
          tStretch = 1.0f + 0.14f * yawn;
          tBounceY = -5.0f * yawn;
          tRoll = quirkDir * 0.09f * yawn;
          tBotL = tBotR = 0.26f * yawn;
          thL = thR = 70 - 24 * yawn;
          mouthO = 7.8f * yawn;
          if (qu > 0.74f) { tSmile = 0.60f; tBlush = 0.48f; }
          leafExtra = -0.25f * yawn;
          allowAutoBlink = false;
        } else if (quirk == Q_HOP) {
          if (qt < 0.16f) { tBounceY = 6.5f; tStretch = 0.84f; }
          else if (qt < 0.62f) {
            float u = (qt - 0.16f) / 0.46f, arcH = 4.0f * u * (1.0f - u);
            tBounceY = -14.0f * arcH;
            tStretch = 1.0f + 0.17f * sinf(u * 3.14159f);
            wantL = wantR = HAPPY;
            tRoll = quirkDir * 0.10f * arcH;
            tBlush = 0.88f; tSmile = 0.90f;
            leafExtra = 0.34f; leafWag = 0.18f * sinf(u * 9.42f);
          } else {
            wantL = wantR = HAPPY;
            tBlush = 0.65f; tSmile = 0.75f; leafExtra = 0.18f;
          }
          allowAutoBlink = false;
        } else if (quirk == Q_SQUISH) {
          wantL = wantR = SQUISH;
          tGap = 42; tBlush = 0.70f; tSmile = 0.62f; tStretch = 0.88f; leafExtra = -0.18f;
          allowAutoBlink = false;
        } else if (quirk == Q_PEEK) {
          if (qu < 0.44f) {
            float u = ease(qu / 0.44f);
            tBounceY = 18.0f * u; tStretch = 1.0f - 0.14f * u; thL = thR = 54; tSmile = 0.35f;
          } else {
            float u = (qu - 0.44f) / 0.56f, pop = sinf(clampf(u * 1.4f, 0, 1) * 3.14159f);
            tBounceY = -9.0f * pop; tStretch = 1.0f + 0.16f * pop;
            thL = thR = 78; twL = twR = 41; tBlush = 0.60f; tSmile = 0.80f;
            glintBoost = 1.18f; leafExtra = 0.35f;
          }
          allowAutoBlink = false;
        } else if (quirk == Q_SIGH) {
          float s = sinf(qu * 3.14159f);
          wantL = wantR = HAPPY;
          tBounceY = -3.0f * s; tStretch = 1.0f + 0.06f * s;
          tRoll = quirkDir * 0.08f * s; tBlush = 0.68f * s; tSmile = 0.78f * s;
          allowAutoBlink = false;
        }
      } else {
        tx += lookX; ty += lookY; tRoll += lookRoll;
        if (lookY < -4.0f) { thL += 4; thR += 4; }
      }
      break;
    }

    case M_THINKING: {
      // Strictly curious, NEVER angry (zero slanted lids!): tall eye + raised brow -> "AHA!" idea!
      uint32_t u = age % 5200;
      float side = u < 1400 ? 1 : -1;
      float dip = beat(u, 2740, 2860, 2980);
      float idea = beat(u, 2900, 3140, 4200);
      float drift = sinf(phase(age, 4300));
      if (u < 2840) {
        tx = side * 13 + 2.5f * drift;
        ty = -4 + 2.2f * sinf(phase(age, 2900));
        tRoll = -side * .11f + .02f * drift;
        (side > 0 ? thR : thL) = 74;
        (side > 0 ? thL : thR) = 50;
        raisedBrowSide = side > 0 ? 1 : -1;
        tSmile = -.30f;
        tBounceY = 4.0f * dip;
        tStretch -= 0.09f * dip;
      } else {
        tx = 3 * drift;
        ty = -1 - 7 * idea;
        thL = thR = 68 + 12 * idea;
        twL = twR = 38 + 6 * idea;
        tBounceY = -8.5f * idea;
        tStretch += .14f * idea;
        tSmile = .45f + .55f * idea;
        tBlush = .66f * idea;
        glintBoost = 1.0f + 0.22f * idea;
        leafExtra = 0.36f * idea;
        leafWag = 0.14f * idea * sinf(phase(age, 420));
      }
      tStretch += .026f * sinf(phase(age, 3490));
      break;
    }

    case M_FOCUSED: {
      // Wide awake, curious, and absorbed — ZERO slanted eyelids!
      uint32_t a = now - jobAt;
      if (job == ACT_READ) {
        // Scanning imaginary lines inside the open hardcover book (his left->right = screen right->left!)
        // Plus crisp page-turn follow and adorable curious wide-eyed peek when lifting the book!
        uint32_t cyc = a % 9600;
        float liftBook = beat(cyc, 4200, 4820, 6500);
        float turn1 = (cyc >= 2350 && cyc < 3120) ? (cyc - 2350) / 770.0f : -1.0f;
        float turn2 = (cyc >= 7450 && cyc < 8220) ? (cyc - 7450) / 770.0f : -1.0f;
        float turn = turn1 >= 0.0f ? turn1 : turn2;
        if (turn >= 0.0f) {
          float f = ease(turn), arcH = sinf(f * 3.14159f);
          tx = -13.0f + 26.0f * f;
          ty = 2.0f - 4.0f * arcH;
          tBounceY = -3.0f * arcH;
          tStretch += 0.07f * arcH;
          tSmile = 0.68f;
          leafExtra = 0.18f * arcH;
        } else {
          uint32_t ln = (cyc / 800) % 3, in = cyc % 800;
          float sweep = in < 640 ? ease(in / 640.0f) : 1.0f - ease((in - 640) / 160.0f);
          float span = (cyc / 2400) % 2 == 0 ? 24.0f : 19.0f;
          tx = 12.0f - span * sweep;  // scans left-to-right from Clawdmentine's POV (right-to-left on screen!)
          ty = 4.5f + ln * 1.8f - 3.0f * liftBook;
          tSmile = 0.50f;
        }
        // Curious wide-eyed peek right over the cream page rim when lifting the book!
        // Lift gaze slightly so his full bright eyes peek cleanly OVER the raised book while his mouth tucks behind it.
        ty -= 7.5f * liftBook;
        tBounceY -= 6.0f * liftBook;
        thL += 6.5f * liftBook; thR += 6.5f * liftBook;
        twL += 2.5f * liftBook; twR += 2.5f * liftBook;
        glintBoost = 1.0f + 0.14f * liftBook;
        leafExtra += 0.18f * liftBook;
        tRoll = tx * 0.0040f;
        tBlush = 0.30f + 0.16f * liftBook;
      } else if (job == ACT_EDIT) {
        // Follows the pencil tip across the right-side-up angled notepad (HIS left -> right = screen right -> left!),
        // pausing mid-note to glance up-left thoughtfully while lifting his yellow pencil!
        uint32_t u = a % 7200;
        bool onLine1 = u < 4100;
        float thinkLift = beat(u, 1750, 2120, 2950);
        float back = onLine1 ? (u < 3600 ? 0.0f : ease((u - 3600) / 500.0f))
                             : (u < 6550 ? 0.0f : ease((u - 6550) / 650.0f));
        float trackX = 15.0f;
        if (onLine1) {
          if (u < 1750)      trackX = 15.0f - 21.0f * (u / 1750.0f);
          else if (u < 2950) trackX = -6.0f;
          else if (u < 3600) trackX = -6.0f - 9.0f * ease((u - 2950) / 650.0f);
          else               trackX = -15.0f + 30.0f * back;
        } else {
          uint32_t v = u - 4100;
          trackX = v < 2450 ? (15.0f - 26.0f * (v / 2450.0f)) : (-11.0f + 26.0f * back);
        }
        tx = trackX * (1.0f - thinkLift) + (-10.5f) * thinkLift;
        ty = (5.8f + 0.8f * sinf(phase(a, 540)) - 2.0f * sinf(back * 3.14159f)) * (1.0f - thinkLift) - 5.5f * thinkLift;
        tRoll = (-0.065f + trackX * 0.0026f) * (1.0f - thinkLift) + 0.09f * thinkLift;
        thL += 5.0f * thinkLift; thR -= 3.0f * thinkLift;
        if (thinkLift > 0.45f) raisedBrowSide = -1;
        tSmile = 0.56f - 0.16f * thinkLift;
        leafExtra = 0.14f * thinkLift;
        editTongue = 1.0f - 0.85f * thinkLift;
      } else if (job == ACT_RUN) {
        // Patiently watches the travelling progress light — never celebrates early while still running!
        uint32_t u = a % 2800;
        float w = u < 2000 ? ease(u / 2000.0f) : 1.0f - ease((u - 2000) / 800.0f);
        float breath = sinf(phase(a, 3400));
        tx = -14.0f + 28.0f * w;
        ty = 4.6f - 1.2f * breath;
        tBounceY = -1.6f * breath;
        tStretch += .032f * breath;
        tRoll = tx * .0042f;
        tSmile = .48f;
        tBlush = .28f;
      } else if (job == ACT_SEARCH) {
        float s = clampf(cosf(phase(a, 3600)) * 1.55f, -1, 1);
        tx = 6.5f * s;
        ty = 3.5f + 1.5f * sinf(phase(a, 1800));
        float bigR = clampf(s, 0, 1), bigL = clampf(-s, 0, 1);
        twR += 13 * bigR; thR += 16 * bigR; thL -= 13 * bigR;
        twL += 13 * bigL; thL += 16 * bigL; thR -= 13 * bigL;
        tRoll = .06f * s;
        tSmile = .58f;
        glintBoost = 1.0f + 0.14f * fabsf(s);
        if (bigR > 0.65f) raisedBrowSide = -1;
        else if (bigL > 0.65f) raisedBrowSide = 1;
      } else {
        // Typing on his chunky mechanical keyboard, looking past us at his imaginary monitor!
        // Rhythmic typing -> thoughtful pause & head tilt -> brief fast burst -> confident Enter -> calm focus.
        uint32_t cyc = a % 11520;
        float pause1     = beat(cyc, 1750, 2150, 2950);
        float pause2     = beat(cyc, 8150, 8500, 9200);
        float pause      = fmaxf(pause1, pause2);
        float burstEnv   = beat(cyc, 2920, 3380, 4050);
        float enterAntic = beat(cyc, 4060, 4240, 4410);
        float enterHit   = beat(cyc, 4340, 4470, 4760);

        float tapCycles = cyc / 480.0f + 2.0f * ease((cyc - 2920.0f) / 1130.0f);
        float wave = sinf(tapCycles * 6.28319f);
        float tapActive = (1.0f - pause) * (1.0f - fmaxf(enterAntic, enterHit));

        // Smooth imaginary-monitor gaze scanning left-to-right across varied line lengths
        uint32_t seg = cyc % 1920;
        float scanX, scanY;
        if (seg < 1520) {
          float u = seg / 1520.0f;
          float len = (cyc / 1920) % 2 == 0 ? 25.0f : 20.0f;
          scanX = -13.0f + len * ease(u);
          scanY = 2.6f + 1.5f * ((cyc / 1920) % 2);
        } else {
          float u = (seg - 1520) / 400.0f;
          float prevEnd = (cyc / 1920) % 2 == 0 ? 12.0f : 7.0f;
          scanX = prevEnd + (-13.0f - prevEnd) * ease(u);
          scanY = 3.2f;
        }
        float glanceX    = pause1 >= pause2 ? 11.0f  : -9.5f;
        float glanceY    = pause1 >= pause2 ? -7.0f  : -4.5f;
        float glanceRoll = pause1 >= pause2 ? -0.105f : 0.08f;
        float breath = sinf(phase(a, 3800));

        tx = scanX * (1.0f - pause) + glanceX * pause;
        ty = scanY * (1.0f - pause) + glanceY * pause - 1.1f * breath - 1.8f * enterAntic + 2.5f * enterHit;
        tRoll = (tx * 0.0036f + 0.024f * wave * tapActive * (0.55f + 0.75f * burstEnv)) * (1.0f - pause)
              + glanceRoll * pause - 0.045f * enterHit;
        tBounceY = -1.4f * breath - 1.8f * fabsf(wave) * burstEnv - 2.5f * enterAntic + 3.4f * enterHit;
        tStretch += 0.028f * breath + 0.035f * burstEnv * fabsf(wave) + 0.055f * enterAntic - 0.06f * enterHit;
        thR += 5.5f * pause1;
        thL -= 3.5f * pause1;
        if (pause1 > 0.45f) raisedBrowSide = 1;
        tSmile = 0.50f - 0.16f * pause + 0.12f * burstEnv + 0.16f * enterHit;
        tBlush = 0.30f - 0.06f * pause + 0.14f * burstEnv + 0.12f * enterHit;
        leafExtra = 0.16f * pause1 + 0.12f * burstEnv + 0.15f * enterAntic - 0.16f * enterHit;
        leafWag = 0.09f * wave * tapActive * (0.45f + 0.95f * burstEnv);
      }
      break;
    }

    case M_ALERT: {
      if (age >= 2700) {  // he has said it. Now he waits, and looks up at the badge once a minute.
        float p = phase(now, 5300), check = beat((age % 60000) * .001f, .05f, .68f, 2.25f);
        tBounceY = 2 * sinf(p) - 4 * check;
        tRoll = .042f * sinf(phase(now, 7300)) + .14f * check;
        tStretch = 1 + .024f * sinf(p);
        tx = -8 * check; ty = -7 * check;
        tSmile = .52f + .36f * check;
        tJaw = 5 * check;
        tBlush = .62f;
        leafExtra = .23f * check;
        leafWag = .12f * sinf(p);
        break;
      }
      // Unmistakable across-the-room anticipation hop — whole-number cycle, plump rounded eyes!
      uint32_t cycMs = age % 1350;
      float cyc = cycMs / 1000.0f;
      uint32_t hopIdx = age / 1350;
      float side = (hopIdx & 1) ? -1.0f : 1.0f;
      float calm = age > 30000 ? 0.55f : 1.0f;
      if (cyc < 0.16f) {
        float u = cyc / 0.16f, e = u * u;
        tBounceY = 6.2f * e * calm;
        tStretch = 1.0f - 0.15f * e * calm;
        tRoll = -side * 0.045f * e * calm;
        tSmile = 0.40f;
        leafExtra = -0.18f * e * calm;
      } else if (cyc < 0.56f) {
        float u = (cyc - 0.16f) / 0.40f, arcH = 4.0f * u * (1.0f - u);
        float launch = sinf(u * 3.14159f);
        tBounceY = -12.5f * arcH * calm;
        tStretch = 1.0f + 0.16f * launch * calm;
        tRoll = side * 0.095f * arcH * calm;
        thL = thR = 77; twL = twR = 45;
        tSmile = 0.85f * launch + 0.38f * (1.0f - launch);
        tJaw = 9.0f * launch * calm;
        tBlush = 0.72f;
        glintBoost = 1.16f;
        leafExtra = 0.38f * launch * calm;
        leafWag = side * 0.15f * launch * calm;
      } else if (cyc < 0.74f) {
        float u = (cyc - 0.56f) / 0.18f, sq = sinf(u * 3.14159f);
        tBounceY = 4.0f * sq * calm;
        tStretch = 1.0f - 0.13f * sq * calm;
        tRoll = side * 0.04f * (1.0f - u) * calm;
        tSmile = 0.42f;
      } else {
        float u = (cyc - 0.74f) / 0.61f;
        tBounceY = -1.6f * sinf(u * 6.28319f) * calm;
        tRoll = side * 0.035f * sinf(u * 3.14159f) * calm;
        tSmile = 0.44f;
      }
      break;
    }

    case M_HAPPY: {
      if (cheerNow >= 0) {
        float j = beat(t, .12f, .4f, .76f), lands = beat(t, .57f, .78f, 1.02f);
        tBounceY = 7 * beat(t, 0, .1f, .24f) - 13 * j + 6 * lands;
        tStretch = 1 + .14f * j - .14f * lands;
        tRoll = (cheerNow == 0 ? -.07f : cheerNow == 1 ? .16f : -.21f) * beat(t, .12f, .51f, 1.87f);
        tBlush = .94f; tJaw = 11 * beat(t, .18f, .48f, 1.42f);
        if (cheerNow == 1) wantL = wantR = HEART;
        if (cheerNow == 2) wantL = EYE;
        leafWag = .27f * sinf(t * 8) * j; leafExtra = .45f * j;
        break;
      }
      tJaw = 15.5f * beat(t, .10f, .34f, 1.85f);
      allowAutoBlink = false;
      if (t < 0.14f) {
        float u = t / 0.14f;
        tBounceY = 8.5f * u; tStretch = 1.0f - 0.20f * u; tRoll = -0.06f * u;
        tBlush = 0.72f; leafExtra = -0.25f * u;
      } else if (t < 0.66f) {
        float u = (t - 0.14f) / 0.52f, arcH = 4.0f * u * (1.0f - u);
        tBounceY = -17.0f * arcH; tStretch = 1.0f + 0.20f * sinf(u * 3.14159f);
        tRoll = 0.13f * arcH; tBlush = 1.0f; tSmile = 1.0f;
        leafExtra = 0.42f; leafWag = 0.22f * sinf(u * 9.42f);
      } else if (t < 0.84f) {
        float u = (t - 0.66f) / 0.18f, sq = sinf(u * 3.14159f);
        tBounceY = 5.5f * sq; tStretch = 1.0f - 0.16f * sq; tRoll = 0.04f * (1.0f - u);
        tBlush = 1.0f;
      } else if (t < 1.32f) {
        float u = (t - 0.84f) / 0.48f, arcH = 4.0f * u * (1.0f - u);
        tBounceY = -10.5f * arcH; tStretch = 1.0f + 0.13f * sinf(u * 3.14159f);
        tRoll = -0.10f * arcH; tBlush = 0.96f;
        leafExtra = 0.34f; leafWag = -0.18f * sinf(u * 6.283f);
      } else {
        uint32_t gMs = age - 1320;
        float p1 = phase(gMs, 2600);
        tBounceY = -3.8f * fabsf(sinf(p1));
        tRoll = 0.065f * sinf(p1);
        tStretch = 1.0f + 0.045f * sinf(phase(gMs, 1300));
        tBlush = 0.96f; leafExtra = 0.20f; leafWag = 0.14f * sinf(p1);
        float chuck = beat((gMs % 2600) / 1000.0f, 1.50f, 1.78f, 2.20f);
        if (chuck > 0.01f) { tBounceY -= 5.0f * chuck; tJaw = fmaxf(tJaw, 9.5f * chuck); }
      }
      break;
    }

    case M_DIZZY: {
      allowAutoBlink = false;
      if (t < 0.18f) {
        wantL = wantR = EYE; twL = twR = 48; thL = thR = 78;
        tStretch = 1.22f; tBounceY = -8.5f; mouthO = 7.2f; glintBoost = 0.72f; leafExtra = 0.42f;
      } else {
        uint32_t wMs = age - 180;
        tRoll = -0.15f + 0.11f * sinf(phase(wMs, 2327));
        tx = -4.0f + 5.0f * sinf(phase(wMs, 2856));
        ty = 2.0f + 3.2f * cosf(phase(wMs, 2027));
        tStretch = 1.0f + 0.06f * sinf(phase(wMs, 1745));
      }
      break;
    }

    case M_SLEEPY: {
      allowAutoBlink = false;
      float cyc = (now % 4200) / 4200.0f;
      float b = cyc < 0.42f ? (0.5f - 0.5f * cosf(cyc / 0.42f * 3.14159f))
              : cyc < 0.52f ? 1.0f
                            : (0.5f + 0.5f * cosf((cyc - 0.52f) / 0.48f * 3.14159f));
      // Peaceful slow breath + gentle drowsy head-bob on every 2nd breath!
      float cyc2 = (now % 8400) / 8400.0f;
      float nod = beat(cyc2, 0.54f, 0.70f, 0.88f);
      ty = 13.0f - 4.8f * b;
      tBounceY = -2.0f * b + 6.4f * nod;
      tStretch = 0.94f + 0.095f * b - 0.045f * nod;
      twL = twR = 45.0f - 2.5f * b;
      thL = thR = 17.0f + 4.8f * b;
      tRoll = 0.10f + 0.042f * sinf(phase(now, 11424)) + 0.082f * nod;
      leafExtra = -0.16f * nod;
      // Sweet peaceful resting smile that softens gently with each slow breath (no sleep bubble, no 1px dot!).
      mouthO = 0.0f;
      tSmile = 0.34f + 0.12f * b;
      // Very occasional sleepy ear-like leaf twitch (once every ~9.2s, crisp double flick).
      uint32_t tw = (age + 7750) % 9200;
      if (tw < 420) {
        float u = tw / 420.0f;
        float flick = beat(u, 0.00f, 0.22f, 0.52f) + 0.58f * beat(u, 0.44f, 0.66f, 1.00f);
        leafWag += 0.38f * flick;
        leafExtra += 0.18f * flick;
      }
      float stir = (now % 8500) / 1000.0f;
      if (stir > 7.4f) {
        float u = (stir - 7.4f) / 1.1f;
        tRoll += 0.06f * sinf(u * 3.14159f);
        ty -= 2.2f * sinf(u * 3.14159f);
      }
      break;
    }

    case M_LOVE: {
      allowAutoBlink = false;
      float hb = (age % 1200) / 1200.0f;
      float lub = beat(hb, 0.00f, 0.12f, 0.28f) + 0.65f * beat(hb, 0.24f, 0.36f, 0.54f);
      twL = twR = 56 + 7 * lub; thL = thR = 52 + 7 * lub;
      tStretch = 1.0f + 0.10f * lub;
      tBounceY = -5.0f * lub - 2.2f * fabsf(sinf(phase(age, 2400)));
      tRoll = 0.085f * sinf(phase(age, 2400));
      leafExtra = 0.28f + 0.16f * lub;
      leafWag = 0.14f * sinf(phase(age, 1200));
      break;
    }

    case M_WINK: {
      // Looks at you, winks with a nod and a flying spark, and looks again: did you see it?
      float w = (age % 2100) / 1000.0f, nod = beat(w, .22f, .42f, .80f), hold = beat(w, .16f, .40f, 1.60f);
      bool shut = w > .20f && w < 1.45f;
      if (!shut) wantR = EYE;
      tRoll = 0.03f + 0.13f * hold;
      tBounceY = 6.0f * nod - 3.5f * beat(w, .50f, .72f, 1.10f);
      tStretch = 1.0f - 0.07f * nod;
      thL += 6.0f * hold;
      tSmile = 0.50f + 0.42f * hold; tBlush = 0.45f + 0.40f * hold;
      leafExtra = 0.30f * hold; leafWag = 0.20f * nod;
      winkSpark = beat(w, .30f, .52f, 1.05f);
      winkFly = clampf((w - .30f) / .75f, 0, 1);
      allowAutoBlink = false;
      break;
    }

    case M_ANGRY: {
      // A little kettle: he fills up with air, trembles, and lets it all out in one huff.
      float w = (age % 1900) / 1000.0f;
      float fill = w < 1.0f ? ease(w / .85f) : 1.0f - ease((w - 1.0f) / .16f), huff = beat(w, 1.0f, 1.13f, 1.65f);
      tStretch = 1.0f + 0.10f * fill - 0.17f * huff;
      tBounceY = -5.0f * fill + 7.0f * huff;
      tRoll = -0.03f + 0.05f * fill * sinf(phase(age, 132)) * (w > .45f ? 1.0f : 0.3f);
      tGap -= 2.5f * huff;
      tSmile = -0.52f - 0.34f * huff;
      tBlush = 0.95f * fill + 0.55f * huff;
      tLidL = tLidR = 0.30f + 0.12f * huff;
      tBotL = tBotR = 0.14f + 0.10f * fill;
      leafExtra = -0.30f * fill + 0.75f * huff;
      break;
    }

    case M_SURPRISED: {
      float pop = t < 0.48f ? sinf(t / 0.48f * 3.14159f) : 0;
      tBounceY = -10.5f * pop;
      tStretch = 1.0f + 0.23f * pop + 0.025f * sinf(phase(age, 1400));
      mouthO = 7.4f + 2.2f * pop;
      leafExtra = 0.42f;
      break;
    }

    case M_SQUISH: {
      float sq = 0.5f + 0.5f * sinf(phase(age, 1500));
      tStretch = 0.88f + 0.08f * sq; tBounceY = 2.5f * (1 - sq);
      tRoll = 0.05f * sinf(phase(age, 2600));
      break;
    }

    case M_SAD: {
      // Looks down, sniffs twice, then peeks up at you with big wet eyes.
      float w = (age % 2800) / 2800.0f, sniff = beat(w, .34f, .39f, .46f) + .8f * beat(w, .47f, .52f, .60f);
      float peek = beat(w, .62f, .76f, .98f);
      tx = -7.0f * (1 - peek);
      ty = 14.0f - 6.0f * peek - 3.0f * sniff;
      tRoll = -0.10f + 0.07f * peek;
      tStretch = 0.96f + 0.07f * sniff;
      thL = thR = 58.0f + 9.0f * peek;
      tLidL = tLidR = 0.27f - 0.11f * peek;
      tSmile = -0.62f - 0.28f * peek;
      tBlush = 0.30f;
      glintBoost = 1.10f + 0.30f * peek;
      leafExtra = -0.12f + 0.16f * sniff;
      break;
    }

    case M_DROWSY: {
      // Lids sink, he nearly nods off, catches himself, then has a big yawn.
      uint32_t u = now % 9000;
      float sink = ease(u / 4300.0f) * (u < 4500 ? 1.0f : 0.0f);
      float jolt = beat(u, 4480, 4640, 5300);
      float yawn = beat(u, 6000, 6900, 8100);
      tLidL = tLidR = clampf(0.40f + 0.40f * sink - 0.38f * jolt + 0.34f * yawn, 0.0f, 0.82f);
      ty = 7 + 9 * sink - 9 * jolt - 3 * yawn;
      tRoll = 0.04f + 0.13f * sink - 0.05f * jolt - 0.07f * yawn;
      tStretch = 1 - 0.05f * sink + 0.09f * jolt + 0.07f * yawn;
      tBounceY = -7 * jolt;
      mouthO = 10.5f * yawn;
      leafExtra = -0.20f * sink + 0.30f * jolt;
      allowAutoBlink = u > 4600 && u < 5900;
      break;
    }

    case M_SMUG: {
      // Slides a look sideways and bounces one eyebrow: "that was me."
      float w = (age % 1700) / 1700.0f, brow = beat(w, .16f, .32f, .50f) + beat(w, .44f, .60f, .86f);
      tx += 4.0f * beat(w, .05f, .45f, .95f);
      tRoll = 0.10f + 0.05f * brow;
      thR += 7.0f * brow;
      tLidR = 0.24f - 0.18f * brow;
      tBounceY = -3.0f * brow;
      raisedBrowSide = 1;
      browLift = 6.5f * brow;
      leafExtra = 0.20f * brow;
      break;
    }

    default: break;
  }

  if (aimAmt > 0) {
    tx += (aimX - tx) * aimAmt;
    ty += (aimY - ty) * aimAmt;
  }

  if (danceAmt > 0) {  // one step to each side takes 1.12 s
    float step = sinf(phase(now, 1120)), hop = fabsf(cosf(phase(now, 1120)));
    tx += danceAmt * 13 * step;
    tRoll += danceAmt * 0.17f * step;
    tBounceY += danceAmt * (5 - 15 * hop);
    tStretch += danceAmt * 0.10f * (hop - 0.5f);
    leafWag += danceAmt * 0.16f * step;
  }

  float txL = tx, txR = tx;
  float actOffX = 0, actLeafWind = 0, actLeafYOff = 0, actTongue = 0, actShiver = 0;
  bool actDrawLeaf = true;
  if (aa > 0.01f) {
    tx += (a.gx - tx) * aa;
    ty += (a.gy - ty) * aa;
    txL = tx + a.crossEye * aa;
    txR = tx - a.crossEye * aa;
    tRoll += a.roll * aa;
    tStretch *= 1.0f + (a.stretch - 1.0f) * aa;
    tBounceY += a.bounceY * aa;
    actOffX = a.offsetX * aa;
    twL *= 1.0f + (a.wScale - 1.0f) * aa;
    twR *= 1.0f + (a.wScale - 1.0f) * aa;
    thL *= 1.0f + (a.hScale - 1.0f) * aa;
    thR *= 1.0f + (a.hScale - 1.0f) * aa;
    if (a.lidL >= 0) tLidL += (a.lidL - tLidL) * aa;
    if (a.lidR >= 0) tLidR += (a.lidR - tLidR) * aa;
    if (a.botL >= 0) tBotL += (a.botL - tBotL) * aa;
    if (a.botR >= 0) tBotR += (a.botR - tBotR) * aa;
    if (a.blush >= 0) tBlush += (a.blush - tBlush) * aa;
    if (a.smile > -50) tSmile += (a.smile - tSmile) * aa;
    if (a.jaw > 0) tJaw += (a.jaw - tJaw) * aa;
    if (a.mouthO > 0) mouthO = fmaxf(mouthO, a.mouthO * aa);
    if (a.shape >= 0 && aa > 0.35f) wantL = wantR = (Shape)a.shape;
    if (a.shapeR >= 0 && aa > 0.35f) wantR = (Shape)a.shapeR;
    glintBoost *= 1.0f + (a.glintBoost - 1.0f) * aa;
    leafExtra += a.leafExtra * aa;
    leafWag += a.leafWag * aa;
    actLeafWind = a.leafWind * aa;
    actLeafYOff = a.leafYOffset * aa;
    actDrawLeaf = a.drawLeaf;
    actTongue = clampf(a.tongue * aa, 0, 1);
    actShiver = clampf(a.shiver * aa, 0, 1);
    if (!a.allowBlink) allowAutoBlink = false;
  } else {
    txL = txR = tx;
  }

  int sub = dt > 0.020f ? 2 : 1;
  float hdt = dt / sub;
  bool propWant = cur == M_FOCUSED && shownJob == job;
  for (int s = 0; s < sub; s++) {
    float kL = txL < gxL.v ? 255.0f : 195.0f;
    float kR = txR > gxR.v ? 255.0f : 195.0f;
    wL.to(twL, hdt, 185, 16); wR.to(twR, hdt, 185, 16);
    hL.to(thL, hdt, 185, 16); hR.to(thR, hdt, 185, 16);
    gapS.to(tGap, hdt, 180, 16);
    lidL.to(tLidL, hdt, 210, 18); lidR.to(tLidR, hdt, 210, 18);
    tiltL.to(tTiltL, hdt, 200, 17); tiltR.to(tTiltR, hdt, 200, 17);
    botL.to(tBotL, hdt, 210, 18); botR.to(tBotR, hdt, 210, 18);
    gxL.to(txL, hdt, kL, 21); gyL.to(ty, hdt, 225, 21);
    gxR.to(txR, hdt, kR, 21); gyR.to(ty, hdt, 225, 21);
    rollS.to(tRoll, hdt, 155, 14);
    stretchS.to(tStretch, hdt, 240, 15);
    bounceY.to(tBounceY, hdt, 220, 16);
    blushS.to(tBlush, hdt, 110, 15);
    smileS.to(tSmile, hdt, 190, 16);
    smirkS.to(cur == M_SMUG ? 1.0f : 0.0f, hdt, 190, 24);
    jawS.to(tJaw, hdt, 230, 19);
    float ck = fabsf(cy - centerS.v) > 35.0f ? 420.0f : 230.0f;
    float cd = fabsf(cy - centerS.v) > 35.0f ? 34.0f : 27.0f;
    centerS.to(cy, hdt, ck, cd);
    zoomS.to(k, hdt, 230, 27);
    propS.to(propWant ? 1.0f : 0.0f, hdt, propWant ? 245.0f : 370.0f, propWant ? 20.0f : 34.0f);
  }

  float shakeX = 0, shakeY = 0, shakeRoll = 0;
  if (trauma > 0.001f) {
    trauma -= dt * 1.15f;
    if (trauma < 0) trauma = 0;
    float sh = trauma * trauma;
    shakePhase += dt * 34.0f;
    shakeX = 10.5f * sh * sinf(shakePhase * 1.7f);
    shakeY = 5.5f * sh * sinf(shakePhase * 2.3f);
    shakeRoll = 0.14f * sh * sinf(shakePhase * 1.1f);
  }

  bool needSwap = shapeL != wantL || shapeR != wantR;
  if (!blinking && (needSwap || (allowAutoBlink && (int32_t)(now - nextBlink) > 0))) {
    if (needSwap) { startBlink(now, 0); blinkStage = 2; }
    else {
      uint32_t r = rngNext() % 100;
      startBlink(now, r < 52 ? 0 : r < 74 ? 1 : r < 90 ? 2 : 3);
    }
  }

  float openL = 1.0f, openR = 1.0f;
  if (blinking) {
    uint32_t b = now - blinkAt;
    uint32_t closeMs = blinkKind == 2 ? 135 : (needSwap ? 52 : 65);
    uint32_t openMs  = blinkKind == 2 ? 175 : 115;
    if (blinkStage == 1) {
      if (b < 28) openL = openR = 1.0f + 0.045f * sinf((b / 28.0f) * 3.14159f);
      else { blinkStage = 2; blinkAt = now; b = 0; }
    }
    if (blinkStage == 2) {
      float uL = clampf((float)b / closeMs, 0, 1);
      float uR = blinkKind == 3 ? clampf(((float)b - 24.0f) / closeMs, 0, 1) : uL;
      openL = 1.0f - uL * uL; openR = 1.0f - uR * uR;
      if (uL >= 1.0f && uR >= 1.0f) {
        shapeL = wantL; shapeR = wantR;
        stretchS.vel -= 1.25f;
        blinkStage = 3; blinkAt = now; b = 0;
      }
    }
    if (blinkStage == 3) {
      float uL = clampf((float)b / openMs, 0, 1);
      float uR = blinkKind == 3 ? clampf(((float)b - 22.0f) / openMs, 0, 1) : uL;
      auto easeOpen = [](float u) { return u >= 1.0f ? 1.0f : easeOutCubic(u) + 0.06f * sinf(u * 3.14159f); };
      openL = easeOpen(uL); openR = easeOpen(uR);
      if (uL >= 1.0f && uR >= 1.0f) {
        if (blinkKind == 1) { blinkStage = 4; blinkAt = now; blinkKind = 0; }
        else { blinking = false; blinkStage = 0; stretchS.vel += 0.55f; nextBlink = now + (uint32_t)rnd(1800, 4400); }
      }
    } else if (blinkStage == 4 && b >= 115) {
      blinkStage = 2; blinkAt = now;
    }
  }

  cy = centerS.v;
  k = zoomS.v;

  float shivX = 0, shivY = 0, shivR = 0;
  if (actShiver > 0.02f) {
    float s1 = sinf(phase(now, 118)), s2 = sinf(phase(now, 83));
    shivX = actShiver * (3.6f * s1 + 1.4f * s2);
    shivY = actShiver * (1.2f * s2);
    shivR = actShiver * (0.045f * s1);
  }
  float sy = clampf(stretchS.v, 0.62f, 1.42f);
  float sx = 1.0f / sqrtf(sy);
  float rot = rollS.v + shakeRoll + shivR;
  if (hasBody) rot += frameBody.turn;
  float cs = cosf(rot), sn = sinf(rot);

  float midGx = (gxL.v + gxR.v) * 0.5f;
  float midGy = (gyL.v + gyR.v) * 0.5f;
  float cx = 120.0f + actOffX + (midGx + shakeX + shivX) * k;
  float fcy = cy + (midGy + bounceY.v + shakeY + shivY) * k;
  if (hasBody) {  // the face turns round his middle
    const Body& b = frameBody;
    float dx = cx - 120, dy = (fcy - b.y) * b.squash, c = cosf(b.turn), s = sinf(b.turn);
    cx = b.x + dx * c - dy * s;
    fcy = b.y + dx * s + dy * c;
  }
  liveX = cx; liveY = fcy; liveRoll = rot;

  // One-frame backdrop (sky weather or crown-tucked feather/blossom) drawn right behind his leaf and face.
  if (behind) {
    auto fn = behind;
    behind = nullptr;
    fn();
  }

  // Nested Sunlit Plush Crown drawn behind any raised brows/magnifying glass!
  if ((!idleOk || actDrawLeaf) && (hasBody || zoomS.v > .72f || aimAmt > 0)) {
    leafSpin = idleOk ? a.leafTurn : 0;
    leaf(now, pal, leafExtra, leafWag, actLeafWind, actLeafYOff, (midGy + bounceY.v) * k, actOffX * 0.45f);
    leafSpin = 0;
  }
  hasBody = false;
  if (a.faceless) return pal.mid;
  if (fcy > 292.0f) return pal.mid;  // face hopped completely off below the bottom rim

  // Soft airbrushed multi-ring rosy cheeks!
  if (blushS.v > 0.04f) {
    uint16_t cheekCol = cur == M_HAPPY ? hex(0xFF82AE) : cur == M_ALERT ? hex(0xFF8354) : hex(0xFF7D78);
    uint8_t maxA = cur == M_HAPPY ? 210 : cur == M_ALERT ? 170 : 155;
    uint8_t ba = (uint8_t)clampf(blushS.v * maxA, 0, maxA);
    float bx = (gapS.v + 20.0f) * k * sx;
    float by = (cur == M_ALERT ? 30.0f : 29.0f) * k;
    drawSoftBlush(cx - bx * cs - by * sn, fcy - bx * sn + by * cs, 15.5f * k * sx, 8.8f * k, cheekCol, rot, ba);
    drawSoftBlush(cx + bx * cs - by * sn, fcy + bx * sn + by * cs, 15.5f * k * sx, 8.8f * k, cheekCol, rot, ba);
  }

  float turn = clampf(midGx * 0.0065f, -0.15f, 0.15f);
  float offL = -gapS.v * k * sx + (gxL.v - midGx) * k;
  float offR =  gapS.v * k * sx + (gxR.v - midGx) * k;
  float eLx = cx + offL * cs, eLy = fcy + offL * sn + (gyL.v - midGy) * k;
  float eRx = cx + offR * cs, eRy = fcy + offR * sn + (gyR.v - midGy) * k;

  float blinkWarm = (blinking && blinkKind == 2) ? 0.20f : 0.0f;

  if (shownJob == ACT_SEARCH && propS.v > .06f) {
    float lf = clampf((propS.v - 0.02f) / 0.14f, 0, 1);
    float lr = 42.0f * (0.90f + 0.10f * clampf(propS.v, 0.0f, 1.15f));
    Pt c = lens(now - propAt, eLx, eRx, eLy, eRy, propS.v);
    circle(c.x, c.y, lr, hex(0xFFFDF8), (uint8_t)(72 * lf));
  }

  drawEye(shapeL, eLx, eLy, wL.v * k * sx * (1.0f - turn * 0.45f), hL.v * k * sy * (1.0f - turn),
          openL, lidL.v, tiltL.v, clampf(botL.v + blinkWarm, 0, 0.36f), rot, gxL.v, gyL.v, -1, k, age, glintBoost);
  drawEye(shapeR, eRx, eRy, wR.v * k * sx * (1.0f + turn * 0.45f), hR.v * k * sy * (1.0f + turn),
          openR, lidR.v, tiltR.v, clampf(botR.v + blinkWarm, 0, 0.36f), rot, gxR.v, gyR.v,  1, k, age, glintBoost);

  const uint16_t ink = hex(0x1E1310);
  if (raisedBrowSide != 0) {
    float ex = raisedBrowSide < 0 ? eLx : eRx;
    float ey = raisedBrowSide < 0 ? eLy : eRy;
    float eh = (raisedBrowSide < 0 ? hL.v : hR.v) * k * sy;
    float lift = eh * 0.5f + (11.0f + browLift) * k;
    float bx = ex + lift * sn, by = ey - lift * cs;
    curve(bx, by, 26.0f * k, -6.8f * k, 5.2f * k, ink, rot - raisedBrowSide * 0.14f, 235);
  }

  if (winkSpark > 0.08f) {
    float sxPos = (cur == M_WINK || quirkDir > 0) ? (eRx + 28.0f * k) : (eLx - 28.0f * k);
    float syPos = (cur == M_WINK || quirkDir > 0) ? (eRy - 22.0f * k) : (eLy - 22.0f * k);
    sxPos += 10.0f * winkFly; syPos -= 16.0f * winkFly;  // flies off
    sparkle(sxPos, syPos, (cur == M_WINK ? 14.0f : 11.0f) * k * winkSpark, hex(0xFFF9F2), phase(now, 3200), (uint8_t)(245 * winkSpark));
  }

  if (drawFirefly && ffAlpha > 0.05f) {
    uint8_t fa = (uint8_t)(ffAlpha * 255.0f);
    circle(ffPrevX, ffPrevY, 3.0f, hex(0xFFE57F), (uint8_t)(ffAlpha * 115.0f));
    circle((ffX + ffPrevX) * 0.5f, (ffY + ffPrevY) * 0.5f + 2.0f, 2.2f, hex(0xFFF8EE), (uint8_t)(ffAlpha * 145.0f));
    circle(ffX, ffY, 12.5f, hex(0xFFE57F), (uint8_t)(ffAlpha * 92.0f));
    ellipse(ffX - 4.0f, ffY - 3.6f - 1.6f * ffWing, 4.6f, 2.4f, hex(0xFFF8EE), -0.4f + 0.3f * ffWing, (uint8_t)(ffAlpha * 200.0f));
    ellipse(ffX + 4.0f, ffY - 3.6f + 1.6f * ffWing, 4.6f, 2.4f, hex(0xFFF8EE),  0.4f - 0.3f * ffWing, (uint8_t)(ffAlpha * 200.0f));
    circle(ffX, ffY, 4.0f, hex(0xFFE066), fa);
    circle(ffX - 0.9f, ffY - 0.9f, 1.7f, hex(0xFFFFFF), fa);
  }

  const bool working = cur == M_FOCUSED;
  float mouthDrop = cur == M_ALERT ? 31.0f : (working && job == ACT_SEARCH) ? 40.0f : working ? 26.0f : 31.0f;
  if (actShiver > 0.35f) {
    float mx = cx - mouthDrop * k * sn, my = fcy + mouthDrop * k * cs;
    drawWavyMouth(mx, my, 22.0f * k, 3.2f * k * actShiver, 4.4f * k, ink, rot, phase(now, 210), (uint8_t)(240));
  } else if (jawS.v > 3.0f && smileS.v > .3f) {
    laugh(cx - (mouthDrop - 2) * k * sn, fcy + (mouthDrop - 2) * k * cs, jawS.v, k, rot);
  } else if (mouthO > 1.2f) {
    float mx = cx - 32.0f * k * sn, my = fcy + 32.0f * k * cs;
    ellipse(mx, my, mouthO * 0.85f * k * sx, mouthO * 1.05f * k * sy, ink, rot);
    if (mouthO > 5.0f) ellipse(mx, my + mouthO * 0.34f * k, mouthO * 0.45f * k, mouthO * 0.28f * k, hex(0xFF8392), rot, 190);
  } else if (smirkS.v > 0.01f && smileS.v > 0.05f) {  // a smirk: one corner glides up
    float q = smirkS.v, s = clampf((smileS.v - 0.22f) / 0.78f, 0, 1), ox = 7.0f * q, oy = mouthDrop - 1.5f * q;
    curve(cx + (ox * cs - oy * sn) * k, fcy + (oy * cs + ox * sn) * k, (17 + 13 * s) * k * sx, (5 + 4 * s) * k * sy, 5.2f * k, ink, rot - 0.30f * q);
  } else if (smileS.v > 0.05f) {  // low enough that a wobble never hides the mouth
    float s = clampf((smileS.v - 0.22f) / 0.78f, 0, 1);
    float mx = cx - mouthDrop * k * sn, my = fcy + mouthDrop * k * cs;
    float showT = (working && shownJob == ACT_EDIT && propS.v > 0.35f && editTongue > 0.20f) ? editTongue : actTongue;
    if (showT > 0.15f) {
      float bob = 1.2f * sinf(phase(now, 420)) * showT;
      float tk = k * (0.45f + 0.55f * showT);
      ellipse(mx + 8.5f * k, my + (5.2f * showT + bob) * k, 6.2f * tk, 7.2f * tk, hex(0x7A252E), .28f);
      ellipse(mx + 8.5f * k, my + (4.9f * showT + bob) * k, 5.0f * tk, 6.0f * tk, hex(0xFF7D96), .28f);
      line(mx + 7.5f * k, my + (2.3f * showT + bob) * k, mx + 9.2f * k, my + (6.6f * showT + bob) * k, 1.5f * tk, hex(0xD9546E));
    }
    curve(mx, my, (17 + 13 * s) * k * sx, (5 + 4 * s) * k * sy, 5.2f * k, ink, rot);
    if (moonAmt > .1f && cur == M_SLEEPY) curve(mx, my, (17 + 13 * s) * k * sx, (5 + 4 * s) * k * sy, 6.2f * k * moonAmt, MOONLIT, rot);
  } else if (smileS.v < -0.2f || cur == M_THINKING) {
    float s = clampf(-smileS.v, 0, 1);
    float mx = cx - 34.0f * k * sn, my = fcy + 34.0f * k * cs;
    if (cur == M_DIZZY) {
      drawWavyMouth(mx, my, 24.0f * k, 4.2f * k, 4.6f * k, ink, rot, phase(age, 1208), (uint8_t)(s * 245));
    } else if (cur == M_THINKING) {
      curve(mx + 6 * raisedBrowSide * k, my - 2 * k, 13 * k, 2.5f * k, 4.6f * k, ink, rot - .12f * raisedBrowSide);
    } else {
      // Full ink: a see-through mouth is lost on the real screen.
      float wob = cur == M_SAD ? 1.6f * sinf(phase(now, 330)) * k : 0;
      curve(mx + wob, my + 2.0f * k, 21.0f * k, -(5.0f + 6.0f * s) * k, 5.2f * k, ink, rot, (uint8_t)(clampf(s * 3.0f, 0, 1) * 255));
    }
  }

  if (danceAmt > 0.05f) {  // paws in the air, one after the other
    float wave = sinf(phase(now, 1120));
    for (int i = -1; i <= 1; i += 2) {
      float up = 0.5f + 0.5f * i * wave;
      float px = cx + i * (80 + 5 * up) * k, py = fcy + (44 - 44 * up) * k + 60 * (1 - danceAmt);
      drawPlushPaw(px, py, 11.0f, 13.5f, i * (0.30f + 0.35f * up), k, i > 0, (uint8_t)(255 * danceAmt), 0.4f);
    }
  }

  int8_t want = working ? job : -1;
  if (shownJob != want && propS.v < .06f) {
    shownJob = want;
    propAt = jobAt;
    propS.v = propS.vel = 0;
  }
  if (shownJob >= 0 && propS.v > .06f) drawProp((Activity)shownJob, now - propAt, propS.v, eLx, eRx, eLy, eRy);
  return pal.mid;
}
}  // namespace face
