// The nights where the camera moves back: candle, sheep, moon, fridge and wish.
#include "night_scenes.h"
#include <math.h>
#include <string.h>
#include "face.h"
#include "gfx.h"
#include "stage.h"
#include "fast_sin.h"
using namespace gfx;
using namespace stage;

namespace {
// ---- Good night: the candle, 9.6 s ----
//  1.6 a big yawn    2.7 he blows, the flame ducks... and comes back, taller than before
//  4.6 what? He fills up like a balloon    6.0 he blows again, and it's dark. Good night.
void candle(float t, uint32_t now, float far, float env, void (*onFace)()) {
  cam.set(94, 140, .46f, far * beat(t, .35f, 1.5f, 8.1f, 9.4f));
  const float OUT = 6.35f;
  float lit = 1 - glide(t, OUT, OUT + .22f);
  float flick = lit * (.94f + .06f * sinf(turn(t, .31f)) * sinf(turn(t, 1.3f)));
  backdrop(mix(hex(0x0B0E26), hex(0x2B1A2E), al(flick)), mix(hex(0x151A3A), hex(0x6A3426), al(flick)));
  hill(120, 192, 460, mix(hex(0x1A1A34), hex(0x7A4528), al(flick)));

  float yawn = beat(t, 1.55f, 2.0f, 2.35f, 2.65f);
  float in1 = beat(t, 2.75f, 3.1f, 3.15f, 3.3f), blow1 = beat(t, 3.2f, 3.3f, 3.6f, 3.75f);
  float puzzled = beat(t, 4.0f, 4.2f, 4.75f, 4.95f), in2 = beat(t, 4.95f, 5.85f, 6.0f, 6.18f), blow2 = beat(t, 6.02f, 6.14f, 6.65f, 6.95f);
  Him h;
  h.yaw = .52f * beat(t, 2.4f, 2.8f, 7.0f, 7.5f);
  h.a.gx = 6 * beat(t, 2.4f, 2.8f, 7.0f, 7.4f);
  h.a.gy = 3 - 5 * puzzled;
  h.a.smile = .3f - .55f * puzzled;
  h.a.blush = .25f + .5f * in2;
  h.a.hScale = 1 + .16f * puzzled - .12f * in2;
  if (t > .6f && t < 2.75f) h.mood = M_DROWSY;  // droopy, never cross
  h.a.lidL = h.a.lidR = .10f * glide(t, .6f, 1.4f) * (1 - glide(t, 2.6f, 2.9f));
  h.a.hScale -= .34f * glide(t, .6f, 1.4f) * (1 - glide(t, 2.6f, 2.9f));
  if (yawn > .3f) h.a.shape = 5;
  h.a.mouthO = 15 * yawn + 8 * fmaxf(blow1, blow2) + 5 * fmaxf(in1, in2);
  h.a.roll = -.10f * yawn + .13f * puzzled;
  if (blow1 > .3f || blow2 > .3f) h.a.shape = 4;
  h.kx = 1 + .05f * in1 + .15f * in2 - .07f * blow2 + .02f * sinf(turn(t, 3));
  h.ky = 1 + .08f * in1 + .19f * in2 - .10f * blow2 + .05f * yawn - .02f * sinf(turn(t, 3));
  h.perk = .35f * puzzled + .5f * in2 - .3f * blow2 - .25f * yawn;
  h.wag = .12f * in2 * sinf(turn(t, .16f));
  h.dark = .10f + .38f * (1 - lit);
  h.a.warmGlow = .35f * lit * glide(t, .3f, 1.3f);
  // In the dark he blinks at you once, content, and he's gone.
  if (t > 7.2f) h.mood = M_SLEEPY, h.a = face::Act(), h.perk = h.wag = 0, h.dark *= 1 - .5f * glide(t, 7.6f, 9.3f);
  him(h, now, env, onFace);

  if (cam.k > .985f) return;
  // The candle, on its little plate.
  const float X = 188, Y = 192;
  uint16_t wax = mix(hex(0x4A4E78), hex(0xFFEFD2), al(flick)), waxD = mix(hex(0x33365C), hex(0xE9B98A), al(flick));
  oval(X, Y + 2, 21, 5.5f, mix(hex(0x262A4E), hex(0xB8683E), al(flick)));
  oval(X, Y, 17, 4, mix(hex(0x30355E), hex(0xE08E58), al(flick)));
  box(X, Y - 18, 17, 36, 4, waxD);
  box(X - 2, Y - 18, 12, 35, 4, wax);
  stick(X - 6, Y - 33, X - 6, Y - 24, 4, wax);
  stick(X + 5, Y - 34, X + 5, Y - 27, 3.5f, waxD);
  stick(X, Y - 36, X + .5f, Y - 42, 2, INK);
  float wind = blow1 * .95f + blow2 * 1.25f, proud = beat(t, 3.75f, 3.95f, 4.5f, 4.9f);
  if (lit > .02f) {
    float sway = 1.6f * sinf(turn(t, .47f)) + 1.1f * sinf(turn(t, .29f)), tall = (18 + 1.5f * sinf(turn(t, .23f)) + 9 * proud) * (1 - .45f * wind) * lit;
    float tipX = X + sway + 20 * wind, tipY = Y - 41 - tall;
    dot(X + 6 * wind, Y - 48, 27 + 5 * proud, hex(0xFFB24A), al(.13f * flick));
    dot(X + 6 * wind, Y - 48, 17 + 3 * proud, hex(0xFFCB6A), al(.20f * flick));
    for (int i = 0; i < 2; i++) {
      float w = (i ? 3.4f : 6.4f) * lit, up = i ? .62f : 1;
      Pt p[8] = {{X, Y - 39}, {X - w * .75f, Y - 41.5f}, {X - w + 2 * wind, Y - 46}, {X - w * .55f + 6 * wind, Y - 46 - tall * .38f * up},
                 {X + (tipX - X) * up, Y - 41 + (tipY - Y + 41) * up}, {X + w * .62f + 8 * wind, Y - 46 - tall * .34f * up}, {X + w + 3 * wind, Y - 46}, {X + w * .75f, Y - 41.5f}};
      shape(p, 8, i ? hex(0xFFF3B8) : hex(0xFFA52E));
    }
  } else {
    float s = t - OUT - .2f;  // a glowing wick, then smoke that curls away
    dot(X + .5f, Y - 42, 1.8f, hex(0xFF6A3A), al(1 - s / 1.1f));
    for (int i = 0; i < 9; i++) {
      float f = s - i * .10f;
      if (f <= 0 || f > 1.9f) continue;
      dot(X + (2 + 7 * f) * sinf(f * 4.2f + .3f), Y - 45 - 34 * f, 2 + 2.6f * f, hex(0x9AA0C8), al(.42f * (1 - f / 1.9f)));
    }
  }
  float puff = fmaxf(blow1, blow2);
  if (puff > .05f)
    for (int i = 0; i < 4; i++) {
      float f = t * 3.1f + i * .37f;
      f -= floorf(f);
      float x = 146 + 26 * f, y = 152 - 3 * f + (i - 1.5f) * (3 + 4 * f);
      stick(x, y, x + 8, y - .5f, 2, CREAM, al(puff * .7f * (1 - f)));
    }
  // The moon shines in once it's dark.
  float moon = 1 - lit;
  if (moon > .02f) {
    static const Star S[5] = {{62, 44, 14}, {92, 26, 26}, {132, 40, 12}, {160, 60, 28}, {112, 58, 10}};
    stars(S, 5, t, moon);
    snore(134, 104, t, glide(t, 7.6f, 8.0f) * (1 - glide(t, 8.4f, 8.9f)));
  }
}

// ---- Counting sheep, 14 s ----
void sheep(float x, float y, float s, int dir, float run, float rot, float loaf, float sleepy) {
  float cs = cosf(rot) * s, sn = sinf(rot) * s;
  auto at = [&](float px, float py) -> Pt { return {x + dir * (px * cs - py * sn), y + px * sn + py * cs}; };
  const uint16_t wool = hex(0xF4EFF6), under = hex(0xB9B4D6), dark = hex(0x3B3154), skin = hex(0x5B4B78);
  for (int i = 0; i < 4 && loaf < .9f; i++) {
    float sw = 5 * sinf(run + (i & 1 ? 3.1416f : 0) + (i > 1 ? .7f : 0)) * (1 - loaf);
    Pt a = at(-8 + i * 5.5f, 6), b = at(-8 + i * 5.5f + sw, 6 + 10 * (1 - loaf));
    stick(a.x, a.y, b.x, b.y, 3.4f * s, i & 1 ? skin : dark);
  }
  static const int8_t PUFF[7][3] = {{-13, 1, 8}, {-7, -7, 8}, {2, -9, 9}, {10, -4, 8}, {8, 4, 8}, {-3, 5, 9}, {-1, -1, 10}};
  for (auto& p : PUFF) { Pt q = at(p[0], p[1] + 2.5f); dot(q.x, q.y, p[2] * s, under); }
  for (auto& p : PUFF) { Pt q = at(p[0], p[1]); dot(q.x, q.y, p[2] * s * .97f, wool); }
  Pt tail = at(-20, -1); dot(tail.x, tail.y, 3.6f * s, wool);
  Pt head = at(17, -4 + 5 * loaf), ear = at(12, -7 + 5 * loaf), eye = at(19, -5.5f + 5 * loaf), nose = at(22.5f, -1.5f + 5 * loaf), top = at(13.5f, -11 + 5 * loaf);
  oval(head.x, head.y, 7.4f * s, 6.4f * s, dark, dir * (.35f + rot));
  oval(ear.x, ear.y, 2.7f * s, 5 * s, skin, dir * .9f);
  dot(top.x, top.y, 4.6f * s, wool);
  if (sleepy > .5f) curve(cam.x(eye.x), cam.y(eye.y + 1), cam.s(5 * s), cam.s(1.8f * s), cam.s(1.6f * s), CREAM);
  else { dot(eye.x, eye.y, 2.3f * s, CREAM); dot(eye.x + dir * .7f * s, eye.y + .3f, 1.2f * s, INK); }
  dot(nose.x, nose.y, 1.2f * s, hex(0xFF9DB0));
}
//  2.0 one    4.1 two    6.2 the third is a round one. It runs, it jumps... and it stays.
// It's soft, it's warm. Then they both sleep.
void sheepNight(float t, uint32_t now, float far, float env, void (*onFace)()) {
  const float HIT = 7.05f;
  cam.set(120, 152, .40f, far * beat(t, .35f, 1.6f, 12.3f, 13.7f));
  backdrop(hex(0x0E1238), hex(0x3A3A78));
  hill(40, 172, 210, hex(0x2A3266));
  hill(120, 184, 420, hex(0x386B6B));   // soft moonlit hill rim matching the other night hills
  hill(120, 187, 420, hex(0x1F4A4C));

  float x[3], y[3], rot[3], look = 0, lookY = 0;
  for (int i = 0; i < 2; i++) {
    float s = t - 1.75f - i * 2.1f, j = clampf((s - .55f) / .95f, 0, 1);
    x[i] = -30 + (s < .55f ? s * 165 : s < 1.5f ? 90.75f + 118 * j : 208.75f + (s - 1.5f) * 165);
    y[i] = 178 - 110 * 4 * j * (1 - j) - 3 * fabsf(sinf(s * 9)) * (j <= 0 || j >= 1);
    rot[i] = j > 0 && j < 1 ? -.55f * cosf(j * 3.1416f) : 0;
    if (x[i] > -25 && x[i] < 262) look = (x[i] - 120) * .17f, lookY = (y[i] - 130) * .16f;
  }
  float s = t - 5.75f, j = clampf((t - 6.35f) / (HIT - 6.35f), 0, 1), after = t - HIT;
  float dent = after > 0 && after < 2.5f ? expf(-3.2f * after) * cosf(after * 15) : 0;
  Him h;
  float asleep = glide(t, 9.6f, 9.9f);
  h.ky = 1 - .17f * dent + .018f * sinf(turn(t, 4.2f));
  h.kx = 1 + .11f * dent;
  const float TOP = 152 - 47 * h.ky + 47 * (1 - h.ky);  // the top of his head
  x[2] = t < 6.35f ? -38 + s * 150 : 52 + 62 * j;
  y[2] = t < 6.35f ? 175 - 3 * fabsf(sinf(s * 11)) : 175 + (TOP - 16 - 175) * j - 60 * 4 * j * (1 - j);
  rot[2] = j < 1 ? (j > 0 ? -.6f * cosf(j * 2.6f) : 0) : .10f * dent * 3 + .05f * sinf(turn(t, 4.2f)) * (1 - asleep * .5f);
  if (t > 5.8f) look = (x[2] - 120) * .17f, lookY = (y[2] - 130) * .16f;

  float tired = .16f * glide(t, 1.4f, 2.4f) + .14f * glide(t, 3.3f, 4.1f) + .16f * glide(t, 5.3f, 6.0f);
  float shock = beat(t, HIT, HIT + .08f, HIT + 1.0f, HIT + 1.4f);
  h.a.gx = look; h.a.gy = 3 + lookY;
  h.a.lidL = h.a.lidR = tired * .22f * (1 - shock);
  h.a.hScale = 1 - .95f * tired;  // small, heavy eyes. Straight lids would look cross.
  if ((t > 3.55f && t < 3.8f) || (t > 5.45f && t < 5.75f)) h.a.shape = 5;
  h.a.smile = .35f + .2f * glide(t, 8.3f, 8.7f);
  h.a.roll = look * .006f;
  if (t > HIT) {
    float up = beat(t, HIT + .1f, HIT + .25f, HIT + 1.5f, HIT + 1.8f);
    h.a.gx = 0; h.a.gy = 3 - 13 * up; h.a.crossEye = 5 * up;
    h.a.mouthO = 9 * beat(t, HIT + .05f, HIT + .15f, HIT + .8f, HIT + 1.0f);
    h.a.wScale = 1 + .14f * shock;
    h.a.hScale = 1 + .06f * shock;
    if (t < HIT + .16f) h.a.shape = 4;
    if (t > HIT + 1.45f && t < HIT + 2.2f) h.a.shape = 1;  // well then
    h.a.blush = .25f + .55f * beat(t, HIT + 1.4f, HIT + 1.7f, 9.4f, 9.8f);
    if (t > HIT + 2.25f) h.a.shape = 5;
  }
  h.dark = .30f - .16f * asleep;
  h.wag = .10f * dent;
  h.perk = -.1f * glide(t, 5, 6);
  if (t > 1.6f && t < HIT) h.mood = M_DROWSY;
  if (t > 9.6f) h.mood = M_SLEEPY, h.a = face::Act(), h.perk = 0;
  him(h, now, env, onFace);

  if (cam.k > .985f) return;
  static const Star S[10] = {{52, 62, 26}, {76, 34, 14}, {101, 52, 12}, {36, 96, 14}, {150, 26, 13}, {206, 98, 26}, {120, 18, 24}, {66, 84, 10}, {186, 84, 12}, {88, 72, 10}};
  stars(S, 10, t);
  dot(182, 56, 17, hex(0xFFF0C9));
  dot(189, 51, 14.5f, mix(hex(0x0E1238), hex(0x3A3A78), 62));
  for (int i = 0; i < 2; i++) if (x[i] > -28 && x[i] < 268) sheep(x[i], y[i], .95f, 1, t * 18, rot[i], 0, 0);
  if (t > 5.7f) {
    float loaf = glide(t, HIT, HIT + .25f), breath = 1 + .025f * sinf(turn(t + .8f, 4.2f)) * asleep;
    sheep(x[2], y[2] + 2 * loaf, 1.28f * breath, 1, t * 21, rot[2], loaf, t > HIT + 2.0f);
  }
  if (after > 0 && after < .45f)  // paff!
    for (int i = 0; i < 6; i++) {
      float a = -3.0f + i * .57f, d = 26 + 46 * after;
      dot(120 + d * cosf(a) * 1.25f, 100 + d * sinf(a) * .5f, 4 * (1 - after / .45f), CREAM, al(.8f));
    }
  static const char* const COUNT[3] = {"1", "2", "3"};
  static const float AT[3] = {2.98f, 5.08f, HIT + .35f};
  for (int i = 0; i < 3; i++) {
    float n = t - AT[i], a = beat(n, 0, .15f, .75f, 1.1f);
    if (a > .02f) text(FONT_L, cam.x(120 + (i == 2 ? 0 : 0)), cam.y(34 + 10 * (1 - springy(n / .4f)) - 7 * glide(n, .7f, 1.1f)), COUNT[i], CREAM, CENTER, al(a));
  }
  snore(152, 128, t, glide(t, 10, 10.4f) * (1 - glide(t, 12.4f, 12.8f)));
  snore(146, 72, t + 1.9f, glide(t, 10.6f, 11) * (1 - glide(t, 12.4f, 12.8f)), hex(0xD9D4F2));
}

// ---- The moon is a swing, 20 s ----
//  0.4 he hangs in the moon, and the stars hang next to him like toys over a cradle
//  5.0 a small cloud comes by    8.0 he pulls it up: a blanket    8.6 a deep, happy sigh
void moonSwing(float t, uint32_t now, float far, float env, void (*onFace)()) {
  const float CX = 120, CY = 108, PIVOT = -60;
  float swing = .085f * sinf(turn(t, 5.6f)) + .02f * sinf(turn(t, 9.1f));
  float cs = cosf(swing), sn = sinf(swing), sink = 0;
  auto hang = [&](float x, float y) -> Pt { return {CX + (x - CX) * cs - (y - PIVOT) * sn, PIVOT + (x - CX) * sn + (y - PIVOT) * cs + sink}; };
  Pt me = hang(120, 126);
  cam.set(me.x, me.y, .31f, far * beat(t, .35f, 2.0f, 17.9f, 19.7f));
  backdrop(hex(0x080A22), hex(0x23265C));

  float got = glide(t, 7.6f, 8.3f), sigh = beat(t, 8.5f, 9.3f, 9.7f, 10.6f);
  float breath = sinf(turn(t, 4.2f));
  Him h;
  h.mood = M_SLEEPY;
  h.ky = 1 + .022f * breath + .06f * sigh;
  h.kx = 1 - .012f * breath + .04f * sigh;
  h.a.roll = -swing * 1.2f + .10f * got;
  h.a.gy = 11; h.a.gx = 0;
  h.a.smile = .42f + .4f * got;
  h.a.blush = .30f + .5f * got;
  h.perk = .30f * beat(t, 7.6f, 7.9f, 8.2f, 8.8f) + .25f * sigh;
  h.wag = .30f * beat(t, 12.8f, 12.9f, 13.0f, 13.2f) + .22f * beat(t, 13.2f, 13.3f, 13.35f, 13.6f) - swing;
  h.dark = .10f;
  him(h, now, env, onFace);
  if (cam.k > .985f) return;
  sink = 26 * smooth((cam.k - .5f) / .5f);  // the moon comes up from below, and leaves the same way

  static const Star S[9] = {{40, 150, 13}, {60, 188, 24}, {92, 216, 12}, {150, 212, 14}, {188, 178, 26}, {208, 138, 12}, {26, 118, 10}, {214, 104, 13}, {120, 226, 10}};
  stars(S, 9, t);
  const uint16_t thread = hex(0x5A5F92);
  // Stars on threads, each with its own swing.
  static const struct { uint8_t x, y, r; float p; } TOY[4] = {{34, 74, 8, 3.7f}, {68, 40, 6, 3.1f}, {172, 36, 7, 3.3f}, {207, 70, 9, 4.1f}};
  for (int i = 0; i < 4; i++) {
    float a = .10f * sinf(turn(t + i, TOY[i].p)), x = TOY[i].x - a * TOY[i].y, y = TOY[i].y;
    stick(TOY[i].x, -30, x, y - TOY[i].r, 1.2f, thread);
    float glow = .5f + .5f * sinf(turn(t + i * .9f, 2.9f));
    Pt p[10];
    for (int k = 0; k < 10; k++) {
      float b = -1.5708f + k * .62832f + a * 3, r = TOY[i].r * (k & 1 ? .52f : 1.08f);
      p[k] = {x + r * cosf(b), y + r * sinf(b)};
    }
    shape(p, 10, mix(hex(0xB99A5A), hex(0xFFE9A8), al(glow)));
  }
  // The moon. It lies in front of him, so he really sits in it.
  constexpr int N = 19;
  static const uint16_t TONE[3] = {hex(0xD9B878), hex(0xF6E2AC), hex(0xFFF4D2)};
  for (int layer = 0; layer < 3; layer++) {
    Pt p[N * 2];
    float r0 = layer == 0 ? 75 : layer == 1 ? 72 : 68.5f, r1 = layer == 2 ? 66 : 64, up = 21;
    float a0 = layer == 2 ? .55f : .13f;
    for (int i = 0; i < N; i++) {
      float u = i / (N - 1.f), a = -.63f + a0 + u * (4.40f - 2 * a0), b = -.39f + a0 * .9f + (1 - u) * (3.92f - 1.8f * a0);
      p[i] = hang(CX + r0 * cosf(a), CY + (layer == 0 ? 0 : -1.5f) + r0 * sinf(a));
      p[N + i] = hang(CX + r1 * cosf(b), CY - up + r1 * sinf(b));
    }
    shape(p, N * 2, TONE[layer]);
  }
  Pt c1 = hang(84, 160), c2 = hang(150, 165), c3 = hang(103, 171);
  oval(c1.x, c1.y, 5, 4, hex(0xE4C98C), .6f); oval(c2.x, c2.y, 6, 3.6f, hex(0xE4C98C), -.3f); oval(c3.x, c3.y, 3, 2.2f, hex(0xE4C98C));
  Pt l = hang(61, 64), r = hang(179, 64), l2 = hang(61, -40), r2 = hang(179, -40);
  stick(l2.x, l2.y, l.x, l.y, 1.6f, thread);
  stick(r2.x, r2.y, r.x, r.y, 1.6f, thread);

  // A small cloud drifts by. It settles on him, and then it's a blanket.
  if (t > 4.4f) {
    float come = 1 - (1 - clampf((t - 4.6f) / 3.0f, 0, 1)) * (1 - clampf((t - 4.6f) / 3.0f, 0, 1));
    Pt lap = hang(121, 150);
    float x = -46 + (lap.x - 8 + 8 * got + 46) * come, y = lap.y + 9 * (1 - got) + 2 * sinf(turn(t, 2.6f)) * (1 - got);
    float wide = 1 + .14f * got, b = 1 + .02f * breath;
    static const int8_t PUFF[7][3] = {{-27, 6, 9}, {-17, -1, 11}, {-3, -4, 13}, {12, -2, 12}, {25, 5, 9}, {6, 7, 11}, {-12, 7, 11}};
    for (auto& p : PUFF) if (p[1] > 4) dot(x + p[0] * wide, y + (p[1] + 3) * b, p[2], hex(0x9AA3D8));
    for (auto& p : PUFF) dot(x + p[0] * wide - .5f, y + p[1] * b, p[2] * .95f, hex(0xDDE2FA));
    dot(x - 6, y - 7, 6, hex(0xF6F8FF));
  }
  Pt z = hang(146, 100);
  snore(z.x, z.y, t, beat(t, 2.4f, 3, 17.6f, 18.1f));
}

// ---- Midnight snack, 14.5 s ----
//  0.5 one eye opens. Is anybody looking?    3.3 the fridge!    4.4 a very big cookie
//  7.9 oh. You're here.    9.2 the door closes, slowly, slowly    12.0 he was asleep all the time
void fridge(float t, uint32_t now, float far, float env, void (*onFace)()) {
  cam.set(74, 152, .40f, far * beat(t, 2.0f, 3.2f, 10.9f, 12.0f));
  float door = glide(t, 3.35f, 3.95f) * (1 - glide(t, 9.1f, 10.5f));  // 1 is wide open
  float creak = beat(t, 9.1f, 9.2f, 10.4f, 10.5f) * .012f * sinf(turn(t, .19f));
  door = clampf(door + creak, 0, 1);
  float lit = clampf(door * 1.6f, 0, 1);
  backdrop(mix(hex(0x0A0D20), hex(0x261E30), al(lit)), mix(hex(0x12162E), hex(0x3C2C36), al(lit)));
  hill(120, 191, 900, mix(hex(0x191B30), hex(0x54392F), al(lit)));

  float caught = glide(t, 7.85f, 7.95f), bite1 = beat(t, 4.95f, 5.1f, 5.15f, 5.3f), bite2 = beat(t, 6.35f, 6.5f, 6.55f, 6.7f);
  float chew = (beat(t, 5.2f, 5.3f, 6.2f, 6.35f) + beat(t, 6.6f, 6.7f, 7.8f, 7.85f)) * sinf(turn(t, .27f));
  float bites = t < 5.1f ? 0 : t < 6.5f ? 1 : 2;
  Him h;
  h.mood = M_SLEEPY;
  h.a.warmGlow = .62f * lit * (1 - glide(t, 11, 11.5f));
  h.dark = .52f * (1 - lit) * (1 - glide(t, 10.9f, 11.9f)) * glide(t, 2, 3);
  if (t < 11.2f && t > .55f) {
    awake(h);
    h.a.gy = 3;
    h.a.smile = .3f;
    if (t < 1.05f) h.a.lidR = .84f, h.a.hScale = 3;               // only one eye
    else if (t < 3.3f) h.a.gx = t < 1.55f ? -17 : t < 2.1f ? 17 : 0, h.a.gy = 0, h.a.botL = h.a.botR = .1f;
    float wow = beat(t, 3.5f, 3.75f, 4.6f, 4.9f);
    h.yaw = .46f * beat(t, 3.0f, 3.4f, 7.86f, 8.0f) - .10f * glide(t, 8.0f, 8.2f) * (1 - glide(t, 10.5f, 10.9f));
    h.a.gx += 5 * beat(t, 3.2f, 3.4f, 7.86f, 7.95f);
    h.a.hScale *= 1 + .16f * wow + .22f * caught;
    h.a.wScale *= 1 + .08f * wow + .10f * caught;
    h.a.glintBoost = 1 + .5f * wow;
    h.a.jaw = 8 * wow;
    h.a.smile = .35f + .5f * wow;
    h.a.blush = .35f + .45f * (t > 5 ? 1 : 0);
    if (t > 4.7f && t < 7.85f) {
      h.a.mouthO = 15 * fmaxf(bite1, bite2) + (chew > 0 ? 6 * chew : 0);
      h.a.smile = .5f;
      if (chew != 0 && bite1 + bite2 < .1f) h.a.shape = 1;        // so good
      h.a.roll = .05f * chew;
    }
    if (caught > 0) {
      h.a.shape = 0; h.a.gx = 0; h.a.gy = 1; h.a.smile = 0; h.a.jaw = 0;
      h.a.mouthO = 6;
      if (t > 9) h.a.gx = 5 * beat(t, 9.0f, 9.15f, 9.35f, 9.5f), h.a.mouthO = 0, h.a.smile = .3f;  // a look at the door, and back
      if ((t > 8.5f && t < 8.62f) || (t > 10.55f && t < 10.67f) || (t > 10.8f && t < 10.92f)) h.a.shape = 5;
    }
    h.perk = .5f * wow + .55f * beat(t, 7.86f, 7.95f, 8.3f, 9) - .2f * glide(t, 9, 9.4f) * (1 - glide(t, 10.9f, 11.3f));
    h.wag = .10f * chew;
    h.ky = 1 + .05f * chew + .10f * beat(t, 7.86f, 7.93f, 7.98f, 8.2f) - .06f * fmaxf(bite1, bite2);
    h.kx = 1 - .035f * chew + .04f * (t > 5.3f && t < 10.8f);
    h.up = 5 * beat(t, 7.86f, 7.93f, 7.95f, 8.05f);
  } else if (t > 12.35f && t < 13.0f) {  // are you still there?
    awake(h);
    h.a.lidR = .84f; h.a.hScale = 3; h.a.gx = 0; h.a.gy = 6; h.a.smile = .3f;
  }
  him(h, now, env, onFace);

  if (cam.k > .985f) return;
  // The fridge. It's the only light in the kitchen.
  const float L = 134, R = 208, T = 62, B = 194;
  uint16_t shell = mix(hex(0x2A3050), hex(0x8FA0B8), al(lit)), shellD = mix(hex(0x1D2240), hex(0x64748E), al(lit));
  box((L + R) / 2, (T + B) / 2, R - L + 8, B - T + 6, 9, shellD);
  if (door > .01f) {
    box((L + R) / 2, (T + B) / 2 - 1, R - L - 2, B - T - 8, 5, hex(0xFFF3CC));
    stick(L + 3, 103, R - 3, 103, 3, hex(0xD9BE8C));
    stick(L + 3, 145, R - 3, 145, 3, hex(0xD9BE8C));
    box(150, 90, 14, 23, 3, hex(0xF7FBFF)); box(150, 92, 14, 8, 0, hex(0x6FA8E0)); box(150, 77, 9, 6, 2, hex(0x6FA8E0));  // milk
    Pt cheese[3] = {{164, 101}, {190, 101}, {188, 86}}; shape(cheese, 3, hex(0xFFB92E)); dot(181, 97, 2.4f, hex(0xE0921A)); dot(186, 92, 1.7f, hex(0xE0921A));
    box(152, 134, 15, 18, 4, hex(0xD8405A)); box(152, 124, 16, 5, 2, hex(0xF4F0E8)); box(152, 135, 15, 6, 0, hex(0xFFE9D8));  // jam
    oval(180, 141, 14, 3, hex(0xB8C4D4)); Pt cake[4] = {{170, 139}, {190, 139}, {190, 129}, {170, 125}}; shape(cake, 4, hex(0xF8D9A0)); stick(171, 126, 190, 130, 4, hex(0xFF8FA8)); dot(180, 122, 3.4f, hex(0xE0304A));
    static const uint16_t VEG[3] = {hex(0x7CC456), hex(0xE8584A), hex(0x9AD06A)};
    for (int i = 0; i < 3; i++) dot(149 + i * 17, 176, 10 - i % 2, VEG[i]);
    box((L + R) / 2, 182, R - L - 10, 14, 4, hex(0xDCE8F0));
  }
  // Its door swings on the right side.
  float open = door * 1.72f, wide = (R - L + 4) * cosf(open), lean = 9 * sinf(open), edge = R + 2 - wide;
  uint16_t face = mix(shell, hex(0xE6EDF4), al(.25f * lit));
  Pt p[4] = {{R + 2, T - 1}, {edge, T - 1 - lean}, {edge, B + 1 + lean}, {R + 2, B + 1}};
  shape(p, 4, face);
  if (cosf(open) > .1f) {
    float hx = edge + 9 * cosf(open);
    stick(edge + 1, T - lean, edge + 1, B + lean, 2.5f, shellD);
    stick(hx, 104, hx, 134, 4 * cosf(open), mix(hex(0x4A5276), hex(0xC8D4E2), al(lit)));
    float mx = R - 20 * cosf(open);  // a drawing on the door
    box(mx, 92, 20 * cosf(open), 18, 1, mix(hex(0x4A5276), hex(0xFFF9EC), al(lit)));
    oval(mx, 93, 5.5f * cosf(open), 5.5f, mix(hex(0x6A4A4A), hex(0xF08A3A), al(lit)));
  }
  if (lit > .05f) {  // light on the floor
    Pt f[4] = {{L - 2, B + 3}, {R - 30, B + 3}, {R - 62, 238}, {L - 70, 238}};
    shape(f, 4, hex(0xFFD98E), al(.30f * lit));
  }
  // The cookie. It stands on the floor and leans on him.
  float out = glide(t, 4.2f, 4.7f), hide = glide(t, 8.4f, 8.9f);
  if (out > .02f && hide < .98f) {
    float near = fmaxf(bite1, bite2), x = 150 - 21 * out - 17 * near - 38 * hide, y = 190 - 12 * out - 9 * near + 8 * hide, r = 15 * (hide > 0 ? 1 - .2f * hide : 1);
    if (hide < .45f) {
      // Where he bit it, the edge follows the bite.
      Pt under[28], top[28];
      for (int i = 0; i < 28; i++) {
        float a = i * 6.28319f / 28, reach = r, cx = cosf(a), cy = sinf(a);
        static const float AT[3][2] = {{-2.75f, 7.5f}, {-2.2f, 5.5f}, {2.95f, 7}};
        for (int k = 0; k < (bites > 1 ? 3 : bites > 0 ? 2 : 0); k++) {
          float along = r * .95f * cosf(a - AT[k][0]), off = r * .95f * sinf(a - AT[k][0]), d = AT[k][1] * AT[k][1] - off * off;
          if (along > 0 && d > 0) reach = fminf(reach, along - sqrtf(d));
        }
        top[i] = {x + reach * cx, y + reach * cy};
        under[i] = {top[i].x + .5f, top[i].y + 2};
      }
      shape(under, 28, hex(0x8A4E24));
      shape(top, 28, hex(0xDC9C56));
      static const int8_t CHIP[5][2] = {{5, -7}, {7, 4}, {0, 1}, {-2, 9}, {10, -1}};
      for (auto& c : CHIP) dot(x + c[0], y + c[1], 2.1f, hex(0x5A2C18));
    }
  }
  for (int i = 0; i < 7; i++) {  // crumbs
    float c = t - (i < 3 ? 5.12f : i < 6 ? 6.52f : 8.45f) - i % 3 * .07f;
    if (c < 0 || c > .75f) continue;
    float x = 104 + (i % 3 - 1) * 26 * c + i, y = 166 + 10 * (i % 2) - 40 * c + 170 * c * c;
    if (y < 200) dot(x, y, 2 - i % 2 * .5f, hex(0xE8B070));
  }
  if (caught > 0 && t < 8.7f) {
    float a = beat(t, 7.88f, 7.96f, 8.35f, 8.6f);
    for (int i = -1; i <= 1; i++) stick(74 + i * 13, 84 - 3 * (i == 0), 74 + i * 20, 72 - 5 * (i == 0), 3, CREAM, al(a));
  }
}

// ---- A wish, 14 s ----
//  2.2 he looks up    3.4 a shooting star!    4.4 eyes closed, he wishes for something
//  6.6 and one after another, the stars answer    9.4 one of them winks
void wish(float t, uint32_t now, float far, float env, void (*onFace)()) {
  cam.set(120, 186, .33f, far * beat(t, .35f, 1.8f, 12.0f, 13.5f));
  backdrop(hex(0x070A26), hex(0x35407E));
  hill(30, 196, 170, hex(0x232E60));
  hill(212, 200, 150, hex(0x1D2756));
  hill(120, 214, 300, hex(0x17404A));

  float f = clampf((t - 3.4f) / .95f, 0, 1), sx = 22 + 190 * f, sy = 40 + 14 * f + 46 * f * f;
  float wishing = beat(t, 4.45f, 4.6f, 6.3f, 6.45f), answer = glide(t, 6.5f, 6.9f), joy = beat(t, 9.6f, 9.75f, 11.2f, 11.5f);
  float hopT = clampf((t - 9.75f) / .5f, 0, 1), hop2 = clampf((t - 10.35f) / .42f, 0, 1);
  Him h;
  h.a.gx = -8 * beat(t, 1.6f, 1.9f, 2.4f, 2.8f) + (t > 3.4f && t < 4.45f ? (sx - 120) * .17f : 0) + 5 * answer * sinf(turn(t - 6.5f, 2.9f)) * (1 - joy);
  h.a.gy = 3 - 17 * beat(t, 1.5f, 2.0f, 4.4f, 4.5f) - 17 * answer * (1 - glide(t, 11.3f, 11.7f));
  h.a.roll = h.a.gx * .007f;
  h.a.smile = .35f + .5f * joy + .15f * answer;
  h.a.mouthO = 10 * beat(t, 3.5f, 3.65f, 4.2f, 4.4f) + 8 * beat(t, 6.9f, 7.2f, 8.8f, 9.2f);
  h.a.hScale = 1 + .12f * beat(t, 3.4f, 3.6f, 4.2f, 4.4f) + .10f * answer * (1 - joy);
  h.a.glintBoost = 1 + .5f * answer * (1 - glide(t, 11, 11.5f));
  h.a.blush = .25f + .35f * wishing + .5f * joy;
  if (wishing > .3f) h.a.shape = t < 4.8f ? 4 : 5;
  if (joy > .3f) h.a.shape = 1;
  if (t > 1.2f && t < 11.5f) h.a.allowBlink = false;
  h.up = 11 * 4 * hopT * (1 - hopT) + 7 * 4 * hop2 * (1 - hop2);
  h.ky = 1 + .03f * sinf(turn(t, 3.2f)) - .05f * wishing + .10f * sinf(hopT * 3.1416f) + .07f * sinf(hop2 * 3.1416f) + .07f * beat(t, 3.42f, 3.52f, 3.6f, 3.8f);
  h.kx = 2 - h.ky;
  h.perk = .5f * beat(t, 3.4f, 3.55f, 4.1f, 4.5f) - .2f * wishing + .5f * joy;
  h.wag = .16f * joy * sinf(turn(t, .3f));
  h.dark = .24f - .12f * answer;
  him(h, now, env, onFace);

  if (cam.k > .985f) return;
  static const Star S[14] = {{30, 92, 12}, {48, 132, 24}, {24, 138, 10}, {62, 58, 12}, {52, 84, 10}, {92, 22, 12}, {150, 16, 10}, {182, 48, 14}, {196, 84, 26}, {214, 116, 12}, {188, 136, 11}, {70, 160, 11}, {172, 164, 13}, {206, 150, 10}};
  stars(S, 14, t);
  static const Star MILKY[12] = {{42, 70, 8}, {58, 74, 7}, {70, 44, 8}, {84, 46, 6}, {176, 30, 7}, {168, 34, 6}, {160, 24, 8}, {40, 104, 7}, {202, 100, 7}, {208, 92, 6}, {196, 124, 8}, {36, 114, 6}};
  for (auto& m : MILKY) dot(m.x, m.y, m.r * .1f, hex(0x8D98DE), 150);
  if (f > 0 && t < 4.75f) {
    float a = 1 - glide(t, 4.2f, 4.75f), len = 62 * fminf(1, f * 3) * a;
    float dx = 190, dy = 14 + 92 * f, n = 1 / sqrtf(dx * dx + dy * dy);
    dx *= n; dy *= n;
    if (f < 1) {
      Pt tail[3] = {{sx - dx * len, sy - dy * len}, {sx - dy * 3.4f, sy + dx * 3.4f}, {sx + dy * 3.4f, sy - dx * 3.4f}};
      shape(tail, 3, hex(0xFFE9A8), 150);
      stick(sx - dx * len * .5f, sy - dy * len * .5f, sx, sy, 2.4f, CREAM);
      twinkle(sx, sy, 10, CREAM, t * 5);
    }
    for (int i = 0; i < 8; i++) {  // dust stays behind for a moment
      float at = i / 8.f, d = t - 3.4f - at * .95f;
      if (d < 0 || d > .9f) continue;
      float px = 22 + 190 * at, py = 40 + 14 * at + 46 * at * at;
      twinkle(px, py + 14 * d + i % 3 * 3, 4.5f * (1 - d / .9f), i & 1 ? GOLD : CREAM, i, al(1 - d / .9f));
    }
  }
  // The answer: him, drawn with stars.
  float gone = glide(t, 11.3f, 12.1f), show = 1 - gone;
  if (t > 6.5f && show > .02f) {
    const float X = 120, Y = 80, RAD = 41;
    constexpr int N = 9;
    Pt p[N];
    for (int i = 0; i < N; i++) {
      float a = -1.5708f + i * 6.28319f / N;
      p[i] = {X + RAD * cosf(a) * (i % 3 == 1 ? 1.05f : 1), Y + RAD * sinf(a) * (i % 3 == 2 ? .95f : 1)};
    }
    auto trace = [&](Pt a, Pt b, float at, float dur = .2f) {
      float u = clampf((t - at) / dur, 0, 1);
      if (u > 0) stick(a.x, a.y, a.x + (b.x - a.x) * u, a.y + (b.y - a.y) * u, 1.7f, hex(0x9FB2FF), al(.75f * show));
    };
    auto light = [&](float x, float y, float at, float r, uint16_t c) {
      float u = t - at;
      if (u <= 0) return;
      float flash = 1 + 1.3f * (1 - clampf(u / .4f, 0, 1));
      twinkle(x, y + 26 * gone * gone, r * springy(u / .35f) * flash * (.86f + .14f * sinf(turn(t + x, 1.7f))), c, 0, al(show));
    };
    for (int i = 0; i < N; i++) trace(p[i], p[(i + 1) % N], 6.6f + i * .19f);
    Pt leaf[4] = {p[0], {X + 12, Y - RAD - 17}, {X + 33, Y - RAD - 15}, {X + 21, Y - RAD - 2}};
    for (int i = 0; i < 4; i++) trace(leaf[i], leaf[(i + 1) % 4], 8.35f + i * .1f, .14f);
    Pt grin[5] = {{X - 13, Y + 11}, {X - 7.5f, Y + 17}, {X, Y + 19}, {X + 7.5f, Y + 17}, {X + 13, Y + 11}};
    for (int i = 0; i < 4; i++) trace(grin[i], grin[i + 1], 9.0f + i * .07f, .08f);
    for (int i = 0; i < N; i++) light(p[i].x, p[i].y, 6.55f + i * .19f, 6.5f, i % 3 ? CREAM : GOLD);
    for (int i = 1; i < 4; i++) light(leaf[i].x, leaf[i].y, 8.35f + i * .1f, 5, hex(0xB6F09A));
    light(X - 15, Y - 4, 8.8f, 9.5f, CREAM);
    float wink = beat(t, 9.45f, 9.55f, 9.85f, 9.95f);
    if (wink < .5f) light(X + 15, Y - 4, 8.9f, 9.5f, CREAM);
    else curve(cam.x(X + 15), cam.y(Y - 3), cam.s(15), cam.s(-5), cam.s(3), CREAM);
  }
}

}  // namespace

