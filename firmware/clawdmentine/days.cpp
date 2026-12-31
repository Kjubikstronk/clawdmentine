// His day, drawn like his nights: bored with the phone, the sunset with a dandelion, and the bath.
// None of them needs hands. He has a nose, his breath and a leaf.
#include "night_scenes.h"
#include <math.h>
#include "face.h"
#include "gfx.h"
#include "stage.h"
#include "fast_sin.h"
using namespace gfx;
using namespace stage;

namespace {
float lerpf(float a, float b, float t) { return a + (b - a) * t; }
float hop(float t, float at, float len) { float u = (t - at) / len; return u <= 0 || u >= 1 ? 0 : 4 * u * (1 - u); }
Pt between(Pt a, Pt b, float t) { return {lerpf(a.x, b.x, t), lerpf(a.y, b.y, t)}; }
const uint16_t WHITE = hex(0xFFFFFF);

// ---- Bored with the phone, 13.6 s ----
//  1.5 a long sigh    3.0 he scrolls, with his nose. Meh.    3.9 Meh.    4.8 oh!
//  5.7 don't laugh, don't laugh    6.4 did you see that?    7.2 it's no use
//  9.4 one hop too many: the phone falls over    10.5 that was nothing
const float FLICK[3] = {3.0f, 3.95f, 4.85f}, BURST = 7.2f, FALL = 9.35f;
void post(int kind, Pt c, float s, float t) {  // what is on the phone. c and s are where and how big.
  auto face = [&](float eye, bool flatMouth) {
    dot(c.x - eye * s, c.y, 1.7f * s, INK); dot(c.x + eye * s, c.y, 1.7f * s, INK);
    if (flatMouth) stick(c.x - 3 * s, c.y + 6 * s, c.x + 3 * s, c.y + 6 * s, 1.5f * s, INK);
  };
  if (kind == 0) {  // a cloud
    dot(c.x - 8 * s, c.y + 3 * s, 7 * s, WHITE); dot(c.x + 8 * s, c.y + 3 * s, 7 * s, WHITE); dot(c.x, c.y - 1 * s, 10 * s, WHITE);
    face(4, true);
  } else if (kind == 1) {  // a potato
    oval(c.x + s, c.y + 2 * s, 13 * s, 10.5f * s, hex(0xA87848), .3f);
    oval(c.x, c.y, 12.5f * s, 10 * s, hex(0xD2A46A), .3f);
    dot(c.x + 8 * s, c.y - 4 * s, 1.2f * s, hex(0xA87848)); dot(c.x - 8 * s, c.y + 5 * s, 1.2f * s, hex(0xA87848));
    face(4, true);
  } else if (kind == 2) {  // a sock
    stick(c.x - 2 * s, c.y - 11 * s, c.x - 2 * s, c.y + 5 * s, 11 * s, hex(0x4FA7A0));
    stick(c.x - 2 * s, c.y + 6 * s, c.x + 7 * s, c.y + 8 * s, 10 * s, hex(0x4FA7A0));
    stick(c.x - 6 * s, c.y - 13 * s, c.x + 2 * s, c.y - 13 * s, 5 * s, CREAM);
    dot(c.x + 10 * s, c.y + 8 * s, 4 * s, CREAM);
  } else {  // a lemon with a very fine moustache
    float w = .10f * sinf(turn(t, .8f)), lift = 1.5f * s * sinf(turn(t, .4f));
    stick(c.x - 15 * s, c.y, c.x + 15 * s, c.y, 7 * s, hex(0xF2B51D));
    oval(c.x + s, c.y + 1.5f * s, 13.5f * s, 12 * s, hex(0xE0A012), w);
    oval(c.x, c.y, 13 * s, 11.3f * s, hex(0xFFDD3C), w);
    oval(c.x - 5 * s, c.y - 6 * s, 3.4f * s, 1.8f * s, hex(0xFFF3A6), -.5f);
    dot(c.x - 4.5f * s, c.y - 2.5f * s, 1.9f * s, INK); dot(c.x + 4.5f * s, c.y - 2.5f * s, 1.9f * s, INK);
    for (int i = -1; i <= 1; i += 2) {
      stick(c.x + i * 1.5f * s, c.y + 3.5f * s, c.x + i * 6 * s, c.y + 4.5f * s, 4 * s, hex(0x4A2A18));
      stick(c.x + i * 6 * s, c.y + 4.5f * s, c.x + i * 10.5f * s, c.y + 1.2f * s - lift, 2.4f * s, hex(0x4A2A18));
    }
  }
}
void phone(float t, uint32_t now, float far, float env, void (*onFace)()) {
  cam.set(82, 141, .43f, far * beat(t, .3f, 1.35f, 12.0f, 13.3f));
  backdrop(hex(0xF0B878), hex(0xDE8F5C));
  hill(120, 187, 900, hex(0x9C5B3A));
  hill(120, 189.5f, 900, hex(0xB97048));

  static const uint16_t POST[4] = {hex(0x8FB4DC), hex(0xB9C79A), hex(0xE8B7B0), hex(0xA98BE8)};
  float at = 0;  // which post is on the screen, with a soft stop
  for (float f : FLICK) at += springy((t - f - .10f) / .42f);
  int shown = (int)(at + .5f);
  if (shown > 3) shown = 3;
  float push = 0, meh = 0;
  for (float f : FLICK) push += beat(t, f - .22f, f + .02f, f + .05f, f + .35f);
  meh = beat(t, 3.35f, 3.5f, 3.6f, 3.8f) + beat(t, 4.3f, 4.45f, 4.55f, 4.7f);
  float sigh1 = beat(t, 1.45f, 2.0f, 2.05f, 2.25f), sigh2 = beat(t, 2.1f, 2.4f, 2.5f, 2.8f);
  float wow = beat(t, 5.15f, 5.3f, 5.6f, 5.8f), hold = beat(t, 5.6f, 6.2f, BURST - .05f, BURST + .02f), you = beat(t, 6.25f, 6.38f, 6.75f, 6.88f);
  float laugh = beat(t, BURST, BURST + .1f, 9.3f, 9.45f), oops = beat(t, FALL + .1f, FALL + .18f, 10.5f, 10.7f);
  float hops = 0, land = 0;
  static const float HOP[5] = {7.25f, 7.72f, 8.18f, 8.62f, 9.0f}, HIGH[5] = {9, 13, 11, 15, 19};
  for (int i = 0; i < 5; i++) hops += HIGH[i] * hop(t, HOP[i], .36f), land += beat(t, HOP[i] + .34f, HOP[i] + .38f, HOP[i] + .39f, HOP[i] + .47f);
  float down = clampf((t - FALL) / .26f, 0, 1);
  down = down * down * (1 - .10f * beat(t, FALL + .27f, FALL + .34f, FALL + .35f, FALL + .45f));

  shadow(cam.hx + 14, 192, 54 - hops * .6f, 7.5f - hops * .08f, hex(0x5A2C20), .75f);
  shadow(194, 188 + 2 * down, 30, 5, hex(0x5A2C20), .7f);

  Him h;
  float atPhone = beat(t, 1.0f, 1.5f, 11.9f, 12.4f) * (1 - you) * (1 - .8f * glide(t, 10.45f, 10.65f)) * (1 - .55f * laugh);
  h.yaw = .46f * atPhone;
  h.side = 13 * push;
  h.up = hops;
  h.a.gx = 6 * atPhone;
  h.a.gy = 3 * atPhone + 4 * sigh2 + 8 * oops - 5 * push;
  h.a.roll = .10f * push + .05f * beat(t, 1.4f, 1.8f, 5.0f, 5.2f) + .10f * laugh * sinf(turn(t, .92f));
  float bored = beat(t, .7f, 1.3f, 5.0f, 5.2f);
  h.a.lidL = h.a.lidR = 0;
  h.a.hScale = 1 - .26f * bored * (1 - push) + .15f * wow + .12f * oops + .04f * you;
  h.a.smile = .3f - .24f * bored;
  h.a.mouthO = 6 * sigh2 + 6 * wow + 6 * oops;
  h.a.blush = .3f + .6f * hold + .5f * laugh;
  if (meh > .4f) h.a.gx -= 3 * meh, h.a.smile = -.25f;
  if (hold > .3f) h.a.botL = h.a.botR = .26f * hold * (1 - you), h.a.shiver = .5f * hold * (1 - you), h.a.smile = .1f;
  if (laugh > .3f) h.a.shape = 4, h.a.jaw = 15 + 7 * fabsf(sinf(turn(t, .46f))), h.a.smile = 1;
  float fine = beat(t, 10.5f, 10.7f, 11.8f, 12.2f);
  h.a.smile += .5f * fine; h.a.blush += .5f * fine;
  if (t > 11.05f && t < 11.75f) h.a.shape = 1;
  if (t > .9f && t < 10.7f) h.a.allowBlink = bored > .9f && push < .1f;
  h.ky = 1 + .05f * sigh1 - .09f * sigh2 + .05f * hold * (1 + .3f * sinf(turn(t, .13f))) - .10f * land + .003f * hops - .05f * push + .06f * oops;
  h.kx = 1 - .02f * sigh1 + .05f * sigh2 + .06f * hold + .08f * land - .002f * hops;
  h.perk = .1f * sigh1 - .45f * sigh2 - .15f * bored + .5f * wow + .35f * laugh + .4f * oops;
  h.wag = .16f * hold * sinf(turn(t, .12f)) + .25f * laugh * sinf(turn(t, .3f));
  h.night = hex(0x3A1810);
  h.dark = .10f;
  float glow = beat(t, .6f, 1.4f, FALL, FALL + .15f);
  h.light = mix(POST[shown], WHITE, 90);
  h.lit = .62f * glow;
  him(h, now, env, onFace);
  if (cam.k > .985f) return;

  // The afternoon comes in through the window, with the shadow of a branch on it.
  const uint16_t SUN = hex(0xF8CC90);
  for (int i = 0; i < 4; i++) {
    float x = 132 + (i & 1) * 31, y = 22 + (i >> 1) * 33, k = (i >> 1) * 9;
    Pt p[4] = {{x + k, y}, {x + k + 27, y + 4}, {x + k + 35, y + 33}, {x + k + 8, y + 29}};
    shape(p, 4, SUN);
  }
  float breeze = 2.5f * sinf(turn(t, 5.1f));
  const uint16_t BR = mix(SUN, hex(0xC8804C), 115);
  stick(214, 34, 174 + breeze, 50, 2.2f, BR);
  for (int i = 0; i < 4; i++) {
    float x = 204 - i * 8.5f + breeze * i * .25f, y = 38 + i * 3.5f + (i & 1 ? 5.5f : -4.5f);
    oval(x, y, 5.8f, 2.8f, BR, i & 1 ? .7f : -.45f);
  }

  // The phone leans on a small block of wood.
  float shake = (1.2f * land + 1.5f * push) * (1 - down);
  Pt bl = {165, 184}, br = {207, 190}, tl = {163 + shake + 12 * down, 97 + 78 * down}, tr = {205 + shake + 13 * down, 90 + 90 * down};
  if (down < .5f) { Pt w[3] = {{196, 150}, {222, 188}, {196, 190}}; shape(w, 3, hex(0x7A4228)); }
  Pt back[4] = {{tl.x + 4, tl.y - 1 + 4 * down}, {tr.x + 4, tr.y + 4 * down}, {br.x + 4, br.y + 1 * down}, {bl.x + 4, bl.y + 2}};
  shape(back, 4, hex(0x23253A));
  auto on = [&](float u, float v) -> Pt { return between(between(tl, tr, u), between(bl, br, u), v); };
  auto quad = [&](float u0, float v0, float u1, float v1, uint16_t c, uint8_t a = 255) {
    Pt p[4] = {on(u0, v0), on(u1, v0), on(u1, v1), on(u0, v1)};
    shape(p, 4, c, a);
  };
  quad(0, 0, 1, 1, hex(0x3A3E5C));
  int a = (int)at;
  if (a > 3) a = 3;
  float off = at - a;
  if (off < .01f || a >= 3) quad(.07f, .05f, .93f, .95f, POST[a]);
  else {
    float edge = .95f - .90f * clampf(off, 0, 1);
    quad(.07f, .05f, .93f, edge, POST[a]);
    quad(.07f, edge, .93f, .95f, POST[a + 1]);
  }
  if (down < .3f) {
    for (int i = a; i <= a + 1 && i < 4; i++) {
      float v = .46f + (i - a - off) * .90f;
      if (v > .24f && v < .78f) post(i, on(.5f, v), i == 3 ? .95f + .06f * land : 1, t);
    }
    if (off < .1f) {  // a heart nobody pressed, and a line of words
      Pt q = on(.24f, .83f), p0 = on(.38f, .82f), p1 = on(.80f, .82f), p2 = on(.38f, .885f), p3 = on(.62f, .885f);
      dot(q.x, q.y, 3, WHITE, 200);
      stick(p0.x, p0.y, p1.x, p1.y, 2.6f, WHITE, 170);
      stick(p2.x, p2.y, p3.x, p3.y, 2.6f, WHITE, 120);
    }
    Pt g[3] = {on(.62f, .05f), on(.93f, .05f), on(.93f, .40f)};
    shape(g, 3, WHITE, 40);
  }
  if (t > FALL + .22f && t < FALL + .7f) {  // clack
    float f = (t - FALL - .22f) / .48f;
    for (int i = -1; i <= 1; i++) stick(190 + i * (14 + 8 * f), 168 - 8 * f, 190 + i * (18 + 12 * f), 161 - 11 * f - 3 * (i == 0), 2.6f, CREAM, al(1 - f));
  }
  for (int i = 0; i < 4; i++) {  // he laughs tears
    float f = (t - BURST - .35f - i * .43f) / .55f;
    if (f <= 0 || f >= 1) continue;
    float s = i & 1 ? 1 : -1;
    dot(82 + s * (34 + 14 * f), 128 - hops - 20 * f + 38 * f * f, 3.5f * (1 - f * .45f), hex(0xBCEBFF));
  }
}

// ---- Dandelion at sunset, 14.8 s. Plays only around the real local sunset. ----
//  4-stop golden-hour sky, smooth pure-integer low sun behind hazy plum mountain ridge,
//  golden-crested olive meadow, long cast shadow, glowing backlight, backlit dandelion
//  shedding 9 luminous seeds across the deepening twilight sky.
struct SunsetBg {
  uint16_t coreC, rimC, glowC;
  float sx, sy, sr;
  int yCut;
} sunBg;

void sunsetSky(int y, uint16_t* row) {
  if (y > sunBg.yCut) return;  // rows below are fully covered by opaque meadow hills
  float dy = (y + .5f) - sunBg.sy;
  float ady = fabsf(dy), sr = sunBg.sr;
  if (ady >= sr * 2.55f) return;
  // 6 smooth feathered halo veils + molten sun core (2 blends/ring instead of per-pixel loop!)
  static const float R[6] = {2.55f, 2.15f, 1.80f, 1.48f, 1.24f, 1.06f};
  static const uint8_t A[6] = {15, 19, 24, 32, 44, 64};
  for (int i = 0; i < 6; i++) {
    float r = sr * R[i];
    if (ady >= r) break;
    float hw = sqrtf(r * r - dy * dy);
    int a = (int)clampf(sunBg.sx - hw, 0, W), b = (int)clampf(sunBg.sx + hw + 1, 0, W);
    veil(row, a, b, sunBg.glowC, A[i]);
  }
  if (ady < sr) {
    float hw = sqrtf(sr * sr - dy * dy);
    span(row, (int)(sunBg.sx - hw), (int)(sunBg.sx + hw + 1), sunBg.rimC, sunBg.rimC);
    float cr = sr * .86f;
    if (ady < cr) {
      float cw = sqrtf(cr * cr - dy * dy);
      span(row, (int)(sunBg.sx - cw), (int)(sunBg.sx + cw + 1), sunBg.coreC, sunBg.coreC);
    }
  }
}

void dandelion(float t, uint32_t now, float far, float env, void (*onFace)()) {
  float zoomEnv = far * beat(t, .25f, 1.50f, 13.15f, 14.55f);
  cam.set(76, 148, .44f, zoomEnv);

  float dusk = glide(t, 1.2f, 12.8f);
  uint8_t d = al(dusk) & 0xF8;  // quantized steps so stage sky cache stays warm
  float inhale = beat(t, 4.30f, 4.90f, 5.10f, 5.32f);
  float blow   = beat(t, 5.26f, 5.52f, 6.40f, 6.78f);
  float watch  = beat(t, 6.68f, 7.28f, 11.30f, 11.90f);
  float peace  = beat(t, 11.50f, 12.00f, 13.15f, 13.75f);
  float sigh   = (t > 11.95f && t < 12.75f) ? sinf((t - 11.95f) / .80f * 3.14159f) : 0;

  // Rich golden-hour sky via stage::backdrop (zero extra RAM, cached in stage::skyRow!)
  uint16_t s0 = mix(hex(0x363168), hex(0x1C1A42), d);  // zenith indigo-violet
  uint16_t s1 = mix(hex(0xC66060), hex(0x883E52), d);  // rose-coral mid
  uint16_t s3 = mix(hex(0xFFD676), hex(0xEA9650), d);  // molten horizon honey-gold
  float sunY = floorf(lerpf(134, 162, dusk));
  sunBg.sx = cam.x(158); sunBg.sy = cam.y(sunY); sunBg.sr = cam.s(25);
  sunBg.yCut = (int)cam.y(188);
  sunBg.coreC = mix(hex(0xFFF6C8), hex(0xFFD080), al(dusk * .6f));
  sunBg.glowC = mix(hex(0xFFB85C), hex(0xF0844E), al(dusk * .7f));
  sunBg.rimC = mix(sunBg.glowC, sunBg.coreC, 160);

  backdrop(s0, s1, s3, 132);
  pattern = sunsetSky;
  // Back hazy purple mountain ridge + coral rim -> Mid golden-crested olive meadow -> long cast shadow!
  hill(186, 152, 155, mix(hex(0x88526C), hex(0x523456), d));
  hill(186, 154, 155, mix(hex(0x623D5E), hex(0x3E2646), d));
  hill(118, 177, 310, mix(hex(0xB89444), hex(0x765C38), d));
  hill(118, 180, 310, mix(hex(0x556838), hex(0x34462A), d));
  shadow(56, 195, 62, 11, hex(0x222E1A), .72f);

  Him h;
  h.kx = 1 + .06f * inhale - .04f * blow + .015f * sinf(t * 1.5f);
  h.ky = 1 + .08f * inhale - .05f * blow - .03f * peace - .015f * sinf(t * 1.5f);
  h.yaw = .22f * beat(t, 1.0f, 2.0f, 3.2f, 3.8f)
        + .36f * beat(t, 3.0f, 3.9f, 6.7f, 7.5f)
        + lerpf(.28f, -.04f, glide(t, 7.1f, 11.2f)) * watch;
  h.night = hex(0x3C2242);
  h.dark = .14f + .14f * dusk;
  h.light = mix(hex(0xFFE48C), hex(0xFFAA60), al(dusk * .8f));
  h.lit = .80f * beat(t, .35f, 1.3f, 13.0f, 14.3f);

  h.a.gx = 8 * beat(t, 1.2f, 2.0f, 6.7f, 7.4f) + lerpf(10, -6, glide(t, 6.9f, 11.0f)) * watch;
  h.a.gy = -2 * inhale - 13 * watch;
  h.a.lidL = h.a.lidR = 0;
  h.a.hScale = 1 + .08f * inhale + .10f * watch;
  h.a.roll = -.06f * inhale + .10f * blow - .08f * watch + .06f * peace;
  h.a.mouthO = 4.6f * inhale + 7.2f * blow + 4.2f * sigh;
  h.a.smile = .55f + .38f * fmaxf(watch, peace);
  h.a.blush = .38f + .45f * fmaxf(watch, peace);
  h.a.shape = peace > .35f ? 1 : -1;
  h.a.glintBoost = 1 + .40f * watch;
  h.a.warmGlow = .28f * (1 - .4f * dusk) * beat(t, .4f, 1.4f, 13.0f, 14.2f);
  h.a.leafWind = .18f * (.5f + .5f * sinf(t * 1.8f));
  h.perk = .24f * inhale - .06f * blow + .16f * watch - .10f * peace;
  h.wag = .10f * sinf(t * 1.8f);
  him(h, now, env, onFace);
  if (cam.k > .985f) return;

  // Painterly backlit rose-gold sunset clouds drifting lazily across upper-mid sky
  float cDrift = t * 1.4f;
  uint16_t clBody = mix(hex(0x985072), hex(0x5E345A), d);
  uint16_t clBelly = mix(hex(0xFFBC7C), hex(0xE2846A), d);
  auto softCloud = [&](float cx, float cy, float sc) {
    oval(cx, cy + 1.2f * sc, 25 * sc, 4.8f * sc, clBody, 0, 82);
    oval(cx - 2.5f * sc, cy - 1.8f * sc, 13.5f * sc, 4.0f * sc, clBody, 0, 86);
    oval(cx + 2 * sc, cy + 3.0f * sc, 20 * sc, 2.5f * sc, clBelly, 0, 108);
  };
  softCloud(54 + cDrift, 64, 1);
  softCloud(186 - cDrift * .7f, 78, .85f);

  // Four early evening stars waking gently near the dark violet zenith
  float stIn = glide(t, 7.5f, 11.3f);
  if (stIn > .04f) {
    static const uint8_t SX[4] = {48, 108, 162, 202}, SY[4] = {42, 24, 34, 54};
    for (int i = 0; i < 4; i++) {
      float tw = .5f + .5f * sinf(t * (2.2f + i * .4f) + i * 1.8f);
      if (i < 2) twinkle(SX[i], SY[i], (3.4f + 2.2f * tw) * stIn, CREAM, 0, al((.5f + .5f * tw) * stIn));
      else dot(SX[i], SY[i], 1.6f * stIn, GOLD, al((.45f + .55f * tw) * stIn));
    }
  }

  // Gentle curved breath ribbons sweeping toward the dandelion
  if (blow > .05f) {
    for (int i = 0; i < 3; i++) {
      float f = fmodf(t * 2.2f + i * .34f, 1);
      float x0 = 112 + 44 * f, y0 = 148 - 12 * f + (i - 1) * (4 + 5 * f);
      stick(x0, y0, x0 + 13, y0 - 2.5f, 2.2f, hex(0xFFF8E6), al(blow * .85f * (1 - f)));
    }
  }

  // Backlit golden-hour dandelion at (168, 188 -> 132)
  float post = t - 6.3f;
  float wob = post > 0 && post < 1.8f ? cosf(post * 7.5f) * (1 - post * .55f) : 0;
  float sway = 4.2f * sinf(t * 1.9f) + 11 * blow + 5.5f * wob;
  float bx = 168, by = 188, tx = bx + sway, ty = 132 + .08f * sway * sway;
  float mx = .5f * (bx + tx) - 2.5f + sway * .35f, my = .5f * (by + ty);
  stick(bx, by, mx, my, 3, hex(0x3D5228));
  stick(mx, my, tx, ty, 2.5f, hex(0x4C6430));
  stick(mx + 1, my, tx + 1, ty, 1.2f, hex(0xD8B458), 150);
  oval(bx - 10, by - 5, 9, 3.2f, hex(0x3C5226), -.45f);
  oval(bx + 10, by - 4, 8, 3.0f, hex(0x526A32), .40f);

  // Fluffy backlit puffball (sheds 8 luminous seeds into the sunset breeze, keeps 2 stubborn tufts)
  float remain = 1 - .80f * glide(t, 5.45f, 6.75f);
  if (remain > .25f) {
    dot(tx, ty, 15.5f * (.55f + .45f * remain), hex(0xFFE8A4), al(.35f * remain));
    dot(tx, ty, 12.0f * (.55f + .45f * remain), hex(0xFFF7E4), al(.75f * remain));
  }
  for (int i = 0; i < 8; i++) {
    float gone = i < 2 ? 0 : glide(t, 5.45f + (i - 2) * .14f, 5.75f + (i - 2) * .14f);
    if (gone >= .98f) continue;
    float ang = -2.6f + i * .7854f + .06f * sway, r = 11.5f * (1 - .35f * gone);
    float sx = tx + r * cosf(ang), sy = ty + r * sinf(ang);
    stick(tx, ty, sx, sy, 1, hex(0xFFF4D6), al((1 - gone) * .72f));
    dot(sx, sy, 2.4f * (1 - gone), WHITE, al((1 - gone) * .92f));
  }
  dot(tx, ty, 3.4f, hex(0x7A5E2C));

  // 8 luminous backlit fluff seeds drifting gracefully across the twilight sky
  for (int i = 0; i < 8; i++) {
    float u = t - (5.45f + i * .15f);
    if (u <= 0) continue;
    float fade = 1 - glide(u, 4.7f, 6.1f);
    if (fade <= .04f) continue;
    float vx = i == 2 ? -18.f : -12.f + (i % 4) * 7.5f;
    float vy = i == 2 ? -22.f : -16.f - (i % 3) * 6.5f;
    float sx = tx + vx * u + 13 * sinf(u * (1.4f + i * .17f) + i * 1.3f);
    float sy = ty + vy * u + 6 * cosf(u * 1.9f + i);
    if (sx < -16 || sx > 256 || sy < -16 || sy > 256) continue;
    float shimmer = .70f + .30f * sinf(t * 5 + i * 2.1f);
    float sc = i == 2 ? 1.22f : .88f + .16f * (i % 3);
    dot(sx, sy - 2 * sc, 4.6f * sc, hex(0xFFE698), al(.34f * fade * shimmer));
    stick(sx, sy + 3.0f * sc, sx, sy - 2.2f * sc, 1.4f * sc, hex(0xC8A468), al(.85f * fade));
    dot(sx, sy - 2.6f * sc, 2.6f * sc, WHITE, al(.96f * fade));
  }

  // Fast scanline dark foreground meadow silhouette + swaying grass framing the corners
  uint16_t fgC = mix(hex(0x283620), hex(0x182216), d);
  float fcx[2] = {cam.x(32), cam.x(212)}, fcy[2] = {cam.y(344), cam.y(348)}, fr = cam.s(146);
  int yStart = (int)fminf(fcy[0], fcy[1]) - (int)fr;
  if (yStart < 0) yStart = 0;
  for (int y = yStart; y < H; y++) {
    uint16_t* row = fb + y * W;
    for (int k = 0; k < 2; k++) {
      float dy = (y + .5f) - fcy[k];
      if (dy <= -fr) continue;
      float hw = dy >= 0 ? fr : sqrtf(fr * fr - dy * dy);
      span(row, (int)(fcx[k] - hw), (int)(fcx[k] + hw + 1), fgC, fgC);
    }
  }
  static const uint8_t GX[6] = {10, 22, 34, 188, 206, 224};
  uint16_t gCol = mix(hex(0x22301C), hex(0x141E14), d);
  for (int i = 0; i < 6; i++) {
    float w = 2.4f * sinf(t * 1.9f + i * .9f), hgt = 11 + (i % 3) * 4;
    stick(GX[i], 218, GX[i] + w, 218 - hgt, 2.4f, gCol);
  }
}

// ---- Beware of the leaf, 13.8 s ----
//  1.8 ahh    3.6 one eye: the duck. An idea.    4.9 he takes a breath and goes down
//  5.9 something green is going round the duck    8.3 nothing. Nothing at all.    8.9 got you!
const float DIVE = 5.0f, UP = 8.95f, RIM = 165;
void tiles(int y, uint16_t* row) {
  static float zoom, my, mx;
  static int16_t col[8];
  static bool line[H];
  if (zoom != cam.zoom || my != cam.my || mx != cam.mx) {
    zoom = cam.zoom; my = cam.my; mx = cam.mx;
    for (int i = 0; i < 8; i++) col[i] = (int16_t)clampf(cam.x(15 + i * 30), -5, 300);
    for (int i = 0; i < H; i++) { float wy = (cam.hy + (i - my) / zoom) / 30; line[i] = wy - floorf(wy) < 1.2f / (30 * zoom); }
  }
  const uint16_t LINE = hex(0x6FA3B0);
  if (line[y]) { span(row, 0, W, LINE, LINE); return; }
  for (int x : col) if (x >= 0 && x < W) row[x] = LINE;
}
void duck(float x, float y, float s, float rot, float turn, bool shut, bool beak = false) {  // turn: 1 looks left, -1 right
  const uint16_t c = hex(0xFFD84A), d = hex(0xE0A21E);
  float cs = cosf(rot) * s, sn = sinf(rot) * s;
  auto at = [&](float a, float b) -> Pt { a *= -turn; return {x + a * cs - b * sn, y + a * sn + b * cs}; };
  Pt tail[3] = {at(-10, -3), at(-20, -10), at(-15, 3)}, b = at(-1, 2), h = at(8, -12), w = at(-4, 0), k = at(17, -10), e = at(10, -14), g = at(5, -16);
  if (fabsf(turn) > .2f) shape(tail, 3, d);
  oval(b.x + s, b.y + 1.6f * s, 16.5f * s, 10 * s, d, rot);
  oval(b.x, b.y, 15.5f * s, 9 * s, c, rot);
  oval(k.x, k.y, 6 * s * fabsf(turn), (beak ? 4.4f : 2.9f) * s, hex(0xF2762E), rot);
  dot(h.x + .7f * s, h.y + .8f * s, 9.3f * s, d);
  dot(h.x, h.y, 8.8f * s, c);
  oval(w.x, w.y, 7.5f * s, 4.6f * s, d, rot + .25f * turn);
  dot(g.x, g.y, 2.4f * s, hex(0xFFEFA0));
  if (shut) curve(cam.x(e.x), cam.y(e.y), cam.s(5 * s), cam.s(-2 * s), cam.s(1.6f * s), INK, rot);
  else dot(e.x, e.y, 1.9f * s, INK);
}
void foam(float x, float y, float s, float t) {
  static const int8_t F[6][3] = {{-22, 3, 9}, {-10, -3, 11}, {5, -5, 12}, {19, 1, 9}, {-3, 5, 11}, {11, 6, 10}};
  for (auto& f : F) if (f[1] > 0) dot(x + f[0] * s + .8f, y + (f[1] + 2.6f) * s, f[2] * s, hex(0xA9CFE4));
  for (int i = 0; i < 6; i++) dot(x + F[i][0] * s, y + F[i][1] * s, (F[i][2] + .5f * sinf(turn(t + i, 2.7f))) * s, WHITE);
}
void bath(float t, uint32_t now, float far, float env, void (*onFace)()) {
  cam.set(120, 131, .45f, far * beat(t, .3f, 1.5f, 12.2f, 13.6f));
  float sink = 50 * smooth((cam.k - .5f) / .5f);  // the tub leaves downwards
  backdrop(hex(0x8CC4C8), hex(0xF4D9B4));
  pattern = tiles;
  // A warm lamp on the left, the back of the tub, and the water in it.
  flat(44, 44, 62, 62, hex(0xFFEFC0), .20f);
  flat(44, 44, 38, 38, hex(0xFFF3CC), .34f);
  flat(120, RIM + sink, 109, 25, hex(0xFFF6E4));
  flat(120, RIM + 1.5f + sink, 101, 20.5f, hex(0x3E9AA8));

  bool under = t > DIVE + .35f && t < UP;
  float down = smooth((t - DIVE) / .4f) * (t < UP ? 1 : 1 - smooth((t - UP) / .17f));
  float in = beat(t, 4.3f, 4.8f, DIVE, DIVE + .15f), ahh = beat(t, 1.5f, 1.9f, 3.4f, 3.6f), bob = 1.8f * sinf(turn(t, 3.3f));
  float jump = 13 * hop(t, UP + .05f, .5f), ha = beat(t, UP + .15f, UP + .3f, 10.6f, 10.8f), look = beat(t, 10.8f, 11.0f, 11.5f, 11.7f);
  float after = t - UP - .55f, wob = after > 0 && after < 1.5f ? cosf(after * 15) * (1 - after / 1.5f) : 0;
  // The duck swims to the middle as soon as there is room.
  float dx = 184 - 58 * glide(t, 5.3f, 6.4f), dy = 160 + 6 * glide(t, 5.3f, 6.4f) + bob * .6f;
  // Once round it, then once more and closer.
  float way = clampf((t - 5.75f) / 2.55f, 0, 1), an = -2.6f + way * 11.6f, wide = 78 - 26 * way;
  float lx = 122 + wide * cosf(an), ly = 168 + (10.5f - 2 * way) * sinf(an), fin = beat(t, 5.6f, 5.95f, 8.05f, 8.3f);

  Him h;
  h.up = bob - 128 * down + jump;
  h.a.gx = 0; h.a.gy = 3;
  h.a.smile = .75f; h.a.blush = .7f;
  h.a.allowBlink = false;
  if (t < 3.6f) {
    if (t > 1.5f) h.a.shape = 5;
    h.a.mouthO = 5 * beat(t, 1.9f, 2.15f, 2.5f, 2.8f);
    h.a.roll = .06f * ahh * sinf(turn(t, 3));
  } else if (t < DIVE + .4f) {
    bool both = t > 4.2f;
    if (!both) h.a.shape = 5, h.a.shapeR = 0;
    h.yaw = .22f * beat(t, 3.6f, 3.9f, 4.2f, 4.4f);
    h.a.gx = 13 * (1 - glide(t, 4.15f, 4.35f));
    h.a.gy = 4 - 4 * in;
    h.a.botL = h.a.botR = .16f;
    h.a.smile = .95f;
    h.a.blush = .6f + .4f * in;
    h.a.mouthO = in > .3f ? 7 * in : 0;
    if (in > .7f) h.a.shape = 4;
  } else {
    h.a.shape = ha > .4f ? 1 : 0;
    h.a.jaw = 20 * ha;
    h.a.smile = .95f; h.a.blush = .9f;
    h.a.gy = 3 - 15 * look;
    h.a.hScale = 1 + .08f * look;
    h.a.glintBoost = 1 + .35f * look;
    h.a.roll = .06f * ha * sinf(turn(t, .9f));
  }
  if (t < .4f || t > 12.4f) h.a.shape = -1;
  h.kx = 1 + .07f * in + .06f * wob + .01f * sinf(turn(t, 3.3f));
  h.ky = 1 + .08f * in - .08f * wob + .03f * ha * sinf(turn(t, .31f)) + .10f * beat(t, UP, UP + .1f, UP + .15f, UP + .35f);
  h.perk = -.25f * ahh + .4f * in + .2f * beat(t, 3.7f, 3.9f, 4.2f, 4.5f) - .35f * beat(t, UP + .5f, UP + .6f, 11.5f, 11.9f);
  h.night = hex(0x14384A);
  h.dark = .07f;
  h.light = hex(0xFFF0C4);
  h.lit = -.55f * beat(t, .5f, 1.4f, 12.4f, 13.5f);
  him(h, now, env, onFace);
  if (cam.k > .985f) return;

  const float w = RIM + sink;
  // A small round window. It's evening outside.
  dot(184, 66, 25, hex(0xD9B48C)); dot(184, 65, 23.5f, hex(0xFFF6E4)); dot(184, 65, 19, hex(0x34407E));
  oval(184, 74, 16, 9, hex(0x5A5A9A)); twinkle(191, 57, 4.5f + sinf(turn(t, 2.3f)), CREAM); dot(177, 62, 1.2f, CREAM, 200);
  stick(184, 46, 184, 84, 2.6f, hex(0xFFF6E4)); stick(165, 65, 203, 65, 2.6f, hex(0xFFF6E4));
  auto swim = [&](bool front) {  // the leaf, on the far or on the near side of the duck
    if (!under || fin < .03f || (sinf(an) > 0) != front) return;
    float s = (.72f + .20f * sinf(an)) * fin, dir = sinf(an) > 0 ? -1 : 1;
    float bx = lx, by = ly + sink;
    stick(bx - dir * 26 * s, by + 5 * s, bx, by - 1, 2.4f * s, WHITE, 170);
    stick(bx - dir * 20 * s, by - 5 * s, bx, by - 1, 2.0f * s, WHITE, 120);
    face::leafAt(cam.x(bx), cam.y(by - 9 * fin + 14 * (1 - fin)), .80f * cam.zoom * s, .35f, 0, -.12f * dir);
    oval(bx, by + 3.5f * s, 15 * s, 3.4f * s, hex(0x63BCC4));
  };
  // The water in front of him. It hides everything that is under it.
  constexpr int N = 11;
  Pt p[N + 2];
  for (int i = 0; i < N; i++) { float a = 3.1416f * i / (N - 1); p[i] = {120 + 101 * cosf(a), w + 1.5f + 20.5f * sinf(a)}; }
  p[N] = {60, w + 3}; p[N + 1] = {180, w + 3};
  shape(p, N + 2, hex(0x4FB0BC));
  if (down > .05f && down < .999f) oval(120, w + 10, 52, 8, hex(0x8A8A70), 0, 120);
  else if (!under) oval(120, w + 9, 50, 7.5f, hex(0x7E9484), 0, 130);  // he shimmers through, and his shadow
  for (int i = 0; i < 3; i++) {  // light on the water
    float x = 44 + i * 68 + 5 * sinf(turn(t + i, 3.9f));
    stick(x - 9, w + 9 + i % 2 * 5, x + 9, w + 9 + i % 2 * 5, 2.2f, hex(0xA6E2E4), 170);
  }
  // The duck.
  float scared = beat(t, 6.6f, 7.4f, UP, UP + .05f), slide = smooth((t - 11.65f) / .5f);
  if (t < UP) {
    float dir = !under ? 1 : t > 8.35f ? (t < 8.6f ? 1 : -1) : clampf((dx - lx) * .06f, -1, 1);
    if (fabsf(dir) < .15f) dir = .15f;
    float sh = scared * 1.1f * sinf(turn(t, .09f));
    swim(false);
    oval(dx, dy + 10 + sink, 19, 4, hex(0x2F8796), 0, 150);
    duck(dx + sh, dy + sink, .88f, .07f * sinf(turn(t, 2.1f)), dir, t > 2 && t < 2.15f);
    oval(dx, dy + 10.5f + sink, 17, 2.8f, hex(0x63BCC4));
    swim(true);
  } else {  // got you
    float d = t - UP, air = 30 * hop(t, UP + .12f, .5f) + 7 * hop(t, UP + .62f, .22f);
    float top = 131 - 53 * h.ky + 53 * (1 - h.ky) - h.up - 11 - air;
    float from = clampf(d / .15f, 0, 1);
    float x = lerpf(dx, 120, from), y = lerpf(dy, top, from);
    x = lerpf(x, 186, slide); y = lerpf(y, 160, slide * slide) - 34 * slide * (1 - slide);
    if (slide > .9f) oval(x, y + 10 + sink, 18, 4, hex(0x2F8796), 0, 150);
    duck(x, y + sink, .88f, .10f * sinf(turn(t, .8f)) * (1 - slide) + .45f * hop(t, UP + .1f, .5f), 1, d < .7f, look > .5f);
    if (slide > .9f) oval(x, y + 10.5f + sink, 16, 2.8f, hex(0x63BCC4));
  }
  // Foam: on his head like a hat, and on the water.
  if (t < DIVE + .4f) {
    float hat = springy((t - .9f) / .6f);
    if (hat > .05f) foam(120 + 8 * h.a.roll * 20, 85 - h.up - 9 * (h.ky - 1) * 10, .62f * hat, t);
  }
  foam(44 + 2 * sinf(turn(t, 4.1f)), w + 5, .85f, t);
  foam(202 + 2 * sinf(turn(t, 4.7f)), w + 7, .75f, t + 1.5f);
  // The tub in front of everything.
  const uint16_t TUB = hex(0xFFF6E4), SHADE = hex(0xDDBFA2);
  Pt q[N * 2];
  for (int i = 0; i < N; i++) {
    float a = 3.1416f * i / (N - 1), c = cosf(a), s = sinf(a);
    q[i] = {120 + 109 * c, w + 25 * s};
    q[N * 2 - 1 - i] = {120 + 100 * c, w + 2 + 19.5f * s};
  }
  int y0 = (int)cam.y(w);
  float below = y0 - cam.y(w), size = 1 / cam.s(1), mid = cam.x(120);
  for (int y = y0 < 0 ? 0 : y0; y < H; y++) {
    float v = (below + y - y0) * size, half = cam.s(106 - .0025f * v * v - .1f * v), low = v * (1 / 23.f);
    float gap = low < 1 ? half * sqrtf(1 - low * low) : 0;  // down to the front rim there is water
    uint16_t* row = fb + y * W;
    int l = (int)(mid - half), r = (int)(mid + half);
    span(row, l, gap > 0 ? (int)(mid - gap) : r, SHADE, SHADE);
    if (gap > 0) span(row, (int)(mid + gap) + 1, r, SHADE, SHADE);
  }
  Pt glint[4] = {{52, w + 34}, {70, w + 38}, {80, 262}, {64, 262}};
  shape(glint, 4, hex(0xF3DDC4));
  shape(q, N * 2, TUB);
  // Bubbles: a few soap ones, and those that give him away.
  for (int i = 0; i < (under ? 7 : 4); i++) {
    bool breath = i >= 4;
    float f = t / (breath ? .8f : 3.4f + i * .5f) + i * .31f;
    f -= floorf(f);
    static const uint8_t X[4] = {28, 58, 198, 214};
    float x = breath ? lx + (i - 5) * 7 : X[i] + 5 * sinf(f * 7 + i), y = breath ? ly - 7 * f + sink : w - 14 - (92 + i * 8) * f, r = breath ? 2.2f : 3.2f + i % 3 * 1.5f;
    float a = smooth(f * 6) * (1 - smooth((f - .8f) / .2f));
    if (a < .1f || (breath && fin < .5f && t > 8)) continue;
    dot(x, y, r * a, hex(0xE8FBFF), 110);
    dot(x - r * .35f, y - r * .4f, r * .32f, WHITE);
  }
  for (int k = 0; k < 2; k++) {  // splash
    float d = t - (k ? UP + .02f : DIVE + .15f);
    if (d < 0 || d > .8f) continue;
    for (int i = 0; i < 10; i++) {
      float vx = (i - 4.5f) * 21, vy = -90 - 26 * (i * 7 % 5);
      dot(120 + (i - 4.5f) * 9 + vx * d, w + 4 + vy * d * (k ? 1.15f : .8f) + 270 * d * d, (4.2f - i % 3) * (1 - d), i & 1 ? WHITE : hex(0xA6E2E4));
    }
  }
}
}  // namespace

namespace nights {
void drawDay(const Show& s, float t, uint32_t now, float env, bool work, void (*onFace)()) {
  float far = smooth(env), len = length(s.night) * .001f;
  float acting = work ? 0 : env * fminf(glide(t, 0, .3f), 1 - glide(t, len - .3f, len));
  if (s.night == DAY_PHONE) phone(t, now, far, acting, onFace);
  if (s.night == DAY_DANDELION) dandelion(t, now, far, acting, onFace);
  if (s.night == DAY_BATH) bath(t, now, far, acting, onFace);
}
}  // namespace nights
