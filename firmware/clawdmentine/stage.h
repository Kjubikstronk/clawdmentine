// The little stage that his scenes share, by night and by day: a camera that moves back until you
// see all of him, what is behind him, light and shadow, and himself. Only nights.cpp, days.cpp and
// party.cpp use it, and only one scene plays at a time.
#pragma once
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "face.h"
#include "gfx.h"
#include "fast_sin.h"

namespace stage {
using namespace gfx;
constexpr uint16_t INK = hex(0x1E1310), CREAM = hex(0xFFF6EC), GOLD = hex(0xFFE066);

inline float clampf(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }
inline float smooth(float x) { x = clampf(x, 0, 1); return x * x * (3 - 2 * x); }
inline float glide(float t, float a, float b) { return smooth((t - a) / (b - a)); }  // 0 before a, 1 after b
inline float beat(float t, float a, float b, float c, float d) { return fminf(glide(t, a, b), 1 - glide(t, c, d)); }
inline float springy(float u) {
  if (u <= 0) return 0;
  if (u >= 1) return 1;
  float d = 1 - u;
  return 1 - d * d * d * cosf(u * 8.2f);
}
inline float turn(float t, float seconds) { float n = t / seconds; return (n - floorf(n)) * 6.28319f; }
inline uint8_t al(float a) { return (uint8_t)(255 * clampf(a, 0, 1)); }

// ---- The camera ----
// Everything in a scene has its place on the 240 x 240 picture as it looks from far away. zoom is
// 1 there and grows while the camera comes in, until he fills the display and the rest is gone.
struct Camera {
  float hx, hy, k0;         // his middle and size, seen from far away
  float zoom = 1, k = 1;    // k is his size right now, 1 fills the display
  float mx = 120, my = 120; // where his middle is right now
  void set(float x, float y, float size, float far) {
    hx = x; hy = y; k0 = size;
    k = powf(size, far);
    zoom = powf(k / k0, 1.3f);  // the rest moves out of the way a little faster than he comes
    float out = (1 - k) / (1 - k0);
    mx = 120 + (hx - 120) * out;
    my = 120 + (hy - 120) * out;
  }
  float x(float wx) const { return mx + (wx - hx) * zoom; }
  float y(float wy) const { return my + (wy - hy) * zoom; }
  float s(float w) const { return w * zoom; }
};
inline Camera cam;

inline void dot(float x, float y, float r, uint16_t c, uint8_t a = 255) { circle(cam.x(x), cam.y(y), cam.s(r), c, a); }
inline void oval(float x, float y, float rx, float ry, uint16_t c, float rot = 0, uint8_t a = 255) {
  ellipse(cam.x(x), cam.y(y), cam.s(rx), cam.s(ry), c, rot, a);
}
inline void stick(float x0, float y0, float x1, float y1, float w, uint16_t c, uint8_t a = 255) {
  line(cam.x(x0), cam.y(y0), cam.x(x1), cam.y(y1), cam.s(w), c, a);
}
inline void box(float x, float y, float w, float h, float r, uint16_t c, float rot = 0, uint8_t a = 255) {
  roundRect(cam.x(x), cam.y(y), cam.s(w), cam.s(h), cam.s(r), c, rot, -999, 0, a);
}
inline void twinkle(float x, float y, float r, uint16_t c, float rot = 0, uint8_t a = 255) { sparkle(cam.x(x), cam.y(y), cam.s(r), c, rot, a); }
inline void shape(Pt* p, int n, uint16_t c, uint8_t a = 255) {
  for (int i = 0; i < n; i++) p[i] = {cam.x(p[i].x), cam.y(p[i].y)};
  poly(p, n, c, a);
}

// ---- What is behind him: a sky from top to bottom, and up to six round things on it ----
// A round thing is a hill, but it can also be flat, such as a shadow on the floor, and let the sky
// shine through, such as a glow.
struct Hill { float x, y, r, wide; };
struct Paint { uint16_t c; uint8_t a; int8_t only; };  // only: which hill it lies on, -1 for any
constexpr int HILLS = 6;
inline uint16_t skyTop, skyMid, skyLow;
inline uint8_t skyBend;               // where the middle colour is, 0 without one
inline Hill hills[HILLS];
inline Paint paints[HILLS];
inline int hillCount = 0;
inline void (*pattern)(int y, uint16_t* row) = nullptr;  // on the sky and its glow, below the first hill
inline void backdrop(uint16_t top, uint16_t low) { skyTop = top; skyLow = low; skyBend = 0; hillCount = 0; pattern = nullptr; }
inline void backdrop(uint16_t top, uint16_t mid, uint16_t low, uint8_t bend) { backdrop(top, low); skyMid = mid; skyBend = bend; }
// The see-through ones need the same colour under them all along a row: the sky or one hill.
inline void flat(float x, float y, float rx, float ry, uint16_t c, float a = 1, int only = -1) {
  if (hillCount < HILLS && a > .03f) paints[hillCount] = {c, al(a), (int8_t)only}, hills[hillCount++] = {cam.x(x), cam.y(y), cam.s(ry), rx / ry};
}
inline void hill(float x, float top, float r, uint16_t c) { flat(x, top + r, r, r, c); }
// On the last hill. Soft at the edge, darker in the middle.
inline void shadow(float x, float y, float rx, float ry, uint16_t c, float a) {
  int on = hillCount - 1;
  while (on > 0 && paints[on].only >= 0) on--;
  flat(x, y, rx, ry, c, a * .45f, on);
  flat(x, y, rx * .8f, ry * .72f, c, a * .6f, on);
}
inline void span(uint16_t* row, int a, int b, uint16_t c0, uint16_t c1) {
  if (a < 0) a = 0;
  if (b > W) b = W;
  if (a & 1 && a < b) row[a++] = c1;
  uint32_t two = c0 | (uint32_t)c1 << 16;
  for (; a + 1 < b; a += 2) *(uint32_t __attribute__((may_alias))*)(row + a) = two;
  if (a < b) row[a] = c0;
}
inline void blend(uint16_t& p, uint32_t add, uint32_t keep) {  // add is the colour, spread out, times 32 - keep
  uint32_t v = (((p | (uint32_t)p << 16) & 0x07E0F81F) * keep + add) >> 5 & 0x07E0F81F;
  p = (uint16_t)(v | v >> 16);
}
inline uint32_t spread(uint16_t c) { return (c | (uint32_t)c << 16) & 0x07E0F81F; }
inline void veil(uint16_t* row, int a, int b, uint16_t c, uint8_t alpha) {
  if (a >= b) return;
  uint32_t part = (alpha + 4) >> 3, add = spread(c) * part;
  int m = (a + b) >> 1 & ~1;
  uint16_t c0 = row[m], c1 = row[m + 1];
  blend(c0, add, 32 - part);
  blend(c1, add, 32 - part);
  span(row, a, b, c0, c1);
}
// Most of the time only he moves and not the camera. Then every row is where it was in the last
// picture, and all the roots are worked out already.
// Made when the first scene plays: the setup WiFi needs this memory, and no scene plays there.
struct Rows {
  int16_t shadeAt[H];
  uint8_t from[HILLS][H], to[HILLS][H];  // W fits in a byte, and memory is short
  uint16_t skyRow[H][2];
  uint8_t known[H];  // bit 0: shadeAt, bits 1 to 6: the hills, bit 7: skyRow
  float sky[3];      // the last picture
  Hill was[HILLS];
  uint16_t colours[4];
};
inline Rows* rows = nullptr;
// Once for each picture, before behind().
inline void ready() {
  if (!rows && !(rows = (Rows*)calloc(1, sizeof(Rows)))) return;
  auto &sky = rows->sky;
  auto &was = rows->was;
  auto &colours = rows->colours;
  const float now[3] = {cam.hy, cam.my, cam.zoom};
  const uint16_t c[4] = {skyTop, skyMid, skyLow, skyBend};
  uint8_t old = 0;
  if (memcmp(sky, now, sizeof sky)) memcpy(sky, now, sizeof sky), old |= 0x81;
  if (memcmp(colours, c, sizeof c)) memcpy(colours, c, sizeof c), old |= 0x80;
  for (int i = 0; i < hillCount; i++)
    if (memcmp(&was[i], &hills[i], sizeof was[i])) was[i] = hills[i], old |= 2 << i;
  if (old) for (auto& k : rows->known) k &= ~old;
}
inline void behind(int y, uint16_t* row) {
  if (!rows) return span(row, 0, W, skyLow, skyLow);  // no memory left: a plain sky
  Rows& r = *rows;
  auto &shadeAt = r.shadeAt;
  auto &from = r.from, &to = r.to;
  auto &skyRow = r.skyRow;
  auto &known = r.known;
  if (!(known[y] & 1)) {
    known[y] |= 1;
    shadeAt[y] = (int16_t)floorf(clampf((cam.hy + (y - cam.my) / cam.zoom) * (255 / 215.f), -9, 300));
  }
  if (!(known[y] & 0x80)) {
    known[y] |= 0x80;
    static const int8_t D[2][2] = {{-3, 1}, {3, -1}};  // hides the steps between two dark colours
    for (int i = 0; i < 2; i++) {
      int v = shadeAt[y] + D[y & 1][i];
      v = v < 0 ? 0 : v > 255 ? 255 : v;
      skyRow[y][i] = !skyBend ? mix(skyTop, skyLow, v) : v < skyBend ? mix(skyTop, skyMid, v * 255 / skyBend) : mix(skyMid, skyLow, (v - skyBend) * 255 / (256 - skyBend));
    }
  }
  span(row, 0, W, skyRow[y][0], skyRow[y][1]);
  bool done = false;
  for (int i = 0; i < hillCount; i++) {
    if (!(known[y] & 2 << i)) {
      known[y] |= 2 << i;
      const Hill& h = hills[i];
      float d = y + .5f - h.y, w = fabsf(d) < h.r ? sqrtf(h.r * h.r - d * d) * h.wide : -1;
      from[i][y] = w < 0 ? W : (uint8_t)clampf(h.x - w, 0, W);
      to[i][y] = w < 0 ? 0 : (uint8_t)clampf(h.x + w + 1, 0, W);
    }
    int a = from[i][y], b = to[i][y], on = paints[i].only;
    if (a >= b) continue;
    if (paints[i].a > 250) {
      if (pattern && !done) pattern(y, row), done = true;
      span(row, a, b, paints[i].c, paints[i].c);
      continue;
    }
    if (on >= 0 && from[on][y] > a) a = from[on][y];
    if (on >= 0 && to[on][y] < b) b = to[on][y];
    veil(row, a, b, paints[i].c, paints[i].a);
  }
  if (pattern && !done) pattern(y, row);
}
struct Star { uint8_t x, y, r; };  // r in tenths
inline void stars(const Star* s, int n, float t, float a = 1) {
  for (int i = 0; i < n; i++) {
    float glow = .55f + .45f * sinf(turn(t + i * 1.7f, 2.3f + i % 4 * .7f));
    if (s[i].r > 22) twinkle(s[i].x, s[i].y, s[i].r * .1f * (.7f + .5f * glow), i & 1 ? CREAM : GOLD, 0, al((.45f + .5f * glow) * a));
    else dot(s[i].x, s[i].y, s[i].r * .1f, hex(0xCFD6FF), al((.25f + .5f * glow) * a));
  }
}

// ---- Him ----
inline bool hurry = false;  // work is waiting
struct Him {
  face::Act a;
  Mood mood = M_NEUTRAL;
  float kx = 1, ky = 1;      // squashed or puffed up
  float up = 0;              // hops, in the size of the far picture
  float yaw = 0;             // looks to the side with his whole body
  float perk = 0, wag = 0;   // his leaf
  float dark = 0;            // 0 to 1, how little light falls on him
  uint16_t night = hex(0x0B1030);
  float side = 0;            // steps to the side, in the size of the far picture
  uint16_t light = 0;        // light that falls on him from one side,
  float lit = 0;             // how much: above 0 from the right, below from the left
};
// Paints that light on the ball that place() has just drawn.
inline void shine(float x, float y, float kx, float ky, uint16_t c, float amount) {
  const float R = 118;
  bool right = amount > 0;
  int most = (int)(fabsf(amount) * 32 * 16);  // in sixteenths of a step
  int y0 = (int)fmaxf(0, ceilf(y - R * ky)), y1 = (int)fminf(H - 1, y + R * ky);
  uint32_t cs = spread(c);
  float inv = 1 / ky;
  for (int py = y0; py <= y1; py++) {
    float v = (py + .5f - y) * inv, h = R * R - v * v;
    if (h <= 4) continue;
    float w = sqrtf(h) * kx - 1;
    int n = (int)(w * .8f);
    if (n < 2) continue;
    int edge = right ? (int)(x + w) : (int)ceilf(x - w), dir = right ? -1 : 1;
    int part = most * 65536 / (n * n) ;
    int from = edge < 0 ? -edge : 0;
    if (right && edge >= W) from = edge - W + 1;
    static const uint8_t D[2][2] = {{2, 10}, {14, 6}};
    for (int i = from; i < n; i++) {
      int px = edge + dir * i, a = ((n - i) * (n - i) * part >> 16) + D[py & 1][px & 1];
      if (px < 0 || px >= W) break;
      a >>= 4;
      if (!a) break;
      // Not on his eyes, they stay black.
      int red = fb[py * W + px] >> 11;
      if (red < 14) a = a * red >> 5;
      if (a > 31) a = 31;
      blend(fb[py * W + px], cs * a, 32 - a);
    }
  }
}
// Open eyes while his skin keeps the warm dark colour he sleeps in.
inline void awake(Him& h, float open = 1) {
  h.a.shape = 0;
  h.a.wScale = .86f;
  h.a.hScale = 3.5f * open;
}
inline void him(Him& h, uint32_t now, float env, void (*onFace)()) {
  float far = clampf((1 - cam.k) / (1 - cam.k0), 0, 1);
  bool out = cam.k < .985f;
  h.a.amount = fmaxf(env, .02f);  // never quite 0, or his own leaf comes back while this one is out
  h.a.allowBlink = h.a.allowBlink && h.mood == M_NEUTRAL;
  h.a.drawLeaf = !out;
  h.a.leafWag = h.wag;
  h.a.leafExtra = h.perk;
  face::act(h.a);
  if (hurry) h.mood = M_NEUTRAL;
  face::setMood(h.mood, now);
  face::draw(now, 108, 1);
  if (onFace) onFace();
  if (!out) return;
  float kx = cam.k * (1 + (h.kx - 1) * far), ky = cam.k * (1 + (h.ky - 1) * far);
  // He stays on the ground when he's squashed.
  // A cut freezes the hop. Release its vertical offset with the camera,
  // otherwise zooming in magnifies it just before the normal face returns.
  float x = cam.mx + h.side * far * cam.k / cam.k0, y = cam.my - h.up * far * cam.k / cam.k0 + 118 * (cam.k - ky);
  ready();
  place(x, y, kx, ky, h.yaw * far, false, behind, h.night, al(h.dark * far));
  if (fabsf(h.lit) * far > .04f) shine(x, y, kx, ky, h.light, h.lit * far);
  // His leaf grows out of the top once you see him from the outside.
  float base = h.mood == M_SLEEPY ? -.42f : 0, side = 118 * kx * sinf(h.yaw * far) * .10f;
  float ly = y + (-86.5f + (-27) * far) * ky, in = 1 - far;
  if (in > .02f) {
    ellipse(x, ly + 1.9f * ky, 20 * kx, 6.9f * ky, h.mood == M_SLEEPY ? hex(0x2D140C) : hex(0x8C3216), 0, al(.46f * in));
    ellipse(x, ly + ky, 12 * kx, 4 * ky, h.mood == M_SLEEPY ? hex(0x2D140C) : hex(0x8C3216), 0, al(.57f * in));
  }
  face::leafAt(x + side, ly, .96f * cam.k * (1 + .35f * far), clampf(base + h.perk + h.wag, -.7f, .9f), 0, h.a.roll * .5f * far);
}
inline void snore(float x, float y, float t, float a, uint16_t c = hex(0xFFD2C4)) {
  for (int i = 0; i < 3; i++) {
    float f = (t + i * 1.25f) / 3.75f;
    f -= floorf(f);
    float v = (f < .15f ? f / .15f : f > .7f ? (1 - f) / .3f : 1) * a;
    if (v > .1f) text(FONT_S, cam.x(x + 20 * f + 5 * sinf(f * 6.28f)), cam.y(y - 36 * f), f > .55f ? "Z" : "z", c, CENTER, al(v));
  }
}
}  // namespace stage
