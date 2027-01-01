// His day, seen from close by: toast for breakfast, a cola that tickles, and a loop along the rim.
// He is a whole ball here (face::body), and the table or the sky is painted around him.
// days.cpp has the other three scenes. night_plan.cpp decides when they come.
#include "night_scenes.h"
#include <math.h>
#include "face.h"
#include "gfx.h"
#include "fast_sin.h"
using namespace gfx;

namespace {
const uint16_t INK = hex(0x1E1310), CREAM = hex(0xFFF6EC), WHITE = hex(0xFFFFFF);
const float PI2 = 6.28319f;

float clampf(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }
float lerpf(float a, float b, float t) { return a + (b - a) * t; }
float smooth(float x) { x = clampf(x, 0, 1); return x * x * (3 - 2 * x); }
float phase(uint32_t now, uint32_t period) { return (now % period) * PI2 / period; }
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

// ---- What all scenes share ----
// This picture, for the painters that face::draw calls without any arguments.
struct { float t = 0, env = 1, s = 1; uint32_t now = 0; } cam;

// A soft wall of light from top to low. Two rounded shades per row, or 16 bits would show stripes.
void wall(uint32_t top, uint32_t low, int to) {
  static const uint8_t BAYER[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
  int c[3], step[3];
  for (int i = 0; i < 3; i++) {
    int a = top >> (16 - 8 * i) & 255, b = low >> (16 - 8 * i) & 255;
    c[i] = a * 256;
    step[i] = (b - a) * 256 / to;
  }
  for (int y = 0; y < to; y++) {
    uint16_t px[4];
    for (int x = 0; x < 4; x++) {
      int b = BAYER[y & 3][x], r = (c[0] >> 8) + b / 2, g = (c[1] >> 8) + b / 4, l = (c[2] >> 8) + b / 2;
      px[x] = (uint16_t)((r > 255 ? 255 : r) >> 3 << 11 | (g > 255 ? 255 : g) >> 2 << 5 | (l > 255 ? 255 : l) >> 3);
    }
    uint32_t p = px[0] | (uint32_t)px[1] << 16, q = px[2] | (uint32_t)px[3] << 16;
    uint32_t* row = (uint32_t*)(fb + y * W);
    for (int x = 0; x < W / 2; x += 2) row[x] = p, row[x + 1] = q;
    for (int i = 0; i < 3; i++) c[i] += step[i];
  }
}
void slab(int y0, int y1, uint16_t c) {
  uint32_t two = c * 0x10001u;
  for (uint32_t *p = (uint32_t*)(fb + y0 * W), *e = (uint32_t*)(fb + y1 * W); p < e; p++) *p = two;
}
void quad(Pt a, Pt b, Pt c, Pt d, uint16_t col, uint8_t alpha = 255) {
  Pt p[4] = {a, b, c, d};
  poly(p, 4, col, alpha);
}
const int TABLE = 204;
void table(uint32_t top, uint32_t edge) {
  slab(TABLE - 12, TABLE + 14, hex(top));
  slab(TABLE + 14, TABLE + 18, hex(edge));
  slab(TABLE + 18, H, mix(hex(edge), INK, 70));
}
void puff(float x, float y, float s, uint16_t c, uint16_t under) {  // a small cloud
  ellipse(x + 1, y + 5 * s, 23 * s, 8 * s, under);
  circle(x - 11 * s, y, 9 * s, c);
  circle(x + 3 * s, y - 5 * s, 12 * s, c);
  circle(x + 15 * s, y + 1 * s, 8 * s, c);
  ellipse(x, y + 4 * s, 22 * s, 6.5f * s, c);
}

// He becomes a small ball at x, y between the times in and out, and fills the screen otherwise.
face::Body small(float t, float out, float r, float x, float y, void (*around)()) {
  float z = smooth(t / 1.2f) * (1 - smooth((t - out) / 1.2f));
  face::Body b;
  b.r = lerpf(122, r, z);
  b.x = lerpf(120, x, z);
  b.y = lerpf(120, y, z);
  b.around = around;
  return b;
}
void squash(face::Body& b, float q) {  // he stays on the ground
  b.squash = q;
  b.y += (1 - q) * b.r;
}
Pt mouth(float down = 31) {
  float x, y, roll;
  face::anchor(x, y, roll);
  return {x - down * cam.s * sinf(roll), y + down * cam.s * cosf(roll)};
}
void crumbs(float d, float x, float y, uint16_t a, uint16_t b) {
  if (d < 0 || d > .8f || cam.env < .5f) return;
  for (int i = 0; i < 7; i++) {
    float vx = (i - 3) * 21, vy = -40 - 19 * (i % 3);
    circle(x + vx * d, y + vy * d + 210 * d * d, (2.7f - (i % 3) * .5f) * (1 - d * .5f), i & 1 ? a : b);
  }
}

// ---- Toast: it goes up, and he has to be under it when it comes down ----
const float POP = 3.5f, BONK = 6.0f, CATCH = 6.75f, BITE[3] = {7.35f, 8.25f, 9.1f};
const Key SHADE[] = {{4.1f, 128}, {4.55f, 62}, {5.0f, 122}, {5.45f, 70}, {5.8f, 90}};
void kitchen() {
  wall(0xBFE6EE, 0xFFF1D2, TABLE - 12);
  // The morning sun in the window, with one cloud that has all the time in the world.
  roundRect(66, 44, 84, 74, 10, hex(0xFFFDF6));
  roundRect(66, 44, 74, 64, 6, hex(0x8FD3F2));
  circle(86, 60, 13, hex(0xFFE27A));
  puff(44 + 9 * sinf(phase(cam.now, 21000)), 40, .62f, WHITE, hex(0xD5EAF5));
  line(66, 12, 66, 76, 3.4f, hex(0xFFFDF6));
  table(0xE9B583, 0xB97945);
}
Mood toastPose(float t, face::Act& a, face::Body& b) {
  const float r = 58;
  b = small(t, 10.5f, r, 80, TABLE + 2 - r, kitchen);
  float chase = keys(SHADE, t - .13f), run = beat(t, 4.1f, 4.3f, 5.8f, 6.0f), z = b.r < 121 ? (122 - b.r) / 64 : 0;
  b.x += z * ((chase - 80) * smooth((t - 4.1f) / .2f) * (1 - smooth((t - 9.6f) / .8f)) + 11 * beat(t, 2.3f, 2.8f, POP, POP + .12f));
  float hop = beat(t, POP, POP + .13f, POP + .17f, POP + .42f), eat = 0, chew = 0;
  for (float at : BITE) {
    eat += beat(t, at - .2f, at - .02f, at + .03f, at + .18f);
    chew += beat(t, at + .08f, at + .18f, at + .55f, at + .68f);
  }
  float wait = beat(t, 1.3f, 1.5f, 2.2f, 2.4f);
  squash(b, 1 + .10f * hop - .13f * wobble(t - BONK, 17, 1.7f) * (t < CATCH) - .11f * wobble(t - CATCH, 17, 1.7f)
              - .05f * wait * fabsf(sinf(t * 9)) + .05f * run * sinf(t * 24) + .035f * chew * sinf(t * 25));
  b.y -= 15 * hop + 5 * run * fabsf(sinf(t * 13));
  b.leafBend = .65f * wobble(t - BONK, 15, 1.2f) * (t > BONK);
  b.turn = .1f * run * sinf(t * 13);

  a.amount = smooth(t / .5f) * (1 - smooth((t - 11.0f) / .6f));
  a.allowBlink = t < 1.3f;
  a.smile = .5f;
  a.blush = .4f;
  if (t < POP) {  // is it ready? Is it ready now?
    float peek = smooth((t - 2.3f) / .5f);
    a.gx = 15 * smooth((t - .6f) / .4f);
    a.gy = 3 - 3 * peek;
    a.roll = .13f * peek;
    a.hScale = 1 + .1f * peek;
    a.lidL = a.lidR = .2f * peek * (1 - beat(t, 3.2f, 3.4f, 9, 10));
    a.tongue = beat(t, 1.4f, 1.6f, 2.2f, 2.4f);
    a.glintBoost = 1.15f;
  } else if (t < CATCH) {
    float up = smooth((t - POP) / .14f), dash = clampf((keys(SHADE, t) - chase) * .5f, -11, 11);
    bool shock = t < 4.1f;
    a.gx = shock ? 9 * (1 - up) : dash;
    a.gy = -17 * up;
    a.hScale = shock ? 1.2f : 1.08f;
    a.wScale = shock ? 1.07f : 1;
    a.mouthO = shock ? 8 : 0;
    a.jaw = shock ? 0 : 13;
    a.smile = shock ? 0 : .9f;
    a.leafExtra = shock ? .5f : 0;
    a.glintBoost = 1.25f;
    if (t > BONK && t < BONK + .3f) a.shape = 4, a.jaw = 0;
  } else if (t < 9.8f) {
    a.gx = 0;
    a.gy = 1 + 2 * eat;
    a.crossEye = t < BITE[0] - .2f ? 4 : 0;
    a.botL = a.botR = .22f;  // the toast pushes his cheeks up, and his eyes stay free
    a.shape = chew > .4f ? 1 : -1;
    a.jaw = 12 * eat;
    a.smile = .8f;
    a.blush = .5f + .45f * chew;
    a.roll = .05f * chew * sinf(t * 12.5f);
    a.leafWag = .2f * chew * sinf(t * 12.5f);
    a.hScale = .92f;
  } else {
    a.shape = t > 9.9f && t < 10.8f ? 1 : -1;
    a.tongue = beat(t, 9.9f, 10.05f, 10.5f, 10.7f);
    a.smile = .95f;
    a.blush = .8f;
    a.leafWag = .12f * sinf(t * 10);
  }
  return M_NEUTRAL;
}
// A slice of toast around x, y. bites come off its upper edge, and three finish it.
void toast(float x, float y, float s, float rot, int bites, float butter) {
  if (bites > 2 || s < .15f) return;
  float cs = cosf(rot), sn = sinf(rot);
  auto at = [&](float a, float b) -> Pt { return {x + (a * cs - b * sn) * s, y + (a * sn + b * cs) * s}; };
  for (int in = 0; in < 2; in++) {
    float w = in ? 14.4f : 17.5f, low = in ? 13.4f : 16.5f, top = -16.5f + 11 * bites + (in ? 3 : 0);
    Pt p[24];
    int n = 0;
    p[n++] = at(-w + 3, low);
    p[n++] = at(-w, low - 3);
    if (!bites) {
      static const Pt CROWN[8] = {{-.93f, -.25f}, {-1.12f, -.5f}, {-1.08f, -.82f}, {-.75f, -1}, {.75f, -1}, {1.08f, -.82f}, {1.12f, -.5f}, {.93f, -.25f}};
      for (auto& c : CROWN) p[n++] = at(c.x * w, c.y * (in ? 13.5f : 16.5f));
    } else {  // three little tooth marks
      top -= in ? 3 : 0;
      for (int i = 0; i <= 12; i++) {
        float u = i / 12.f;
        p[n++] = at(lerpf(-w, w, u), top + 3.4f * fabsf(sinf(u * 9.42478f)));
      }
    }
    p[n++] = at(w, low - 3);
    p[n++] = at(w - 3, low);
    poly(p, n, in ? hex(0xF6CF8E) : hex(0xA9642B));
  }
  if (bites < 2) {
    Pt c = at(1, 5);
    roundRect(c.x, c.y + s, 13 * s, 10 * s, 3 * s, hex(0xE8B23A), rot, -999, 0, al(butter));
    roundRect(c.x, c.y, 12 * s, 9 * s, 2.5f * s, hex(0xFFE88C), rot, -999, 0, al(butter));
  }
}
void toastDraw(float t, float env) {
  float gone = 130 * (1 - env) + 130 * (1 - smooth(t / 1.1f)) + 130 * smooth((t - 10.4f) / .9f);
  float rattle = beat(t, 2.4f, 3.0f, POP - .02f, POP) * 1.5f * sinf(t * 70), jump = 7 * beat(t, POP, POP + .06f, POP + .08f, POP + .25f);
  const float x = 172 + rattle + gone, y = 177 - jump, sink = 2 * wobble(t - POP, 20, 1.5f);
  float bx = keys(SHADE, t);
  if (t > 4.1f && t < BONK) {  // only its shadow is back
    float near = smooth((t - 4.1f) / 1.9f);
    ellipse(bx, TABLE + 3, 9 + 11 * near, 2.5f + 2 * near, hex(0x7A4520), 0, al((.25f + .35f * near) * env));
  }
  if (t < POP + .6f) {
    float u = t - POP;
    if (u < 0) toast(x, y - 25 - 1.4f * sink, 1, 0, 0, 0);
    else toast(x - 26 * u, y - 25 - 470 * u + 170 * u * u, 1, -u * 9, 0, 0);
  }
  roundRect(x, y + 27, 62, 7, 3, hex(0x3E5F63));
  roundRect(x + 1, y + 2, 72, 50, 15, hex(0x3F8C8A));
  roundRect(x - 1, y, 68, 47, 13, hex(0x74C9C0));
  roundRect(x - 4, y - 17, 44, 5, 2.5f, hex(0xC9F1EA));
  roundRect(x, y + 13, 50, 4, 2, hex(0x4FA49E));
  circle(x - 14, y + 1, 6, CREAM);
  float dial = -2 + 2.4f * clampf(t / POP, 0, 1) * (t < POP);
  line(x - 14, y + 1, x - 14 + 4.5f * sinf(dial), y + 1 - 4.5f * cosf(dial), 2, INK);
  circle(x + 12, y + 1, 3.6f, t < POP ? hex(0xFF7A3C) : hex(0x3F8C8A));
  roundRect(x + 36, y + (t < POP ? 8 : -9 + 2 * sink), 9, 7, 3, hex(0x35474A));
  if (t > 1.2f && t < POP + 1.4f)  // warm air
    for (int i = 0; i < 3; i++) {
      float f = fmodf(t * .7f + i * .333f, 1);
      circle(x - 14 + 14 * i + 4 * sinf(f * 6 + i), y - 32 - 26 * f, 2 + 3 * f, WHITE, al(.55f * (1 - f) * smooth(f * 5) * env));
    }
  float lx, ly;
  face::leafTip(lx, ly);
  Pt m = mouth();
  if (t >= BONK - .32f && t < BONK) {
    float u = (t - BONK + .32f) / .32f;
    toast(lerpf(bx + 4, lx - 8, u), lerpf(-30, ly - 14, u * u * .4f + u * .6f), 1.2f * env, u * 4 - 3.7f, 0, 1);
  } else if (t >= BONK && t < CATCH) {  // off his leaf, round once, and in
    float u = (t - BONK) / (CATCH - BONK);
    toast(lerpf(lx - 8, m.x, u) + 210 * u * u * (1 - u), lerpf(ly - 14, m.y + 20, u * u) - 100 * u * (1 - u), lerpf(1.2f, 1.05f, u) * env, .3f + u * 5.98f, 0, 1);
  } else if (t >= CATCH && t < BITE[2]) {
    int n = 0;
    float eat = 0;
    for (float at : BITE) n += t >= at, eat += beat(t, at - .2f, at - .02f, at + .02f, at + .2f);
    toast(m.x, m.y + 20 - 11 * n - 3 * eat + 3 * wobble(t - CATCH, 18, 2), 1.05f * env, .06f * sinf(t * 12.5f) * (t > BITE[0]), n, 1);
  }
  for (float at : BITE) crumbs(t - at, m.x, m.y, hex(0xF6CF8E), hex(0xB87235));
  if (t > BITE[2] && t < 10.4f && env > .5f) circle(m.x + 13, m.y - 1, 2, hex(0xB87235));
}

// ---- Cola: a tiny, cute burp, and it makes him giggle ----
//  1.8 and 3.2 he drinks and sways    4.3 mmm!    5.1 oh? A tiny tickle.    6.65 tiny cute burp (two little bubbles)
//  7.3 ooh, bubbles!    8.0 he giggles    9.6 and one more sip    10.9 happy
const float TICKLE = 5.1f, BURP = 6.65f, AFTER = 7.25f, GIGGLE = 8.0f, AGAIN = 9.6f;
const uint16_t COLA = hex(0x5A2414), FIZZ = hex(0xE9B98A), CAN_RED = hex(0xD92B2B);
float burping(float t) { return beat(t, BURP, BURP + .12f, BURP + .26f, AFTER); }
void lunch() {
  wall(0x8FD6C6, 0xE9F6D8, TABLE - 12);
  // A garland of paper flags swaying peacefully in the gentle breeze.
  for (int i = 0; i < 7; i++) {
    static const uint32_t C[4] = {0xFF8A6B, 0xFFD15C, 0xFFF6EC, 0x6FB8E8};
    float x = 24 + i * 32, y = 30 + 13 * (1 - (i - 3) * (i - 3) / 9.f);
    float sw = 2.6f * sinf(phase(cam.now, 3100) + i * .9f);
    if (i < 6) {
      float y2 = 30 + 13 * (1 - (i - 2) * (i - 2) / 9.f);
      line(x, y, x + 32, y2, 1.6f, hex(0x4B8F80));
    }
    Pt p[3] = {{x - 10, y}, {x + 10, y}, {x + sw, y + 21}};
    poly(p, 3, hex(C[i & 3]));
  }
  table(0xF7D9A8, 0xC98F55);
}
Mood colaPose(float t, face::Act& a, face::Body& b) {
  const float r = 60;
  b = small(t, 11.3f, r, 76, TABLE + 2 - r, lunch);
  float gulp = beat(t, 1.7f, 1.9f, 2.7f, 2.9f) + beat(t, 3.1f, 3.3f, 4.1f, 4.3f) + beat(t, AGAIN, AGAIN + .2f, 10.6f, 10.8f);
  float yum = beat(t, 4.35f, 4.5f, 4.55f, 4.75f) + beat(t, 10.85f, 11.0f, 11.05f, 11.25f);  // a small happy hop
  float full = smooth((t - TICKLE) / (BURP - TICKLE)) * (t < BURP);
  float pre = beat(t, 5.75f, 5.95f, 6.05f, 6.30f);  // one tiny soft tummy tickle
  float out = burping(t);
  float bup = beat(t, BURP, BURP + .09f, BURP + .15f, BURP + .36f);  // tiny polite upward pop
  float after = t - AFTER, giggle = beat(t, GIGGLE, GIGGLE + .15f, 9.0f, 9.25f);
  // Gentle polite motion: tiny puff, soft "bup!" micro-bob, zero violent shake.
  squash(b, 1 + .022f * gulp * sinf(t * 20) + .035f * full + .03f * pre
              - .045f * beat(t, BURP - .16f, BURP - .02f, BURP + .02f, BURP + .10f)
              + .040f * bup - .03f * (after > 0 ? wobble(after, 12, 2.4f) : 0)
              + .03f * giggle * sinf(t * 22) + .05f * yum);
  b.y -= 2.5f * pre + 3.8f * bup + 6 * yum + 2.5f * giggle * fabsf(sinf(t * 11));
  b.turn = -.025f * full + .038f * out + .035f * gulp * sinf(t * 6.3f) + .05f * giggle * sinf(t * 5.5f);
  b.leafBend = -.10f * pre - .18f * out + .16f * (after > 0 ? wobble(after, 11, 2.0f) : 0);

  a.amount = smooth(t / .5f) * (1 - smooth((t - 11.8f) / .6f));
  a.allowBlink = false;
  a.blush = .45f;
  a.smile = .5f;
  if (t < 4.35f) {
    a.gx = 13 * smooth((t - .7f) / .4f);
    a.gy = 4;
    a.shape = gulp > .4f ? 1 : -1;
    a.mouthO = t > 1.5f ? 4 : 0;
    a.hScale = 1 - .14f * smooth((t - 1.2f) / .3f);
    a.botL = a.botR = .16f * smooth((t - 1.2f) / .3f);
    a.blush = .45f + .4f * gulp;
    a.leafWag = .16f * gulp * sinf(t * 10);
    a.roll = .06f;
  } else if (t < TICKLE) {  // mmm!
    a.shape = 1;
    a.tongue = beat(t, 4.4f, 4.5f, 4.85f, 5.0f);
    a.smile = .9f;
    a.blush = .85f;
  } else if (t < BURP) {  // oh? a tiny tickle inside
    float glance = beat(t, TICKLE, TICKLE + .22f, 5.75f, 5.95f);
    float hold = smooth((t - 6.15f) / .35f);
    a.crossEye = 4.2f * glance;
    a.gy = 8 * glance - 2 * hold;
    a.hScale = 1.04f + .08f * pre;
    a.wScale = 1 + .03f * full;
    a.smile = .15f * (1 - hold);
    a.mouthO = 2.6f * hold;
    a.blush = .48f + .32f * full;
    a.botL = a.botR = .14f * hold;
    a.leafExtra = .20f * full;
    a.roll = -.04f * glance;
  } else if (t < AFTER) {  // tiny cute "bup!" with a small round 'o' mouth and rosy cheeks
    a.gx = 3 * out;
    a.gy = -3 * out;
    a.hScale = 1.0f - .10f * out;
    a.botL = a.botR = .22f * out;
    a.mouthO = 6.5f * out;
    a.smile = .15f * (1 - out);
    a.blush = .88f;
    a.leafExtra = .26f * bup;
    a.roll = .05f * out;
  } else if (t < GIGGLE) {  // ooh! He watches his two tiny bubbles float up
    float wow = beat(t, AFTER, AFTER + .15f, 7.8f, GIGGLE);
    a.gx = 8 + 8 * smooth((t - AFTER) / .5f);
    a.gy = -1 - 10 * smooth((t - AFTER) / .5f);
    a.hScale = 1.03f + .11f * wow;
    a.wScale = 1 + .04f * wow;
    a.smile = .55f;
    a.mouthO = 3 * beat(t, AFTER, AFTER + .05f, 7.5f, 7.65f);
    a.blush = .8f;
    a.leafExtra = .25f * wow;
    a.glintBoost = 1.25f;
  } else if (t < 9.25f) {  // that was funny
    a.shape = 1;
    a.jaw = 10 * giggle * (.7f + .3f * fabsf(sinf(t * 11)));
    a.smile = .95f;
    a.blush = .95f;
    a.leafWag = .18f * giggle * sinf(t * 21);
  } else if (t < 10.8f) {  // and one more sip
    float go = smooth((t - 9.25f) / .25f);
    a.gx = 13 * go;
    a.gy = 4 * go;
    a.shape = gulp > .4f ? 1 : -1;
    a.mouthO = t > 9.5f ? 4 : 0;
    a.smile = .7f;
    a.blush = .7f + .25f * gulp;
    a.botL = a.botR = .16f * go;
    a.leafWag = .16f * gulp * sinf(t * 10);
    a.roll = .06f * go;
  } else {  // the best cola of the day
    a.shape = t < 11.5f ? 1 : -1;
    a.smile = .95f;
    a.blush = .9f;
    a.leafExtra = .3f * yum;
    a.leafWag = .12f * (1 - smooth((t - 11.2f) / .5f)) * sinf(t * 14);
  }
  return M_NEUTRAL;
}
void can(float x, float foot, float rot) {  // red, with a label of its own
  const float w = 23, h = 66;
  float cs = cosf(rot), sn = sinf(rot);
  auto at = [&](float a, float b) -> Pt { return {x + a * cs + b * sn, foot + a * sn - b * cs}; };
  auto part = [&](float l0, float r0, float y0, float l1, float r1, float y1, uint16_t c, uint8_t alpha = 255) {
    quad(at(l0, y0), at(r0, y0), at(r1, y1), at(l1, y1), c, alpha);
  };
  auto oval = [&](float a, float b, float rx, float ry, uint16_t c) { Pt p = at(a, b); ellipse(p.x, p.y, rx, ry, c, rot); };
  const uint16_t TIN = hex(0xC9D3DA), SHADE = hex(0x8E9AA6), DARK = hex(0xA51A22);
  oval(0, 3, w - 4, 4.5f, SHADE);
  part(-w + 4, w - 4, 2, -w, w, 8, TIN);
  oval(0, 9, w, 5, CAN_RED);
  part(-w, w, 9, -w, w, h - 9, CAN_RED);
  part(w - 9, w, 8, w - 9, w, h - 9, DARK);
  part(-w, w, h - 9, -w + 5, w - 5, h - 1, hex(0xEF4A42));
  part(w - 9, w, h - 9, w - 11, w - 5, h - 1, CAN_RED);
  oval(0, h, w - 4, 4.6f, SHADE);
  oval(0, h + 1.2f, w - 4, 4.4f, hex(0xE8EEF2));
  oval(0, h + 1, w - 7.5f, 2.8f, TIN);
  oval(3, h + 1.6f, 5, 1.5f, SHADE);
  part(-w + 5, -w + 9, 13, -w + 5, -w + 9, h - 13, hex(0xFF8277));
  // A cream badge with three bubbles on it
  Pt m = at(-1, 36), word = at(-1, 31);
  ellipse(m.x, m.y, 20.5f, 19, CREAM, rot);
  static const Pt B[3] = {{-6, 45}, {1, 48}, {6, 43}};
  for (int i = 0; i < 3; i++) { Pt p = at(B[i].x - 1, B[i].y); circle(p.x, p.y, 2.9f - .5f * i, COLA); circle(p.x - .8f, p.y - .8f, .8f, FIZZ); }
  text(FONT_S, word.x, word.y, "cola", CAN_RED);
}
void colaDraw(float t, float env) {
  float gone = 130 * (1 - env) + 130 * (1 - smooth(t / 1.1f)) + 130 * smooth((t - 11.2f) / .9f);
  float cx = 196 + gone;
  ellipse(cx + 2, TABLE + 1, 27, 4.5f, hex(0xC98F55), 0, 150);
  can(cx, TABLE, 0);

  const float gx = 142 + gone * 1.05f, gy = TABLE + 6, tall = 37;
  static const Key FULL[] = {{1.8f, .90f}, {2.8f, .66f}, {3.2f, .66f}, {4.2f, .40f}, {AGAIN + .1f, .40f}, {10.6f, .14f}};
  float level = keys(FULL, t), half = 13 + 4.5f * level, top = gy - 3 - (tall - 6) * level;
  Pt rim = {gx - 4, gy - tall - 5};
  float sip = beat(t, 1.35f, 1.6f, 4.3f, 4.5f) + beat(t, 9.25f, 9.5f, 10.7f, 10.9f);
  Pt m = mouth(32), tip = {lerpf(rim.x - 12, m.x + 2, sip * env), lerpf(rim.y - 4, m.y, sip * env)};
  quad({gx - 18, gy - tall}, {gx + 18, gy - tall}, {gx + 13, gy}, {gx - 13, gy}, hex(0xF4FFFB), 95);
  line(gx + 5, gy - 6, rim.x, rim.y, 5.4f, CREAM);
  line(rim.x, rim.y, tip.x, tip.y, 5.4f, CREAM);
  for (int i = 0; i < 4; i++) {
    float u = i / 4.f + .06f;
    line(lerpf(gx + 5, rim.x, u), lerpf(gy - 6, rim.y, u), lerpf(gx + 5, rim.x, u + .1f), lerpf(gy - 6, rim.y, u + .1f), 5.4f, hex(0xF0567A));
  }
  bool pull = (t > 1.75f && t < 2.8f) || (t > 3.15f && t < 4.2f) || (t > AGAIN && t < 10.6f);
  if (pull) line(rim.x, rim.y, tip.x, tip.y, 3, COLA);
  else circle(lerpf(rim.x, tip.x, .5f), lerpf(rim.y, tip.y, .5f), 2.7f, hex(0xF0567A));
  quad({gx - half, top}, {gx + half, top}, {gx + 12, gy - 3}, {gx - 12, gy - 3}, COLA, 240);
  line(gx - half + 2, top, gx + half - 2, top, 3.6f, FIZZ);  // foam
  for (int i = 0; i < 5; i++) {  // bubbles go up all the time
    float f = t * (.9f + .13f * i) + i * .37f;
    f -= floorf(f);
    circle(gx - 9 + 4.5f * i + 1.2f * sinf(f * 9 + i), gy - 6 - (tall - 12) * level * f, 1.1f + .5f * (i & 1), FIZZ);
  }
  line(gx - 18, gy - tall, gx - 13, gy, 2.2f, WHITE, 200);
  line(gx + 18, gy - tall, gx + 13, gy, 2.2f, WHITE, 200);
  line(gx - 13, gy, gx + 13, gy, 3.4f, WHITE, 220);
  line(gx - 11.5f, gy - tall + 8, gx - 9, gy - 16, 3, WHITE, 130);

  if (env < .05f) return;
  // Just two tiny, cute bubbles drifting cleanly out past his cheek into the open mint sky and popping gently.
  static const float B_AT[2] = {0.05f, 0.24f}, B_LIFE[2] = {1.50f, 1.32f}, B_R[2] = {4.8f, 3.1f};
  static const float B_DX[2] = {64.0f, 52.0f}, B_DY[2] = {62.0f, 54.0f};
  for (int i = 0; i < 2; i++) {
    float d = t - (BURP + B_AT[i]);
    if (d <= 0 || d >= B_LIFE[i]) continue;
    float u = d / B_LIFE[i], inv = 1.0f - u;
    float easeX = 1.0f - inv * inv * inv;
    float easeY = u * u;
    float r = B_R[i] * smooth(d * 8.5f);
    float x = m.x + 5.0f + B_DX[i] * easeX + 2.2f * sinf(d * 5.6f + i * 2.1f);
    float y = m.y + 1.0f - B_DY[i] * easeY;
    if (u > .88f) {  // delicate tiny pop
      float pf = (u - .88f) / .12f;
      uint8_t pa = al((1.0f - pf) * env);
      for (int k = 0; k < 4; k++) {
        float ang = k * 1.5708f + .4f + i * .6f;
        circle(x + (r + 1.8f + 3.2f * pf) * cosf(ang), y + (r + 1.8f + 3.2f * pf) * sinf(ang), 1.05f, WHITE, pa);
      }
      continue;
    }
    circle(x, y, r + 1.0f, hex(0x9C6B4E), al(.68f * env));
    circle(x, y, r, hex(0xFFF6EA), al(.82f * env));
    circle(x - r * .33f, y - r * .35f, r * .34f, WHITE, al(env));
  }
}

// ---- Loop: he notices he is round, and so is the wooden rim ----
// Two whole loops turn him exactly three times when RIM = 2.5 * LR (true no-slip rolling).
const float RIM = 110.5f, LR = RIM / 2.5f, WAY = RIM - LR;
// Four alternating weighted pendulum swings -> cliffhanger peak -> two full loops -> damped cradle settle at 4*pi.
const Key SWING[] = {
  {2.60f, 0.0f},
  {3.12f, 0.68f},
  {3.84f, -1.32f},
  {4.72f, 1.94f},
  {5.80f, -2.38f},
  {8.98f, 13.42f},
  {9.60f, 12.00f},
  {10.08f, 12.76f},
  {10.48f, 12.56637f},
};

// Physics-shaped track angle: whips fast through the bottom (6 o'clock) and briefly floats lighter across the apex (12 o'clock).
float loopAngle(float t) {
  float u = keys(SWING, t);
  float loopPhase = beat(t, 5.95f, 6.28f, 8.70f, 9.10f);
  return u + 0.24f * loopPhase * sinf(u);
}

float loopVel(float t) {
  return (loopAngle(t + .02f) - loopAngle(t - .02f)) / .04f;
}

float loopSquash(float t, float th, float v) {
  float speed = fabsf(v);
  float ready = beat(t, 2.06f, 2.30f, 2.50f, 2.70f);
  float land = beat(t, .88f, 1.05f, 1.08f, 1.32f);
  float settle = t > 10.35f ? wobble(t - 10.35f, 11.5f, 1.8f) : 0;
  float crouch = beat(t, 11.42f, 11.54f, 11.56f, 11.65f);
  float hop = beat(t, 11.60f, 11.73f, 11.77f, 11.96f);
  float hopLand = t > 11.94f ? wobble(t - 11.94f, 17.0f, 2.6f) : 0;
  // Centripetal + gravity weight aligned with the rim normal (cos(2*th): +1 top/bottom -> wide/flat, -1 sides -> narrow/tall).
  float gPress = clampf(speed * speed * 0.00060f + 0.025f * fmaxf(0.0f, cosf(th)), 0.0f, 0.090f);
  float rolling = beat(t, 2.65f, 2.95f, 9.85f, 10.35f);
  float sq = 1.0f
           - 0.045f * land
           - 0.15f * ready
           - gPress * rolling * cosf(2.0f * th)
           - 0.035f * settle
           - 0.13f * crouch
           + 0.11f * hop
           - 0.09f * hopLand;
  return clampf(sq, 0.82f, 1.13f);
}

void loopAnchor(float t, float z, float sq, float& bx, float& by, float& br, float& th, float& hopY) {
  th = loopAngle(t);
  br = lerpf(122.0f, LR, z);
  float nx = sinf(th), ny = cosf(th);
  float rx = br / sqrtf(sq), ry = br * sq;
  // Exact support distance of the squashed ball along the rim normal so his skin stays tangent to the wooden track!
  float radN = sqrtf(rx * rx * nx * nx + ry * ry * ny * ny);
  float dist = fmaxf(0.0f, RIM - radN);
  hopY = 20.0f * beat(t, 11.60f, 11.75f, 11.77f, 11.98f);
  bx = lerpf(120.0f, 120.0f + dist * nx, z);
  by = lerpf(120.0f, 120.0f + dist * ny - hopY, z);
}

void park() {
  // Sunlit sky with warm horizon band inside the circular park bowl.
  wall(0x49ADEB, 0xDDF4F0, 178);
  slab(178, H, hex(0xE8F6DA));

  // Warm radiant sun (upper-left, matching Clawdmentine's 3D sphere lighting; single compact glow for ESP32-C3 speed).
  circle(74, 62, 22, hex(0xFFF1AA), 76);
  circle(74, 62, 14.5f, hex(0xFFE16A));
  circle(70, 58, 5.8f, hex(0xFFF9D6));

  // Two soft parallax clouds drifting across the sky.
  puff(162 - 14 * sinf(phase(cam.now, 24000)), 80, .88f, WHITE, hex(0xBFE0F0));
  puff(76 + 11 * sinf(phase(cam.now, 17500)), 118, .62f, WHITE, hex(0xC9E6F2));

  // Layered sunlit park hills (soft distant ridge + crisp sunlit crests on foreground hills) & miniature trees for scale.
  ellipse(122, 208, 134, 44, hex(0x88CE9B));
  ellipse(46, 224, 94, 46, hex(0xADE086));
  ellipse(46, 228, 94, 46, hex(0x76C070));
  ellipse(196, 228, 100, 52, hex(0x8FD17A));
  ellipse(196, 232, 100, 52, hex(0x5AA85F));

  // Tiny distant park trees perched on the hills (gives real height thrill at the top of the loop!).
  line(46, 187, 46, 196, 2.6f, hex(0x6C4A32));
  circle(41, 184, 6.2f, hex(0x4E9852));
  circle(51, 185, 5.8f, hex(0x4E9852));
  circle(46, 179, 7.2f, hex(0x68B862));

  line(195, 191, 195, 200, 2.4f, hex(0x66442E));
  circle(191, 188, 5.4f, hex(0x458E4C));
  circle(199, 189, 5.0f, hex(0x458E4C));
  circle(195, 184, 6.2f, hex(0x5CA95A));

  // Sculpted 3D wooden circular ramp: 1 main ring + 2 half-ring bevels (same fast cost as 2 full arcs) + 12 plank joins.
  arc(120, 120, RIM + 1.8f, 123.5f, 0, 360, hex(0xD2793B));
  // Upper-left sunlit bevel (210..390 deg) & lower-right shaded bevel (30..210 deg), aligned cleanly to 30-deg plank seams.
  arc(120, 120, RIM - .5f, RIM + 2.3f, 210, 390, hex(0xFFE7B8));
  arc(120, 120, RIM - .5f, RIM + 2.3f, 30, 210, hex(0x9E4D22));
  for (int i = 0; i < 12; i++) {
    float a = i * (PI2 / 12.0f), c = cosf(a), s = sinf(a);
    line(120 + (RIM + .4f) * s, 120 + (RIM + .4f) * c, 120 + (RIM + 8.5f) * s, 120 + (RIM + 8.5f) * c, 1.6f, hex(0x7D3B1A));
    if ((i & 1) == 0) {
      float a2 = a + PI2 / 24.0f;
      circle(120 + (RIM + 4.8f) * sinf(a2), 120 + (RIM + 4.8f) * cosf(a2), 1.4f, hex(0xFFDBA4));
    }
  }

  // Dynamic tangential contact shadow hugging the wooden rim directly beneath Clawdmentine!
  float z = smooth(cam.t / 1.15f) * (1 - smooth((cam.t - 12.05f) / 1.15f)) * cam.env;
  if (z > .08f) {
    float th = loopAngle(cam.t), v = loopVel(cam.t);
    float sq = loopSquash(cam.t, th, v);
    float hopY = 20.0f * beat(cam.t, 11.60f, 11.75f, 11.77f, 11.98f);
    float air = clampf(1.0f - hopY / 26.0f, .25f, 1.0f);
    float sx = 120.0f + (RIM - 1.2f) * sinf(th);
    float sy = 120.0f + (RIM - 1.2f) * cosf(th);
    float sw = (26.0f + 8.0f * (1.0f - sq)) * z * air;
    float sh = 4.2f * z * air;
    ellipse(sx, sy, sw, sh, hex(0x4B2B18), -th, al(.58f * z * air));
  }
}

Mood loopPose(float t, face::Act& a, face::Body& b) {
  float z = smooth(t / 1.15f) * (1 - smooth((t - 12.05f) / 1.15f));
  float th = loopAngle(t), v = loopVel(t);
  float sq = loopSquash(t, th, v);
  float fast = clampf((fabsf(v) - 1.6f) / 7.8f, 0.0f, 1.0f);
  float hopY = 0;
  loopAnchor(t, z, sq, b.x, b.y, b.r, th, hopY);
  float dizzy = beat(t, 10.05f, 10.30f, 11.08f, 11.38f);
  float dizzyRock = dizzy > .01f ? .085f * dizzy * sinf((t - 10.05f) * 5.8f) : 0.0f;
  b.around = park;
  b.squash = sq;
  b.turn = th * 1.5f + dizzyRock;
  // Expressive trailing leaf lag following rolling speed + gentle settle spring!
  float settleWag = t > 10.40f ? .38f * wobble(t - 10.40f, 12.0f, 1.6f) : 0;
  b.leafBend = clampf(v * .065f, -.68f, .68f) + settleWag;

  float ready = beat(t, 2.06f, 2.30f, 2.50f, 2.70f);
  float apexHang = beat(t, 5.45f, 5.72f, 5.90f, 6.14f);  // breathless cliffhanger peak at 10:30 before launching!
  float blink = beat(t, 11.36f, 11.42f, 11.46f, 11.52f);
  float cheer = beat(t, 11.54f, 11.66f, 12.05f, 12.25f);

  a.amount = smooth(t / .4f) * (1 - smooth((t - 12.55f) / .6f));
  a.allowBlink = false;
  a.smile = .6f;
  a.blush = .5f;
  if (t < 2.08f) {  // traces the round wooden rim up-left, over the top, right... then looks down at his own round belly!
    static const Key X[] = {{.55f, 0}, {.95f, -17}, {1.28f, -8}, {1.52f, 10}, {1.76f, 17}, {1.92f, 0}};
    static const Key Y[] = {{.55f, 0}, {.95f, -4}, {1.28f, -17}, {1.52f, -17}, {1.76f, -4}, {1.92f, 12}};
    float aha = beat(t, 1.85f, 1.95f, 2.05f, 2.12f);
    a.gx = keys(X, t);
    a.gy = keys(Y, t);
    a.roll = clampf(a.gx * 0.0055f, -0.09f, 0.09f);
    a.hScale = 1.07f + .08f * aha;
    a.mouthO = beat(t, 1.02f, 1.15f, 1.62f, 1.80f) * 4.8f;
    a.smile = .55f + .40f * aha;
    a.blush = .45f + .30f * aha;
    a.leafExtra = .30f * aha;
    a.glintBoost = 1.15f + .25f * aha;
  } else if (t < 2.66f) {  // focused cheeky anticipation crouch ("here I go!" looking right toward first push)
    a.gx = 6 * ready;
    a.gy = 3 * ready;
    a.lidL = a.lidR = .22f * ready;
    a.tongue = ready;
    a.smile = .85f;
    a.blush = .68f;
    a.leafExtra = .35f * ready;
    a.leafWag = .18f * ready * sinf(t * 22);
    a.glintBoost = 1.25f;
  } else if (t < 10.05f) {  // swinging higher -> breathless cliffhanger -> pure joy through the double loop!
    a.gx = clampf(v * 2.4f, -13, 13);
    a.gy = -6 * apexHang;
    bool looping = t > 6.08f && t < 9.10f;
    a.shape = (fast > .52f || (looping && fast > .32f)) ? 1 : -1;
    a.jaw = looping ? 7.0f + 7.5f * fast : (t > 4.2f && apexHang < .3f ? 5.5f * fast : 0.0f);
    a.mouthO = 6.2f * apexHang;
    a.hScale = 1.05f + .15f * apexHang;
    a.wScale = 1.0f + .05f * apexHang;
    a.shiver = .22f * apexHang;
    a.smile = .95f;
    a.blush = .68f + .25f * fast;
    a.glintBoost = 1.2f + .25f * fast;
    a.leafExtra = .25f * fast;
  } else if (t < 11.42f) {  // woozy giddy dizzy settle (warm orange face, NEVER M_DIZZY!)
    float d = t - 10.05f;
    a.gx = 13.0f * dizzy * cosf(d * 8.4f);
    a.gy = 7.8f * dizzy * sinf(d * 8.4f);
    a.crossEye = 5.0f * dizzy;
    a.roll = .15f * dizzy * sinf(d * 5.8f);
    a.lidL = .24f * dizzy * (.5f + .5f * sinf(d * 5.2f));
    a.lidR = .24f * dizzy * (.5f - .5f * sinf(d * 5.2f));
    a.hScale = .94f;
    a.mouthO = 4.6f * dizzy;
    a.smile = .18f;
    a.blush = .82f;
    a.leafWag = .18f * dizzy * sinf(d * 6.5f);
  } else {  // crisp snap-awake blink -> joyful celebration hop -> return to calm smile
    a.gx = 0;
    a.gy = -3 * cheer;
    if (blink > .45f) a.shape = 5;
    else if (cheer > .35f && t < 12.15f) a.shape = 1;
    a.jaw = 12.5f * beat(t, 11.58f, 11.68f, 11.98f, 12.14f);
    a.smile = .95f;
    a.blush = .55f + .38f * cheer;
    a.glintBoost = 1.0f + .35f * cheer;
    a.leafExtra = .40f * cheer;
    a.leafWag = .22f * cheer * sinf(t * 24);
  }
  return M_NEUTRAL;
}

void loopDraw(float t, float env) {
  if (env < .05f) return;
  auto star = [&](float x, float y, float r, float rot, uint16_t rimCol, float a) {
    sparkle(x, y, r, rimCol, rot, al(a));
    sparkle(x, y, r * .55f, WHITE, rot, al(a));
  };

  // 1. "Aha!" idea sparkle above his crown when he realizes he's round too!
  float aha = beat(t, 1.88f, 2.00f, 2.12f, 2.30f);
  if (aha > .04f) {
    float lx, ly;
    face::leafTip(lx, ly);
    star(lx + 11, ly - 10, 9.0f * aha, t * 3.0f, hex(0xFFB830), aha * env);
    star(lx + 21, ly - 2, 5.2f * aha, -t * 4.0f, hex(0xFFD248), .90f * aha * env);
  }

  // 2. Smoothly ramped golden & white speed ribbons trailing behind him along the loop!
  float curA = loopAngle(t), v = loopVel(t);
  float rush = smooth((fabsf(v) - 3.6f) / 5.4f) * env;
  if (rush > .04f) {
    static const uint16_t COL[3] = {hex(0xFFD86B), WHITE, hex(0xFFC94D)};
    static const float OFF[3] = {-19.0f, 0.0f, 19.0f};
    static const float THK[3] = {1.6f, 2.4f, 1.5f};
    for (int i = 0; i < 3; i++) {
      float b = loopAngle(t - .13f - .035f * i);
      float lo = fminf(curA, b), hi = fmaxf(curA, b);
      float ahead = LR / WAY * (i == 1 ? 1.02f : .82f);
      if (curA > b) hi -= ahead; else lo += ahead;
      if (hi - lo < .05f) continue;
      if (hi - lo > 2.35f) lo = hi - 2.35f;
      float from = fmodf(180.0f - hi * 57.2958f + 1440.0f, 360.0f);
      float to = from + (hi - lo) * 57.2958f;
      float r = WAY + OFF[i];
      arc(120, 120, r - THK[i], r + THK[i], from, to, COL[i], al(rush * (i == 1 ? .86f : .68f)));
    }
    // Tiny kicked-up sunlit dust motes flying tangentially off the rim at high speed!
    float dir = v >= 0 ? 1.0f : -1.0f;
    for (int i = 0; i < 4; i++) {
      float f = fmodf(t * 3.8f + i * .25f, 1.0f);
      float ta = curA - dir * (.32f + .16f * i);
      float px = 120.0f + (RIM - 3.5f - 8.0f * f) * sinf(ta) - dir * (14.0f * f) * cosf(ta);
      float py = 120.0f + (RIM - 3.5f - 8.0f * f) * cosf(ta) + dir * (14.0f * f) * sinf(ta);
      circle(px, py, (2.6f - .3f * i) * (1.0f - f), i & 1 ? WHITE : hex(0xFFD25A), al(rush * (1.0f - f) * .90f));
    }
  }

  // 3. Apex star-twinkle pop flanking him cleanly in the open blue sky at Loop 1 (7.07s) and Loop 2 (7.94s)!
  float apex1 = beat(t, 6.92f, 7.04f, 7.12f, 7.36f);
  float apex2 = beat(t, 7.80f, 7.91f, 7.98f, 8.20f);
  float apex = fmaxf(apex1, apex2 * .85f);
  if (apex > .04f) {
    star(70, 48, 9.5f * apex, t * 4.5f, hex(0xFFB830), apex * env);
    star(170, 48, 9.5f * apex, -t * 4.5f, hex(0xFFB830), apex * env);
    star(120, 108, 6.2f * apex, t * 3.5f, hex(0xFFD248), .90f * apex * env);
  }

  // 4. Playful 3D orbiting halo of rich golden stars and fresh emerald leaves while woozy!
  float d = t - 10.05f;
  if (d > 0.0f && d < 1.38f) {
    float x, y, roll;
    face::anchor(x, y, roll);
    float s = smooth(d * 5.0f) * (1.0f - smooth((d - 1.08f) / .30f)) * env;
    if (s > .04f) {
      for (int i = 0; i < 5; i++) {
        float an = d * 6.2f + i * (PI2 / 5.0f);
        float sn = sinf(an), cs = cosf(an);
        float depth = .78f + .28f * sn;
        float ox = x + 40.0f * cs, oy = y - 37.0f + 9.0f * sn;
        if (i & 1) {
          star(ox, oy, 7.0f * s * depth, an, sn > 0 ? hex(0xFFB328) : hex(0xD98B1E), s * (.76f + .24f * sn));
        } else {
          ellipse(ox, oy, 6.2f * s * depth, 3.0f * s * depth, sn > 0 ? hex(0x52B83E) : hex(0x327D2C), an, al(s));
        }
      }
    }
  }

  // 5. Crisp golden victory sparkles popping around his joyful celebration hop!
  float joy = beat(t, 11.62f, 11.74f, 11.88f, 12.16f);
  if (joy > .04f) {
    float x, y, roll;
    face::anchor(x, y, roll);
    float spread = smooth((t - 11.62f) / .40f) * 8.0f;
    star(x - 40 - spread, y - 24 - spread * .5f, 8.0f * joy, t * 4.0f, hex(0xFFB830), joy * env);
    star(x + 40 + spread, y - 22 - spread * .5f, 7.4f * joy, -t * 4.0f, hex(0xFFD248), joy * env);
    star(x + 6, y - 46 - spread * .4f, 6.0f * joy, t * 3.0f, hex(0xFFB830), .92f * joy * env);
  }
}


}  // namespace

namespace nights {
void drawPlay(const Show& s, float t, uint32_t now, float env, bool work, void (*onFace)()) {
  face::Act a;
  face::Body b;
  env = smooth(env);
  cam.t = t;
  cam.now = now;
  cam.env = env;
  Mood mood = s.night == DAY_TOAST ? toastPose(t, a, b) : s.night == DAY_COLA ? colaPose(t, a, b) : loopPose(t, a, b);
  a.amount *= env;
  face::act(a);
  // Without this he is as big as the screen, which is also what is left when work cuts in.
  b.x = lerpf(120, b.x, env);
  b.y = lerpf(120, b.y, env);
  b.r = lerpf(122, b.r, env);
  b.squash = lerpf(1, b.squash, env);
  b.turn = remainderf(b.turn, PI2) * env;
  b.leafBend *= env;
  cam.s = b.r / 122;
  if (b.r < 121.5f || b.turn != 0 || b.leafBend != 0) face::body(b);
  face::setMood(work ? M_NEUTRAL : mood, now);
  face::draw(now, 108, 1);
  if (onFace) onFace();
  if (env < .02f) return;
  if (s.night == DAY_TOAST) toastDraw(t, env);
  if (s.night == DAY_COLA) colaDraw(t, env);
  if (s.night == DAY_LOOP) loopDraw(t, env);
}
}  // namespace nights