namespace nights {
void draw(const Show& s, uint32_t age, uint32_t now, float env, bool work, void (*onFace)()) {
  float t = age / 1000.f, far = smooth(env), len = length(s.night) * .001f;
  float acting = work ? 0 : env * fminf(glide(t, 0, .3f), 1 - glide(t, len - .3f, len));
  hurry = work;
  switch (s.night) {
    case NIGHT_CANDLE: candle(t, now, far, acting, onFace); break;
    case NIGHT_SHEEP: sheepNight(t, now, far, acting, onFace); break;
    case NIGHT_MOON: moonSwing(t, now, far, acting, onFace); break;
    case NIGHT_FRIDGE: fridge(t, now, far, acting, onFace); break;
    case NIGHT_WISH: wish(t, now, far, acting, onFace); break;
    case NIGHT_STARFALL: case NIGHT_FLOCK: case NIGHT_ROLL: case NIGHT_DAWN: drawSky(s, t, now, env, work, onFace); break;
    case DAY_PHONE: case DAY_DANDELION: case DAY_BATH: drawDay(s, t, now, env, work, onFace); break;
    case DAY_TOAST: case DAY_COLA: case DAY_LOOP: drawPlay(s, t, now, env, work, onFace); break;
    default: drawClose(s, t, now, env, work, onFace); break;
  }
}
}  // namespace nights
