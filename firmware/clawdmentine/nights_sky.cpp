// The nights under his own sky: a star falls on his leaf, sheep jump over him, he turns over, and
// the morning comes.
#include "night_scenes.h"
#include <math.h>
#include <stdlib.h>
#include "face.h"
#include "gfx.h"
#include "fast_sin.h"
using namespace gfx;

namespace {
const uint16_t INK = hex(0x1E1310), CREAM = hex(0xFFF6EC), GOLD = hex(0xFFE066), GLOW = hex(0xFFC860);

float clampf(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }
float lerpf(float a, float b, float t) { return a + (b - a) * t; }
float smooth(float x) { x = clampf(x, 0, 1); return x * x * (3 - 2 * x); }
float phase(uint32_t now, uint32_t period) { return (now % period) * 6.28319f / period; }
float beat(float t, float a, float b, float c, float d) {
  return t <= a || t >= d ? 0 : t < b ? smooth((t - a) / (b - a)) : t <= c ? 1 : 1 - smooth((t - c) / (d - c));
}
// Swings around 0 and calms down: 1 at the start.
float wobble(float t, float speed, float calm) { return t < 0 ? 0 : cosf(t * speed) * clampf(1 - t * calm, 0, 1); }
struct Key { float t, v; };
template <int N> float keys(const Key (&k)[N], float t) {
  if (t <= k[0].t) return k[0].v;
  for (int i = 1; i < N; i++)
    if (t < k[i].t) return lerpf(k[i - 1].v, k[i].v, smooth((t - k[i - 1].t) / (k[i].t - k[i - 1].t)));
  return k[N - 1].v;
}
uint8_t al(float a) { return (uint8_t)(255 * clampf(a, 0, 1)); }

// ---- His sky ----
// He fills it himself, one star an hour. The eight of them, in the order he gets them,
// turn out to be a smiling face with a leaf. It only shows towards the morning.
const Pt SPOT[8] = {{97, 54}, {147, 37}, {133, 81}, {119, 37}, {169, 54}, {134, 12}, {112, 72}, {154, 72}};

// What the sky looks like in this picture. face::draw calls sky() without any arguments.
struct {
  int stars = 0;        // how many are up there
  float in = 0;         // they come out one after the other, 0..1
  float dawn = 0;       // 0 night, 1 first light
  float wave = -1;      // a twinkle that runs through all of them
  float gone = 0;       // 0..8, they go out one by one
  int gap = -1;         // where the next one belongs
  float gapA = 0;
  float drawn = 0, line = 0;  // how much of the smile's line is there, and how strong
  float wink = 0;
  uint32_t now = 0;
} up;

void star(float x, float y, float r, float rot, uint16_t c, uint8_t a = 255) {
  if (r < 1) return;
  Pt p[10];
  for (int i = 0; i < 10; i++) {
    float an = rot + i * .628319f, q = i & 1 ? r * .56f : r;
    p[i] = {x + q * sinf(an), y - q * cosf(an)};
  }
  poly(p, 10, c, a);
}

void sky() {
  // Dark blue down to plum. Two rounded shades per row, or 16 bits would show stripes.
  const float d = up.dawn;
  const float top[3] = {lerpf(9, 62, d), lerpf(12, 74, d), lerpf(34, 128, d)};
  const float low[3] = {lerpf(44, 236, d), lerpf(32, 150, d), lerpf(74, 118, d)};
  int c[3], step[3];
  for (int i = 0; i < 3; i++) c[i] = (int)(top[i] * 256), step[i] = (int)((low[i] - top[i]) * 256 / 215);
  static const uint8_t BAYER[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
  for (int y = 0; y < H; y++) {
    uint32_t two[2];
    uint16_t px[4];
    for (int x = 0; x < 4; x++) {
      int b = BAYER[y & 3][x], r = (c[0] >> 8) + b / 2, g = (c[1] >> 8) + b / 4, l = (c[2] >> 8) + b / 2;
      px[x] = (uint16_t)((r > 255 ? 255 : r) >> 3 << 11 | (g > 255 ? 255 : g) >> 2 << 5 | (l > 255 ? 255 : l) >> 3);
    }
    two[0] = px[0] | (uint32_t)px[1] << 16;
    two[1] = px[2] | (uint32_t)px[3] << 16;
    uint32_t* row = (uint32_t*)(fb + y * W);
    for (int x = 0; x < W / 2; x += 2) row[x] = two[0], row[x + 1] = two[1];
    if (y < 215) for (int i = 0; i < 3; i++) c[i] += step[i];
  }
  // Far away stars, single pixels that twinkle.
  static const uint8_t FAR[14][2] = {{30, 96}, {44, 128}, {22, 140}, {80, 24}, {196, 40}, {214, 84}, {204, 118}, {222, 132}, {186, 92}, {92, 90}, {60, 160}, {186, 146}, {36, 68}, {176, 18}};
  for (int i = 0; i < 14; i++) {
    float tw = .5f + .5f * sinf(phase(up.now, 2300 + i * 370) + i);
    uint8_t a = al((.25f + .55f * tw) * (1 - d));
    int x = FAR[i][0], y = FAR[i][1];
    for (int k = 0; k < (i % 3 ? 1 : 2); k++) fb[y * W + x + k] = mix(fb[y * W + x + k], CREAM, a);
  }
  if (up.drawn > 0) {
    static const uint8_t SMILE[5] = {0, 6, 2, 7, 4};
    for (int i = 0; i < 4; i++) {
      float u = clampf(up.drawn * 4 - i, 0, 1);
      Pt a = SPOT[SMILE[i]], b = SPOT[SMILE[i + 1]];
      if (u > 0) line(a.x, a.y, lerpf(a.x, b.x, u), lerpf(a.y, b.y, u), 1.6f, GOLD, al(.55f * up.line));
    }
  }
  for (int i = 0; i < up.stars; i++) {
    float in = clampf(up.in * (up.stars + 2) - i, 0, 1), out = clampf(up.gone - i, 0, 1);
    float hit = up.wave < 0 ? 0 : clampf(1 - fabsf(up.wave - i) * .8f, 0, 1);
    float r = (5.4f + .8f * sinf(phase(up.now, 1900 + i * 230)) + 3.4f * hit) * smooth(in) * (1 - smooth(out)) * (i == 1 ? 1 - .8f * up.wink : 1);
    star(SPOT[i].x, SPOT[i].y, r, .12f * sinf(phase(up.now, 5300 + i * 410)), hit > .3f ? CREAM : GOLD);
    if (out > 0 && out < 1)  // each one goes out with a tiny puff
      for (int k = 0; k < 4; k++) circle(SPOT[i].x + 12 * out * cosf(k * 1.571f + .4f), SPOT[i].y + 12 * out * sinf(k * 1.571f + .4f), 1.8f * (1 - out), CREAM);
  }
  if (up.gap >= 0 && up.gapA > .05f)  // an empty place, dotted
    for (int k = 0; k < 7; k++) {
      float an = k * .8976f + phase(up.now, 6000);
      circle(SPOT[up.gap].x + 7.5f * cosf(an), SPOT[up.gap].y + 7.5f * sinf(an), 1.3f, CREAM, al(up.gapA * .85f));
    }
  // The soft hill he sits on, with light from the moon along its edge.
  ellipse(120, 302, 178, 96, mix(hex(0x5B4A7E), hex(0xF3B48C), al(d)));
  ellipse(121, 304, 178, 96, mix(hex(0x3B2D5A), hex(0x8E5A6A), al(d)));
}

// From his normal size (0) to the little one on the hill (1).
const float SMALL_R = 66, SMALL_Y = 165;
face::Body small(float z) {
  face::Body b;
  b.r = lerpf(122, SMALL_R, z);
  b.y = lerpf(120, SMALL_Y, z);
  b.around = sky;
  return b;
}

// ---- Star: one falls on his leaf, and he flicks it back up ----
const float FALL = 1.55f, CATCH = 2.35f, FLICK = 6.15f, HOME = 6.95f;
float leafBend(float t) {
  static const Key K[] = {{CATCH - .02f, 0}, {CATCH + .12f, .72f}, {2.7f, .3f}, {2.95f, .5f}, {3.2f, .42f}, {5.1f, .42f}, {5.75f, .86f}, {FLICK, .9f}, {FLICK + .07f, -.55f}};
  if (t > FLICK + .07f) return -.55f * wobble(t - FLICK - .07f, 19, .85f);
  return keys(K, t) + (t > 5.5f && t < FLICK ? .035f * sinf(t * 75) : 0);
}
Mood starPose(const nights::Show& s, float t, face::Act& a, face::Body& b) {
  float z = smooth(t / 1.4f) * (1 - smooth((t - 10.1f) / 1.4f));
  b = small(z);
  b.leafBend = leafBend(t);
  up.stars = s.stars + (t >= HOME);
  up.in = clampf((t - .5f) / 1.1f, 0, 1);
  up.gap = t < HOME ? s.stars : -1;
  up.gapA = beat(t, 3.5f, 3.8f, HOME - .1f, HOME) * (.65f + .35f * sinf(t * 7));
  up.wave = t > HOME && t < HOME + 1.7f ? (t - HOME) * 7.5f - 1 : -1;
  if (s.asleep && (t < CATCH + .1f || t > 9.5f)) return M_SLEEPY;

  a.amount = s.asleep ? 1 : smooth(t / .5f) * (1 - smooth((t - 10.9f) / .6f));
  a.allowBlink = t > 2.9f && t < 5;
  a.smile = .5f;
  a.blush = .4f;
  a.gy = 3;
  if (t < CATCH) {  // awake: he looks around, then follows it down
    a.gx = t < FALL ? 12 * sinf(t * 2.4f) : 16;
    a.gy = t < FALL ? -9 : -15;
  } else if (t < 5) {
    float bump = wobble(t - CATCH, 16, 1.6f);
    a.bounceY = 7 * bump;
    a.stretch = 1 - .13f * bump;
    bool wow = t < 3.2f, there = t > 3.7f && t < 4.45f;  // at the star, at the gap, at the star
    a.gx = there ? lerpf(0, 6, up.gap >= 0 && SPOT[up.gap].x > 120) + (SPOT[s.stars & 7].x < 120 ? -9 : 0) : 13;
    a.gy = there ? -17 : -12;
    a.hScale = wow ? 1.12f : 1.04f;
    a.mouthO = wow ? 7 : 0;
    a.roll = there ? -.07f : .09f;
    a.glintBoost = 1.15f;
    a.warmGlow = .28f;
  } else if (t < FLICK) {  // an idea: down he goes
    float d = smooth((t - 5.05f) / .7f);
    a.stretch = 1 - .15f * d;
    a.bounceY = 9 * d;
    a.gx = 10;
    a.gy = -10 - 4 * d;
    a.lidL = a.lidR = 0.0f;
    a.hScale = 1.0f - 0.14f * d;
    a.wScale = 1.0f + 0.06f * d;
    a.botL = a.botR = .24f * d;
    a.tongue = d;
    a.smile = .6f;
    a.roll = -.1f * d;
    a.warmGlow = .28f;
  } else if (t < 8.6f) {
    float j = t - FLICK, hop = fabsf(sinf(clampf((t - HOME) / 1.0f, 0, 1) * 6.28319f));
    a.stretch = 1 + .16f * wobble(j, 13, 1.5f) + .07f * hop;
    a.bounceY = -13 * beat(j, 0, .12f, .2f, .5f) - 11 * hop;
    a.gx = lerpf(8, (SPOT[s.stars & 7].x - 120) * .25f, smooth(j / .5f));
    a.gy = -16;
    a.shape = t > HOME + .05f && t < HOME + 1.15f ? 1 : -1;
    a.jaw = 9 * beat(t, HOME, HOME + .12f, HOME + .9f, HOME + 1.1f);
    a.smile = .9f;
    a.blush = .8f;
    a.hScale = 1.06f;
    a.warmGlow = .28f * (1 - smooth(j / .4f));
  } else {  // one last look, a yawn
    float yawn = beat(t, 8.75f, 9.2f, 9.45f, 9.9f);
    a.gx = 4 * (1 - yawn);
    a.gy = t < 8.75f ? -13 : 3;
    a.mouthO = 9 * yawn;
    a.stretch = 1 + .09f * yawn;
    if (yawn > .35f) a.shape = 5;
    a.lidL = a.lidR = s.asleep ? .22f * (1 - yawn) : 0;
    a.leafExtra = -.25f * yawn;
    a.roll = .06f * yawn;
  }
  return M_NEUTRAL;
}
void little(float x, float y, float r, float rot, float sad, uint32_t now) {  // the star, close up
  circle(x, y, r * 1.75f, GLOW, 40);
  circle(x, y, r * 1.3f, GLOW, 52);
  star(x, y, r + 1.6f, rot, hex(0xA8641E));
  star(x, y, r, rot, GOLD);
  if (r < 8) return;
  float c = cosf(rot), s = sinf(rot), open = now % 2300 < 130 ? .25f : 1;
  for (int i = -1; i <= 1; i += 2) ellipse(x + i * r * .24f * c, y + i * r * .24f * s - r * .08f * sad, r * .1f, r * .16f * open, INK);
  curve(x - r * .24f * s, y + r * .24f * c, r * .26f, r * (sad > .5f ? -.1f : .13f), 1.5f, INK, rot);
}
void starDraw(const nights::Show& s, float t, uint32_t now, float env) {
  static Pt from = {150, 100};
  const Pt to = SPOT[s.stars & 7];
  float tx, ty;
  face::leafTip(tx, ty);
  Pt on = {tx - 2, ty - 10};
  const float k = env;
  if (t > FALL && t < CATCH) {
    float u = (t - FALL) / (CATCH - FALL), v = u * u * .55f + u * .45f;
    Pt p = {lerpf(236, on.x, v), lerpf(-6, on.y, v)};
    float dx = 236 - on.x, dy = -6 - on.y, tail = .34f * (1 - u * .5f);
    for (int i = 5; i > 0; i--) circle(p.x + dx * tail * i / 5, p.y + dy * tail * i / 5, 4.6f - .7f * i, i < 3 ? GOLD : GLOW, al((1 - i * .16f) * k));
    little(p.x, p.y, 10 * k, u * 5, 0, 1000);
  } else if (t >= CATCH && t < FLICK) {
    from = on;
    float rot = .2f * sinf(phase(now, 1700)) + .4f * wobble(t - CATCH, 14, 1.3f);
    if (k > .3f) little(on.x, on.y, 11 * k, rot, beat(t, 3.3f, 3.5f, 4.6f, 4.8f), now);
    for (int i = 0; i < 5; i++) {  // stardust from the landing
      float d = (t - CATCH) / (.55f + i * .06f);
      if (d < 1) circle(on.x + (i - 2) * 13 * d, on.y - 16 * d * (1.7f - d * 1.5f) + (i & 1) * 5, 2.4f * (1 - d), CREAM);
    }
  } else if (t >= FLICK && t < HOME) {
    auto at = [&](float u) -> Pt {
      u = clampf(u, 0, 1);
      u = 1 - (1 - u) * (1 - u);
      Pt mid = {from.x + 46, (from.y + to.y) * .5f - 34};
      float v = 1 - u;
      return {v * v * from.x + 2 * u * v * mid.x + u * u * to.x, v * v * from.y + 2 * u * v * mid.y + u * u * to.y};
    };
    float u = (t - FLICK) / (HOME - FLICK);
    for (int i = 6; i > 0; i--) {
      Pt q = at(u - i * .05f);
      circle(q.x, q.y, (4.4f - .55f * i) * k, i & 1 ? GOLD : CREAM, al((1 - i * .13f) * k));
    }
    Pt p = at(u);
    little(p.x, p.y, lerpf(11, 6.5f, u) * k, u * 12.566f, 0, 1000);
  } else if (t >= HOME && t < HOME + .6f) {  // it is home
    float d = (t - HOME) / .6f;
    arc(to.x, to.y, 6 + 15 * d, 6 + 15 * d + 2.6f * (1 - d), 0, 360, CREAM, al((1 - d) * k));
    for (int i = 0; i < 6; i++) circle(to.x + (9 + 14 * d) * cosf(i * 1.0472f), to.y + (9 + 14 * d) * sinf(i * 1.0472f), 2 * (1 - d) * k, GOLD);
  }
}

// ---- Sheep: they hop over him, and the third one stays ----
Mood sheepPose(float t, face::Act& a, face::Body& b) {
  b = small(smooth(t / 1.4f) * (1 - smooth((t - 10.6f) / 1.4f)));
  up.stars = 0;
  float on = t - 6.0f, off = t - 9.75f;
  float sit = on > 0 && off < 0 ? 1 : 0;
  b.squash = 1 - .09f * wobble(on, 15, 1.5f) * (on > 0) - .035f * sit + .07f * wobble(off, 15, 2) * (off > 0);
  b.y += (1 - b.squash) * b.r;
  b.leafBend = sit * (.5f + .3f * wobble(on, 15, 1.5f)) - .4f * wobble(off, 17, 1.4f) * (off > 0);
  if (t < 6.35f || t > 8.35f) {
    // Every sheep that passes ruffles his leaf, and makes him smile in his sleep.
    float pass = beat(t, 2.2f, 2.4f, 2.5f, 3.1f) + beat(t, 3.8f, 4.0f, 4.1f, 4.7f);
    a.amount = pass;
    a.gy = 9;
    a.smile = .9f;
    a.blush = .8f;
    a.leafWag = .3f * sinf(t * 21);
    return M_SLEEPY;
  }
  // One eye opens. "Is there a sheep on my head?" Fine, then.
  float peek = beat(t, 6.5f, 6.7f, 7.8f, 8.1f);
  a.amount = 1;
  a.allowBlink = false;
  a.shape = 5;
  a.shapeR = peek > .1f ? 0 : 5;
  a.hScale = peek > .1f ? .78f : .27f;
  a.lidR = 0.0f;
  a.gx = 4 * peek;
  a.gy = 11 - 15 * peek;
  a.roll = .1f - .04f * peek;
  a.smile = t > 7.5f ? .85f : .2f;
  a.blush = t > 7.5f ? .8f : .3f;
  return M_NEUTRAL;
}
// dir is how far it leans, legs 1 is a full gallop, lie 1 has curled up.
void sheep(float x, float y, float s, float lean, float legs, float lie, float shut, uint32_t now) {
  const uint16_t wool = hex(0xE9E0EE), shade = hex(0xA99BC0), dark = hex(0x54436E);
  float c = cosf(lean), n = sinf(lean);
  auto at = [&](float lx, float ly) -> Pt { return {x + (lx * c - ly * n) * s, y + (lx * n + ly * c) * s}; };
  if (lie < .9f)
    for (int i = 0; i < 4; i++) {
      float reach = (i < 2 ? -1 : 1) * 7 * legs + (i & 1 ? 2.5f : -2.5f);
      Pt h = at((i < 2 ? -7 : 7) + (i & 1 ? 2.f : -2.f), 6), f = at((i < 2 ? -7 : 7) + reach, 15.5f * (1 - lie) - 3.5f * legs);
      line(h.x, h.y, f.x, f.y, 3.4f * s, dark);
    }
  static const float PUFF[7][3] = {{-11, 2, 7}, {-7, -6, 7.5f}, {1, -8, 8}, {9, -4, 7}, {9, 4, 6.5f}, {-3, 6, 8}, {0, 0, 10}};
  for (auto& p : PUFF) { Pt q = at(p[0], p[1] + 1.8f); circle(q.x, q.y, p[2] * s + .6f, shade); }
  for (auto& p : PUFF) { Pt q = at(p[0], p[1]); circle(q.x, q.y, p[2] * s, wool); }
  Pt tail = at(-17, -1);
  circle(tail.x, tail.y, 3.4f * s, wool);
  float nod = lie * 3 + .6f * sinf(phase(now, 2100)) * lie;
  Pt ear = at(9, -7 + nod), ear2 = at(20, -8 + nod), head = at(15, -3 + nod), tuft = at(13, -10 + nod);
  ellipse(ear.x, ear.y, 4.6f * s, 2.3f * s, dark, lean - .5f);
  ellipse(ear2.x, ear2.y, 4.2f * s, 2.1f * s, dark, lean + .5f);
  ellipse(head.x, head.y, 6.2f * s, 7.4f * s, dark, lean - .15f);
  circle(tuft.x, tuft.y, 4.6f * s, wool);
  for (int i = 0; i < 2; i++) {
    Pt e = at(13.2f + i * 4.8f, -3.6f + nod);
    if (shut > .5f) curve(e.x, e.y, 3.8f * s, 1.3f * s, 1.3f * s, CREAM, lean);
    else circle(e.x, e.y, 1.6f * s, CREAM);
  }
}
void sheepDraw(float t, uint32_t now, float env) {
  const float s = 1.05f * env;
  if (s < .3f) return;
  const float START[2] = {1.75f, 3.35f};
  for (float at : START) {
    float u = (t - at) / 1.75f;
    if (u <= 0 || u >= 1) continue;
    float x = lerpf(-24, 264, u), y = 196 - 4 * 126 * u * (1 - u);
    sheep(x, y, s, -.62f * cosf(u * 3.14159f), .4f + .6f * sinf(u * 3.14159f), 0, 0, now);
  }
  // The third one is too tired.
  const float seat = 86;
  if (t > 5.05f && t < 6) {
    float u = (t - 5.05f) / .95f;
    sheep(lerpf(-24, 118, u), lerpf(178, seat, u) - 4 * 58 * u * (1 - u), s, -.6f * (1 - u) + .12f * u, 1 - u, 0, 0, now);
  } else if (t >= 6 && t < 9.75f) {
    float lie = smooth((t - 7.5f) / .5f) * (1 - smooth((t - 9.35f) / .3f));
    float y = seat + 6 * wobble(t - 6, 15, 1.5f) + 6 * lie + 1.2f * sinf(phase(now, 4200)) * lie;
    sheep(118, y, s, .05f * sinf(phase(now, 2600)), 0, lie, lie, now);
    if (lie > .5f) {  // its own, smaller z
      float f = ((now + 500) % 1900) / 1900.f;
      text(FONT_S, 146 + 9 * f, 82 - 24 * f, "z", hex(0xE9E0EE), CENTER, al(beat(f, 0, .2f, .6f, 1) * env * lie));
    }
  } else if (t >= 9.75f && t < 10.8f) {
    float u = (t - 9.75f) / 1.05f;
    sheep(lerpf(118, 268, u), seat + 100 * u * u - 4 * 26 * u * (1 - u), s, -.4f + 1.0f * u, 1, 0, 0, now);
  }
}

// ---- Roll: he turns over in his sleep, all the way round, as only a ball can ----
Mood rollPose(float t, face::Act& a, face::Body& b) {
  static const Key TURN[] = {{.3f, 0}, {1.2f, -.3f}, {3.3f, 6.5f}, {4.1f, 6.2f}, {4.7f, 6.28319f}};
  b.turn = keys(TURN, t);
  b.squash = 1;
  b.leafBend = .25f * beat(t, 1.6f, 2.2f, 2.6f, 3.2f) - .2f * beat(t, 3.2f, 3.4f, 3.5f, 4);
  if (t < .3f || t > 4.7f) b.turn = 0;
  a.amount = beat(t, .2f, .7f, 4.6f, 5.3f);
  a.gy = 11;
  a.smile = t > 3.3f ? .8f : .3f;
  a.blush = t > 3.3f ? .7f : .3f;
  a.stretch = 1 + .07f * beat(t, 3.4f, 3.9f, 4.2f, 5.0f);  // a deep, happy sigh
  a.mouthO = 4.5f * beat(t, 1.1f, 1.5f, 1.9f, 2.4f);
  return M_SLEEPY;
}

// ---- Dawn: what he made all night, and then the stars go out ----
Mood dawnPose(const nights::Show& s, float t, face::Act& a, face::Body& b) {
  b = small(smooth(t / 1.4f) * (1 - smooth((t - 9.9f) / 1.4f)));
  up.stars = 8;
  up.in = clampf((t - .4f) / 1.2f, 0, 1);
  up.wave = t > 2.4f && t < 3.7f ? (t - 2.4f) * 8 - 1 : -1;
  up.line = 1 - smooth((t - 4.5f) / .6f);
  up.drawn = up.line > 0 ? smooth((t - 2.5f) / 1.0f) : 0;
  up.wink = beat(t, 3.8f, 3.92f, 4.02f, 4.2f);
  up.dawn = smooth((t - 4.2f) / 3.6f);
  up.gone = clampf((t - 5.2f) * 3.4f, 0, 8);
  if (s.asleep && (t < 1.7f || t > 9.6f)) return M_SLEEPY;
  a.amount = s.asleep ? 1 : smooth(t / .5f) * (1 - smooth((t - 10.7f) / .6f));
  a.allowBlink = true;
  a.smile = .6f;
  a.blush = .5f;
  if (t < 4.3f) {  // it is smiling at him, so he smiles back
    a.gx = 5 * sinf(t * 1.7f);
    a.gy = -16;
    a.hScale = 1.08f;
    a.glintBoost = 1.2f;
    a.shape = t > 3.3f ? 1 : -1;
    a.mouthO = t > 1.9f && t < 2.7f ? 5 : 0;
    a.smile = .95f;
    a.blush = .8f;
    a.roll = .08f * sinf(t * 1.7f);
  } else if (t < 7.7f) {
    int i = (int)clampf(up.gone, 0, 7);
    a.gx = (SPOT[i].x - 120) * .3f;
    a.gy = -15;
    a.smile = .5f;
  } else {
    float yawn = beat(t, 7.8f, 8.4f, 8.8f, 9.4f);
    a.gy = 3 - 6 * yawn;
    a.mouthO = 10.5f * yawn;
    a.shape = yawn > .3f ? 5 : -1;
    a.hScale = yawn > .3f ? .3f : 1;
    a.stretch = 1 + .14f * yawn;
    a.leafExtra = .5f * yawn;
    a.leafWag = .1f * yawn * sinf(t * 25);
    a.lidL = a.lidR = s.asleep && t > 9.2f ? .6f : 0;
  }
  return M_NEUTRAL;
}
}  // namespace

namespace nights {
void drawSky(const Show& s, float t, uint32_t now, float env, bool work, void (*onFace)()) {
  face::Act a;
  face::Body b;
  Mood mood = M_NEUTRAL;
  env = smooth(env);
  up.stars = 0;
  up.in = up.dawn = up.gone = up.gapA = up.drawn = up.wink = 0;
  up.wave = -1;
  up.gap = -1;
  up.now = now;
  float z = smooth(t / 1.4f) * (1 - smooth((t - 10.1f) / 1.4f)), rest = s.asleep ? 1 : 0, dusk = 1;
  switch (s.night) {
    case NIGHT_STARFALL: mood = starPose(s, t, a, b); dusk = lerpf(rest, .8f, z); break;
    case NIGHT_FLOCK: mood = sheepPose(t, a, b); break;
    case NIGHT_ROLL: mood = rollPose(t, a, b); break;
    default:
      mood = dawnPose(s, t, a, b);
      dusk = lerpf(lerpf(s.asleep ? 1 : .8f * smooth(t / 1.4f), 0, smooth((t - 5.0f) / 3.4f)), rest, s.asleep ? smooth((t - 9.4f) / 1.6f) : 0);
  }
  a.amount *= env;
  face::act(a);
  // Without this he is as big as the screen, which is also what is left when work cuts in.
  b.r = lerpf(122, b.r, env);
  b.y = lerpf(120, b.y, env);
  b.squash = lerpf(1, b.squash, env);
  if (b.turn > 3.14159f) b.turn -= 6.28319f;
  b.turn *= env;
  b.leafBend *= env;
  if (b.r < 121.5f || b.turn != 0 || b.leafBend != 0) face::body(b);
  face::setMood(work ? M_NEUTRAL : mood, now);
  face::dusk(dusk * env);
  face::draw(now, 108, 1);
  face::dusk(0);
  if (onFace) onFace();
  if (env < .02f) return;
  if (s.night == NIGHT_STARFALL) starDraw(s, t, now, env);
  if (s.night == NIGHT_FLOCK) sheepDraw(t, now, env);
}
}  // namespace nights
