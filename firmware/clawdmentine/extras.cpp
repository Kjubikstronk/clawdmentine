// Every function here can be redrawn freely, as long as its
// name, inputs and the meaning of env in extras.h stay the same.
#include "extras.h"
#include "digits.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "face.h"
#include "gfx.h"
#include "fast_sin.h"
using namespace gfx;

namespace extras {
namespace {
const uint16_t INK = hex(0x1E1310), CREAM = hex(0xFFF6EC), GOLD = hex(0xFFE066), AMBER = hex(0xFFC044),
               SKYBLUE = hex(0xD6F0FF), RED = hex(0xFF5A45);
const uint16_t SHD_W  = hex(0x6E2410);
const uint16_t LEAF_D = hex(0x43852F);
const uint16_t LEAF_L = hex(0x6EC249);
const uint16_t LEAF_H = hex(0xB4F478);

float phase(uint32_t now, uint32_t period) { return (now % period) * 6.28319f / period; }
float clampf(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }
float lerpf(float a, float b, float t) { return a + (b - a) * t; }
float smooth(float x) { x = clampf(x, 0, 1); return x * x * (3 - 2 * x); }
float easeOutCubic(float x) { x = clampf(x, 0, 1); float u = 1 - x; return 1 - u * u * u; }
float easeInCubic(float x)  { x = clampf(x, 0, 1); return x * x * x; }
float easeOutBack(float x) {
  x = clampf(x, 0, 1);
  const float c1 = 1.70158f, c3 = c1 + 1.0f;
  float u = x - 1.0f;
  return 1.0f + c3 * u * u * u + c1 * u * u;
}
float springy(float u) {
  if (u <= 0) return 0;
  if (u >= 1) return 1;
  float d = 1 - u;
  return 1 - d * d * d * cosf(u * 8.2f);
}
float calmer(float u) { float v = springy(u); return v > 1 ? 1 + (v - 1) * .3f : v; }
float beat(float t, float a, float b, float c, float d) {
  if (t <= a || t >= d) return 0;
  if (t < b) return smooth((t - a) / (b - a));
  if (t <= c) return 1;
  return 1.0f - smooth((t - c) / (d - c));
}
float bump(float t, float a, float b) { return t <= a || t >= b ? 0 : sinf((t - a) / (b - a) * 3.14159f); }
struct Key { float t, v; };
template <int N> float keys(const Key (&k)[N], float t) {
  if (t <= k[0].t) return k[0].v;
  for (int i = 1; i < N; i++)
    if (t < k[i].t) return lerpf(k[i - 1].v, k[i].v, smooth((t - k[i - 1].t) / (k[i].t - k[i - 1].t)));
  return k[N - 1].v;
}
uint8_t al(float a) { return (uint8_t)(255 * clampf(a, 0, 1)); }

// Unified clear-blue raindrop used EVERYWHERE (weather-rain, weather-storm, scout-rain-soon, scout-umbrella, scout-cut-find).
// Direct-FB plump teardrop in pure sky-blue (0x389BFF) + cobalt rim (0x14428A): never teal, green, grey, or white!
void raindrop(float x, float y, float s, uint8_t a = 255) {
  if (s < 0.18f || a < 10) return;
  int hTop = (int)(7.0f * s + 0.5f);
  int hBot = (int)(5.5f * s + 0.5f);
  float R  = 4.4f * s;
  if (hTop < 2 || R < 1.2f) return;
  const uint16_t DRIM  = hex(0x14428A);  // crisp deep cobalt-blue outline
  const uint16_t DCORE = hex(0x389BFF);  // clear, pure sky-blue core (zero teal/green!)
  const uint16_t DHI   = hex(0xA6DCFF);  // subtle soft light-blue upper-left glint
  int cx = (int)(x + 0.5f), cy = (int)(y + 0.5f);
  float invSpan = 1.0f / (float)(hTop + hBot);
  float glintX = -1.4f * s, glintY = 1.4f * s, glintR2 = (1.45f * s) * (1.45f * s);

  for (int dy = -hTop; dy <= hBot; dy++) {
    int py = cy + dy;
    if ((unsigned)py >= H) continue;
    float t = (float)(dy + hTop) * invSpan;
    float wf;
    if (t < 0.58f) {
      float u = t * (1.0f / 0.58f);
      wf = R * (0.14f + 0.86f * u * sqrtf(u));  // clean classic pointed teardrop top!
    } else {
      float u = (t - 0.58f) * (1.0f / 0.42f);
      wf = R * sqrtf(fmaxf(0.0f, 1.0f - u * u));  // plump rounded lower belly!
    }
    int hw = (int)(wf + 0.5f);
    if (hw < 0) continue;
    uint16_t* row = fb + py * W;
    for (int dx = -hw; dx <= hw; dx++) {
      int px = cx + dx;
      if ((unsigned)px >= W) continue;
      bool rim = (dy == -hTop || dy == hBot || dx == -hw || dx == hw ||
                  (dy == hBot - 1 && (dx <= -hw + 1 || dx >= hw - 1)));
      uint16_t c;
      if (rim) {
        c = DRIM;
      } else {
        float gx = (float)dx - glintX, gy = (float)dy - glintY;
        c = (gx * gx + gy * gy <= glintR2) ? DHI : DCORE;
      }
      row[px] = (a >= 252) ? c : mix(row[px], c, a);
    }
  }
}

// Sweat drop (used in sweating & scout-hot; keeps raindrop() exclusively consistent across all rain scenes).
void drop(float x, float y, float s, uint8_t a) {
  raindrop(x, y, s * 1.15f, a);
}

// Vivid pure-yellow crescent moon with crisp dark outline (stays unmistakable yellow on pale LCD & 96-color GIFs!).
void moon(float x, float y, float r, uint32_t now, uint8_t a = 255) {
  if (r < 2.0f || a < 8) return;
  Pt rim[24], p[24];
  float rock = -.32f + .05f * sinf(phase(now, 7200));
  float cs = cosf(rock), sn = sinf(rock);
  float ro = r + 2.3f, ri = r * .76f - 1.6f;
  for (int i = 0; i < 12; i++) {
    float t = i / 11.0f;
    float angA = -2.26f + t * 4.52f, angB = 2.26f - t * 4.52f;
    float ox = r * cosf(angA), oy = r * sinf(angA);
    float ix = -.48f * r + .76f * r * cosf(angB * .90f), iy = .80f * r * sinf(angB * .90f);
    p[i] = {x - (ox * cs - oy * sn), y + ox * sn + oy * cs};
    p[12 + i] = {x - (ix * cs - iy * sn), y + ix * sn + iy * cs};
    // Full all-around darker outline (expanded outer arc + tighter inner bite, zero stray white dot!)
    float angAo = -2.34f + t * 4.68f, angBo = 2.34f - t * 4.68f;
    float rox = ro * cosf(angAo), roy = ro * sinf(angAo);
    float rix = -.50f * r + ri * cosf(angBo * .90f), riy = (ri + .04f * r) * sinf(angBo * .90f);
    rim[i] = {x - (rox * cs - roy * sn), y + rox * sn + roy * cs};
    rim[12 + i] = {x - (rix * cs - riy * sn), y + rix * sn + riy * cs};
  }
  poly(rim, 24, hex(0x5E2C0C), a);
  poly(p, 24, hex(0xFFE814), a);
}

void sun(float x, float y, float s, uint32_t now, uint8_t a = 255) {
  if (s < .1f || a < 8) return;
  float turn = phase(now, 28000);
  Pt rim[16], ray[16];  // crisp warm amber outline so the sun pops cleanly on sunlit orange
  for (int i = 0; i < 16; i++) {
    float b = turn + i * .3927f, r = (i & 1 ? 12.2f : 20.5f + 1.3f * sinf(phase(now, 3200) + i * 1.5708f)) * s;
    rim[i] = {x + (r + 1.6f * s) * cosf(b), y + (r + 1.6f * s) * sinf(b) + .9f * s};
    ray[i] = {x + r * cosf(b), y + r * sinf(b)};
  }
  poly(rim, 16, hex(0xB84E18), a);
  poly(ray, 16, GOLD, a);
  circle(x, y, 11.4f * s, AMBER, a);
  circle(x - .8f * s, y - 1 * s, 9.6f * s, GOLD, a);
  ellipse(x - 3.8f * s, y - 4.8f * s, 3.4f * s, 2.0f * s, hex(0xFFFBE0), -.6f, (uint8_t)(a * 9 / 10));
}

// Plump, soft, living Sunlit Plush marshmallow cloud (lean 18-pt contour -> ~3.5 us, ZERO harsh line!).
// style: 0 = day cloud, 1 = night cloud (cool blue-periwinkle), 2 = rain brother, 3 = storm brother.
void fluff(float x, float y, float s, int style, uint32_t now, float lookReact = 0.0f, uint8_t a = 255) {
  if (s < 0.08f || a < 8) return;
  bool heavy = style >= 2;
  // Gentle living breath + shy squash/hop reaction when Clawdmentine looks up at it!
  float b0 = sinf(phase(now, 2900));
  float b1 = sinf(phase(now, 3400) + 1.5f);
  float b2 = sinf(phase(now, 2500) + 3.1f);
  float sx = s * (1.0f + 0.028f * b0 + 0.09f * lookReact);
  float sy = s * (1.0f - 0.022f * b0 - 0.08f * lookReact);
  float cy = y + 1.4f * b1 - 2.4f * lookReact;

  // Heavy rain/storm brother has fuller, lower-hanging brooding lobes (not just day cloud in grey!).
  float rL = (heavy ? 11.8f : 10.6f) * (1.0f + 0.045f * b1);
  float rM = (heavy ? 15.0f : 14.0f) * (1.0f + 0.050f * b0);
  float rR = (heavy ? 11.6f : 10.2f) * (1.0f + 0.045f * b2);
  float lx = -12.6f, ly = heavy ? 1.8f : 2.6f;
  float mx = -1.6f,  my = heavy ? -6.6f : -5.6f;
  float rx = 12.0f,  ry = heavy ? 2.4f : 3.2f;
  float bellyY = heavy ? 14.2f : 12.8f;

  // Lean 19-point smooth 3-puff contour (zero self-intersections, 100% solid fast fills!).
  Pt p[19];
  int k = 0;
  for (int i = 0; i < 5; i++) {
    float ang = 1.86f + i * (2.72f / 4.0f);
    p[k++] = {lx + cosf(ang) * rL, ly + sinf(ang) * rL};
  }
  for (int i = 0; i < 6; i++) {
    float ang = 3.33f + i * (2.80f / 5.0f);
    p[k++] = {mx + cosf(ang) * rM, my + sinf(ang) * rM};
  }
  for (int i = 0; i < 5; i++) {
    float ang = -1.61f + i * (2.91f / 4.0f);
    p[k++] = {rx + cosf(ang) * rR, ry + sinf(ang) * rR};
  }
  p[k++] = { 6.0f, bellyY + (heavy ? 1.8f : 1.1f)};
  p[k++] = { 0.0f, bellyY + (heavy ? 1.0f : 0.6f)};
  p[k++] = {-6.5f, bellyY + (heavy ? 1.8f : 1.1f)};

  // Cool sky-periwinkle/indigo palettes so shape + shade carry the cloud even on a paler peach LCD!
  static const uint32_t RIM[4]   = {0x5A769A, 0x3D527C, 0x283554, 0x1D2340};
  static const uint32_t BELLY[4] = {0xB2CBE6, 0x7A93C0, 0x566B92, 0x3E4C72};
  static const uint32_t TOP[4]   = {0xF3F9FF, 0xB8CDE8, 0x8EA3C4, 0x6C7DA6};
  static const uint32_t HI[4]    = {0xFFFFFF, 0xDCE8FA, 0xBACCE6, 0x98A9CE};
  int st = style < 0 ? 0 : style > 3 ? 3 : style;

  Pt rim[19], bel[19], top[19];
  for (int i = 0; i < 19; i++) {
    float px = p[i].x * sx, py = p[i].y * sy;
    rim[i] = {x + px * 1.07f + 0.6f * s, cy + py * 1.08f + 1.5f * s};
    bel[i] = {x + px,                    cy + py};
    float tuck = p[i].y > 5.0f ? 0.72f : 0.94f;
    top[i] = {x + px * 0.94f - 0.8f * s, cy + py * tuck - 2.2f * s};
  }
  poly(rim, 19, hex(RIM[st]), a);
  poly(bel, 19, hex(BELLY[st]), a);
  poly(top, 19, hex(TOP[st]), a);
  // Crisp 6-pt sunlit specular gleam on hero dome (5x faster than 32-pt ellipse!)
  float hx = x - 5.2f * sx, hy = cy - 11.2f * sy;
  Pt hi[6] = {{hx - 4.8f * sx, hy + 1.2f * sy}, {hx - 2.4f * sx, hy - 2.4f * sy}, {hx + 2.4f * sx, hy - 2.8f * sy},
              {hx + 4.8f * sx, hy - 0.4f * sy}, {hx + 2.0f * sx, hy + 2.0f * sy}, {hx - 2.6f * sx, hy + 2.2f * sy}};
  poly(hi, 6, hex(HI[st]), a);
}

// ---- Fireworks ----
const uint16_t SPARKS[6] = {hex(0xFFD84A), hex(0xFF7B8E), hex(0x7FD8FF), hex(0x9CF08A), hex(0xFFA24A), hex(0xE8A8FF)};

void burst(float x, float y, int kind, uint16_t c, uint32_t h, float f, float env) {
  float open = 1 - (1 - f) * (1 - f) * (1 - f), fade = clampf((1 - f) * 2.2f, 0, 1) * env;
  if (f < .14f) {
    float u = 1 - f / .14f;
    circle(x, y, 19 * u + 4, c, al(env * u * .7f));
    circle(x, y, 11 * u + 3, hex(0xFFFBEA), al(env));
  };
  if (fade < .03f) return;
  if (kind == 2) {
    for (int i = 0; i < 16; i++) {
      float a = i * .3927f, sn = sinf(a);
      float hx = 16 * sn * sn * sn, hy = -(13 * cosf(a) - 5 * cosf(2 * a) - 2 * cosf(3 * a) - cosf(4 * a));
      circle(x + hx * 2.3f * open, y + hy * 2.3f * open + 14 * f * f, 4.6f - 1.8f * f, i % 2 ? c : hex(0xFFD0DC), al(fade));
    }
    return;
  }
  int n = 10;
  float turn = (h & 63) * .01f, reach = kind == 1 ? 40 : 47;
  for (int i = 0; i < n; i++) {
    float a = turn + i * 6.28319f / n, cs = cosf(a), sn = sinf(a);
    float fall = (kind == 1 ? 46 : 15) * f * f;
    float tail = kind == 1 ? .30f : .20f, back = clampf(open - tail * (1 - f * .7f), 0, 1);
    float px = x + reach * open * cs, py = y + reach * open * sn + fall;
    float qx = x + reach * back * cs, qy = y + reach * back * sn + fall * (kind == 1 ? .45f : .8f);
    line(qx, qy, px, py, 4.6f - 1.6f * f, c, al(fade));
    if (i % 2) circle(px, py, 3.3f - f, hex(0xFFFBEA), al(fade));
    if (kind != 1 && i % 2 == 0) {
      float r = reach * .52f * open;
      circle(x + r * cosf(a + .26f), y + r * sinf(a + .26f) + fall * .8f, 3.4f - 1.2f * f, kind == 3 ? hex(0xFFFBEA) : GOLD, al(fade));
    }
  }
  if (f > .45f)
    for (int i = 0; i < 4; i++) {
      float a = turn + i * 1.7f + .4f, tw = sinf(f * 40 + i * 2);
      if (tw > 0) sparkle(x + reach * .8f * cosf(a), y + reach * .7f * sinf(a) + 20 * f * f, 6 * tw * (1.3f - f), CREAM, a, al(env));
    }
}
}  // namespace

void newYear(int32_t ms, int year, float, float, float env) {
  if (env <= 0.02f) return;
  char b[24];
  static const uint8_t STAR[7][2] = {{38, 76}, {60, 48}, {88, 62}, {154, 58}, {184, 52}, {204, 84}, {30, 112}};
  for (int i = 0; i < 7; i++) {
    float tw = .55f + .45f * sinf(phase(ms + 20000 + i * 577, 2100 + i * 230));
    circle(STAR[i][0], STAR[i][1], 1.1f + .8f * tw, CREAM, al(tw * env * .8f));
  }
  if (ms < 0) {
    int left = (-ms + 999) / 1000;
    float f = (1000 - (-ms) % 1000) % 1000 / 1000.0f;
    float in = smooth(f / .16f), out = smooth((f - .86f) / .14f), rise = 8 * (1 - in) - 10 * out;
    bool close = left <= 3;
    snprintf(b, sizeof b, "%d", left);
    if (f < .55f) {
      float u = f / .55f, r = 34 + (close ? 30 : 16) * (1 - (1 - u) * (1 - u));
      arc(120, 78, r - 4 * (1 - u) - 1, r, 0, 360, close ? GOLD : CREAM, al((1 - u) * .8f * env));
    }
    text(FONT_XL, 122, 81 + rise, b, hex(0x2C1D50), CENTER, al(in * (1 - out) * env * .5f));
    text(FONT_XL, 120, 78 + rise, b, close ? GOLD : CREAM, CENTER, al(in * (1 - out) * env));
    return;
  }
  bool loud = ms < 60000;
  uint32_t period = loud ? 2700 : 5200;
  for (int r = 0; r < 3; r++) {
    uint32_t t = ms + period - r * period / 3;
    if (ms < 2700 && r == 0) t = ms + 430;
    else if (t < period) continue;
    uint32_t n = t / period * 3 + r, h = n * 2654435761u;
    float u = t % period / 2150.0f;
    if (u >= 1) continue;
    static const uint8_t PLACE[6][2] = {{120, 62}, {66, 78}, {174, 72}, {92, 58}, {182, 90}, {58, 92}};
    int spot = n % 6;
    float x = PLACE[spot][0] + (int)(h >> 28) - 8, y = PLACE[spot][1];
    int kind = n % 9 == 3 ? 2 : (h >> 20) % 5 == 1 ? 1 : (h >> 20) % 5 == 2 ? 3 : 0;
    uint16_t c = kind == 1 ? SPARKS[0] : kind == 2 ? SPARKS[1] : SPARKS[(h >> 24) % 6];
    if (u < .2f) {
      float f = u / .2f, ease = 1 - (1 - f) * (1 - f), sx = 120 + (x < 120 ? -78 : 78);
      float ry = 206 - (206 - y) * ease, rx = sx + (x - sx) * f;
      line(rx, ry, rx - (x - sx) * .10f, ry + 16 * (1 - f) + 4, 3.6f, GOLD, al(env * .85f));
      circle(rx, ry, 2.6f, hex(0xFFFBEA), al(env));
    } else {
      float f = (u - .2f) / .8f;
      burst(x, y, kind, c, h, f, env);
      float glow = (1 - f) * (1 - f) * env;
      if (glow > .06f) {
        float mid = x < 100 ? 292 : x > 140 ? 68 : (n & 1) ? 58 : 302;
        arc(120, 120, 112, 118, mid - 34, mid + 34, c, al(glow * .85f));
      }
    }
  }
  float in = smooth(ms / 420.0f), big = ms < 3600 ? 1 - smooth((ms - 3200) / 400.0f) : 0;
  snprintf(b, sizeof b, year ? "%d" : "", year);
  float ty = 108 - 10 * (1 - in);
  if (big > .5f) {
    text(FONT_XL, 122, ty + 1, b, hex(0x2C1D50), CENTER, al(in * (big * 2 - 1) * env * .5f));
    text(FONT_XL, 120, ty - 2, b, hex(0xFFF3C4), CENTER, al(in * (big * 2 - 1) * env));
  } else {
    float a = (1 - big * 2) * env;
    text(FONT_L, 122, 113, b, hex(0x2C1D50), CENTER, al(a * .5f));
    text(FONT_L, 120, 110, b, hex(0xFFF3C4), CENTER, al(a));
  }
  text(FONT_S, 120, 208, "Happy New Year!", CREAM, CENTER, al(smooth((ms - 500) / 600.0f) * env));
}

// ============================================================================
// SUNLIT PLUSH ICING KIT: shared by the calm clock, the away-trip clock, and
// all weather words so every view belongs to one warm, tactile world.
// ============================================================================
namespace {
constexpr int TUBE_MAX = 24;
struct Tube {
  Pt mid[TUBE_MAX], nor[TUBE_MAX];
  int n = 0;
  void add(float x, float y) { if (n < TUBE_MAX) mid[n++] = {x, y}; }
  void finish() {
    for (int i = 0; i < n; i++) {
      Pt a = mid[i ? i - 1 : 0], b = mid[i < n - 1 ? i + 1 : n - 1];
      float dx = b.x - a.x, dy = b.y - a.y, l = sqrtf(dx * dx + dy * dy);
      l = l > .01f ? 1 / l : 0;
      nor[i] = {-dy * l, dx * l};
    }
  }
  void draw(float width, uint16_t c, uint8_t a = 255, float ox = 0, float oy = 0, int from = 0, int to = TUBE_MAX) const {
    if (to > n - 1) to = n - 1;
    if (to <= from || width < .4f || !a) return;
    Pt p[TUBE_MAX * 2 + 6];
    int k = 0;
    float r = width * .5f;
    auto cap = [&](int i, float s) {
      Pt m = {mid[i].x + ox, mid[i].y + oy}, v = {nor[i].x * r * s, nor[i].y * r * s};
      p[k++] = {m.x - v.x * .7f + v.y * .72f, m.y - v.y * .7f - v.x * .72f};
      p[k++] = {m.x + v.y, m.y - v.x};
      p[k++] = {m.x + v.x * .7f + v.y * .72f, m.y + v.y * .7f - v.x * .72f};
    };
    for (int i = from; i <= to; i++) p[k++] = {mid[i].x - nor[i].x * r + ox, mid[i].y - nor[i].y * r + oy};
    cap(to, 1);
    for (int i = to; i >= from; i--) p[k++] = {mid[i].x + nor[i].x * r + ox, mid[i].y + nor[i].y * r + oy};
    cap(from, -1);
    poly(p, k, c, a);
  }
};

// Middle lines of the plump rounded digits, in thirds of a pixel.
const int8_t INK_PATH[] = {
  12,9,21,2,33,0,45,2,54,9,61,20,65,35,66,55,65,76,61,91,54,102,45,109,33,111,21,109,12,102,5,91,1,76,0,56,1,35,5,20,12,9,
  0,22,17,8,23,5,26,12,26,111,
  3,28,6,16,14,7,23,1,34,-1,45,1,54,7,61,16,63,28,59,44,49,58,35,73,19,88,4,102,5,110,12,111,66,111,
  4,14,14,5,26,1,38,0,49,4,57,13,60,26,57,37,50,45,40,50,27,52,27,52,40,53,51,57,59,63,64,71,66,81,63,94,57,104,47,109,35,112,22,110,10,105,0,96,
  42,0,4,69,3,75,9,76,69,76,51,42,51,111,
  58,0,22,0,15,2,12,9,8,48,19,42,31,40,44,42,55,48,63,59,66,75,63,90,57,101,47,108,35,111,22,110,10,105,0,96,
  51,0,34,9,20,21,9,37,2,55,0,75,3,91,10,102,21,109,33,111,45,109,56,102,63,91,66,75,62,58,51,48,37,44,21,46,9,55,1,69,
  0,0,52,0,60,2,60,10,24,111,
  17,5,28,0,40,1,51,7,59,16,61,28,58,40,49,49,38,54,26,53,15,47,7,38,5,26,8,14,17,5,14,57,26,52,40,52,52,57,62,66,66,78,64,90,58,101,46,108,33,111,20,108,8,101,2,90,0,78,4,66,14,57,
  15,111,32,102,46,90,57,74,64,56,66,36,63,20,56,9,45,2,33,0,21,2,10,9,3,20,0,36,4,53,15,63,29,67,45,65,57,56,65,42
};
struct Numeral { uint8_t at0, n0, at1, n1; float w; };
const Numeral NUMERALS[10] = {
  {0, 21, 0, 0, 22}, {21, 5, 0, 0, 8.5}, {26, 17, 0, 0, 22}, {43, 11, 54, 13, 22}, {67, 5, 72, 2, 23},
  {74, 18, 0, 0, 22}, {92, 20, 0, 0, 22}, {112, 5, 0, 0, 21}, {117, 15, 132, 16, 22}, {148, 20, 0, 0, 22}
};
constexpr float DIGIT_H = 37, DIGIT_W = 12.4f, DIGIT_RIM = 17.6f;

void icingDigit(int d, float x, float foot, float scale, float k, float rot, bool dusk, uint8_t a) {
  if (scale * k < .08f || a < 8) return;
  const Numeral& N = NUMERALS[d % 10];
  float sx = scale * clampf(1.0f / sqrtf(fmaxf(0.20f, k)), 0.80f, 1.32f);
  float sy = scale * k;
  float cs = cosf(rot), sn = sinf(rot);
  float baseY = foot - DIGIT_W * 0.5f * scale;
  Tube s[2];
  int parts = N.n1 ? 2 : 1;
  for (int p = 0; p < parts; p++) {
    int at = p ? N.at1 : N.at0, n = p ? N.n1 : N.n0;
    for (int i = 0; i < n; i++) {
      float lx = (INK_PATH[(at + i) * 2] * .33333f - N.w * .5f) * sx;
      float ly = -(DIGIT_H - INK_PATH[(at + i) * 2 + 1] * .33333f) * sy;
      s[p].add(x + lx * cs - ly * sn, baseY + lx * sn + ly * cs);
    }
    s[p].finish();
  }
  const uint16_t rim  = dusk ? hex(0x260F08) : hex(0x5A1C0E);
  const uint16_t low  = dusk ? hex(0xDDA878) : hex(0xFFC98F);
  const uint16_t body = dusk ? hex(0xFFE9C9) : hex(0xFFF6E6);
  const uint16_t lit  = dusk ? hex(0xFFFDF0) : hex(0xFFFFFF);
  for (int p = 0; p < parts; p++) s[p].draw((DIGIT_RIM + .6f) * scale, rim, a, .5f * scale, 1.2f * scale);
  for (int p = 0; p < parts; p++) s[p].draw(DIGIT_W * scale, low, a);
  for (int p = 0; p < parts; p++) s[p].draw((DIGIT_W - 2.8f) * scale, body, a, -.4f * scale, -1.5f * scale);
  int best = 0;
  for (int i = 1; i < s[0].n; i++)
    if (s[0].mid[i].x + s[0].mid[i].y * .8f < s[0].mid[best].x + s[0].mid[best].y * .8f) best = i;
  s[0].draw(2.6f * scale, lit, a, -2.4f * scale, -3.0f * scale, best > 0 ? best - 1 : 0, best + 1);
}

// The digit at rest, copied from flash. Much faster than drawing it.
void restingDigit(int d, int cx, int foot, bool dusk) {
  const DigitPixels& D = DIGIT_PIXELS[dusk][d];
  int x = 0, y = foot - DIGIT_UP;
  for (int i = 0; i < D.count; i++) {
    int l = D.runs[i] & 31, s = D.runs[i] >> 5 & 7;
    uint16_t c = DIGIT_COLORS[dusk][D.runs[i] >> 8];
    while (l) {
      int part = l < DIGIT_HALF * 2 - x ? l : DIGIT_HALF * 2 - x;
      if (s && y >= 0 && y < H) {
        uint16_t* p = gfx::fb + y * W + cx - DIGIT_HALF + x;
        for (int j = 0; j < part; j++) p[j] = s == 7 ? c : mix(p[j], c, s * 36);
      }
      x += part; l -= part;
      if (x == DIGIT_HALF * 2) x = 0, y++;
    }
  }
}

// Plain round cream colon dot matching the icing digits (same outline & cream, no leaf, no orange).
void colonDot(float cx, float cy, float r, bool dusk, uint8_t a) {
  if (r < 1.0f || a < 8) return;
  const uint16_t rim  = dusk ? hex(0x260F08) : hex(0x5A1C0E);
  const uint16_t low  = dusk ? hex(0xDDA878) : hex(0xFFC98F);
  const uint16_t body = dusk ? hex(0xFFE9C9) : hex(0xFFF6E6);
  circle(cx + .4f, cy + .9f, r + 2.4f, rim, a);
  circle(cx, cy, r, low, a);
  circle(cx - .3f, cy - .7f, r * .86f, body, a);
}

void icingText(const Font& f, float x, float y, const char* s, float a, bool dusk = false) {
  if (a < .03f || !s || !*s) return;
  uint8_t ba = al(a);
  const uint16_t rim = dusk ? hex(0x260F08) : hex(0x5A1C0E);
  static const int8_t EDGE[4][2] = {{-2, -1}, {2, -1}, {-2, 2}, {2, 2}};
  for (auto& e : EDGE) text(f, x + e[0], y + e[1], s, rim, CENTER, ba);
  text(f, x, y + 3.0f, s, rim, CENTER, ba);
  text(f, x, y + 1.0f, s, dusk ? hex(0xDDA878) : hex(0xFFC98F), CENTER, ba);
  text(f, x, y,        s, dusk ? hex(0xFFE9C9) : hex(0xFFF6E6), CENTER, ba);
}

void drawIcingLine(const char* s, float cx, float cy, float a, float maxW = 192.0f, bool dusk = false) {
  if (a < 0.03f || !s || !*s) return;
  int wB = textWidth(FONT_B, s);
  const Font& f = (wB <= (int)maxW) ? FONT_B : FONT_M;
  int tw = textWidth(f, s);
  float dy = cy - 120.0f;
  float chord = sqrtf(fmaxf(0.0f, 111.0f * 111.0f - dy * dy));
  float half = tw * 0.5f + 5.0f;
  if (cx + half > 120.0f + chord) cx = 120.0f + chord - half;
  if (cx - half < 120.0f - chord) cx = 120.0f - chord + half;
  icingText(f, cx, cy, s, a, dusk);
}

// Chunky two-layer knitted winter scarf hugging softly under his chin, with an unmistakable
// overlapping wrap fold, plush pillow knot, and dual swinging fringed ends.
// Painted straight into gfx::fb with flat integer spans & zero overdraw (faster than typing!).
// enter: 0..1 snug wrap-in animation; leave: 0..1 solid drop-off below rim (normal exit or work cut-in).
void drawWrapScarf(float fx, float fy, float roll, uint32_t now, float enter,
                   float leave = 0.0f, bool coldNews = false, bool windy = false) {
  if (enter <= 0.02f || leave >= 0.99f) return;
  float cl = clampf(enter, 0.0f, 1.0f);
  float lv = clampf(leave, 0.0f, 1.0f);
  // Entering: bouncy hug-in wrap right under his chin (never a wipe, never crosses eyes or digits!).
  // Exiting / work cut-in: drops 100% SOLID straight below the rim (never fades or shrinks to a crumb!).
  float u1 = cl - 1.0f;
  float pop = cl < 1.0f ? (1.0f + 1.55f * u1 * u1 * u1 + 0.55f * u1 * u1) : 1.0f;
  float enterScale = cl < 1.0f ? clampf(pop, 0.22f, 1.10f) : 1.0f;
  float dropY = 175.0f * lv * lv + 38.0f * lv;
  float liftY = (1.0f - pop) * 24.0f + dropY;
  if (liftY > 148.0f) return;

  const uint16_t OUT    = hex(0x0E2F3D);  // deep pine-navy cloth outline & fold shadow
  const uint16_t BACK   = hex(0x1B5E73);  // deeper shaded teal on under-wrap & back tail
  const uint16_t BASE   = hex(0x287E97);  // warm winter spruce-teal main wool
  const uint16_t LIT    = hex(0x4AA7BF);  // sunlit plush upper cloth curve
  const uint16_t HI     = hex(0x88DCEF);  // soft upper-left wool catchlight
  const uint16_t CREASE = hex(0x134151);  // chunky knit rib & gather crease
  const uint16_t CRM    = hex(0xFFF4E2);  // bold warm cream stripes & fringe
  const uint16_t CRM_D  = hex(0xD8BEA4);  // shaded cream on back layer & back fringe

  // Precomputed tables (initialized once!): padded wool/cream ramps (with deep limb-shadow tail!),
  // spherical wrap thickness profile (NEVER tapers to a floating point!), organic puff edges, ribs & invSpan.
  static uint16_t fWool[52], fCrm[44], bWool[44], bCrm[44];
  static uint16_t wrapEnv[129];      // rim-to-rim wrap profile: full & plush across chin, smooth 0.56 wrap around sides!
  static int16_t  puffTab[2][2][129];
  static int8_t   ribTab[129];
  static int32_t  invSpanTab[64];
  if (!wrapEnv[64]) {
    uint16_t rawF[44], rawFC[44], rawB[44], rawBC[44];
    for (int k = 0; k < 32; k++) {
      if (k < 6)       rawF[k] = mix(LIT, HI, (uint8_t)(k * 38));
      else if (k < 13) rawF[k] = mix(HI, LIT, (uint8_t)((k - 6) * 36));
      else if (k < 22) rawF[k] = mix(LIT, BASE, (uint8_t)((k - 13) * 28));
      else             rawF[k] = mix(BASE, BACK, (uint8_t)((k - 22) * 26));
      if (k < 12)      rawFC[k] = mix(CRM, hex(0xFFFFFF), (uint8_t)(k < 6 ? k * 24 : (12 - k) * 24));
      else if (k < 23) rawFC[k] = mix(CRM, CRM_D, (uint8_t)((k - 12) * 14));
      else             rawFC[k] = mix(CRM_D, hex(0xB4977F), (uint8_t)((k - 23) * 24));
      rawB[k]  = k < 12 ? mix(BASE, BACK, (uint8_t)(k * 18)) : mix(BACK, CREASE, (uint8_t)((k - 12) * 11));
      rawBC[k] = k < 15 ? mix(CRM_D, hex(0xC2A78E), (uint8_t)(k * 14))
                        : mix(hex(0xC2A78E), hex(0x8D7462), (uint8_t)((k - 15) * 14));
    }
    // Limb-darkening extension (indices 32..43): smoothly deepens into spherical shadow at left/right bezel edges!
    for (int k = 32; k < 44; k++) {
      uint8_t s = (uint8_t)((k - 31) * 16);
      rawF[k]  = mix(rawF[31],  OUT, s);
      rawFC[k] = mix(rawFC[31], hex(0x523B32), s);
      rawB[k]  = mix(rawB[31],  OUT, s);
      rawBC[k] = mix(rawBC[31], hex(0x423029), s);
    }
    for (int i = 0; i < 52; i++) {
      int k = i - 4;
      fWool[i] = rawF[k < 0 ? 0 : k > 43 ? 43 : k];
    }
    for (int i = 0; i < 44; i++) { fCrm[i] = rawFC[i]; bWool[i] = rawB[i]; bCrm[i] = rawBC[i]; }
    for (int i = 0; i <= 128; i++) {
      float u = i * (1.0f / 128.0f), t = u * 2.0f - 1.0f, t2 = t * t;
      // Full plush middle (1.0) smoothly foreshortening to 0.56 as cloth curves behind his round body (ZERO point!).
      float e = 0.56f + 0.44f * (1.0f - t2) * (1.0f - 0.35f * t2);
      wrapEnv[i] = (uint16_t)lroundf(e * 1024.0f);
      float mask = 0.35f + 0.65f * (1.0f - t2);
      for (int b = 0; b < 2; b++) {
        float ph = b ? 2.1f : 0.4f;
        puffTab[b][0][i] = (int16_t)lroundf((1.75f * sinf(u * 13.5f + ph) + 0.75f * cosf(u * 23.0f + ph)) * mask * 256.0f);
        puffTab[b][1][i] = (int16_t)lroundf((2.05f * cosf(u * 11.2f + ph) + 0.75f * sinf(u * 19.5f - ph)) * mask * 256.0f);
      }
      float rib = sinf(u * 44.0f + 0.6f);
      ribTab[i] = rib < -0.42f ? 3 : (rib > 0.55f ? -2 : 0);
    }
    invSpanTab[0] = 0;
    for (int i = 1; i < 64; i++) invSpanTab[i] = (31 << 16) / i;
  }

  float sc = coldNews ? 1.03f : 0.92f;
  // Stays wrapped rim-to-rim on enter (NO shrinking into a floating middle stub!); hugs snugly onto his chin!
  float sx = sc;
  float sy = sc * lerpf(0.30f, 1.0f, enterScale);
  float cx = 120.0f + (fx - 120.0f) * 0.38f;  // anchored to his round body sphere so edges always reach the bezel!
  float cy = fy + (coldNews ? 48.0f : 44.0f) + liftY;
  float tilt = clampf(roll, -0.22f, 0.22f) * 0.36f;
  float breath = 0.9f * sinf(phase(now, 4100));
  float cs = cosf(tilt), sn = sinf(tilt);

  auto flr = [](float v) -> int { int i = (int)v; return v < (float)i ? i - 1 : i; };
  auto cil = [](float v) -> int { int i = (int)v; return v > (float)i ? i + 1 : i; };
  auto pt = [&](float lx, float ly) -> Pt {
    float x = lx * sx, y = ly * sy + breath;
    return {cx + x * cs - y * sn, cy + x * sn + y * cs};
  };

  // Front wrap spans cleanly past the LEFT edge of the 240x240 circle (-200) right into the knot (+52)!
  // Back wrap spans cleanly past BOTH left & right edges of the 240x240 circle (-200..+200) in every frame!
  const float FRONT_XL = -200.0f, FRONT_XR = 52.0f;
  const float BACK_XL  = -200.0f, BACK_XR  = 200.0f;

  // The board has no unit for decimal numbers, so everything per column is in whole numbers:
  // positions in 1/256 pixel, and bx (-1 to 1 across his body) in 1/16384.
  struct Band {
    int x0, x1;           // columns
    int32_t y, dy;        // the middle line in 1/65536 pixel, and its step per column
    int32_t half, sag, slant;
    int puff;
  };
  const int32_t bxStep = 1048576 / 120;  // across the whole circle, so both ends leave the picture
  const int32_t puffScale = (int32_t)(sy * 256.0f);
  auto makeBand = [&](float xL, float xR, float yMid, float sag, float thick, float slant, int puff) {
    Band b;
    float sxL = cx + xL * sx * cs, span = (xR - xL) * sx * cs;
    b.x0 = cil(sxL); b.x1 = span < 6.0f ? -1 : flr(sxL + span);
    if (b.x0 < 0) b.x0 = 0;
    if (b.x1 >= W) b.x1 = W - 1;
    float slope = sn / cs;
    b.dy = (int32_t)(slope * 65536.0f);
    b.y = (int32_t)((cy + breath + yMid * sy + xL * sx * sn - sxL * slope) * 65536.0f);
    b.half = (int32_t)(thick * 0.5f * sy * 256.0f);
    b.sag = (int32_t)(sag * sy * 256.0f);
    b.slant = (int32_t)(slant * sy * 256.0f);
    b.puff = puff;
    return b;
  };
  // Upper and lower edge of the cloth in one column. False if there is none.
  auto edges = [&](const Band& b, int px, int32_t bx, int idx, int32_t& yf0, int32_t& yf1) {
    int32_t h = wrapEnv[idx] * b.half >> 10;
    if (h < 307) return false;
    int32_t ym = ((b.y + px * b.dy) >> 8) + (b.sag * (16384 - (bx * bx >> 14)) >> 14) + (b.slant * bx >> 14);
    yf0 = ym - h - (puffTab[b.puff][0][idx] * puffScale >> 8);
    yf1 = ym + h + (puffTab[b.puff][1][idx] * puffScale >> 8);
    return yf1 - yf0 >= 512;
  };
  auto acrossBody = [&](int px, int& idx) {
    int32_t bx = (px - 120) * bxStep >> 6;
    bx = bx < -16384 ? -16384 : bx > 16384 ? 16384 : bx;
    idx = ((bx + 16384) * 128 + 16384) >> 15;
    return bx;
  };
  const float sagBoth = coldNews ? 26.0f : 23.0f;
  const Band front = makeBand(FRONT_XL, FRONT_XR, -10.0f, sagBoth, 35.0f, 6.5f, 1);

  // ---- Helper 1: Direct-FB rim-to-rim wrapped knitted wool band (spherical curve + limb shadow!) ----
  auto drawWoolBand = [&](const Band& band, int32_t stripeBX, bool isFront) {
    const int32_t baseOut = (int32_t)(2.65f * sc * 256.0f);
    const int crHalfI = (int)(1.35f * sc + 0.5f);

    for (int px = band.x0; px <= band.x1; px++) {
      int idx;
      int32_t yf0, yf1, bx = acrossBody(px, idx);
      if (!edges(band, px, bx, idx, yf0, yf1)) continue;
      int32_t bx2 = bx * bx >> 14, spanY = yf1 - yf0;
      int y0 = yf0 >> 8, y1 = (yf1 + 255) >> 8;

      // The back band stays out of the front band, and skips the column if nothing of it shows.
      int oT = H, oB = -1;
      int32_t f0, f1;
      if (!isFront && px >= front.x0 && px <= front.x1 && edges(front, px, bx, idx, f0, f1)) {
        oT = (f0 >> 8) + 1; oB = ((f1 + 255) >> 8) - 1;
        if (oT >= oB) { oT = H; oB = -1; }
        else if (y0 >= oT && y1 <= oB) continue;
      }

      int32_t outPx = spanY * 102 >> 8;
      if (outPx > baseOut) outPx = baseOut;
      int limbShift = (bx2 * bx2 >> 14) * 11 >> 14;

      bool aaEdge = bx2 < 11141;
      if (y0 >= 0 && y0 < H && (y0 < oT || y0 > oB)) {
        fb[y0 * W + px] = aaEdge ? mix(fb[y0 * W + px], OUT, (uint8_t)((256 - (yf0 & 255)) * 255 >> 8)) : OUT;
      }
      if (y1 >= 0 && y1 < H && (y1 < oT || y1 > oB)) {
        if (aaEdge) {
          uint8_t fa = (uint8_t)((yf1 - (y1 - 1) * 256) * 255 >> 8);
          if (isFront && fa < 136) fa = 136;
          fb[y1 * W + px] = mix(fb[y1 * W + px], OUT, fa);
        } else {
          fb[y1 * W + px] = OUT;
        }
      }
      if (isFront && bx > -10158 && bx < 7209 && y1 + 1 >= 0 && y1 + 1 < H) {
        fb[(y1 + 1) * W + px] = mix(fb[(y1 + 1) * W + px], OUT, 128);
      }

      int ys = y0 + 1 < 0 ? 0 : y0 + 1;
      int ye = y1 - 1 >= H ? H - 1 : y1 - 1;
      if (ys > ye) continue;

      int inTop = (yf0 + outPx + 255) >> 8;
      int inBot = (yf1 - outPx) >> 8;
      if (inTop < ys) inTop = ys;
      if (inBot > ye) inBot = ye;
      int inSpan = inBot - inTop;
      int32_t dkFix = inSpan <= 0 ? 0 : (inSpan < 64 ? invSpanTab[inSpan] : (31 << 16) / inSpan);

      // Helper to paint vertical segment [segA..segB] cleanly without touching front-occluded pixels!
      auto paintSeg = [&](int segA, int segB) {
        if (segA > segB) return;
        int tEnd = segB < inTop - 1 ? segB : inTop - 1;
        uint16_t* col = fb + segA * W + px;
        for (int py = segA; py <= tEnd; py++, col += W) *col = OUT;

        int mA = segA > inTop ? segA : inTop;
        int mB = segB < inBot ? segB : inBot;
        if (mA <= mB) {
          int32_t kFix = (mA - inTop) * dkFix;
          const uint16_t* wool = isFront ? (fWool + 4 + ribTab[idx] + limbShift) : (bWool + limbShift);
          const uint16_t* crm  = isFront ? (fCrm + limbShift) : (bCrm + limbShift);
          bool nearStripe = bx - stripeBX < 2294 && stripeBX - bx < 2294;
          bool hasCrease = isFront && bx > -819 && bx < 5898;
          col = fb + mA * W + px;
          if (!nearStripe && !hasCrease) {
            for (int py = mA; py <= mB; py++, col += W) {
              *col = wool[kFix >> 16];
              kFix += dkFix;
            }
          } else if (nearStripe && !hasCrease) {
            int32_t dsuFix = 1090519 / (spanY > 1024 ? spanY : 1024);  // 0.065 of the way across, top to bottom
            int32_t suCur = (bx - stripeBX) * 4 + ((mA * 256 - (yf0 + spanY / 2)) * dsuFix >> 8);
            const int32_t SH = (int32_t)(0.072f * 65536.0f);
            for (int py = mA; py <= mB; py++, col += W) {
              int k = kFix >> 16;
              *col = (suCur > -SH && suCur < SH) ? crm[k] : wool[k];
              kFix += dkFix; suCur += dsuFix;
            }
          } else {
            int32_t fu = (bx + 819) * 9991 >> 18;  // 0 to 256 along the creases
            int c1 = (yf0 + (spanY * (72 + (46 * fu >> 8)) >> 8)) >> 8;
            int c2 = (yf0 + (spanY * (195 - (36 * fu >> 8)) >> 8)) >> 8;
            int c1a = c1 - crHalfI, c1b = c1 + crHalfI, c2a = c2 - crHalfI, c2b = c2 + crHalfI;
            for (int py = mA; py <= mB; py++, col += W) {
              *col = ((py >= c1a && py <= c1b) || (py >= c2a && py <= c2b)) ? CREASE : wool[kFix >> 16];
              kFix += dkFix;
            }
          }
        }

        int bStart = segA > inBot + 1 ? segA : inBot + 1;
        if (bStart <= segB) {
          col = fb + bStart * W + px;
          for (int py = bStart; py <= segB; py++, col += W) *col = OUT;
        }
      };

      if (isFront || oB < ys || oT > ye) {
        paintSeg(ys, ye);
      } else {
        if (ys < oT) paintSeg(ys, oT - 1);
        if (ye > oB) paintSeg(oB + 1, ye);
      }
    }
  };

  // ---- Delayed secondary motion for the hanging ends (trails shivers, turns & breeze!) ----
  float arriveWhip = bump(cl, 0.22f, 1.0f) * 0.42f * sinf((cl - 0.22f) * 10.5f);
  float tailSwing = arriveWhip;
  float backSwing = arriveWhip * 0.62f;
  if (coldNews) {
    uint32_t lag1 = now > 105 ? now - 105 : 0;
    uint32_t lag2 = now > 165 ? now - 165 : 0;
    tailSwing += 0.17f * sinf(phase(lag1, 340)) + 0.09f * sinf(phase(lag1, 210)) + 0.07f * sinf(phase(now, 1500));
    backSwing += 0.14f * sinf(phase(lag2, 340)) + 0.06f * sinf(phase(now, 1750));
  } else {
    uint32_t lag1 = now > 170 ? now - 170 : 0;
    uint32_t lag2 = now > 250 ? now - 250 : 0;
    float breeze = windy ? 0.25f : 0.08f;
    tailSwing += -roll * 0.90f + breeze * sinf(phase(lag1, windy ? 1350 : 3100))
               + (windy ? 0.11f * sinf(phase(lag1, 660)) : 0.03f * sinf(phase(lag1, 1700)));
    backSwing += -roll * 0.70f + breeze * 0.78f * sinf(phase(lag2, windy ? 1350 : 3100));
  }
  tailSwing = clampf(tailSwing, -0.44f, 0.56f);
  backSwing = clampf(backSwing, -0.38f, 0.50f);

  // ---- Helper 2: Flat horizontal span-fill curved hanging tail + chunky yarn fringe (~1.5 us!) ----
  auto drawScarfTail = [&](Pt anchor, float baseAng, float swing, float clothLen, float wTop, float wBot,
                           uint16_t bodyCol, uint16_t litCol, uint16_t shdCol,
                           uint16_t stripeCol, uint16_t stripeShd, int nFringe) {
    float tSc = lerpf(0.36f, 1.0f, enterScale);
    clothLen *= tSc;
    float fLen = (coldNews ? 12.6f : 10.8f) * sc * tSc;
    float totalLen = clothLen + fLen;
    if (clothLen < 4.0f) return;

    float aMid = clampf(baseAng + tilt + swing * 1.15f, -0.85f, 1.15f);
    float sa = sinf(aMid), ca = cosf(aMid);
    float invCa = 1.0f / ca, tanA = sa * invCa;
    bool tilted = fabsf(sa) > 0.015f;
    float invSa = tilted ? (1.0f / sa) : 0.0f;
    float bendMax = swing * clothLen * 0.24f;
    float bendK = bendMax / (totalLen * totalLen);
    float pad = 2.55f * sc, padX = pad * invCa, padFX = pad * 0.92f * invCa;
    float tipLim = totalLen + pad * 0.85f;
    float stS0 = clothLen * 0.56f, stS1 = clothLen * 0.82f;
    float hemS = clothLen - pad * 0.85f;
    float fMinS = clothLen + fLen * 0.06f, fMaxS = clothLen + fLen * 0.92f;
    float maxReach = (wBot * 1.14f + pad) * fabsf(sa);
    int y0 = flr(anchor.y - maxReach);
    int y1 = cil(anchor.y + (tipLim + 1.0f) * ca + maxReach);
    if (y0 < 0) y0 = 0; if (y1 >= H) y1 = H - 1;
    if (y0 > y1) return;

    auto fillSpan = [](uint16_t* row, int a, int b, uint16_t c) {
      if (a < 0) a = 0; if (b >= W) b = W - 1;
      for (int x = a; x <= b; x++) row[x] = c;
    };
    auto clipS = [&](float S0, float S1, float dy, int& a, int& b) {
      if (!tilted) {
        float sRow = dy * ca;
        if (sRow < S0 || sRow > S1) { a = 1; b = 0; }
        return;
      }
      float xa = anchor.x + (S0 - dy * ca) * invSa;
      float xb = anchor.x + (S1 - dy * ca) * invSa;
      if (sa < 0.0f) { float tmp = xa; xa = xb; xb = tmp; }
      int ia = cil(xa), ib = flr(xb);
      if (ia > a) a = ia;
      if (ib < b) b = ib;
    };

    float invCloth = 1.0f / clothLen;
    float invFringe = 1.0f / fmaxf(2.0f, fLen);
    for (int py = y0; py <= y1; py++) {
      float dy = (float)py - anchor.y;
      float sMid = dy * invCa;
      float scClamped = clampf(sMid, 0.0f, totalLen);
      float xc = anchor.x + dy * tanA + (bendK * scClamped * scClamped) * invCa;
      uint16_t* row = fb + py * W;

      // 1. Cloth segment on this scanline (s in [0, clothLen])
      float vc = clampf(sMid * invCloth, 0.0f, 1.0f);
      float hwX = lerpf(wTop, wBot, vc) * invCa;
      float fOutLx = xc - hwX - padX, fOutRx = xc + hwX + padX;
      int rawOutL = flr(fOutLx), rawOutR = cil(fOutRx);
      int cOutL = rawOutL, cOutR = rawOutR;
      clipS(0.0f, clothLen, dy, cOutL, cOutR);
      if (cOutL <= cOutR && cOutR >= 0 && cOutL < W) {
        // 1px soft AA on unclipped outer cloth silhouette
        if (cOutL >= 0 && cOutL < W)
          row[cOutL] = (cOutL == rawOutL) ? mix(row[cOutL], OUT, (uint8_t)((1.0f - (fOutLx - (float)rawOutL)) * 255.0f)) : OUT;
        if (cOutR >= 0 && cOutR < W)
          row[cOutR] = (cOutR == rawOutR) ? mix(row[cOutR], OUT, (uint8_t)((fOutRx - (float)(rawOutR - 1)) * 255.0f)) : OUT;
        fillSpan(row, cOutL + 1, cOutR - 1, OUT);

        int cInL = cil(xc - hwX), cInR = flr(xc + hwX);
        clipS(0.0f, hemS, dy, cInL, cInR);
        if (cInL <= cInR) {
          int xLitEnd = flr(xc - hwX * 0.14f);
          int xShdBeg = cil(xc + hwX * 0.50f);
          if (cInL <= xLitEnd) fillSpan(row, cInL, cInR < xLitEnd ? cInR : xLitEnd, litCol);
          int bBeg = cInL > xLitEnd + 1 ? cInL : xLitEnd + 1;
          int bEnd = cInR < xShdBeg - 1 ? cInR : xShdBeg - 1;
          if (bBeg <= bEnd) fillSpan(row, bBeg, bEnd, bodyCol);
          if (xShdBeg <= cInR) fillSpan(row, cInL > xShdBeg ? cInL : xShdBeg, cInR, shdCol);

          // Bold perpendicular cream stripe across lower third of tail!
          int sL = cInL, sR = cInR;
          clipS(stS0, stS1, dy, sL, sR);
          if (sL <= sR) {
            int sMidX = xShdBeg - 1;
            if (sL <= sMidX) fillSpan(row, sL, sR < sMidX ? sR : sMidX, stripeCol);
            if (sR > sMidX)  fillSpan(row, sL > sMidX + 1 ? sL : sMidX + 1, sR, stripeShd);
          }
        }
      }

      // 2. Chunky outlined cream yarn fringe segment on this scanline (s in (clothLen, tipLim])
      float vf = clampf((sMid - clothLen) * invFringe, 0.0f, 1.0f);
      float hwFX = wBot * (1.0f + 0.12f * vf) * invCa;
      int fOutL = flr(xc - hwFX - padFX), fOutR = cil(xc + hwFX + padFX);
      clipS(clothLen, tipLim, dy, fOutL, fOutR);
      if (fOutL <= fOutR && fOutR >= 0 && fOutL < W) {
        fillSpan(row, fOutL, fOutR, OUT);
        int fInL = cil(xc - hwFX), fInR = flr(xc + hwFX);
        clipS(fMinS, fMaxS, dy, fInL, fInR);
        if (fInL < 0) fInL = 0; if (fInR >= W) fInR = W - 1;
        if (fInL <= fInR) {
          float inv2HW = (float)nFringe * 4096.0f / (2.0f * hwFX);
          int32_t step = (int32_t)(inv2HW + 0.5f);
          int32_t pos = (int32_t)(((float)fInL - (xc - hwFX)) * inv2HW + 0.5f);
          for (int px = fInL; px <= fInR; px++, pos += step) {
            int32_t tf = pos & 4095;
            if (tf >= 820 && tf <= 3276) {
              row[px] = ((pos >> 12) >= nFringe - 1) ? stripeShd : stripeCol;
            }
          }
        }
      }
    }
  };

  // ---- Helper 3: Direct-FB plush squircle-pillow tied wool knot (100% pure int, quick corner reject!) ----
  auto drawWoolKnot = [&](Pt center, float rx, float ry, float rot) {
    float pad = 2.65f * sc;
    float ox = rx + pad, oy = ry + pad;
    float kcs = cosf(rot), ksn = sinf(rot);
    float bx = fabsf(ox * kcs) + fabsf(oy * ksn) + 1.5f;
    float by = fabsf(ox * ksn) + fabsf(oy * kcs) + 1.5f;
    int x0 = (int)floorf(center.x - bx), x1 = (int)ceilf(center.x + bx);
    int y0 = (int)floorf(center.y - by), y1 = (int)ceilf(center.y + by);
    if (x0 < 0) x0 = 0; if (x1 >= W) x1 = W - 1;
    if (y0 < 0) y0 = 0; if (y1 >= H) y1 = H - 1;
    if (x0 > x1 || y0 > y1) return;

    const int32_t ONE = 4096;
    float invOx = (float)ONE / ox, invOy = (float)ONE / oy;
    int32_t duX = (int32_t)lroundf(kcs * invOx), duY = (int32_t)lroundf(ksn * invOx);
    int32_t dvX = (int32_t)lroundf(-ksn * invOy), dvY = (int32_t)lroundf(kcs * invOy);
    int32_t inLimI = (int32_t)lroundf((rx / ox) * (rx / ox) * ONE);
    float dx0 = (float)x0 - center.x, dy0 = (float)y0 - center.y;
    int32_t uRow = (int32_t)lroundf(dx0 * kcs * invOx + dy0 * ksn * invOx);
    int32_t vRow = (int32_t)lroundf(-dx0 * ksn * invOy + dy0 * kcs * invOy);

    for (int py = y0; py <= y1; py++, uRow += duY, vRow += dvY) {
      int32_t u = uRow, v = vRow;
      uint16_t* row = fb + py * W;
      for (int px = x0; px <= x1; px++, u += duX, v += dvX) {
        if (u < -4350 || u > 4350 || v < -4350 || v > 4350) continue;
        int32_t u2 = (u * u) >> 12, v2 = (v * v) >> 12;
        int32_t r2 = u2 + v2;
        if (r2 > 5400) continue;
        int32_t d2 = r2 - (((u2 * v2) >> 12) * 900 >> 12);
        if (d2 > 4588) continue;
        if (d2 > 3850) {
          row[px] = mix(row[px], OUT, (uint8_t)(((4588 - d2) * 354) >> 10));
        } else if (d2 > inLimI) {
          row[px] = OUT;
        } else {
          int32_t crDiff = v - (820 + (u * 737 >> 12));
          if (crDiff > -590 && crDiff < 590 && u > -2540 && u < 2540) {
            row[px] = CREASE;
          } else if (v > 1310) {
            row[px] = BACK;
          } else if (v < 450) {
            int32_t hu = u + 655, hv = v + 1392;
            if (((hu * hu) >> 12) * 9 + ((hv * hv) >> 12) * 28 < 9000) row[px] = HI;
            else {
              int32_t lu = u + 410, lv2 = v + 983;
              row[px] = (((lu * lu) >> 12) * 7 + ((lv2 * lv2) >> 12) * 21 < 18000) ? LIT : BASE;
            }
          } else {
            row[px] = BASE;
          }
        }
      }
    }
  };

  // ==========================================================================
  // 1. BACK / UNDER WRAP LAYER (curves all the way behind BOTH sides of his body!)
  // ==========================================================================
  drawWoolBand(makeBand(BACK_XL, BACK_XR, -16.0f, sagBoth, 32.0f, -6.5f, 0), 9175, false);

  // ==========================================================================
  // 2. DUAL HANGING FRINGED TAILS (back shorter peeking tail + front hero tail!)
  // ==========================================================================
  Pt knot = pt(coldNews ? 47.0f : 49.0f, coldNews ? 12.0f : 9.0f);
  Pt backAnc = {knot.x - (coldNews ? 2.0f : 5.5f) * sc, knot.y + 3.0f * sc};
  drawScarfTail(backAnc, coldNews ? 0.08f : 0.28f, backSwing, (coldNews ? 33.0f : 27.0f) * sc,
                8.2f * sc, 10.6f * sc, BACK, BACK, CREASE, CRM_D, hex(0xA68D78), 3);
  drawScarfTail(knot, coldNews ? 0.33f : 0.64f, tailSwing, (coldNews ? 46.0f : 36.0f) * sc,
                10.6f * sc, 14.5f * sc, BASE, LIT, BACK, CRM, CRM_D, 4);

  // ==========================================================================
  // 3. FRONT / OVER WRAP LAYER (wraps smoothly from behind his left edge right into the knot!)
  // ==========================================================================
  drawWoolBand(front, -3604, true);

  // ==========================================================================
  // 4. PLUSH TIED WOOL PILLOW KNOT (soft folded cushion wrapping over the gather!)
  // ==========================================================================
  drawWoolKnot(knot, 12.8f * sx, 10.2f * sy, tilt + 0.20f + tailSwing * 0.16f);
}

// ============================================================================
// CALM, LIVING CLOCK & WEATHER VIEW
// Rule: one hero (the time), one friend (him), one weather idea.
// Sun & cloud sit cleanly in open upper-left sky (zero eye overlap!), scarf
// wraps cleanly around the ball, and Clawdmentine reacts one gentle beat at a time.
// ============================================================================
int32_t minuteMs(const struct tm& t, uint32_t now) {
  static int sec = -1;
  static uint32_t since = 0;
  if (t.tm_sec != sec) sec = t.tm_sec, since = now;
  uint32_t d = now - since;
  return (t.tm_sec % 60) * 1000 + (d > 999 ? 999 : d);
}

bool hasLeftSkyHero(const Weather& w) {
  return w.sky == SKY_CLEAR || w.sky == SKY_PARTLY || w.sky == SKY_CLOUDY ||
         w.sky == SKY_RAIN || w.sky == SKY_STORM || w.sky == SKY_FOG;
}

Weather skyNow;
uint32_t skyAt = 0;
float skyIn = 0;
float skyLookReact = 0;
bool skyDusk = false;

void skyBehind() {
  const Weather& w = skyNow;
  const uint32_t now = skyAt;
  float b = smooth((skyIn - .36f) / .48f);
  if (b < .02f || w.sky == SKY_UNKNOWN) return;
  // Soft puff-in / puff-out as ONE intact piece inside the bezel (never chopped off by the round edge!).
  float pop = b < 1.0f ? clampf(easeOutBack(b), 0.0f, 1.12f) : 1.0f;
  float driftY = 9.0f * (1.0f - b);
  float sway = sinf(phase(now, 10000));
  uint8_t a = al(fminf(1.0f, b * 1.45f));

  if (w.sky == SKY_CLEAR) {
    // Cleanly parked in the wide open upper-left sky pocket (>= 18 px clear of his left eye!).
    float x = 51.0f, y = 53.0f - driftY;
    if (w.night || skyDusk) {
      moon(x, y, 19.5f * pop, now, a);
      static const uint8_t STAR[3][2] = {{86, 30}, {194, 48}, {206, 82}};
      for (int i = 0; i < 3; i++) {
        float tw = .55f + .45f * sinf(phase(now + i * 850, 2600 + i * 420));
        if (i == 1) sparkle(STAR[i][0], STAR[i][1], 5.8f * tw * pop, GOLD, .2f, al(b * tw));
        else circle(STAR[i][0], STAR[i][1], 1.8f * tw * pop, CREAM, al(b * tw));
      }
    } else {
      circle(x - 4.0f, y - 1.0f, 24.0f * pop, hex(0xFFE9A8), al(b * .24f));
      sun(x - 4.0f, y - 1.0f, 1.08f * pop, now, a);
    }
    return;
  }

  if (w.sky == SKY_PARTLY) {
    // Bigger bright yellow moon (or golden sun) peeking generously out behind cool-shaded living cloud!
    bool night = w.night || skyDusk;
    if (night) {
      moon(60.0f, 44.0f - driftY, 19.0f * pop, now, a);
      float tw = .55f + .45f * sinf(phase(now + 400, 2600));
      sparkle(194, 48, 5.4f * tw * pop, GOLD, .2f, al(b * tw));
      fluff(46.0f + 2.2f * sway, 63.0f - driftY * 0.6f, 0.80f * pop, 1, now, skyLookReact, a);
    } else {
      float mx = 46.0f, my = 43.0f - driftY;
      circle(mx, my, 20.0f * pop, hex(0xFFE9A8), al(b * .22f));
      sun(mx, my, 0.94f * pop, now, a);
      fluff(52.0f + 2.2f * sway, 59.0f - driftY * 0.6f, 0.84f * pop, 0, now, skyLookReact, a);
    }
    return;
  }

  if (w.sky == SKY_CLOUDY) {
    // Soft living plush cloud with cool sky-shaded belly!
    bool night = w.night || skyDusk;
    fluff(49.0f + 2.5f * sway, 52.0f - driftY * 0.6f, 0.95f * pop, night ? 1 : 0, now, skyLookReact, a);
    return;
  }

  if (w.sky == SKY_FOG) {
    // Sculpted, low-lying Sunlit Plush mist banks counter-drifting smoothly at two depths —
    // unmistakable soft fog at 3 cm, zero stiff stripes or clip-art icons!
    bool night = w.night || skyDusk;
    const uint16_t RIM_B  = night ? hex(0x3D527C) : hex(0x5E789C);
    const uint16_t BEL_B  = night ? hex(0x7B94C0) : hex(0xB4CCE6);
    const uint16_t TOP_B  = night ? hex(0xB8CDE8) : hex(0xEFF7FF);
    const uint16_t HI_B   = night ? hex(0xDCE8FA) : hex(0xFFFFFF);
    const uint16_t RIM_F  = night ? hex(0x4A6390) : hex(0x6C88AC);
    const uint16_t BEL_F  = night ? hex(0x92ABD4) : hex(0xCBE0F4);
    const uint16_t TOP_F  = night ? hex(0xCEDFF4) : hex(0xFFFFFF);
    // Crisp solid opacity once popped in (avoids muddy semi-transparent alpha overlap on entry).
    uint8_t solidA = al(smooth(b * 2.6f));

    // Soft rounded, flat-bottomed Sunlit Plush mist bank (plump dome puffs + smooth misty base — zero sharp peaks!).
    auto mistBank = [&](float cx, float cy, float w, float h, float flip, uint16_t rC, uint16_t bC, uint16_t tC, uint16_t hC) {
      if (w < 8.0f || solidA < 12) return;
      float rA = h * 0.62f, rB = h * 0.48f;
      float ax = cx - flip * w * 0.14f, ay = cy - h * 0.24f;
      float bx = cx + flip * w * 0.22f, by = cy - h * 0.10f;
      float baseY = cy + h * 0.14f, baseH = h * 0.54f, baseR = baseH * 0.5f;
      // 1) Cohesive cool sky-periwinkle plush outline shadow
      circle(ax + 0.6f, ay + 1.4f, rA + 2.2f, rC, solidA);
      circle(bx + 0.6f, by + 1.4f, rB + 2.0f, rC, solidA);
      roundRect(cx + 0.6f, baseY + 1.4f, w + 4.2f, baseH + 4.0f, baseR + 2.0f, rC, 0, -999, 0, solidA);
      // 2) Soft cool periwinkle belly
      circle(ax, ay, rA, bC, solidA);
      circle(bx, by, rB, bC, solidA);
      roundRect(cx, baseY, w, baseH, baseR, bC, 0, -999, 0, solidA);
      // 3) Sunlit frosted white-blue upper billow
      circle(ax - 0.6f, ay - 1.4f, rA * 0.88f, tC, solidA);
      circle(bx - 0.5f, by - 1.2f, rB * 0.86f, tC, solidA);
      roundRect(cx - 0.5f, baseY - 1.4f, w * 0.94f, baseH * 0.72f, baseR * 0.72f, tC, 0, -999, 0, solidA);
      // 4) Soft top mist highlight gleam
      ellipse(ax - rA * 0.22f, ay - rA * 0.36f, rA * 0.40f, rA * 0.24f, hC, -.28f, solidA);
    };

    // Subtle far-right horizon mist swells behind his head (tapered soft lenses, zero blunt pills!).
    auto softWisp = [&](float cx, float cy, float rx, float ry, uint8_t alW) {
      if (rx < 4.0f || alW < 8) return;
      Pt p[8] = {{cx - rx, cy}, {cx - rx * .55f, cy - ry * .80f}, {cx, cy - ry}, {cx + rx * .55f, cy - ry * .80f},
                 {cx + rx, cy}, {cx + rx * .55f, cy + ry * .55f}, {cx, cy + ry * .62f}, {cx - rx * .55f, cy + ry * .55f}};
      poly(p, 8, night ? hex(0xA4BCE0) : hex(0xEEF6FF), alW);
    };
    float dR1 = 8.0f * sinf(phase(now, 8200));
    float dR2 = -7.0f * sinf(phase(now, 6600) + 1.4f);
    softWisp(194.0f + dR1, 52.0f - driftY * .6f, 28.0f * pop, 7.5f * pop, al(b * 0.28f));
    softWisp(198.0f + dR2, 68.0f - driftY * .5f, 32.0f * pop, 6.8f * pop, al(b * 0.34f));

    // Upper-left layered fog banks counter-drifting for genuine depth (100% clear of eyes & scarf!).
    float dBack  =  5.2f * sinf(phase(now, 7400));
    float dFront = -5.8f * sinf(phase(now, 5800) + 1.1f);
    float dLow   =  4.2f * sinf(phase(now, 4900) + 2.3f);
    float react  =  1.6f * skyLookReact;
    mistBank(56.0f + dBack,  44.0f - driftY * .6f - react, 50.0f * pop, 18.0f * pop,  1.0f, RIM_B, BEL_B, TOP_B, HI_B);
    mistBank(50.0f + dFront, 61.0f - driftY * .5f,         58.0f * pop, 15.5f * pop, -1.0f, RIM_F, BEL_F, TOP_F, HI_B);
    // One delicate low mist ribbon tucked neatly above his scarf edge
    roundRect(45.0f + dLow + 0.5f, 75.5f - driftY * .4f, 34.0f * pop + 3.2f, 6.4f * pop + 3.2f, 4.8f * pop, RIM_B, 0, -999, 0, solidA);
    roundRect(45.0f + dLow,        74.5f - driftY * .4f, 34.0f * pop,        6.4f * pop,        3.2f * pop, TOP_F, 0, -999, 0, solidA);
    return;
  }

  if (w.sky == SKY_SNOW) {
    // Six bolder, crisper snowflakes painted straight into gfx::fb (< 1.5 us total, crisp at 3 cm!).
    static const uint8_t SX[6] = {28, 49, 68, 178, 198, 212};
    const uint16_t RIM_S = hex(0x6BA4D4), WHT = hex(0xFFFFFF);
    auto putPx = [](int x, int y, uint16_t c, uint8_t a) {
      if ((unsigned)x >= W || (unsigned)y >= H) return;
      uint16_t& d = fb[y * W + x];
      d = (a >= 252) ? c : mix(d, c, a);
    };
    for (int i = 0; i < 6; i++) {
      float f = ((now + i * 1120) % 6200) / 6200.0f;
      int cx = (int)(SX[i] + 4.5f * sinf(f * 6.283f + i * 1.3f) + 0.5f);
      int cy = (int)(38.0f + 92.0f * f + 0.5f);
      uint8_t fa = al(fminf(1.0f, fminf(f, 1.0f - f) * 6.0f) * b);
      if (fa < 8) continue;
      if (i == 1 || i == 4) {
        // Bold crisp 6-arm snow star (direct pixel arms + rim halo -> ~0.3 us!)
        float rot = f * 3.14f + i;
        for (int dy = -2; dy <= 2; dy++)
          for (int dx = -2; dx <= 2; dx++)
            if (dx * dx + dy * dy <= 5) putPx(cx + dx, cy + dy, WHT, fa);
        for (int k = 0; k < 3; k++) {
          float ang = rot + k * 1.0472f;
          int32_t dxF = (int32_t)(cosf(ang) * 256.0f), dyF = (int32_t)(sinf(ang) * 256.0f);
          for (int s = -7; s <= 7; s++) {
            int px = cx + ((s * dxF + 128) >> 8), py = cy + ((s * dyF + 128) >> 8);
            putPx(px + 1, py + 1, RIM_S, (uint8_t)(fa >> 1));
            putPx(px, py, WHT, fa);
            putPx(px + 1, py, WHT, fa);
            putPx(px, py + 1, WHT, fa);
          }
        }
      } else {
        // Plump crisp diamond/round snow crystal with subtle cool-blue rim (zero polygon overhead!)
        int r = 4 + (i & 1);
        for (int dy = -r - 1; dy <= r + 1; dy++) {
          int ady = dy < 0 ? -dy : dy;
          int span = r + 1 - ady;
          int py = cy + dy;
          if ((unsigned)py >= H) continue;
          uint16_t* row = fb + py * W;
          for (int dx = -span; dx <= span; dx++) {
            int px = cx + dx;
            if ((unsigned)px >= W) continue;
            int manh = ady + (dx < 0 ? -dx : dx);
            uint16_t c = (manh <= r - 1) ? WHT : RIM_S;
            row[px] = (fa >= 252) ? c : mix(row[px], c, fa);
          }
        }
      }
    }
    return;
  }

  // SKY_RAIN or SKY_STORM: brooding darker cloud brother + unified clear-blue raindrops (+ 0.58s yellow bolt in storm!).
  bool storm = w.sky == SKY_STORM;
  static const uint8_t RX[5] = {26, 46, 65, 196, 214};
  int nr = storm ? 4 : 5;
  for (int i = 0; i < nr; i++) {
    float f = ((now + i * 260) % 1150) / 1150.0f;
    // Stay 100% pure solid blue for most of the fall; shrink gently at spawn/end so drops never turn muddy grey/green!
    float vis = clampf(fminf(f, 1.0f - f) * 7.5f, 0.0f, 1.0f) * b;
    if (vis < 0.08f) continue;
    float ds = 0.96f * (0.45f + 0.55f * vis);
    uint8_t fa = vis >= 0.85f ? 255 : al(0.55f + 0.45f * vis);
    raindrop(RX[i], 56.0f + 78.0f * f, ds, fa);
  }
  // Storm lightning: ONE crisp yellow bolt stands clearly under the storm cloud for ~0.58 s (no screen flash!).
  uint32_t boltMs = now % 2400;
  if (storm && boltMs < 580 && b > 0.25f) {
    float ba = boltMs < 70 ? smooth(boltMs / 70.0f) : boltMs > 460 ? smooth((580.0f - boltMs) / 120.0f) : 1.0f;
    uint8_t la = al(ba * b);
    float lx = 49.0f + 2.2f * sway, ly = 59.0f - driftY * 0.6f;
    Pt rim[6] = {{lx + 7, ly - 1}, {lx - 10, ly + 21}, {lx - 1, ly + 21}, {lx - 7, ly + 40}, {lx + 13, ly + 14}, {lx + 4, ly + 14}};
    Pt z[6]   = {{lx + 5, ly + 1}, {lx - 7,  ly + 19}, {lx + 1, ly + 19}, {lx - 4, ly + 35}, {lx + 10, ly + 15}, {lx + 2, ly + 15}};
    poly(rim, 6, hex(0x222844), la);
    poly(z,   6, GOLD, la);
  }
  fluff(49.0f + 2.2f * sway, 50.0f - driftY * 0.6f, (storm ? 0.94f : 0.92f) * pop, storm ? 3 : 2, now, skyLookReact, a);
}

const float CLOCK_FOOT = 191.0f;

void drawCalmClock(const struct tm& t, int32_t ms, float foot, float arrive, bool dusk, float a) {
  int nowMin = t.tm_hour * 60 + t.tm_min, wasMin = (nowMin + 1439) % 1440;
  auto split = [](int m, int* d) { d[0] = m / 600; d[1] = m / 60 % 10; d[2] = m % 60 / 10; d[3] = m % 10; };
  int d[4], was[4];
  split(nowMin, d);
  split(wasMin, was);
  const float PRESS = 110.0f, SPRING = 740.0f, GAP = 14.2f, COLON = 15.0f;
  float w[4], sy[4], total = COLON;
  int show[4];
  for (int i = 0; i < 4; i++) {
    float e = ms - (3 - i) * 75.0f;
    bool fresh = d[i] != was[i] && e < PRESS + SPRING;
    show[i] = fresh && e < PRESS ? was[i] : d[i];
    sy[i] = !fresh || e < 0 ? 1.0f : e < PRESS ? 1.0f - .72f * smooth(e / PRESS) : .28f + .72f * springy((e - PRESS) / SPRING);
    w[i] = lerpf(NUMERALS[was[i]].w, NUMERALS[d[i]].w, d[i] != was[i] ? smooth((e - PRESS * .5f) / 260.0f) : 1.0f) + GAP;
    total += w[i];
  }
  float x = 120.0f - total * 0.5f;
  for (int i = 0; i < 5; i++) {
    int k = i > 2 ? i - 1 : i;
    float u = clampf((arrive - .10f * i) / .58f, 0, 1), rise = calmer(u);
    float y = foot + (1.0f - rise) * (296.0f - foot);
    float pull = 1.0f + .12f * sinf(u * 9.0f) * (1.0f - u);
    if (i == 2) {
      float pulse = 1.0f + 0.06f * sinf(phase((uint32_t)ms, 1000));
      if (u > .03f) {
        colonDot(x + COLON * .5f, y - 15.0f, 4.4f * pulse, dusk, al(a));
        colonDot(x + COLON * .5f, y - 34.0f, 4.4f * pulse, dusk, al(a));
      }
      x += COLON;
      continue;
    }
    float h = sy[k] * pull;
    float cx = x + w[k] * 0.5f;
    float rot = .04f * sinf(u * 8.5f) * (1.0f - u);
    int px = (int)lroundf(cx), py = (int)lroundf(y);
    if (fabsf(h - 1.0f) < .012f && fabsf(rot) < .008f && a > .99f && px > 27 && px < 213) {
      restingDigit(show[k], px, py, dusk);
    } else if (u > .02f && y < 296.0f) {
      icingDigit(show[k], cx, y, 1.0f, h, rot, dusk, al(a));
    }
    x += w[k];
  }
}
}  // namespace

bool chilly(const Weather& w) {
  return w.sky != SKY_UNKNOWN && (w.cold || w.sky == SKY_SNOW || w.temp < (w.fahrenheit ? 50.0f : 10.0f));
}

ScenePose clockPose(const struct tm& t, const Weather& w, uint32_t now, float in, bool dusk, bool scarf) {
  skyNow = w; skyAt = now; skyIn = in; skyDusk = dusk; skyLookReact = 0.0f;
  if (in > .02f && w.sky != SKY_UNKNOWN) face::backdrop(skyBehind);
  int32_t ms = minuteMs(t, now);

  float e = smooth(in / .42f);
  float b = smooth((in - .36f) / .48f);

  if (dusk) {
    // Peaceful quiet sleep, shifted gently right & skin shine faded when moon/cloud sits upper-left!
    if (hasLeftSkyHero(w)) {
      face::Act a;
      a.amount = b;
      a.offsetX = hasLeftSkyHero(w) ? 16.0f * b : 0.0f;
      a.glossDim = b;
      face::act(a);
    }
    return {108.0f - 32.0f * e, 1.0f - .22f * e, M_SLEEPY};
  }

  face::Act a;
  a.amount = smooth(in / .28f);
  // Generous right shift (+18 px) + faded upper-left shine so cloud/moon/sun NEVER touch his eye or shine!
  a.offsetX = hasLeftSkyHero(w) ? 18.0f * b : 0.0f;
  a.glossDim = (hasLeftSkyHero(w)) ? b : 0.0f;

  // Soft living desk breathing & gentle sway so he never looks frozen while awake.
  float br = sinf(phase(now, 4100));
  a.stretch = 1.0f + 0.032f * br;
  a.bounceY = -1.8f * br;
  a.roll    = 0.036f * sinf(phase(now, 7400));
  a.leafWag = 0.06f * sinf(phase(now, 4100) - 0.5f);
  a.smile   = .54f;
  a.blush   = .40f;

  // Entrance beat: watches his icing digits rise left-to-right!
  float watch = beat(in, .24f, .38f, .70f, .86f);
  a.gx = lerpf(-8.0f, 13.0f, smooth((in - .28f) / .46f)) * watch;
  a.gy = lerpf(-1.0f, 9.0f, watch);

  // Living one-beat-at-a-time rhythm (9.0 s cycle, with calm breathing between beats!):
  float cyc = (now % 9000) / 1000.0f;
  float quiet = (1.0f - watch) * b;
  float actA = beat(cyc, 2.8f, 3.2f, 4.6f, 5.1f) * quiet;
  float actB = beat(cyc, 6.5f, 6.9f, 7.8f, 8.2f) * quiet;

  if (actA > .02f) {
    switch (w.sky) {
      case SKY_CLEAR:
        a.gx += -8.0f * actA;
        a.gy += -11.0f * actA;
        a.roll += -0.07f * actA;
        a.leafExtra += 0.28f * actA;
        if (!w.night) {
          a.blush += 0.34f * actA;
          a.smile = lerpf(a.smile, 0.94f, actA);
          if (cyc > 3.45f && cyc < 4.40f) a.shape = 1;  // warm sunlit happy bask!
        } else {
          a.botL = a.botR = 0.16f * actA;
        }
        break;
      case SKY_PARTLY: {
        // Notices sun/moon peeking past the living cloud (cloud shyly squashes in reaction!).
        float tilt = sinf((cyc - 2.8f) * 1.9f);
        skyLookReact = actA;
        a.gx += -7.5f * actA;
        a.gy += -10.0f * actA;
        a.roll += (-0.06f + 0.04f * tilt) * actA;
        a.smile = lerpf(a.smile, 0.86f, actA);
        a.blush += 0.26f * actA;
        a.leafExtra += 0.24f * actA;
        if (cyc > 3.70f && cyc < 4.35f) a.shape = 1;
        break;
      }
      case SKY_CLOUDY:
        // Watches the soft living cloud with a cozy head tilt (eye stays >= 17 px clear!).
        skyLookReact = actA;
        a.gx += -7.5f * actA;
        a.gy += -10.0f * actA;
        a.roll += -0.065f * actA;
        a.stretch -= 0.04f * actA;
        a.leafExtra += 0.14f * actA;
        break;
      case SKY_FOG: {
        // Peers curiously with a cozy squint left and right through the layered mist banks!
        float scan = sinf((cyc - 2.8f) * 2.4f);
        skyLookReact = actA * 0.6f;
        a.gx += 12.0f * scan * actA;
        a.gy += -5.5f * actA;
        a.roll += 0.065f * scan * actA;
        a.botL = a.botR = 0.14f * actA;
        a.wScale = a.hScale = 1.0f + 0.05f * actA;
        break;
      }
      case SKY_RAIN: {
        // Tracks a falling raindrop down with curious awe, eye staying well clear of the cloud!
        float u = clampf((cyc - 2.95f) / 1.75f, 0, 1);
        skyLookReact = actA * 0.7f;
        a.gx += -7.5f * actA;
        a.gy += lerpf(-10.0f, 10.0f, smooth(u)) * actA;
        a.roll += lerpf(-0.06f, 0.04f, smooth(u)) * actA;
        a.mouthO = 3.6f * beat(cyc, 3.2f, 3.5f, 4.3f, 4.7f);
        a.wScale = a.hScale = 1.0f + 0.06f * actA;
        a.leafExtra += 0.22f * actA;
        break;
      }
      case SKY_SNOW: {
        // Follows a drifting snowflake down on the right with delighted rosy cheeks & tiny tongue peek!
        float u = clampf((cyc - 2.95f) / 1.75f, 0, 1);
        a.gx += (13.0f + 3.0f * sinf(u * 6.28f)) * actA;
        a.gy += lerpf(-12.0f, 8.0f, smooth(u)) * actA;
        a.roll += 0.08f * actA;
        a.wScale = a.hScale = 1.0f + 0.08f * actA;
        a.tongue = beat(cyc, 3.35f, 3.65f, 4.35f, 4.75f) * quiet;
        a.blush += 0.30f * actA;
        a.leafExtra += 0.25f * actA;
        break;
      }
      case SKY_STORM:
        skyLookReact = actA * 0.7f;
        a.gx += -7.5f * actA;
        a.gy += -9.0f * actA;
        a.roll += -0.055f * actA;
        a.wScale = a.hScale = 1.0f + 0.06f * actA;
        break;
      default: {
        // No city: curious gentle glance & playful leaf perk.
        a.gx += 12.0f * sinf((cyc - 2.8f) * 2.1f) * actA;
        a.gy += -4.0f * actA;
        a.roll += 0.07f * actA;
        a.leafExtra += 0.22f * actA;
        break;
      }
    }
  }

  // Beat B: glances down to check the time (and snuggles warmly into his scarf if he wears it!).
  if (actB > .02f) {
    float scan = smooth(clampf((cyc - 6.7f) / 1.1f, 0, 1));
    a.gx += lerpf(-7.0f, 11.0f, scan) * actB;
    a.gy += 11.0f * actB;
    a.roll += lerpf(-0.04f, 0.06f, scan) * actB;
    a.smile = lerpf(a.smile, 0.84f, actB);
    a.leafExtra += 0.16f * actB;
    if (scarf) {
      float sn = beat(cyc, 7.1f, 7.45f, 7.85f, 8.25f) * quiet;
      a.bounceY += 5.5f * sn;
      a.stretch -= 0.06f * sn;
      a.blush += 0.36f * sn;
      if (sn > 0.50f) a.shape = 1;
    }
  }
  // Cozy snuggle right as the chunky scarf pops up around his chin!
  if (scarf) {
    float snIn = beat(in, 0.68f, 0.80f, 0.90f, 0.99f);
    if (snIn > 0.02f) {
      a.bounceY += 5.0f * snIn;
      a.stretch -= 0.05f * snIn;
      a.blush += 0.30f * snIn;
      a.smile = lerpf(a.smile, 0.88f, snIn);
    }
  }

  switch (w.sky) {
    case SKY_CLEAR:  if (!w.night) a.warmGlow = .38f * b; break;
    case SKY_PARTLY: if (!w.night) a.warmGlow = .22f * b; break;
    case SKY_CLOUDY: a.greyFade = .14f * b; break;
    case SKY_FOG:    a.greyFade = .22f * b; break;
    case SKY_RAIN:   a.coolTint = .15f * b; break;
    case SKY_SNOW:   a.coolTint = .22f * b; break;
    case SKY_STORM: {
      a.greyFade = .24f * b;
      float flinch = beat((now % 2400) / 1000.0f, .02f, .12f, .45f, .82f) * b;
      skyLookReact = fmaxf(skyLookReact, flinch);
      a.bounceY += 5.2f * flinch;
      a.stretch *= 1.0f - .08f * flinch;
      a.wScale = a.hScale = fmaxf(a.wScale, 1.0f + 0.11f * flinch);
      a.mouthO = fmaxf(a.mouthO, 4.8f * flinch);
      a.leafExtra += 0.36f * flinch;
      a.gx = lerpf(a.gx, -7.5f, flinch);
      a.gy = lerpf(a.gy, -8.5f, flinch);
      break;
    }
    default: break;
  }

  // Anticipation before the minute ticks over + pleased happy beam when the new digit springs up!
  if (in > .92f && ms > 59100) {
    float pre = smooth((ms - 59100) / 500.0f);
    a.gx = lerpf(a.gx, 13.0f, pre);
    a.gy = lerpf(a.gy, 9.0f, pre);
    a.roll = lerpf(a.roll, 0.06f, pre);
  }
  if (in > .92f && ms < 2200) {
    float joy = beat(ms / 1000.0f, .10f, .35f, 1.35f, 2.10f);
    a.gx = lerpf(a.gx, 11.0f, joy);
    a.gy = lerpf(a.gy, 7.0f, joy);
    a.bounceY += -5.5f * beat(ms / 1000.0f, .12f, .28f, .34f, .62f);
    a.stretch *= 1.0f + 0.07f * beat(ms / 1000.0f, .12f, .28f, .34f, .62f);
    a.smile = lerpf(a.smile, .94f, joy);
    a.blush = lerpf(a.blush, .80f, joy);
    a.leafExtra += .30f * joy;
    if (ms > 360 && ms < 1000) a.shape = 1;
  }
  face::act(a);
  return {108.0f - (scarf ? 42.0f : 34.0f) * e, 1.0f - (scarf ? .25f : .22f) * e, M_NEUTRAL};
}

void weatherWear(const Weather& w, float fx, float fy, float roll, uint32_t now, float in) {
  if (!chilly(w)) return;
  float e = clampf((in - .48f) / .36f, 0, 1);
  if (e <= 0.02f) return;
  static float prevIn = 0.0f;
  static uint32_t prevNow = 0;
  bool cont = prevNow && (now - prevNow) < 400;
  bool leaving = cont && in < prevIn - 0.002f && in < 0.99f;
  prevIn = in;
  prevNow = now;
  bool windy = w.sky == SKY_STORM || w.sky == SKY_SNOW;
  if (leaving) drawWrapScarf(fx, fy, roll, now, 1.0f, 1.0f - e, false, windy);
  else         drawWrapScarf(fx, fy, roll, now, e,    0.0f,     false, windy);
}

void timeAndWeather(const struct tm& t, const Weather& w, uint32_t now, float in, bool dusk, bool scarf) {
  if (in <= 0.02f) return;
  int32_t ms = minuteMs(t, now);
  bool cold = !dusk && scarf;
  float foot = cold ? CLOCK_FOOT + 7.0f : CLOCK_FOOT;
  drawCalmClock(t, ms, foot, clampf((in - .24f) / .54f, 0, 1), dusk, 1.0f);

  float b = calmer((in - .56f) / .36f);
  if (b <= .02f) return;
  float y = (cold ? 220.0f : 216.0f) + 36.0f * (1.0f - b);
  char s[24];
  if (w.sky == SKY_UNKNOWN) {
    static const char* const DAY[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
    static const char* const MON[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                      "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    snprintf(s, sizeof s, "%s %d %s", DAY[t.tm_wday], t.tm_mday, MON[t.tm_mon]);
    icingText(textWidth(FONT_M, s) <= 132 ? FONT_M : FONT_S, 120.0f, y, s, 1.0f, dusk);
  } else {
    snprintf(s, sizeof s, "%d\xC2\xB0", (int)lroundf(w.temp));
    const Font& f = textWidth(FONT_B, s) <= 68 ? FONT_B : FONT_M;
    icingText(f, 123.0f, y, s, 1.0f, dusk);
  }
}

void sweat(float fx, float fy, float roll, uint32_t age, float how, float env) {
  if (env <= 0.02f) return;
  float cs = cosf(roll), sn = sinf(roll);
  int n = how > .6f ? 4 : 3;
  uint32_t period = how > .6f ? 2000 : 2800;
  for (int i = 0; i < n; i++) {
    float f = ((age + i * period / n) % period) / (float)period;
    float grow = smooth(f / .35f), run = f < .45f ? 0 : (f - .45f) / .55f;
    float a = (f > .88f ? (1 - f) / .12f : 1) * env, side = i % 2 ? 1 : -1;
    float x = side * (70 + i / 2 * 9 + 5 * run), y = -36 + i / 2 * 13 + 46 * run * run;
    drop(fx + x * cs - y * sn, fy + x * sn + y * cs, (i / 2 ? .62f : .85f) * grow * env, al(a));
  }
}

void limitLow(float, float, uint32_t age, float left, float env) {
  if (env <= 0.02f) return;
  // Parked cleanly at y = 156 (top = 146) well below his drowsy mouth (~126) and clear above "Fresh in" (180)!
  float x = 118, y = 156 + 8 * (1 - env);
  roundRect(x + 1.5f, y + 2.5f, 46, 20, 5.5f, hex(0x5E1D0C), 0, -999, 0, al(env * .38f));
  roundRect(x + 25, y, 6, 9, 2.2f, CREAM, 0, -999, 0, al(env));
  roundRect(x, y, 46, 20, 5.5f, CREAM, 0, -999, 0, al(env));
  roundRect(x, y, 38, 13, 3.2f, hex(0x3A231C), 0, -999, 0, al(env));
  float w = 6.5f + 26 * clampf(left / 100, 0, 1), beatB = .55f + .45f * sinf(phase(age, 1800));
  roundRect(x - 16.5f + w / 2, y, w, 9.5f, 2.2f, RED, 0, -999, 0, al(env * beatB));
  line(x - 16, y - 7.0f, x + 14, y - 7.0f, 1.8f, hex(0xFFFFFF), al(env * .85f));
}

void helpers(float shown, uint32_t now, float env) {
  if (env <= 0.02f || shown <= 0.02f) return;
  static const float AT[4] = {127, 233, 101, 259};
  for (int i = 0; i < 4 && i < shown; i++) {
    float in = smooth(shown - i) * env;
    if (in < .05f) continue;
    float p = phase(now + i * 1700, 3600), walk = sinf(p), dir = cosf(p) > 0 ? 1 : -1;
    float gait = sinf(phase(now + i * 130, 460)), d = (AT[i] + 9 * walk) * .0174533f;
    float r = 98 + 28 * (1 - in), x = 120 + r * sinf(d), y = 120 - r * cosf(d) - 2 * fabsf(gait);
    float faceDir = -dir;
    ellipse(x - 4, y + 9.5f + 1.2f * gait, 3.4f, 2.2f, hex(0x8A3416), 0, al(in));
    ellipse(x + 4, y + 9.5f - 1.2f * gait, 3.4f, 2.2f, hex(0x8A3416), 0, al(in));
    circle(x + .8f, y + 1.6f, 10.4f * in, hex(0xA8481C), al(in));
    circle(x, y, 9.8f * in, hex(0xFF9A3C), al(in));
    ellipse(x - 3, y - 4, 4 * in, 2.6f * in, hex(0xFFD08A), -.6f, al(in * .9f));
    ellipse(x + 4.5f, y - 10.5f, 5.4f * in, 2.6f * in, hex(0x3E8A34), -.45f + .15f * gait, al(in));
    ellipse(x + 4, y - 11, 3.6f * in, 1.3f * in, hex(0x7CCB5C), -.45f + .15f * gait, al(in));
    float lx = 1.5f * faceDir;
    bool blink = (now + i * 910) % 3100 < 130;
    for (int e = -1; e <= 1; e += 2) {
      if (blink) line(x + e * 3.4f + lx - 1.4f, y + .5f, x + e * 3.4f + lx + 1.4f, y + .5f, 1.6f, INK, al(in));
      else ellipse(x + e * 3.4f + lx, y + .5f, 1.7f, 2.4f, INK, 0, al(in));
    }
  }
}

// Tidying up: three long sweeps push the scraps into a pile, the pile goes up in sparkles, he
// hops for joy, and new scraps drop in. tidyPose and tidy share these numbers.
namespace {
const uint32_t TIDY_SWEEP = 1250, TIDY_LOOP = 3 * TIDY_SWEEP + 1500;
struct Sweep {
  float u;     // 0 = broom on the right, 1 = on the left
  float lift;  // the broom is off the floor on the way back
  float pile;  // how far the scraps have been pushed, 0..1
  float joy;   // seconds into the happy end, below 0 while he sweeps
};
Sweep sweepAt(uint32_t age) {
  uint32_t c = age % TIDY_LOOP;
  if (c >= 3 * TIDY_SWEEP) return {0, 0, 1, (c - 3 * TIDY_SWEEP) / 1000.0f};
  static const float REACH[4] = {.10f, .42f, .72f, 1.0f};
  int n = c / TIDY_SWEEP;
  float f = (c % TIDY_SWEEP) / (float)TIDY_SWEEP;
  float push = smooth((f - .12f) / .46f), back = smooth((f - .64f) / .36f);
  float u = REACH[n + 1] * push * (1 - back);
  return {u, sinf(back * 3.14159f), fmaxf(REACH[n], REACH[n + 1] * push), -1};
}
}  // namespace

void tidyPose(uint32_t age, float env) {
  Sweep s = sweepAt(age);
  face::Act a;
  a.amount = smooth(age / 260.0f) * env;
  if (s.joy < 0) {
    a.gx = 8.0f - 17.0f * s.u;  // his eyes stay on the broom
    a.gy = 3.0f;
    a.roll = .055f - .13f * s.u;
    a.stretch = 1.0f - .05f * s.u + .04f * s.lift;
    a.bounceY = 2.0f * s.u - 3.5f * s.lift;
    a.smile = .50f;
    a.tongue = s.lift > .3f ? 0 : .9f;
    a.blush = .38f;
    a.leafWag = .16f * (s.u - s.lift);
  } else {
    float hop = bump(s.joy, .22f, .62f) + .55f * bump(s.joy, .64f, .92f);
    a.gy = 1.0f;
    a.shape = s.joy > .14f && s.joy < 1.12f ? 1 : -1;
    a.bounceY = 3.0f * bump(s.joy, .02f, .22f) - 9.0f * hop;
    a.stretch = 1.0f - .10f * bump(s.joy, .02f, .22f) + .11f * hop;
    a.roll = -.07f * bump(s.joy, .20f, .64f) + .05f * bump(s.joy, .62f, 1.0f);
    a.smile = .92f; a.blush = .80f;
    a.leafExtra = .36f * hop;
  }
  a.allowBlink = s.joy < 0 && s.lift > .1f;
  face::act(a);
}

void tidy(uint32_t age, float env) {
  if (env <= 0.02f) return;
  Sweep s = sweepAt(age);
  float low = 110 * (1 - env) * (1 - env);  // comes up from below the rim and drops back, as one piece
  uint8_t a = al(env * 5);
  // Sweeps cleanly above "Tidying up" (y=200) and cleanly below his mouth & eyes (y<=120)!
  const float FLOOR = 170;

  // The scraps: tactile folded notes and crumbs pushed into a neat growing pile.
  static const uint8_t HOME[6] = {144, 123, 103, 87, 133, 73}, SIZE[6] = {14, 11, 13, 10, 9, 12};
  static const uint32_t PAPER[6] = {0xFFF6EC, 0xFFE066, 0xFFF6EC, 0xBFE3F7, 0xFFC044, 0xFFF6EC};
  float front = 154 - 98 * s.pile;  // at 0 it is right of every scrap, so the first push moves none of them at once
  bool first = age < TIDY_LOOP;
  for (int i = 0; i < 6; i++) {
    float home = HOME[i], x = fminf(home, front + i * 3.8f - 8), y = FLOOR, r = SIZE[i], turn = (x - home) * .06f + i;
    if (x < home) y -= 3.2f * (i % 3) * s.pile;  // they stack up
    if (s.joy >= 0) {
      float gone = s.joy / .16f;
      if (gone < 1) r *= 1 + .25f * gone;
      else {  // the next ones drop in, one after the other
        float f = (s.joy - .95f - i * .045f) / .30f;
        if (f <= 0) continue;
        x = home; turn = i; r = SIZE[i];
        y = f < 1 ? FLOOR - 30 * (1 - f * f) : FLOOR - 4.5f * bump(f, 1, 1.6f);
        r *= fminf(1, f * 3);
      }
    } else if (first && s.pile <= .1f) r *= smooth(age / 60.0f - i * .5f);
    if (r < 1) continue;
    roundRect(x + 1.0f, y + 2.2f + low, r + 2.2f, r * .82f + 2.2f, 3.4f, hex(0x7A3418), turn, -999, 0, a);
    roundRect(x, y + low, r, r * .82f, 2.8f, hex(PAPER[i]), turn, -999, 0, a);
    if (r > 8.5f) line(x - r * .24f, y - 0.8f + low, x + r * .22f, y + 0.8f + low, 1.5f, hex(0xD4A286), a);
  }
  if (s.joy >= 0 && s.joy < .75f) {  // the pile goes up in bright golden-cream sparkles
    float f = s.joy / .75f;
    for (int i = 0; i < 5; i++) {
      float b = -1.25f + i * .62f, d = 10 + 32 * easeOutCubic(f);
      sparkle(58 + d * sinf(b), 165 - d * .8f * cosf(b) + low, (i % 2 ? 6.8f : 9.4f) * sinf(fminf(1, f * 1.15f) * 3.14159f),
              i % 2 ? GOLD : CREAM, f * 2 + i, a);
    }
  }

  // Compact Sunlit Plush desk broom: rounded wooden cap stays 100% inside the round bezel
  // and cleanly clear of his right eye in every sweep frame!
  float rest = s.joy >= 0 ? smooth(s.joy / .25f) : 0, hop = s.joy >= 0 ? 7 * bump(s.joy, .22f, .62f) : 0;
  float hx = 154 - 66 * s.u, hy = FLOOR - 12 - 8.5f * s.lift - hop + low;               // where the straw begins
  float px = 196 - 24 * s.u - 2 * rest, py = 127 + 6.5f * s.u - 4.5f * s.lift - hop + low;  // upper paw anchor
  float dx = px - hx, dy = py - hy, l = sqrtf(dx * dx + dy * dy);
  dx /= l; dy /= l;
  float nx = -dy, ny = dx;  // perpendicular unit vector (points upper-left of the handle)
  const float LONG = 72;
  float ang = atan2f(dx, -dy);  // 0 = upright
  float tx = hx + dx * LONG, ty = hy + dy * LONG;

  // Grounded soft floor shadow beneath brush & handle
  ellipse(hx + 2.0f, FLOOR + 6.0f + low, 17.5f * (1 - .25f * s.lift), 4.2f, hex(0x8C3214), 0, (uint8_t)(a * (1 - .5f * s.lift) * 3 / 10));
  line(hx + 1.5f, hy + 3.2f, tx + 1.5f, ty + 3.2f, 8.2f, hex(0x8A3216), (uint8_t)(a * 2 / 5));

  // Rich sunlit wooden broomstick with cute rounded pommel cap inside the screen
  line(hx, hy, tx, ty, 9.0f, hex(0x4E2412), a);
  line(hx, hy, tx, ty, 5.8f, hex(0xBA7244), a);
  line(hx + dx * 6 + nx * 1.4f, hy + dy * 6 + ny * 1.4f, tx - dx * 2 + nx * 1.4f, ty - dy * 2 + ny * 1.4f, 1.9f, hex(0xE8AE7E), a);
  // Rounded wooden end-cap pommel
  circle(tx, ty, 5.4f, hex(0x4E2412), a);
  circle(tx, ty, 3.8f, hex(0xC87E4E), a);
  circle(tx + nx * 1.1f - dx * 0.6f, ty + ny * 1.1f - dy * 0.6f, 1.5f, hex(0xF2C298), a);

  // Plump Sunlit Plush straw brush: trails naturally with sweep velocity and flares gently on the floor.
  float lean = ang * .40f, cl = cosf(lean), sl = sinf(lean);
  float vel = s.joy >= 0 ? 0 : (sweepAt(age).u - sweepAt(age > 60 ? age - 60 : 0).u) / .06f;
  float trail = clampf(vel * 4.0f, -8.5f, 8.5f), wide = 1 + .13f * (1 - s.lift);
  auto at = [&](float x, float y) -> Pt { return {hx + x * cl - y * sl, hy + x * sl + y * cl}; };
  auto tip = [&](float x, float y) -> Pt { Pt p = at(x * wide, y); p.x += trail; return p; };
  Pt rim[8]   = {at(-9.5f, -4), at(9.5f, -4), at(15.5f, 6), tip(21.0f, 16.5f), tip(7, 18.5f), tip(-7, 18.5f), tip(-21.0f, 16.5f), at(-15.5f, 6)};
  Pt straw[8] = {at(-7.5f, -3), at(7.5f, -3), at(13.2f, 6), tip(18.2f, 14.5f), tip(6, 16.3f), tip(-6, 16.3f), tip(-18.2f, 14.5f), at(-13.2f, 6)};
  Pt sheen[4] = {at(-7.0f, -2), at(1.0f, -2), tip(-1.0f, 14.5f), tip(-15.5f, 13.5f)};
  poly(rim,   8, hex(0x662B12), a);
  poly(straw, 8, hex(0xFFC84A), a);
  poly(sheen, 4, hex(0xFFE68A), (uint8_t)(a * 3 / 5));
  for (int i = -1; i <= 1; i++) {
    Pt p = at(i * 5.0f, 2.5f), q = tip(i * 10.0f, 14.2f);
    line(p.x, p.y, q.x, q.y, 2.0f, hex(0xCC8226), a);
  }
  // Chunky crimson-coral collar band with sunlit cream highlight stitch
  Pt b0 = at(-9.0f, -2.5f), b1 = at(9.0f, -2.5f);
  line(b0.x, b0.y, b1.x, b1.y, 9.2f, hex(0x781A0E), a);
  line(b0.x, b0.y, b1.x, b1.y, 6.2f, hex(0xE8442C), a);
  Pt bh0 = at(-6.5f, -4.0f), bh1 = at(3.5f, -4.0f);
  line(bh0.x, bh0.y, bh1.x, bh1.y, 1.8f, hex(0xFFA894), a);

  // Two plush mittens gripping the broom naturally at opposing angles with clean wood spacing between!
  float d1 = 24.0f, d2 = 57.0f;
  float handleRot = atan2f(dy, dx);
  face::paw(hx + dx * d1 - nx * 2.5f, hy + dy * d1 - ny * 2.5f, 10.4f, 7.8f, handleRot + 0.16f, .96f, false, a, 1.0f);
  face::paw(hx + dx * d2 + nx * 2.0f, hy + dy * d2 + ny * 2.0f, 10.2f, 7.8f, handleRot - 0.18f, .96f, true,  a, 1.0f);
}

// ============================================================================
// THE LITTLE SCOUT & THE EXCITED WEATHER REPORTER
// Every trip tells its own story (distinct departure, away-time hint, and climb),
// every find reads clearly at 3 cm real size, nothing crosses his eyes, and work
// cuts in cleanly by dropping props SOLID off the rim (zero translucent ghosts!).
// ============================================================================
namespace {

bool isNewsScene(const Moment& m) { return m.scene >= NEWS_RAIN; }

// ---- Away Clock (exact same icing digits + plain cream colon dots as the calm clock!) ----
struct Fall { float dy, k, rot; };
Fall fallIn(float u, float side) {
  if (u <= 0) return {-190, 1, 0};
  if (u >= 1) return {0, 1, 0};
  if (u < .42f) { float f = u / .42f; return {-150 * (1 - f * f), 1.10f, .20f * side * (1 - f)}; }
  float v = (u - .42f) / .58f, damp = (1 - v) * (1 - v);
  float hop = v > .18f && v < .60f ? sinf((v - .18f) / .42f * 3.14159f) : 0;
  return {-9 * hop, 1 - .28f * bump(v, 0, .24f) + .08f * hop - .09f * bump(v, .58f, .85f), .09f * side * damp * sinf(v * 14)};
}
Fall hopOut(float u, float side) {
  if (u <= 0) return {0, 1, 0};
  if (u >= 1) return {-190, 1, 0};
  if (u < .36f) return {0, 1 - .24f * smooth(u / .36f), 0};
  float f = (u - .36f) / .64f;
  return {-165 * f * (.55f + .45f * f), 1.14f, .28f * side * f};
}

// Same glossy icing clock dropping in while he is away; solid zip-up on work cut-in!
void awayClock(const struct tm& t, float T0, float T, float out, float bonk, float env) {
  float cutU = 1.0f - smooth(env);
  if (cutU > 0.72f) return;
  int d[4] = {t.tm_hour / 10, t.tm_hour % 10, t.tm_min / 10, t.tm_min % 10};
  const float SC = 1.05f, GAP = 14.5f * SC, COLON = 15.5f * SC;
  float w[4], total = COLON;
  for (int i = 0; i < 4; i++) { w[i] = NUMERALS[d[i]].w * SC + GAP; total += w[i]; }
  Fall f[4];
  for (int i = 0; i < 4; i++) {
    float side = i % 2 ? 1.0f : -1.0f;
    f[i] = out > 0 ? hopOut(out * 1.45f - i * .14f, side) : fallIn((T - T0 - i * .10f) / .70f, side);
    if (i > 1 && bonk > (3 - i) * .10f && out <= 0) {
      float b = bonk - (3 - i) * .10f, rock = expf(-2.6f * b) * (i == 3 ? 1.0f : .38f);
      f[i].rot += .38f * rock * sinf(b * 11.0f);
      f[i].dy  -= (i == 3 ? 13.0f : 5.0f) * bump(b, 0, .26f);
      f[i].k   -= .15f * bump(b, .24f, .42f);
    }
  }
  float goneUp = -210.0f * cutU * cutU - 40.0f * cutU;  // zips cleanly solid off top on cut-in!
  float x = 120.0f - total * 0.5f;
  float foot = 128.0f + goneUp;
  float colonIn = smooth((T - T0 - .28f) / .48f) * (1.0f - out);
  float pulse = 1.0f + 0.06f * sinf(T * 6.283185f);
  for (int i = 0; i < 5; i++) {
    if (i == 2) {
      for (int j = 0; j < 2; j++) {
        float cin = clampf(colonIn * 1.3f - (1 - j) * .3f, 0, 1);
        if (cin > .05f) {
          float cy = foot - (j ? 34.0f : 15.0f) * SC - 125.0f * (1.0f - easeOutBack(cin));
          if (cy > -20.0f) colonDot(x + COLON * .5f, cy, 4.4f * SC * pulse, false, 255);
        }
      }
      x += COLON;
      continue;
    }
    int k = i > 2 ? i - 1 : i;
    if (foot + f[k].dy > -25.0f && f[k].dy > -155.0f) {
      icingDigit(d[k], x + w[k] * .5f, foot + f[k].dy, SC, f[k].k, f[k].rot, false, 255);
    }
    x += w[k];
  }
}

// Something small thrown up from below the rim: 0 crumb, 1 little leaf, 2 forked twig, 3 acorn.
void toss(float t, float t0, float x, float vx, float vy, int kind, float s = 1) {
  float u = t - t0;
  if (u < 0 || u > 2.0f) return;
  float px = x + vx * u, py = 246.0f - vy * u + 260.0f * u * u, r = u * (vx > 0 ? 7.0f : -7.0f) + kind;
  if (py > 252.0f) return;
  if (kind == 0) {
    circle(px + .6f, py + 1.0f, 3.4f * s, hex(0x5E2A14));
    circle(px, py, 2.6f * s, hex(0x9C5A34));
  } else if (kind == 1) {
    ellipse(px + .7f, py + 1.2f, 8.4f * s, 4.4f * s, hex(0x2C5E1E), r);
    ellipse(px, py, 7.6f * s, 3.6f * s, LEAF_L, r);
    line(px - 5 * cosf(r), py - 5 * sinf(r), px + 5 * cosf(r), py + 5 * sinf(r), 1.3f, LEAF_D);
  } else if (kind == 2) {
    float c = cosf(r) * s, d = sinf(r) * s;
    line(px - 13 * c, py - 13 * d, px + 13 * c, py + 13 * d, 6.4f * s, hex(0x4A2414));
    line(px + 2 * c, py + 2 * d, px + 8 * c + 7 * d, py + 8 * d - 7 * c, 5.0f * s, hex(0x4A2414));
    line(px - 12 * c, py - 12 * d - .8f, px + 12 * c, py + 12 * d - .8f, 3.4f * s, hex(0xA86A40));
  } else {
    float c = cosf(r) * s, d = sinf(r) * s;
    ellipse(px, py + .8f, 9.6f * s, 12.0f * s, hex(0x4A2414), r);
    ellipse(px + 2 * d, py + 2 * c, 7.8f * s, 9.4f * s, hex(0xE0A04A), r);
    ellipse(px + 6 * d, py - 6 * c, 9.0f * s, 5.6f * s, hex(0x8A5230), r);
    line(px + 10 * d, py - 10 * c, px + 15 * d, py - 15 * c, 3.0f * s, hex(0x5E2A14));
    circle(px - 3 * c, py + 1, 1.8f * s, hex(0xFFE6A8));
  }
}

// ---- Cloudy-day follower cloud (same soft plump living style as the clock's new cloud!) ----
void drawFollowerCloud(float px, float py, float s, uint32_t age, float lookReact, float puffOut, float cutU) {
  if (cutU >= 0.96f || puffOut >= 0.99f) return;
  if (cutU > 0.01f) {
    // Work cut-in: zips IMMEDIATELY & SOLID up-right off the top bezel (zero freeze!).
    fluff(px + 86.0f * cutU, py - 46.0f * cutU, s, 0, age, 0.0f, 255);
    return;
  }
  // Gentle puff-away dissolve at the end: soft swell -> shrink + three wispy micro-puffs rising!
  float sc = s * (1.0f + 0.14f * sinf(puffOut * 3.14159f)) * (1.0f - puffOut);
  float lift = -10.0f * puffOut;
  uint8_t ca = al(1.0f - puffOut * puffOut);
  if (sc > 0.08f && ca > 10) fluff(px, py + lift, sc, 0, age, lookReact, ca);
  if (puffOut > 0.12f && puffOut < 0.95f) {
    float pa = sinf(clampf((puffOut - 0.12f) / 0.83f, 0.0f, 1.0f) * 3.14159f);
    static const float OX[3] = {-11.0f, 2.0f, 13.0f};
    static const float OY[3] = {-4.0f, -12.0f, -2.0f};
    for (int i = 0; i < 3; i++) {
      float u = puffOut;
      float mx = px + OX[i] * (0.6f + 0.9f * u);
      float my = py + OY[i] - 14.0f * u;
      float mr = (i == 1 ? 4.4f : 3.2f) * pa;
      if (mr > 0.6f) circle(mx, my, mr, hex(0xF6F8FF), al(pa * 0.85f));
    }
  }
}

// ---- Six Blossoms (look 0..5; 4 = Lucky 4-Leaf Clover, 5 = Golden Sun Blossom!) ----
void drawBlossomLook(uint8_t look, float cx, float cy, float s, float rot, uint32_t age, float a) {
  if (s < 0.1f || a < 0.03f) return;
  uint8_t ba = al(a);

  if (look == 4) {
    float r = 17.5f * s;
    circle(cx + 1.5f * s, cy + 3.5f * s, r * 1.05f, SHD_W, al(a * 0.28f));
    line(cx, cy + 2 * s, cx + 11 * s, cy + 16 * s, 3.8f * s, hex(0x28561C), ba);
    for (int i = 0; i < 4; i++) {
      float ang = rot + i * 1.5708f + 0.7854f;
      float px = cx + cosf(ang) * r * 0.62f, py = cy + sinf(ang) * r * 0.62f;
      circle(px, py, r * 0.60f, hex(0x28561C), ba);
      circle(px - 0.6f * s, py - 0.6f * s, r * 0.46f, LEAF_L, ba);
      circle(px - 2.0f * s, py - 2.0f * s, r * 0.18f, LEAF_H, al(a * 0.85f));
    }
    circle(cx, cy, 4.2f * s, LEAF_H, ba);
    float tw = 0.65f + 0.35f * sinf(phase(age, 1200));
    sparkle(cx - 15 * s, cy - 12 * s, 7.2f * s * tw, GOLD, age * 0.003f, ba);
    return;
  }

  float r = 20.0f * s;
  line(cx + 4 * s, cy + 6 * s, cx + 18 * s, cy + 14 * s, 3.8f * s, hex(0x28561C), ba);
  circle(cx + 1.5f * s, cy + 3.5f * s, r * 1.05f, SHD_W, al(a * 0.30f));

  static const uint32_t P_RIM[6]  = {0x9C6C54, 0xA84264, 0xB87010, 0x2A5498, 0, 0xB26808};
  static const uint32_t P_MAIN[6] = {0xFFF6EC, 0xFFC8DA, 0xFFE866, 0x90C4FF, 0, 0xFFF2A0};
  static const uint32_t CORE[6]   = {0xFFC044, 0xFF6B8A, 0xE06E28, 0xFFE066, 0, 0xFF8C36};
  uint8_t k = look > 5 ? 0 : look;
  int petals = (k == 2 || k == 5) ? 6 : 5;
  for (int i = 0; i < petals; i++) {
    float ang = rot + i * (6.28319f / petals) - 0.31f;
    float px = cx + cosf(ang) * r * 0.66f, py = cy + sinf(ang) * r * 0.66f;
    circle(px, py, r * 0.56f, hex(P_RIM[k]), ba);
    circle(px - 0.6f * s, py - 0.8f * s, r * 0.45f, hex(P_MAIN[k]), ba);
  }
  circle(cx, cy, r * 0.40f, hex(CORE[k]), ba);
  circle(cx - r * 0.10f, cy - r * 0.10f, r * 0.22f, k == 5 ? hex(0xFFFBEA) : GOLD, ba);
  if (k == 5) {
    float tw = 0.65f + 0.35f * sinf(phase(age, 1000));
    sparkle(cx - 17 * s, cy - 12 * s, 7.6f * s * tw, GOLD, age * 0.0035f, ba);
  }
}

// BIG sheltering umbrella (drawn SOLID, spanning right over his head with handle angled cleanly left of his eyes!).
void drawBigUmbrella(float cx, float cy, float s, float rot, float handleAng) {
  if (s < 0.1f) return;
  float cs = cosf(rot), sn = sinf(rot);
  auto pt = [&](float lx, float ly) -> Pt { return {cx + (lx * cs - ly * sn) * s, cy + (lx * sn + ly * cs) * s}; };

  // Handle attaches cleanly left of his cheek/eye (cx - 35*s) so his left eye stays 100% clear in every frame!
  float hs = cosf(handleAng), hn = sinf(handleAng);
  auto hpt = [&](float lx, float ly) -> Pt { return {cx - 35.0f * s + (lx * hs - ly * hn) * s, cy - 2.0f * s + (lx * hn + ly * hs) * s}; };
  Pt h0 = hpt(0, 0), h1 = hpt(0, 56);
  line(h0.x + 1.8f * s, h0.y + 3.0f * s, h1.x + 1.8f * s, h1.y + 3.0f * s, 5.2f * s, SHD_W, 80);
  line(h0.x, h0.y, h1.x, h1.y, 4.8f * s, hex(0x522612));
  line(h0.x, h0.y, h1.x, h1.y, 2.5f * s, hex(0xA06038));
  Pt hookC = hpt(-6.8f, 56.0f);
  arc(hookC.x, hookC.y, 3.8f * s, 8.6f * s, 90, 270, hex(0x522612));
  arc(hookC.x, hookC.y, 5.0f * s, 7.4f * s, 96, 264, hex(0xA06038));

  // Top ferrule tip
  Pt top0 = pt(0, -34), top1 = pt(0, -24);
  line(top0.x, top0.y, top1.x, top1.y, 4.4f * s, hex(0x522612));

  // Big plush blue-and-cream sheltering canopy right OVER his head!
  Pt rim[16], dome[16], sh[16], midP[9];
  for (int i = 0; i < 15; i++) {
    float ang = 3.14159f + i * (3.14159f / 14.0f);
    rim[i]  = pt(cosf(ang) * 44.5f, sinf(ang) * 28.0f);
    dome[i] = pt(cosf(ang) * 42.0f, sinf(ang) * 25.8f);
    sh[i]   = {dome[i].x + 2 * s, dome[i].y + 5 * s};
  }
  rim[15]  = pt(0, 1.5f);
  dome[15] = pt(0, -0.5f);
  sh[15]   = {dome[15].x + 2 * s, dome[15].y + 5 * s};
  poly(sh, 16, SHD_W, 78);
  poly(rim, 16, hex(0x1B4A74));
  poly(dome, 16, hex(0x3684CA));
  for (int i = 0; i < 8; i++) {
    float ang = 3.14159f + (4.4f + i * (5.2f / 7.0f)) * (3.14159f / 14.0f);
    midP[i] = pt(cosf(ang) * 41.8f, sinf(ang) * 25.6f);
  }
  midP[8] = pt(0, -0.5f);
  poly(midP, 9, CREAM);
  // Subtle scallop rib highlights
  Pt r0 = pt(-18, -17), r1 = pt(-31, -4);
  line(r0.x, r0.y, r1.x, r1.y, 2.6f * s, hex(0x92D6FF), 220);
}

void drawHourglassFind(float cx, float cy, float s, float rot, float prog, float a) {
  if (s < 0.1f || a < 0.03f) return;
  uint8_t ba = al(a);
  float cs = cosf(rot), sn = sinf(rot);
  auto pt = [&](float lx, float ly) -> Pt { return {cx + (lx * cs - ly * sn) * s, cy + (lx * sn + ly * cs) * s}; };
  ellipse(cx + 1.5f * s, cy + 28.0f * s, 23.0f * s, 6.2f * s, SHD_W, 0, al(a * 0.36f));
  Pt topG[3] = {pt(-15.5f, -21), pt(15.5f, -21), pt(0, 1)};
  Pt botG[3] = {pt(-15.5f,  21), pt(15.5f,  21), pt(0, -1)};
  poly(topG, 3, hex(0xE8F6FF), al(a * 0.90f));
  poly(botG, 3, hex(0xE8F6FF), al(a * 0.90f));
  float topRem = clampf(1.0f - prog, 0.06f, 0.55f);
  float tw = 14.0f * sqrtf(topRem), ty = -1.0f - 18.5f * sqrtf(topRem);
  Pt topS[3] = {pt(-tw, ty), pt(tw, ty), pt(0, -1)};
  poly(topS, 3, GOLD, ba);
  float botFill = clampf(prog, 0.45f, 0.94f);
  float bh = 18.5f * botFill;
  Pt botS[4] = {pt(-14.5f, 20), pt(14.5f, 20), pt(4.2f, 20 - bh), pt(-4.2f, 20 - bh)};
  poly(botS, 4, AMBER, ba);
  Pt mound = pt(0, 20 - bh);
  circle(mound.x, mound.y, 4.2f * s, GOLD, ba);
  Pt st0 = pt(0, -1), st1 = pt(0, 19 - bh);
  line(st0.x, st0.y, st1.x, st1.y, 2.2f * s, GOLD, ba);
  Pt pl0 = pt(-16.5f, -22), pl1 = pt(-16.5f, 22), pr0 = pt(16.5f, -22), pr1 = pt(16.5f, 22);
  line(pl0.x, pl0.y, pl1.x, pl1.y, 4.0f * s, hex(0x6E3A1E), ba);
  line(pr0.x, pr0.y, pr1.x, pr1.y, 4.0f * s, hex(0x6E3A1E), ba);
  line(pl0.x, pl0.y, pl1.x, pl1.y, 2.0f * s, hex(0xB8743A), ba);
  line(pr0.x, pr0.y, pr1.x, pr1.y, 2.0f * s, hex(0xB8743A), ba);
  Pt tc = pt(0, -23.5f), bc = pt(0, 23.5f);
  roundRect(tc.x, tc.y, 42 * s, 8.2f * s, 4.0f * s, hex(0x5A2C14), rot, -999, 0, ba);
  roundRect(tc.x, tc.y - 0.8f * s, 36 * s, 4.4f * s, 2.0f * s, hex(0xC68042), rot, -999, 0, ba);
  roundRect(bc.x, bc.y, 42 * s, 8.2f * s, 4.0f * s, hex(0x5A2C14), rot, -999, 0, ba);
  roundRect(bc.x, bc.y - 0.8f * s, 36 * s, 4.4f * s, 2.0f * s, hex(0xC68042), rot, -999, 0, ba);
}

void drawHeadSnail(float x, float y, float s, bool faceRight, float peekDown, float antWag, float a) {
  if (s < 0.1f || a < 0.03f) return;
  float dir = faceRight ? 1.0f : -1.0f;
  uint8_t ba = al(a);
  float hx = x + dir * 15.0f * s;
  float hy = y - 4.0f * s + 3.0f * peekDown * s;
  ellipse(x + 1 * s, y + 6.5f * s, 22 * s, 4.5f * s, SHD_W, 0, al(a * 0.34f));
  roundRect(x + dir * 2 * s, y + 2 * s, 40 * s, 11 * s, 5.5f * s, hex(0xB88B66), 0, -999, 0, ba);
  roundRect(x + dir * 2 * s, y + 1 * s, 38 * s, 9.5f * s, 4.8f * s, hex(0xF6DEC0), 0, -999, 0, ba);
  circle(hx, hy + 1.5f * s, 8.2f * s, hex(0xB88B66), ba);
  circle(hx, hy + 0.8f * s, 7.2f * s, hex(0xFFF0DC), ba);
  circle(hx + dir * 2.2f * s, hy + 2.8f * s, 2.0f * s, hex(0xFF948A), al(a * 0.78f));
  for (int i = 0; i < 2; i++) {
    float spread = (i == 0 ? -0.22f : 0.24f);
    float ang = lerpf(-1.5708f + dir * 0.26f, dir > 0 ? 0.52f : 2.62f, peekDown) + spread + antWag * (i == 0 ? 1.0f : -0.8f);
    float len = (13.0f + 4.5f * peekDown) * s;
    float ox = hx + dir * (i == 0 ? -1.5f : 3.0f) * s;
    float oy = hy - 1.5f * s;
    float ex = ox + cosf(ang) * len;
    float ey = oy + sinf(ang) * len;
    line(ox, oy, ex, ey, 2.8f * s, hex(0xD8B48E), ba);
    line(ox, oy, ex, ey, 1.9f * s, hex(0xFFF1DA), ba);
    circle(ex, ey, 3.2f * s, hex(0xFFF1DA), ba);
    circle(ex + dir * 0.6f * s, ey + 0.6f * peekDown * s, 1.7f * s, INK, ba);
    circle(ex + dir * 0.2f * s, ey - 0.7f * s, 0.65f * s, hex(0xFFFFFF), ba);
  }
  float sx = x - dir * 5.0f * s, sy = y - 10.0f * s, sr = 13.8f * s;
  circle(sx, sy, sr + 1.6f * s, hex(0x6E331A), ba);
  circle(sx, sy, sr, hex(0xB56032), ba);
  circle(sx - 1.0f * s, sy - 1.2f * s, sr * 0.86f, hex(0xD88248), ba);
  arc(sx, sy, sr * 0.48f, sr * 0.66f, 20, 290, hex(0x8C4220), al(a * 0.85f));
  arc(sx + dir * 0.8f * s, sy + 0.4f * s, sr * 0.16f, sr * 0.32f, 80, 340, hex(0x783518), al(a * 0.85f));
  ellipse(sx - 4.2f * s, sy - 5.2f * s, 4.2f * s, 2.2f * s, hex(0xFFE0B8), -0.5f, al(a * 0.80f));
}

void drawGiantTeacup(float cx, float cy, float s, float rot, float steamT, float a) {
  if (s < 0.1f || a < 0.03f) return;
  uint8_t ba = al(a);
  float cs = cosf(rot), sn = sinf(rot);
  auto pt = [&](float lx, float ly) -> Pt { return {cx + (lx * cs - ly * sn) * s, cy + (lx * sn + ly * cs) * s}; };
  const float w = 86.0f, h = 55.0f;
  ellipse(cx + 2 * s, cy + (h * 0.56f) * s, w * 0.56f * s, 10.0f * s, SHD_W, 0, al(a * 0.38f));
  Pt hPos = pt(w * 0.49f, 2.0f);
  arc(hPos.x, hPos.y, 11.0f * s, 18.6f * s, 10, 175, hex(0x6E3E26), ba);
  arc(hPos.x, hPos.y, 12.6f * s, 16.8f * s, 14, 170, CREAM, ba);
  roundRect(cx, cy, (w + 4.4f) * s, (h + 4.4f) * s, 15.5f * s, hex(0x6E3E26), rot, -999, 0, ba);
  roundRect(cx, cy, w * s, h * s, 14.0f * s, CREAM, rot, -999, 0, ba);
  Pt bc = pt(0, 6.0f);
  roundRect(bc.x, bc.y, (w - 3.0f) * s, 17.0f * s, 4.5f * s, hex(0x3B8B9E), rot, -999, 0, ba);
  circle(bc.x, bc.y, 5.5f * s, hex(0xFF9442), ba);
  circle(bc.x + 1.6f * s, bc.y - 3.8f * s, 2.4f * s, LEAF_L, ba);
  Pt topC = pt(0, -h * 0.42f);
  ellipse(topC.x, topC.y, (w * 0.48f) * s, 11.2f * s, hex(0xD8C2B0), rot, ba);
  ellipse(topC.x, topC.y + 1.6f * s, (w * 0.41f) * s, 8.0f * s, hex(0xB85C24), rot * 0.06f, ba);
  ellipse(topC.x - 8 * s, topC.y + 0.5f * s, (w * 0.16f) * s, 2.4f * s, hex(0xF6B46E), rot * 0.06f, al(a * 0.85f));
  for (int i = -1; i <= 1; i += 2) {
    float cyc = fmodf(steamT * 0.52f + (i < 0 ? 0.0f : 0.48f), 1.0f);
    float sa = sinf(cyc * 3.14159f) * a * 0.85f;
    if (sa < 0.04f) continue;
    float sx0 = topC.x + i * 27.0f * s + 4.0f * sinf(cyc * 6.283f + i) * s;
    float sy0 = topC.y - (7.0f + cyc * 24.0f) * s;
    curve(sx0, sy0, 11.5f * s, 3.8f * s, 2.8f * s, CREAM, 1.57f, al(sa));
  }
}

void drawSnowflake(float x, float y, float r, float rot, float a) {
  if (r < 2.0f || a < 0.04f) return;
  uint8_t ba = al(a);
  circle(x, y, r * 0.96f, hex(0x7AAED6), al(a * 0.34f));
  for (int i = 0; i < 3; i++) {
    float ang = rot + i * 1.0472f;
    float dx = cosf(ang) * r, dy = sinf(ang) * r;
    line(x - dx, y - dy, x + dx, y + dy, fmaxf(2.4f, r * 0.25f), hex(0xFFFFFF), ba);
  }
  circle(x, y, r * 0.30f, hex(0xFFFFFF), ba);
  for (int i = 0; i < 6; i++) {
    float ang = rot + i * 1.0472f;
    circle(x + cosf(ang) * r * 0.92f, y + sinf(ang) * r * 0.92f, fmaxf(1.8f, r * 0.19f), hex(0xFFFFFF), ba);
  }
}

// Cute patch of garden soil + tiny perky twin-leaf sprout perched on his head after digging (no pebble, no hands!).
void drawHeadSprout(float x, float y, float s, float rot, float dirtAmt, float sproutPop) {
  if (s < 0.1f) return;
  float cs = cosf(rot), sn = sinf(rot);
  auto pt = [&](float lx, float ly) -> Pt { return {x + (lx * cs - ly * sn) * s, y + (lx * sn + ly * cs) * s}; };

  // Cozy clump of dark garden earth clinging to his upper-left forehead until he shakes it off!
  if (dirtAmt > 0.05f) {
    float ds = s * (0.4f + 0.6f * dirtAmt);
    Pt d0 = pt(0, 4), d1 = pt(-9, 6), d2 = pt(9, 5.5f), d3 = pt(-3, 0);
    ellipse(d0.x, d0.y + 1.5f * ds, 15.5f * ds, 6.2f * ds, hex(0x3E1E10), rot);
    ellipse(d0.x, d0.y,            14.0f * ds, 5.2f * ds, hex(0x6E3B20), rot);
    circle(d1.x, d1.y, 4.8f * ds, hex(0x5C2F18));
    circle(d2.x, d2.y, 4.4f * ds, hex(0x824B2C));
    circle(d3.x, d3.y, 4.2f * ds, hex(0x8E5634));
  }

  // Cute fresh baby twin-leaf sprout bobbing happily right beside his crown leaf!
  if (sproutPop > 0.05f) {
    float sp = s * sproutPop;
    Pt st0 = pt(0, 2), st1 = pt(-1.5f, -11.5f * sproutPop);
    line(st0.x, st0.y, st1.x, st1.y, 4.4f * sp, hex(0x28561C));
    line(st0.x, st0.y, st1.x, st1.y, 2.4f * sp, LEAF_L);
    Pt lA = pt(-9.5f * sproutPop, -15.5f * sproutPop);
    Pt lB = pt( 7.5f * sproutPop, -16.0f * sproutPop);
    ellipse(lA.x, lA.y, 9.6f * sp, 5.6f * sp, hex(0x28561C), rot - 0.55f);
    ellipse(lA.x, lA.y - 0.5f * sp, 7.6f * sp, 4.0f * sp, LEAF_L, rot - 0.55f);
    ellipse(lA.x - 1.2f * sp, lA.y - 1.2f * sp, 3.6f * sp, 1.8f * sp, LEAF_H, rot - 0.55f);
    ellipse(lB.x, lB.y, 8.8f * sp, 5.2f * sp, hex(0x28561C), rot + 0.48f);
    ellipse(lB.x, lB.y - 0.5f * sp, 6.8f * sp, 3.7f * sp, LEAF_L, rot + 0.48f);
    ellipse(lB.x - 0.8f * sp, lB.y - 1.2f * sp, 3.2f * sp, 1.6f * sp, LEAF_H, rot + 0.48f);
  }
}

// ---- Crown-tucked Feather / Blossom / Plain-Trip Sprout + First-Sun Backdrop (instant solid cut-in!) ----
struct BackdropState {
  Scene scene = SCENE_NONE;
  uint8_t look = 0;
  float T = 0;
  float ray = 0;
  uint32_t age = 0;
  uint32_t lastAge = 0;
  float cutU = 0;  // advances IMMEDIATELY on frame 1 when work cuts in (age freezes -> solid quick exit!)
} crownProp;

void updateCrownCut(Scene sc, uint32_t age) {
  if (crownProp.scene == sc && age == crownProp.lastAge) {
    crownProp.cutU = fminf(1.0f, crownProp.cutU + 0.34f);  // leaves SOLID in 3 frames (~0.12 s)!
  } else {
    crownProp.cutU = 0.0f;
  }
  crownProp.scene = sc;
  crownProp.lastAge = age;
}

void crownPropBehind() {
  if (crownProp.cutU >= 0.96f) return;
  if (crownProp.scene == NEWS_SUN) {
    // Warm sunlit rays behind his leaf & eyes — zips SOLID up-left on work cut-in (never freezes!).
    float r = crownProp.ray;
    if (r < 0.03f) return;
    float zip = 120.0f * crownProp.cutU * crownProp.cutU + 28.0f * crownProp.cutU;
    Pt r1[4] = {{14 - zip, 16 - zip}, {52 - zip, 6 - zip},  {84 - zip, 58 - zip}, {40 - zip, 74 - zip}};
    Pt r2[4] = {{60 - zip, 4 - zip},  {86 - zip, 6 - zip},  {102 - zip, 46 - zip}, {78 - zip, 52 - zip}};
    poly(r1, 4, hex(0xFFF6C2), al(r * 0.36f));
    poly(r2, 4, hex(0xFFFFFF), al(r * 0.26f));
    return;
  }

  float fx, fy, roll;
  face::anchor(fx, fy, roll);
  float follow = fy > 118.0f ? (fy - 108.0f) : 0.0f;
  float leafX  = 120.0f + (fx - 120.0f) * 0.45f;
  float cy = 33.5f + follow;
  if (cy > 250.0f) return;
  float T = crownProp.T;
  float leave = fmaxf(easeInCubic((T - 11.05f) / 0.85f), crownProp.cutU);
  if (leave >= 0.98f) return;
  float bob = 0.08f * sinf(T * 5.0f) * (1.0f - leave);

  if (crownProp.scene == TRIP_FEATHER) {
    // Tiny plump living cloud follows him home on a cloudy day, floats beside his leaf, reacts shyly, then puffs away!
    if (T < 6.18f && crownProp.cutU <= 0.01f) return;
    float inU = clampf((T - 6.18f) / 0.56f, 0.0f, 1.0f);
    float pop = inU < 1.0f ? clampf(easeOutBack(inU), 0.0f, 1.12f) : 1.0f;
    float puffOut = smooth((T - 10.85f) / 0.72f);
    float react = bump(T, 6.82f, 7.72f);  // shy squash-hop when he notices it with surprise!
    float swayX = 2.4f * sinf((T - 6.2f) * 2.2f);
    float swayY = 2.0f * cosf((T - 6.2f) * 3.1f);
    float px = 177.0f + swayX + 3.0f * react + 10.0f * (1.0f - pop);
    float py = 43.0f + swayY - 3.0f * react + 6.0f * (1.0f - pop);
    drawFollowerCloud(px, py, 0.76f * pop, crownProp.age, react, puffOut, crownProp.cutU);
  } else if (crownProp.scene == TRIP_BLOSSOM) {
    float px = leafX - 44.0f + 10.0f * roll - 86.0f * leave;
    float py = cy + 9.5f - 40.0f * leave;
    float rot = -0.22f + roll * 0.65f + bob * 0.8f - 0.48f * leave;
    drawBlossomLook(crownProp.look, px, py, 1.04f, rot, crownProp.age, 1.0f);
  } else if (crownProp.scene == TRIP_PEBBLE) {
    // Garden earth clump (shaken off at T = 8.15..8.55!) + cute baby sprout perched cleanly ABOVE his left eye!
    float dirtAmt = 1.0f - smooth((T - 8.12f) / 0.34f);
    float sproutPop = smooth((T - 5.90f) / 0.45f) * (1.0f + 0.16f * bump(T, 8.35f, 9.15f));
    float px = leafX - 38.0f + 12.0f * roll - 76.0f * leave;
    float py = cy + 4.5f - 46.0f * leave;
    float rot = -0.24f + roll * 0.90f + bob * 1.1f;
    drawHeadSprout(px, py, 1.02f, rot, dirtAmt, sproutPop);
  }
}

// ---- Unified Pawless Trip Timeline with Unique Story Beats Per Trip! ----
float tripStoryT(const Moment& m, float t) {
  if (!m.quick) return t;
  if (t < 0.92f) return t * (1.72f / 0.92f);
  if (t < 1.98f) return 1.72f + (t - 0.92f) * (3.30f / 1.06f);
  return 5.96f + (t - 1.98f) * (6.04f / 3.52f);
}

// Varied pawless Act 1 departures (T = 0..1.74): each trip starts with its own personality!
ScenePose pawlessLeapPose(const Moment& m, float T) {
  face::Act a;
  a.amount = 1.0f;
  float y = 108.0f;

  if (m.scene == TRIP_FEATHER) {
    // Cloudy-day curious glance up at the sky, cheerful bounce down over the rim (no feather!).
    static const Key Y[]  = {{0, 108}, {.34f, 101}, {.66f, 114}, {1.06f, 124}, {1.28f, 76}, {1.42f, 74}, {1.74f, 354}};
    static const Key ST[] = {{.30f, 1}, {.62f, .92f}, {1.02f, .78f}, {1.26f, 1.32f}, {1.46f, 1.15f}, {1.70f, 1.36f}};
    y = keys(Y, T);
    a.stretch = keys(ST, T);
    a.gx = keys((const Key[]){{0, 0}, {.34f, -10}, {.76f, 12}, {1.18f, 6}, {1.52f, 0}}, T);
    a.gy = keys((const Key[]){{0, 0}, {.34f, -16}, {.76f, -14}, {1.12f, 14}, {1.38f, -6}, {1.65f, 18}}, T);
    a.roll = keys((const Key[]){{0, 0}, {.34f, -.09f}, {.76f, .09f}, {1.20f, .04f}, {1.55f, 0}}, T);
    a.wScale = a.hScale = 1.0f + .08f * bump(T, .10f, .90f);
    a.smile = .82f; a.blush = .58f;
    a.jaw = 9.5f * smooth((T - 1.18f) / .10f);
    a.leafExtra = .46f * bump(T, .08f, .85f) + .58f * smooth((T - 1.22f) / .12f);
    a.leafWag = .20f * sinf(T * 14.0f) * bump(T, .45f, 1.15f);
    a.leafYOffset = -24.0f * bump(T, 1.28f, 1.74f);
  } else if (m.scene == TRIP_BLOSSOM) {
    // Gentle happy breeze sniff + two tiny joyful skipping bounces before diving!
    static const Key Y[]  = {{0, 108}, {.34f, 98}, {.58f, 114}, {.84f, 100}, {1.14f, 126}, {1.34f, 78}, {1.46f, 76}, {1.74f, 354}};
    static const Key ST[] = {{.25f, 1}, {.58f, .86f}, {.82f, 1.14f}, {1.12f, .76f}, {1.34f, 1.30f}, {1.70f, 1.34f}};
    y = keys(Y, T);
    a.stretch = keys(ST, T);
    a.gx = 10.0f * bump(T, .06f, .88f);
    a.gy = keys((const Key[]){{0, 0}, {.34f, -8}, {.84f, 6}, {1.18f, 16}, {1.42f, -4}, {1.65f, 18}}, T);
    a.roll = .11f * bump(T, .08f, .75f) - .09f * bump(T, .75f, 1.25f);
    a.smile = .92f; a.blush = .72f;
    a.shape = (T > .25f && T < .56f) ? 1 : -1;
    a.leafExtra = .45f * bump(T, .10f, .90f) + .55f * smooth((T - 1.24f) / .12f);
    a.leafYOffset = -24.0f * bump(T, 1.34f, 1.74f);
  } else if (m.scene == TRIP_UMBRELLA) {
    // A raindrop plinks near his leaf! Surprised wide glance UP -> brisk urgent dash over the rim!
    static const Key Y[]  = {{0, 108}, {.32f, 114}, {.62f, 106}, {.96f, 128}, {1.18f, 76}, {1.32f, 74}, {1.70f, 354}};
    static const Key ST[] = {{.24f, 1}, {.40f, .86f}, {.62f, 1.08f}, {.96f, .74f}, {1.18f, 1.34f}, {1.64f, 1.38f}};
    y = keys(Y, T);
    a.stretch = keys(ST, T);
    a.gy = keys((const Key[]){{0, 0}, {.28f, -18}, {.66f, -16}, {.96f, 16}, {1.26f, -4}, {1.58f, 18}}, T);
    a.gx = -8.0f * bump(T, .18f, .74f);
    a.wScale = a.hScale = 1.0f + .13f * bump(T, .22f, .76f);
    a.mouthO = 6.5f * bump(T, .28f, .72f);
    a.smile = .62f; a.blush = .55f;
    a.leafExtra = -.38f * bump(T, .24f, .44f) + .58f * bump(T, .44f, 1.50f);
    a.leafWag = .30f * sinf(T * 26.0f) * bump(T, .26f, .70f);
    a.leafYOffset = -26.0f * bump(T, 1.22f, 1.70f);
  } else if (m.scene == TRIP_HOURGLASS || m.scene == TRIP_TEA) {
    // Calm, thoughtful glance & composed smooth dip over the rim (unhurried!).
    static const Key Y[]  = {{0, 108}, {.42f, 104}, {.92f, 124}, {1.22f, 92}, {1.74f, 354}};
    static const Key ST[] = {{.40f, 1}, {.92f, .84f}, {1.22f, 1.18f}, {1.68f, 1.28f}};
    y = keys(Y, T);
    a.stretch = keys(ST, T);
    a.gx = (m.scene == TRIP_HOURGLASS ? 11.0f : -9.0f) * bump(T, .10f, .78f);
    a.gy = keys((const Key[]){{0, 0}, {.38f, -10}, {.90f, 14}, {1.60f, 18}}, T);
    a.roll = (m.scene == TRIP_HOURGLASS ? .08f : -.08f) * bump(T, .12f, .84f);
    a.smile = .68f; a.blush = .50f;
    a.leafExtra = .28f * bump(T, .15f, .75f) + .40f * smooth((T - 1.20f) / .18f);
    a.leafYOffset = -20.0f * bump(T, 1.28f, 1.74f);
  } else {
    // Classic #1 leap (pebble / quick / snail): idea -> chubby crouch-wiggle -> stretchy vault!
    static const Key Y[]  = {{0, 108}, {.28f, 104}, {.60f, 118}, {1.06f, 128}, {1.22f, 130}, {1.38f, 78}, {1.46f, 76}, {1.74f, 354}};
    static const Key ST[] = {{.28f, 1}, {.60f, .90f}, {1.02f, .76f}, {1.20f, .70f}, {1.36f, 1.32f}, {1.48f, 1.14f}, {1.70f, 1.36f}};
    y = keys(Y, T);
    a.stretch = keys(ST, T);
    float wig = bump(T, .62f, 1.20f) * sinf((T - .62f) * 32.0f);
    a.offsetX = 8.0f * wig;
    a.roll = .12f * wig - .10f * bump(T, .05f, .52f);
    a.gx = -10.0f * bump(T, .08f, .58f);
    a.gy = keys((const Key[]){{0, 0}, {.24f, -8}, {.54f, 15}, {1.18f, 18}, {1.36f, -6}, {1.62f, 18}}, T);
    a.smile = .82f; a.blush = .62f;
    a.jaw = 10.5f * smooth((T - 1.24f) / .10f);
    a.wScale = a.hScale = 1.0f + .10f * bump(T, .12f, .48f);
    a.leafExtra = .50f * bump(T, .05f, .48f) - .46f * bump(T, .74f, 1.24f) + .64f * smooth((T - 1.28f) / .10f);
    a.leafWag = .32f * wig;
    a.leafYOffset = -26.0f * bump(T, 1.34f, 1.74f);
  }
  a.allowBlink = T < .55f;
  if (m.quick) a.leafYOffset *= .5f;
  face::act(a);
  return {y, 1.0f, M_NEUTRAL};
}

// Unique away-time hints per trip while the unified icing clock sits on screen!
void drawPawlessAway(const Moment& m, const struct tm& tmNow, float T, uint32_t age, float env) {
  float cutU = 1.0f - smooth(env);
  if (T < 1.74f) {
    if (cutU > 0.25f) return;
    if (m.scene == TRIP_UMBRELLA) {
      // Single early alert raindrop plinks down near his leaf right before he rushes off!
      if (T > 0.06f && T < 0.34f) {
        float u = (T - 0.06f) / 0.26f;
        raindrop(100.0f, lerpf(-4.0f, 30.0f, u * u), 1.02f, 255);
      }
      float sp = bump(T, 0.28f, 0.56f);
      if (sp > .08f) {
        float u = (T - 0.28f) / 0.28f;
        circle(100.0f - 14.0f * u, 28.0f - 10.0f * u + 18.0f * u * u, 2.8f * sp, hex(0x389BFF));
        circle(100.0f + 14.0f * u, 28.0f - 12.0f * u + 18.0f * u * u, 2.4f * sp, hex(0xA6DCFF));
      }
    } else if (m.scene == TRIP_PEBBLE || m.scene == TRIP_SNAIL) {
      for (int i = 0; i < 6; i++)
        toss(T, 1.38f + i * .022f, 74 + i * 18, (i - 2.5f) * 26, 95 + i * 37 % 60, i % 3 == 1);
    }
    return;
  }
  if (T > 5.45f || cutU > 0.70f) return;

  bool digTrip = (m.scene == TRIP_PEBBLE);
  float bonk = (digTrip && !m.quick) ? (T - 3.44f) : -1.0f;
  awayClock(tmNow, 1.56f, T, smooth((T - 4.55f) / .48f), bonk, env);

  float dropDown = 110.0f * cutU * cutU + 25.0f * cutU;
  float dig = bump(T, 1.98f, 4.42f);
  float lx = 120.0f + 48.0f * sinf((T - 1.88f) * (m.scene == TRIP_TEA || m.scene == TRIP_HOURGLASS ? 1.25f : 1.75f))
             * (T < 3.98f ? 1.0f : 1.0f - smooth((T - 3.98f) / .30f));
  float hop = fabsf(sinf(T * (m.scene == TRIP_TEA || m.scene == TRIP_HOURGLASS ? 5.8f : 9.2f)));
  float ly = keys((const Key[]){{1.92f, 262}, {2.18f, 224}, {3.98f, 224}, {4.10f, 232}, {4.22f, 205}, {4.44f, 222}, {4.72f, 224}, {4.98f, 262}}, T)
           - 6.0f * hop * dig + dropDown;

  // Each trip's unmistakable away-time hint around the clock!
  if (m.scene == TRIP_FEATHER) {
    // Cloudy-day follower cloud: clean bouncing leaf under the clock while the tiny cloud trails shyly behind!
    if (T > 3.70f && T < 4.95f) {
      float u = bump(T, 3.70f, 4.95f);
      fluff(156.0f, 234.0f - 22.0f * u + dropDown, 0.56f * u, 0, age, 0.0f, 255);
    }
  } else if (m.scene == TRIP_BLOSSOM) {
    // Four delicate blossom petals matching m.look drift softly past the clock on a spring breeze!
    static const uint32_t PCOL[6] = {0xFFF6EC, 0xFFC8DA, 0xFFE866, 0x90C4FF, 0x6EC249, 0xFFF2A0};
    uint16_t pcol = hex(PCOL[m.look > 5 ? 0 : m.look]);
    for (int i = 0; i < 4; i++) {
      float u = (T - 1.90f - i * 0.38f) / 2.15f;
      if (u <= 0 || u >= 1) continue;
      float px = lerpf(22.0f + i * 26.0f, 218.0f - i * 16.0f, u) + 12.0f * sinf(u * 7.5f + i);
      float py = lerpf(24.0f, 212.0f, u) + 8.0f * cosf(u * 6.0f + i) - 120.0f * cutU;
      if (py > 0 && py < 232) {
        ellipse(px + 0.6f, py + 1.0f, 7.6f, 4.4f, hex(0x8A3E20), u * 6.0f + i);
        ellipse(px, py, 6.4f, 3.4f, pcol, u * 6.0f + i);
      }
    }
  } else if (m.scene == TRIP_UMBRELLA) {
    // First clear-blue raindrops begin falling past the clock, then the blue umbrella tip peeks up!
    static const uint8_t RX[4] = {36, 86, 158, 204};
    for (int i = 0; i < 4; i++) {
      float f = fmodf(T * 1.10f + i * 0.27f, 1.0f);
      float py = 26.0f + 195.0f * f - 140.0f * cutU;
      float vis = clampf(fminf(f, 1.0f - f) * 7.5f, 0.0f, 1.0f);
      if (py > 10 && py < 228 && vis > 0.08f)
        raindrop(RX[i], py, 0.94f * (0.45f + 0.55f * vis), vis >= 0.85f ? 255 : al(0.55f + 0.45f * vis));
    }
    if (T > 3.95f && T < 4.95f) {
      float u = bump(T, 3.95f, 4.95f);
      // Blue umbrella tip peeks briefly over the bottom rim!
      circle(120.0f, 242.0f - 22.0f * u + dropDown, 16.0f, hex(0x3684CA));
      circle(120.0f, 242.0f - 22.0f * u + dropDown, 7.0f, CREAM);
    }
  } else if (m.scene == TRIP_HOURGLASS) {
    // Gentle golden sand grains & soft amber sparkles trickle slowly down beside the clock!
    for (int i = 0; i < 5; i++) {
      float f = fmodf(T * 0.58f + i * 0.21f, 1.0f);
      float sx = (i % 2 ? 196.0f : 44.0f) + 5.0f * sinf(f * 6.28f + i);
      float sy = 38.0f + 158.0f * f - 120.0f * cutU;
      float r = 2.4f + (i % 2) * 1.2f;
      if (sy > 12 && sy < 224) circle(sx, sy, r, i % 2 ? GOLD : AMBER, al(sinf(f * 3.14159f)));
    }
  } else if (m.scene == TRIP_TEA) {
    // Calm careful leaf + warm fragrant cream steam wisps drifting up past the clock!
    if (T > 3.25f) {
      float preS = smooth((T - 3.25f) / .70f) * (1.0f - cutU);
      for (int i = -1; i <= 1; i++) {
        float cyc = fmodf(T * 0.72f + (i + 1) * 0.33f, 1.0f);
        float sa = sinf(cyc * 3.14159f) * preS * 0.90f;
        curve(120.0f + i * 28.0f + 5.0f * sinf(cyc * 6.283f), 232.0f - cyc * 58.0f, 13.0f, 4.4f, 3.2f, CREAM, 1.57f, al(sa));
      }
    }
  } else if (m.scene == TRIP_SNAIL) {
    // Gentle rustle leaf + tiny snail peeks curiously at the bottom rim beside his leaf!
    toss(T, 2.35f, 94, -22, 165, 1, 1.1f);
    if (T > 2.75f && T < 4.75f) {
      float u = beat(T, 2.75f, 3.30f, 4.25f, 4.75f);
      float sx = lerpf(168.0f, 132.0f, smooth((T - 2.75f) / 2.0f));
      drawHeadSnail(sx, 248.0f - 24.0f * u + dropDown, 0.72f, false, 0.1f, 0.12f * sinf(T * 5.0f), 1.0f);
    }
  } else {
    // Classic #1 PEBBLE / ordinary weather trip: digging crumbs, forked twig, and the acorn bonking digit 3!
    for (int i = 0; i < 9; i++)
      toss(T, 2.08f + i * .21f, 78 + i * 53 % 84, (i % 2 ? 1 : -1) * (18 + i * 7 % 30), 90 + i * 31 % 70, i % 4 == 2);
    if (!m.quick) {
      toss(T, 2.28f, 100, -34, 205, 2);           // forked wooden twig
      toss(T, 2.84f, 138,  74, 362, 3, 1.14f);    // acorn bonks the 4th digit!
      toss(T, 3.44f,  96,  16, 190, 1, 1.38f);    // fluttering leaf
    }
  }

  if (ly < 252.0f) face::leafAt(lx, ly, 1.0f, .32f * sinf(T * 17.0f) * dig + .44f * bump(T, 4.08f, 4.50f), 0, .24f * sinf(T * 11.0f) * dig);
  float found = bump(T, 4.10f, 4.76f) * (1.0f - cutU);
  if (m.scene != TRIP_TEA && found > .08f) {
    for (int i = 0; i < 5; i++) {
      float b = -1.1f + i * .55f, r0 = 34.0f + 8.0f * found, r1 = r0 + 13.0f * found;
      line(120 + r0 * sinf(b), 236 - r0 * cosf(b), 120 + r1 * sinf(b), 236 - r1 * cosf(b), 4.2f * found + .5f, i % 2 ? CREAM : GOLD);
    }
  }
}

// ---- Ordinary Trips: PEBBLE (pure weather words), FEATHER (big plume), BLOSSOM (big flower) ----
ScenePose poseOrdinaryTrip(const Moment& m, float T, uint32_t age) {
  if (T < 1.74f) return pawlessLeapPose(m, T);
  if (T < 5.12f) {
    face::Act a; a.amount = 1.0f; a.drawLeaf = false;
    face::act(a);
    return {354.0f, 1.0f, M_NEUTRAL};
  }
  if (m.scene == TRIP_FEATHER || m.scene == TRIP_BLOSSOM || m.scene == TRIP_PEBBLE) {
    updateCrownCut(m.scene, age);
    crownProp.look  = m.look;
    crownProp.T     = T;
    crownProp.age   = age;
    if (T > 5.16f && T < 11.90f && crownProp.cutU < 0.96f) face::backdrop(crownPropBehind);
  }

  float y = 80.0f, k = 0.80f;
  if (m.scene == TRIP_FEATHER) {
    // Smooth climb & settled framing (y = 88 -> wide clear gap below the floating follower cloud even on surprise!).
    static const Key Y[] = {
      {5.12f, 340}, {5.48f, 198}, {5.68f, 212},
      {6.06f,  78}, {6.34f,  92}, {6.58f,  88},
      {11.05f, 88}, {11.95f, 108}
    };
    static const Key K[] = {{5.10f, .76f}, {6.45f, .76f}, {11.10f, .76f}, {11.95f, 1.0f}};
    y = keys(Y, T); k = keys(K, T);
  } else if (m.scene == TRIP_BLOSSOM) {
    // Gentle shy peek -> beaming rise!
    static const Key Y[] = {
      {5.12f, 340}, {5.60f, 206}, {5.86f, 204},
      {6.38f,  74}, {6.64f,  88}, {6.82f,  84},
      {7.08f,  94}, {7.30f,  72}, {7.54f,  84},
      {11.05f, 84}, {11.95f, 108}
    };
    static const Key K[] = {{5.10f, .78f}, {6.50f, .78f}, {11.10f, .78f}, {11.95f, 1.0f}};
    y = keys(Y, T); k = keys(K, T);
  } else {
    // Classic #1 determined two-heave climb!
    static const Key Y[] = {
      {5.12f, 340}, {5.56f, 208}, {5.76f, 206}, {5.96f, 236},
      {6.32f,  68}, {6.54f,  86}, {6.72f,  82},
      {7.06f,  92}, {7.28f,  66}, {7.52f,  80},
      {11.05f, 80}, {11.95f, 108}
    };
    static const Key K[] = {{5.10f, .80f}, {6.55f, .80f}, {11.10f, .80f}, {11.95f, 1.0f}};
    y = keys(Y, T); k = keys(K, T);
  }

  face::Act a;
  a.amount = 1.0f - smooth((T - 11.65f) / .35f);
  float strain = bump(T, 5.42f, 6.22f);
  float boop   = bump(T, 7.06f, 7.52f);
  float show   = smooth((T - 7.36f) / .18f) * (1.0f - smooth((T - 10.95f) / .35f));
  float settled = smooth((T - 6.10f) / .45f) * (1.0f - smooth((T - 11.10f) / .55f));
  bool hasCrown = (m.scene == TRIP_FEATHER || m.scene == TRIP_BLOSSOM);

  // Give the cloudy-day follower cloud wide open sky upper-right, and blossom/sprout wide sky upper-left!
  if (m.scene == TRIP_FEATHER)      a.offsetX = -18.0f * settled;
  else if (m.scene == TRIP_BLOSSOM) a.offsetX =  10.0f * settled;
  else if (m.scene == TRIP_PEBBLE)  a.offsetX =   8.0f * settled;

  // Cloudy-day follower cloud story: notices it (T=6.7..7.7 -> SURPRISED wide eyes + O mouth + hop!), then HAPPY (^ ^ + big smile)!
  bool cloudTrip = (m.scene == TRIP_FEATHER);
  float cSurp  = cloudTrip ? bump(T, 6.80f, 7.72f) : 0.0f;
  float cHappy = cloudTrip ? smooth((T - 7.72f) / 0.30f) * (1.0f - smooth((T - 10.85f) / 0.35f)) : 0.0f;

  a.gy = keys((const Key[]){
    {5.30f, -2}, {5.82f, 6}, {6.26f, -4}, {6.70f, -12.0f},
    {7.45f, -12.0f}, {7.85f, -4.0f}, {8.55f, 8.0f}, {9.45f, -9.0f},
    {10.15f, 6.0f}, {10.95f, -10.0f}, {11.35f, 8.0f}, {11.88f, 0}
  }, T);
  a.gx = keys((const Key[]){
    {5.30f, 0}, {5.58f, -10}, {5.80f, 10}, {6.00f, 0},
    {6.70f, cloudTrip ? 13.0f : -13.0f},
    {7.55f, cloudTrip ? 13.0f : 0.0f}, {8.15f, 0},
    {9.20f, cloudTrip ? 11.0f : -10.0f},
    {9.85f, 0}, {10.95f, cloudTrip ? 10.0f : 0.0f}, {11.85f, 0}
  }, T);
  // Plain trip (TRIP_PEBBLE) comedy payoff: brisk head-shake shakes off the garden earth & bursts into a happy laugh!
  float shakeEnv = (m.scene == TRIP_PEBBLE) ? bump(T, 8.05f, 8.68f) : 0.0f;
  float laughEnv = (m.scene == TRIP_PEBBLE) ? bump(T, 8.62f, 9.75f) : 0.0f;
  float shOsc = shakeEnv * sinf((T - 8.05f) * 32.0f);
  a.offsetX += 6.5f * shOsc;
  a.roll = -.08f * strain * sinf(T * 10.0f)
         + (cloudTrip ? -.09f * cSurp + .08f * bump(T, 7.80f, 9.20f) : .10f * bump(T, 6.55f, 7.12f))
         + .06f * sinf((T - 7.8f) * 2.4f) * show
         + .20f * shOsc;
  a.stretch = 1.0f + .24f * bump(T, 5.96f, 6.38f) - .18f * bump(T, 6.38f, 6.64f)
            + (cloudTrip ? .07f * cSurp : -.14f * bump(T, 6.84f, 7.12f) + .18f * bump(T, 7.12f, 7.42f))
            - .10f * bump(T, 7.42f, 7.64f) + .10f * laughEnv;
  a.bounceY = -3.0f * cSurp - 3.8f * fabsf(sinf((T - 8.65f) * 5.2f)) * bump(T, 8.65f, 9.55f) - 4.0f * laughEnv;
  a.wScale = 1.0f - .10f * strain + (cloudTrip ? .15f * cSurp : .12f * boop) + .06f * show;
  a.hScale = 1.0f - .10f * strain + (cloudTrip ? .07f * cSurp : .12f * boop) + .06f * show;
  a.blush = .32f + .32f * strain + .58f * show + .28f * laughEnv + .22f * cHappy;
  a.smile = strain > .12f ? .14f : (cSurp > 0.25f ? 0.0f : .52f + .46f * (cloudTrip ? cHappy : show));
  a.mouthO = 7.6f * cSurp;
  if (strain > .22f && T < 6.02f && m.scene == TRIP_PEBBLE) a.botL = a.botR = .30f;
  a.botL = a.botR = fmaxf(a.botL, .24f * show * (1.0f - boop) * (1.0f - cSurp));
  a.jaw = fmaxf(cloudTrip ? 11.5f * bump(T, 7.80f, 9.25f) : 12.0f * bump(T, 7.26f, 8.10f), 13.5f * laughEnv);
  a.tongue = bump(T, 6.68f, 7.08f) > .28f && !hasCrown ? 1.0f : 0.0f;
  a.glintBoost = 1.0f + .34f * show + .24f * cSurp;
  a.shape = (shakeEnv > 0.35f) ? 4 : ((cloudTrip && T > 8.05f && T < 9.20f) || (!cloudTrip && T > 8.70f && T < 9.65f) ? 1 : -1);
  a.leafExtra = (cloudTrip ? .65f * cSurp + .32f * cHappy : .55f * boop + .28f * show) - .32f * strain + .30f * laughEnv;
  a.leafWag = .18f * sinf(T * 8.5f) * show * bump(T, 7.2f, 9.5f) + .36f * shOsc + .24f * sinf(T * 18.0f) * cSurp;
  a.warmGlow = .26f * show;
  a.allowBlink = T > 8.2f && T < 10.9f && shakeEnv < 0.1f && cSurp < 0.1f;
  face::act(a);
  return {y, k, M_NEUTRAL};
}

void drawOrdinaryTrip(const Moment& m, const struct tm& tmNow, float T, uint32_t age, float env) {
  if (T < 5.35f) drawPawlessAway(m, tmNow, T, age, env);
  if (T < 5.95f) return;

  float cutU = 1.0f - smooth(env);
  if (cutU > 0.72f) return;
  float gone = 155.0f * cutU * cutU + 45.0f * cutU;  // drops SOLID below rim on cut-in!

  if (m.scene == TRIP_PEBBLE && T < 7.2f && cutU < 0.15f) {
    for (int i = 0; i < 5; i++)
      toss(T, 6.12f + i * .03f, 78 + i * 21, (i - 2) * 32, 102 + i * 39 % 52, i % 2);
  }
  // Shaken-off garden earth crumbs flying playfully off his head during the brisk head-shake!
  if (m.scene == TRIP_PEBBLE && T > 8.12f && T < 9.10f && cutU < 0.15f) {
    float u = T - 8.12f;
    static const float VX[5] = {-74, -46, -24, 48, 72}, VY[5] = {-28, -48, -36, -42, -22};
    for (int i = 0; i < 5; i++) {
      float t0 = i * 0.045f, dt = u - t0;
      if (dt <= 0 || dt > 0.72f) continue;
      float px = 88.0f + VX[i] * dt;
      float py = 44.0f + VY[i] * dt + 210.0f * dt * dt;
      if (px > 4 && px < 236 && py > 4 && py < 236) {
        float r = (i % 2 ? 3.6f : 2.8f) * (1.0f - dt * 0.7f);
        circle(px + 0.5f, py + 0.8f, r + 0.8f, hex(0x4A2210));
        circle(px, py, r, i == 2 ? hex(0x8E5634) : hex(0x6E3B20));
      }
    }
  }

  float rayT = (m.scene == TRIP_FEATHER) ? 7.72f : 7.24f;
  float ray = bump(T, rayT, rayT + 0.74f) * (1.0f - cutU);
  if (ray > .05f && cutU < 0.35f) {
    for (int i = 0; i < 6; i++) {
      float b = -1.35f + i * .54f, r0 = 44.0f + 14.0f * (T - rayT) / .74f, r1 = r0 + 13.0f * ray;
      line(120 + r0 * sinf(b), 146 - r0 * .52f * cosf(b), 120 + r1 * sinf(b), 146 - r1 * .52f * cosf(b),
           4.0f * ray + .4f, i % 2 ? CREAM : GOLD);
    }
  }

  if (m.top[0] || m.bottom[0]) {
    const char* row[2] = {m.top[0] ? m.top : m.bottom, m.top[0] ? m.bottom : ""};
    bool two = row[1][0] != 0;
    for (int i = 0; i < 2; i++) {
      if (!row[i][0]) continue;
      float t0 = (m.scene == TRIP_FEATHER ? 7.68f : 7.20f) + i * .15f;
      if (T < t0) continue;
      float u = keys((const Key[]){{t0, 0}, {t0 + .28f, 1.12f}, {t0 + .44f, .96f}, {t0 + .56f, 1.0f}}, T);
      float leaveDelay = (two && i == 0) ? 0.11f : 0.0f;  // bottom line leaves FIRST so lines never collide!
      float leave = easeInCubic((T - 10.86f - leaveDelay) / .38f);
      if (leave >= 1.0f) continue;
      float hopAway = -10.0f * sinf(clampf((T - 10.74f - leaveDelay) / .18f, 0, 1) * 3.14159f);
      float baseY = two ? (i ? 188.0f : 148.0f) : 168.0f;
      float happyBob = -2.5f * fabsf(sinf((T - 8.65f) * 5.2f)) * bump(T, 8.65f, 9.55f);
      float y = lerpf(268.0f, baseY, u) + hopAway + 96.0f * leave * leave + happyBob + gone;
      if (y < 262.0f) drawIcingLine(row[i], 120.0f, y, 1.0f, 192.0f, false);
    }
  }
}

// ---- Umbrella Trip (BIG sheltering umbrella RIGHT OVER HIS HEAD, solid clean cut-in!) ----
ScenePose poseUmbrellaTrip(const Moment& m, float T) {
  if (T < 1.74f) return pawlessLeapPose(m, T);
  if (T < 5.00f) {
    face::Act a; a.amount = 1.0f; a.drawLeaf = false;
    face::act(a);
    return {354.0f, 1.0f, M_NEUTRAL};
  }
  // Brisk eager scramble straight up underneath his big sheltering umbrella!
  static const Key Y[] = {
    {5.00f, 340}, {5.42f, 200}, {5.62f, 214},
    {6.02f,  90}, {6.28f, 105}, {6.52f, 101},
    {11.05f, 101}, {11.95f, 108}
  };
  static const Key K[] = {{5.00f, .74f}, {6.35f, .74f}, {11.10f, .74f}, {11.95f, 1.0f}};
  float y = keys(Y, T);
  float k = keys(K, T);

  face::Act a;
  a.amount = 1.0f - smooth((T - 11.65f) / .35f);
  float strain = bump(T, 5.25f, 5.98f);
  float settled = smooth((T - 6.08f) / .38f) * (1.0f - smooth((T - 11.05f) / .45f));
  float hurry = bump(T, 6.32f, 7.55f);

  a.offsetX = 15.0f * settled;  // cozily centered beneath the big overhead dome, eye well clear of handle!
  a.leafYOffset = 14.0f * settled;  // crown leaf tucks snugly beneath the blue canopy!
  a.gx = keys((const Key[]){{5.20f, 0}, {5.52f, -8}, {5.74f, 8}, {6.05f, 0}, {6.50f, -6}, {7.30f, -6}, {7.70f, 0}, {9.40f, 0}, {9.85f, -8}, {10.45f, -8}, {10.90f, 0}}, T);
  a.gy = keys((const Key[]){{5.20f, -2}, {6.30f, -13}, {7.30f, -13}, {7.70f, 4}, {9.20f, 4}, {9.65f, -11}, {10.45f, -11}, {11.20f, 10}, {11.88f, 0}}, T);
  a.roll = -.07f * strain * sinf(T * 11.0f) + .05f * sinf((T - 6.4f) * 3.0f) * settled;
  a.stretch = 1.0f + .20f * bump(T, 5.65f, 6.08f) - .14f * bump(T, 6.08f, 6.38f);
  a.bounceY = -3.8f * fabsf(sinf((T - 6.35f) * 9.0f)) * hurry;
  a.wScale = a.hScale = 1.0f - .08f * strain + .09f * hurry + .05f * settled;
  a.smile = strain > .15f ? .18f : .76f;
  a.blush = .34f + .28f * strain + .44f * settled;
  a.leafExtra = .34f * settled - .26f * strain;
  a.leafWag = .16f * sinf(T * 11.0f) * hurry;
  a.allowBlink = T > 7.6f && T < 10.9f;
  face::act(a);
  return {y, k, M_NEUTRAL};
}

void drawUmbrellaTrip(const Moment& m, const struct tm& tmNow, float T, uint32_t age, float env) {
  if (T < 5.25f) drawPawlessAway(m, tmNow, T, age, env);
  if (T < 5.80f) return;

  float dropU = clampf((1.0f - env) * 2.2f, 0, 1);  // brisk, 100% solid clear-out (~0.12 s) when work cuts in!
  if (dropU >= 0.99f) return;

  // BIG sheltering umbrella arches proudly OVER his whole head (ferrule to J-hook 100% inside bezel!);
  // on work cut-in it zips SOLID straight UP off top rim in ~3 frames (NEVER crosses eyes!).
  float uIn  = easeOutBack(clampf((T - 5.96f) / .52f, 0, 1));
  float uOut = easeInCubic((T - 11.02f) / .55f);
  if (uIn > .02f && uOut < .99f) {
    float sway = .035f * sinf((T - 6.2f) * 2.6f) + .07f * bump(T, 6.60f, 7.35f) * sinf(T * 14.0f);
    float ux = 118.0f - 10.0f * uOut;
    float uy = lerpf(-34.0f, 56.0f, uIn) - 98.0f * uOut * uOut - 140.0f * dropU * dropU - 35.0f * dropU;
    if (uy > -68.0f) {
      drawBigUmbrella(ux, uy, 1.26f, -0.05f + sway, 0.28f + sway * 0.5f);
      if (T > 6.55f && T < 10.95f && dropU < 0.08f) {
        for (int i = 0; i < 3; i++) {
          float cyc = fmodf((T - 6.55f) * 0.95f + i * 0.34f, 1.0f);
          float vis = clampf(fminf(cyc, 1.0f - cyc) * 7.5f, 0.0f, 1.0f);
          if (vis < 0.08f) continue;
          float dx = ux + (i == 0 ? -34.0f : i == 1 ? 34.0f : 6.0f);
          raindrop(dx, uy - 40.0f + cyc * 22.0f, 0.90f * (0.45f + 0.55f * vis), vis >= 0.85f ? 255 : al(0.55f + 0.45f * vis));
        }
      }
    }
  }

  // Crisp glossy icing words ("RAIN" / "16:00") drop SOLID straight below the rim before "Needs you!" settles!
  if (m.top[0] || m.bottom[0]) {
    float gone = 185.0f * dropU * dropU + 45.0f * dropU;
    const char* row[2] = {m.top[0] ? m.top : m.bottom, m.top[0] ? m.bottom : ""};
    for (int i = 0; i < 2; i++) {
      if (!row[i][0]) continue;
      float t0 = 6.72f + i * .15f;
      if (T < t0) continue;
      float u = keys((const Key[]){{t0, 0}, {t0 + .28f, 1.12f}, {t0 + .44f, .96f}, {t0 + .55f, 1.0f}}, T);
      float leave = easeInCubic((T - 10.86f - (row[1][0] && i == 0 ? 0.11f : 0.0f)) / .38f);
      if (leave >= 1.0f) continue;
      float baseY = i ? 195.0f : 159.0f;
      float y = lerpf(268.0f, baseY, u) + 96.0f * leave * leave + gone;
      if (y < 262.0f) drawIcingLine(row[i], 124.0f, y, 1.0f, 168.0f, false);
    }
  }
}

// ---- Hourglass Trip (RESET / 15:40 — calm composed climb, hourglass standing beside him!) ----
ScenePose poseHourglassTrip(const Moment& m, float T) {
  if (T < 1.74f) return pawlessLeapPose(m, T);
  if (T < 5.12f) {
    face::Act a; a.amount = 1.0f; a.drawLeaf = false;
    face::act(a);
    return {354.0f, 1.0f, M_NEUTRAL};
  }
  // Smooth, careful, steady single rise (carrying glass!)
  static const Key Y[] = {
    {5.12f, 336}, {5.96f, 152}, {6.62f, 82},
    {11.05f, 82}, {11.95f, 108}
  };
  static const Key K[] = {{5.10f, .80f}, {6.60f, .80f}, {11.10f, .80f}, {11.95f, 1.0f}};
  float y = keys(Y, T);
  float k = keys(K, T);

  face::Act a;
  a.amount = 1.0f - smooth((T - 11.65f) / .35f);
  float settled = smooth((T - 6.42f) / .42f) * (1.0f - smooth((T - 11.05f) / .45f));

  a.offsetX = 10.0f * settled;
  a.gx = keys((const Key[]){{5.30f, 0}, {5.90f, -8}, {6.75f, -12}, {8.45f, -12}, {8.85f, 0}, {10.25f, 0}, {10.65f, -10}, {11.30f, 0}}, T);
  a.gy = keys((const Key[]){{5.30f, 4}, {6.75f, 12}, {8.45f, 12}, {8.85f, -3}, {10.25f, -3}, {10.65f, 11}, {11.88f, 0}}, T);
  a.roll = .05f * sinf((T - 5.2f) * 2.2f) * (1.0f - smooth((T - 11.1f) / .5f));
  a.smile = .58f;
  a.blush = .34f + .30f * settled;
  a.botL = a.botR = .14f * settled;
  a.leafExtra = .16f * settled;
  a.allowBlink = T > 7.2f && T < 10.9f;
  face::act(a);
  return {y, k, M_NEUTRAL};
}

void drawHourglassTrip(const Moment& m, const struct tm& tmNow, float T, uint32_t age, float env) {
  if (T < 5.35f) drawPawlessAway(m, tmNow, T, age, env);
  if (T < 5.95f) return;

  float cutU = 1.0f - smooth(env);
  if (cutU > 0.72f) return;
  float gone = 155.0f * cutU * cutU + 45.0f * cutU;  // drops SOLID below rim on cut-in!

  float hIn  = easeOutBack(clampf((T - 6.32f) / .54f, 0, 1));
  float hOut = easeInCubic((T - 11.00f) / .52f);
  if (hIn > .02f && hOut < .99f) {
    float settleRock = .10f * expf(-3.2f * fmaxf(0.0f, T - 6.72f)) * sinf((T - 6.72f) * 14.0f);
    float sandProg = lerpf(0.56f, 0.94f, clampf((T - 6.45f) / 4.40f, 0, 1));
    float hy = lerpf(268.0f, 168.0f, hIn) + 96.0f * hOut * hOut + gone;
    if (hy < 268.0f) drawHourglassFind(62.0f, hy, 0.96f, settleRock, sandProg, 1.0f);
  }

  if (m.top[0] || m.bottom[0]) {
    const char* row[2] = {m.top[0] ? m.top : m.bottom, m.top[0] ? m.bottom : ""};
    for (int i = 0; i < 2; i++) {
      if (!row[i][0]) continue;
      float t0 = 6.92f + i * .15f;
      if (T < t0) continue;
      float u = keys((const Key[]){{t0, 0}, {t0 + .28f, 1.12f}, {t0 + .44f, .96f}, {t0 + .55f, 1.0f}}, T);
      float leave = easeInCubic((T - 10.86f - (row[1][0] && i == 0 ? 0.11f : 0.0f)) / .38f);
      if (leave >= 1.0f) continue;
      float baseY = i ? 186.0f : 148.0f;
      float y = lerpf(268.0f, baseY, u) + 96.0f * leave * leave + gone;
      if (y < 262.0f) drawIcingLine(row[i], 152.0f, y, 1.0f, 114.0f, false);
    }
  }
}

// ---- Snail Trip (#1's leap + snail peek away + oblivious head-snail comedy!) ----
ScenePose poseSnailTrip(const Moment& m, float t) {
  if (t < 1.74f) return pawlessLeapPose(m, t);
  if (t < 5.12f) {
    face::Act a; a.amount = 1.0f; a.drawLeaf = false;
    face::act(a);
    return {354.0f, 1.0f, M_NEUTRAL};
  }
  static const Key Y[] = {
    {5.12f, 340}, {5.56f, 210}, {5.74f, 208}, {5.94f, 234},
    {6.32f,  96}, {6.56f, 114}, {6.76f, 112},
    {13.30f, 112}, {13.80f, 108}
  };
  float cy = keys(Y, t);
  float rt = t - 6.45f;
  float strain = bump(t, 5.42f, 6.24f);
  float endFade = 1.0f - smooth((t - 13.35f) / 0.45f);
  face::Act a;
  a.amount = endFade;
  if (rt < 0.15f) {
    a.gx = keys((const Key[]){{5.30f, 0}, {5.58f, -9}, {5.80f, 9}, {6.05f, 0}}, t);
    a.stretch = 1.0f + .20f * bump(t, 5.94f, 6.36f) - .14f * bump(t, 6.36f, 6.60f);
    a.roll = -.07f * strain * sinf(t * 10.0f);
    a.blush = .32f + .30f * strain;
    a.smile = strain > .15f ? .16f : .45f;
    if (strain > .22f && t < 5.96f) a.botL = a.botR = .28f;
  } else if (rt < 3.45f) {
    float look = sinf((rt - 0.55f) * 2.0f);
    a.gx = rt > 0.65f ? 15.0f * look : 0;
    a.gy = 2.0f;
    a.roll = rt > 0.65f ? 0.06f * look : 0;
    a.smile = 0.44f;
    a.blush = 0.30f;
    float tickle = beat(rt, 3.05f, 3.22f, 3.34f, 3.52f);
    a.leafWag = 0.30f * sinf(rt * 28.0f) * tickle;
  } else if (rt < 4.90f) {
    float susp = beat(rt, 3.45f, 3.68f, 4.54f, 4.90f);
    a.allowBlink = false;
    a.gx = 3.0f * susp;
    a.gy = -22.0f * susp;
    a.crossEye = 14.5f * susp;
    a.wScale = 1.0f + 0.14f * susp;
    a.hScale = 1.0f + 0.12f * susp;
    a.mouthO = 4.8f * beat(rt, 3.48f, 3.66f, 4.10f, 4.44f);
    a.bounceY = -6.0f * beat(rt, 3.45f, 3.60f, 3.72f, 3.96f);
    a.leafExtra = 0.38f * susp;
  } else {
    float checkL = beat(rt, 4.90f, 5.20f, 5.55f, 5.85f);
    float checkR = beat(rt, 5.75f, 6.03f, 6.40f, 6.75f);
    float tilt   = beat(rt, 6.30f, 6.60f, 6.90f, 7.25f);
    a.gx = -16.0f * checkL + 16.0f * checkR;
    a.gy = -6.0f * (checkL + checkR);
    a.roll = -0.09f * checkL + 0.16f * (checkR + tilt);
    a.smile = 0.38f;
  }
  face::act(a);
  return {cy, 1.0f, M_NEUTRAL};
}

void drawSnailTrip(const Moment& m, const struct tm& tmNow, float t, uint32_t age, float fy, float env) {
  if (t < 5.35f) drawPawlessAway(m, tmNow, t, age, env);
  if (t < 5.15f) return;
  float cutU = 1.0f - smooth(env);
  if (cutU > 0.65f) return;
  float rt = t - 6.45f;
  float leave = smooth((rt - 4.50f) / 1.50f);
  if (rt > 6.10f) return;
  float creep = smooth((rt - 0.65f) / 2.25f);
  float peekD = beat(rt, 2.10f, 2.75f, 3.80f, 4.45f);
  // On work cut-in, snail zips SOLID up-right off the top bezel (never slides over his eyes!).
  float sx = lerpf(138.0f, 118.0f, creep) + 92.0f * easeInCubic(leave) + 125.0f * cutU;
  float sy = (fy > 118.0f ? (fy - 76.0f) : 36.0f) + 5.0f * creep + 18.0f * leave * leave - 65.0f * cutU;
  if (sy > -20.0f && sy < 252.0f && sx < 265.0f) {
    drawHeadSnail(sx, sy, 0.92f, leave > 0.08f || cutU > 0.05f, peekD, 0.14f * sinf(t * 6.5f), 1.0f);
  }
}

// ---- Big Tea Trip (calm hop + fragrant steam away + slow wobbling mug climb!) ----
ScenePose poseTeaTrip(const Moment& m, float t) {
  if (t < 1.74f) return pawlessLeapPose(m, t);
  if (t < 5.12f) {
    face::Act a; a.amount = 1.0f; a.drawLeaf = false;
    face::act(a);
    return {354.0f, 1.0f, M_NEUTRAL};
  }
  float rt = t - 5.12f;
  const float CLIMB = 3.70f, TUCK = 14.50f, TOTAL = 15.80f;
  float tuckU = smooth((t - TUCK) / (TOTAL - TUCK));
  face::Act a;
  a.amount = 1.0f - tuckU * 0.98f;
  a.warmGlow = 0.24f * (1.0f - tuckU);

  float cy = 86.0f, sc = 0.88f;
  if (rt < CLIMB) {
    float u = smooth(rt / CLIMB);
    float stepWob = sinf(rt * 2.95f) * (1.0f - 0.65f * smooth((rt - 3.05f) / 0.65f));
    cy = lerpf(216.0f, 86.0f, easeOutCubic(clampf(rt / (CLIMB * 0.84f), 0, 1)));
    sc = lerpf(0.90f, 0.88f, u);
    a.allowBlink = false;
    a.gx = 5.5f * stepWob;
    a.gy = 13.0f;
    a.roll = 0.095f * stepWob;
    a.bounceY = fabsf(stepWob) * 3.5f;
    a.wScale = 1.06f; a.hScale = 0.96f;
    a.blush = 0.62f;
    a.smile = 0.42f;
    a.tongue = beat(rt, 0.30f, 0.65f, 3.35f, 3.68f);
    a.leafWag = 0.14f * stepWob;
  } else if (rt < 4.55f) {
    float rel = beat(rt, CLIMB, CLIMB + 0.25f, CLIMB + 0.50f, 4.55f);
    a.gy = lerpf(13.0f, 4.0f, smooth((rt - CLIMB) / 0.72f));
    a.bounceY = 4.5f * rel;
    a.stretch = 1.0f - 0.09f * rel;
    a.smile = 0.68f;
    a.blush = 0.74f;
  } else if (t < TUCK) {
    float up = smooth((rt - 4.55f) / 0.75f);
    a.gy = lerpf(4.0f, -9.0f, up);
    a.roll = 0.08f * up;
    a.wScale = 1.0f + 0.11f * up;
    a.hScale = 1.0f + 0.12f * up;
    a.glintBoost = 1.0f + 0.42f * up;
    a.botL = a.botR = 0.22f * up;
    a.smile = lerpf(0.55f, 0.94f, up);
    a.blush = lerpf(0.68f, 0.95f, up);
    a.leafExtra = 0.30f * up;
  } else {
    cy = lerpf(86.0f, 108.0f, tuckU);
    sc = lerpf(0.88f, 1.0f, tuckU);
    a.gy = 10.0f * beat(t, TUCK, TUCK + 0.30f, TUCK + 0.75f, TOTAL - 0.10f);
    a.smile = lerpf(0.84f, 0.28f, tuckU);
    a.blush = lerpf(0.82f, 0.22f, tuckU);
  }
  face::act(a);
  return {cy, sc, M_NEUTRAL};
}

void drawTeaTrip(const Moment& m, const struct tm& tmNow, float t, uint32_t age, float env) {
  if (t < 5.35f) drawPawlessAway(m, tmNow, t, age, env);
  if (t < 5.10f) return;
  float cutU = 1.0f - smooth(env);
  if (cutU > 0.72f) return;
  const float CLIMB = 3.70f, TUCK = 14.50f, TOTAL = 15.80f;
  float rt = t - 5.12f;
  float climbU = smooth(rt / CLIMB);
  float nudgeU = beat(rt, 4.55f, 5.35f, TUCK - 5.12f - 0.10f, TUCK - 5.12f + 0.40f);
  float tuckU  = easeInCubic((t - TUCK) / (TOTAL - TUCK - 0.12f));
  float settleDip = beat(rt, CLIMB - 0.04f, CLIMB + 0.12f, CLIMB + 0.24f, CLIMB + 0.50f);
  float wobble = (1.0f - smooth((rt - 3.05f) / 0.65f)) * 0.088f * sinf(rt * 2.95f);
  float gone = 155.0f * cutU * cutU + 45.0f * cutU;  // drops SOLID below rim on cut-in!

  float cupY = lerpf(272.0f, 174.0f, climbU) + 4.0f * settleDip + 4.0f * nudgeU + 98.0f * tuckU + gone;
  float cupS = 1.00f + 0.14f * nudgeU;
  if (cupY < 268.0f) drawGiantTeacup(116.0f, cupY, cupS, wobble, t * 2.6f, 1.0f);
}

// ---- Weather News Moments (ZERO eye overlap on hot / first-sun / snowing, wrap scarf in cold!) ----
ScenePose poseNews(const Moment& m, float t, float dur) {
  float body = beat(t, 0.08f, 0.46f, dur - 0.85f, dur - 0.15f);
  float wordRaise = beat(t, 0.95f, 1.35f, dur - 0.85f, dur - 0.25f);
  face::Act a;
  a.amount = body;
  float cy = 108.0f - 22.0f * wordRaise;
  float sc = 1.0f - 0.16f * wordRaise;

  switch (m.scene) {
    case NEWS_RAIN: {
      float plop = beat(t, 0.52f, 0.64f, 0.72f, 1.04f);
      a.gx = 5.0f * sinf(t * 2.4f);
      a.gy = -17.0f;
      a.roll = -0.10f + 0.06f * sinf(t * 2.4f);
      a.wScale = 1.10f; a.hScale = 1.10f;
      a.glintBoost = 1.28f;
      a.smile = 0.68f;
      a.blush = 0.58f;
      a.bounceY = -6.5f * plop;
      a.stretch = 1.0f + 0.09f * plop;
      a.leafExtra = 0.42f - 0.35f * beat(t, 0.46f, 0.54f, 0.58f, 0.72f);
      a.leafWag = 0.28f * sinf(t * 22.0f) * plop + 0.12f * sinf(t * 6.0f);
      break;
    }
    case NEWS_SNOW: {
      a.coolTint = 0.28f;
      float chase = beat(t, 0.10f, 0.38f, 2.55f, 2.80f);
      float catchPop = beat(t, 2.58f, 2.80f, 4.15f, 4.75f);
      float flakeX = 6.0f * sinf(t * 2.8f) * (1.0f - smooth((t - 2.10f) / 0.45f));
      if (chase > 0.05f) {
        a.allowBlink = false;
        a.gx = flakeX * 0.9f * chase;
        a.gy = lerpf(-15.0f, -2.0f, clampf(t / 2.4f, 0, 1)) * chase;
        a.roll = a.gx * 0.008f;
        a.wScale = 1.10f; a.hScale = 1.08f;
        a.tongue = beat(t, 0.72f, 1.02f, 2.52f, 2.72f);
        a.smile = 0.72f;
        a.blush = 0.68f;
        a.bounceY = -8.0f * beat(t, 2.18f, 2.40f, 2.52f, 2.72f);
      }
      if (catchPop > 0.05f) {
        a.allowBlink = false;
        a.shape = (catchPop > 0.22f) ? 1 : -1;
        a.smile = 0.98f;
        a.blush = 0.92f;
        a.bounceY = -10.0f * beat(t, 2.60f, 2.80f, 3.00f, 3.30f);
        a.stretch = 1.0f + 0.12f * beat(t, 2.60f, 2.80f, 3.00f, 3.30f);
        a.leafExtra = 0.45f * catchPop;
        a.leafWag = 0.20f * sinf(t * 10.0f) * catchPop;
      }
      break;
    }
    case NEWS_HOT: {
      a.warmGlow = 0.78f;
      a.stretch = 0.80f;
      a.bounceY = 6.0f + 2.5f * sinf(t * 3.8f);
      a.wScale = 1.08f;
      a.hScale = 0.74f;
      a.botL = a.botR = 0.24f;
      a.roll = 0.08f;
      a.gy = 5.0f;
      a.smile = 0.48f;
      a.tongue = 0.92f;
      a.blush = 0.88f;
      a.leafExtra = -0.46f;
      cy = 108.0f - 28.0f * wordRaise;
      sc = 1.0f - 0.18f * wordRaise;
      break;
    }
    case NEWS_COLD: {
      float snuggle = beat(t, 0.56f, 0.80f, 1.15f, 1.48f);
      a.coolTint = 0.50f;
      a.shiver = 1.0f - 0.55f * snuggle;
      a.stretch = 0.90f - 0.06f * snuggle;
      a.bounceY = -2.0f + 6.5f * snuggle;
      a.wScale = 1.05f;
      a.blush = 0.84f + 0.12f * snuggle;
      a.leafExtra = -0.20f + 0.25f * snuggle;
      if (snuggle > 0.55f) a.shape = 1;
      cy = 108.0f - 39.0f * wordRaise;
      sc = 1.0f - 0.23f * wordRaise;
      break;
    }
    case NEWS_WIND: {
      float gust = beat(t, 0.12f, 0.40f, dur - 0.95f, dur - 0.40f);
      float rebound = beat(t, dur - 0.55f, dur - 0.35f, dur - 0.22f, dur - 0.04f);
      a.leafWind = gust;
      a.leafExtra = 0.36f * rebound;
      a.roll = -0.22f * gust + 0.06f * rebound;
      a.offsetX = 11.0f * gust;
      a.gx = -12.0f * gust;
      a.shape = (gust > 0.45f && t < dur - 1.45f) ? 4 : -1;
      a.smile = 0.78f;
      a.blush = 0.78f;
      a.stretch = 1.0f - 0.06f * gust + 0.08f * rebound;
      break;
    }
    case NEWS_SUN: {
      float grey = (1.0f - smooth((t - 0.35f) / 0.40f)) * beat(t, 0.0f, 0.10f, 0.50f, 0.85f);
      float sunBeam = beat(t, 0.42f, 0.85f, dur - 0.85f, dur - 0.15f);
      float squint  = beat(t, 0.45f, 0.65f, 1.00f, 1.32f);
      float bask    = beat(t, 1.12f, 1.55f, dur - 0.95f, dur - 0.30f);
      // Draw the warm sunbeams BEHIND his leaf & eyes via backdrop — leaves immediately on work cut-in!
      updateCrownCut(NEWS_SUN, (uint32_t)(t * 1000.0f));
      crownProp.ray = sunBeam;
      if (sunBeam > 0.03f && crownProp.cutU < 0.96f) face::backdrop(crownPropBehind);

      a.greyFade = 0.72f * grey;
      a.warmGlow = 0.88f * sunBeam;
      if (squint > 0.35f && bask < 0.35f) {
        a.shape = 4;
        a.roll = -0.06f;
        a.smile = 0.68f;
        a.blush = 0.65f;
      } else if (bask > 0.05f) {
        a.shape = (bask > 0.30f) ? 1 : -1;
        a.gx = -12.0f * bask;
        a.gy = -10.0f * bask;
        a.roll = -0.12f * bask;
        a.smile = 0.98f;
        a.blush = 0.92f;
        a.leafExtra = 0.46f * bask;
        a.leafWag = 0.12f * sinf(t * 5.0f) * bask;
      }
      break;
    }
    default: break;
  }
  face::act(a);
  return {cy, sc, M_NEUTRAL};
}

void drawNewsWords(const Moment& m, float t, float dur, float cx, float cy, float env, float shakeX = 0) {
  float cutU = 1.0f - smooth(env);
  if (cutU > 0.72f) return;
  const char* row[2] = {m.top[0] ? m.top : m.bottom, m.top[0] ? m.bottom : ""};
  bool two = row[1][0] != 0;
  float gone = 155.0f * cutU * cutU + 45.0f * cutU;  // drops SOLID below rim on cut-in!
  for (int i = 0; i < 2; i++) {
    if (!row[i][0]) continue;
    float t0 = 0.98f + i * 0.14f;
    if (t < t0) continue;
    float u = keys((const Key[]){{t0, 0}, {t0 + .26f, 1.12f}, {t0 + .40f, .97f}, {t0 + .50f, 1.0f}}, t);
    // Bottom line drops away FIRST so the upper line NEVER slides through it!
    float leaveDelay = (two && i == 0) ? 0.13f : 0.0f;
    float leave = easeInCubic((t - (dur - 0.98f) - leaveDelay) / 0.34f);
    if (leave >= 1.0f) continue;
    float baseY = two ? (i ? cy + 19.0f : cy - 19.0f) : cy;
    float y = lerpf(262.0f, baseY, u) + 106.0f * leave * leave + gone;
    if (y < 262.0f) drawIcingLine(row[i], cx + shakeX, y, 1.0f, 192.0f, false);
  }
}

void drawNews(const Moment& m, float fx, float fy, float roll, float t, float dur, float env) {
  float cutU = 1.0f - smooth(env);
  float fxA  = beat(t, 0.12f, 0.42f, dur - 0.72f, dur - 0.22f) * (1.0f - cutU);
  float wordY = (m.top[0] && m.bottom[0]) ? 174.0f : 178.0f;

  switch (m.scene) {
    case NEWS_RAIN: {
      if (t > 0.18f && t < 0.56f && cutU < 0.2f) {
        float u = (t - 0.18f) / 0.34f;
        raindrop(134.0f, lerpf(-6.0f, 32.0f, u * u), 1.02f, 255);
      }
      float sp = bump(t, 0.50f, 0.88f) * (1.0f - cutU);
      if (sp > .05f) {
        float u = (t - 0.50f) / 0.38f;
        circle(134.0f - 16.0f * u, 30.0f - 14.0f * u + 22.0f * u * u, 3.0f * sp, hex(0x389BFF), al(sp));
        circle(134.0f + 18.0f * u, 30.0f - 12.0f * u + 20.0f * u * u, 2.6f * sp, hex(0xA6DCFF), al(sp));
      }
      for (int i = 0; i < 3; i++) {
        float cyc = fmodf(t * 0.85f + i * 0.34f, 1.0f);
        float vis = clampf(fminf(cyc, 1.0f - cyc) * 7.5f, 0.0f, 1.0f) * fxA;
        if (vis < 0.08f) continue;
        raindrop(i == 0 ? 32.0f : i == 1 ? 208.0f : 44.0f, 44.0f + cyc * 54.0f,
                 0.94f * (0.45f + 0.55f * vis), vis >= 0.85f ? 255 : al(0.55f + 0.45f * vis));
      }
      drawNewsWords(m, t, dur, 120.0f, wordY, env);
      break;
    }
    case NEWS_SNOW: {
      // Hero snowflake zig-zags strictly down the clean bridge BETWEEN his eyes (x = 120 +- 6, r = 9.0 -> NEVER touches eyes!).
      if (t > 0.12f && t < 2.75f && cutU < 0.25f) {
        float u = clampf((t - 0.12f) / 2.48f, 0, 1);
        float sx = 120.0f + 6.0f * sinf(t * 2.8f) * (1.0f - smooth((u - 0.75f) / 0.25f));
        float sy = lerpf(28.0f, 114.0f, u);
        float sa = smooth(u / 0.12f) * (1.0f - smooth((t - 2.55f) / 0.18f)) * (1.0f - cutU);
        drawSnowflake(sx, sy, 10.2f, t * 1.4f, sa);
      }
      float sp = beat(t, 2.55f, 2.72f, 3.05f, 3.45f) * (1.0f - cutU);
      if (sp > 0.04f) {
        // Sparkles cleanly on his tongue & outer cheeks (NEVER across eyes!).
        sparkle(120, 116, 12.0f * sp, hex(0xFFFFFF), t * 4.0f, al(sp));
        sparkle(48,  104, 7.5f * sp, SKYBLUE, -t * 3.5f, al(sp));
        sparkle(192, 106, 7.5f * sp, GOLD,     t * 3.5f, al(sp));
      }
      for (int i = 0; i < 2; i++) {
        float cyc = fmodf(t * 0.42f + i * 0.52f, 1.0f);
        float da = sinf(cyc * 3.14159f) * fxA;
        float fx0 = (i ? 198.0f : 40.0f) + 4.0f * sinf(cyc * 6.283f), fy0 = 46.0f + cyc * 96.0f;
        circle(fx0, fy0, 5.2f, hex(0x6BA4D4), al(da * 0.72f));
        circle(fx0, fy0, 4.1f, hex(0xFFFFFF), al(da));
      }
      drawNewsWords(m, t, dur, 120.0f, wordY, env);
      break;
    }
    case NEWS_HOT: {
      // Sweat drop sits cleanly outside on his right temple (x = 192..197 -> 18+ px clear of his right eye!).
      float beadU = fmodf(t * 0.48f, 1.0f);
      float ba = sinf(beadU * 3.14159f) * fxA;
      drop(192.0f + 5.0f * beadU, 66.0f + 34.0f * beadU * beadU, 0.78f, al(ba));
      for (int i = 0; i < 2; i++) {
        float cyc = fmodf(t * 0.60f + i * 0.5f, 1.0f);
        float ha = sinf(cyc * 3.14159f) * fxA * 0.65f;
        curve(i ? 202.0f : 38.0f, 148.0f - cyc * 44.0f, 14.0f, 4.0f, 2.8f, GOLD, 1.57f, al(ha));
      }
      drawNewsWords(m, t, dur, 120.0f, 180.0f, env);
      break;
    }
    case NEWS_COLD: {
      // Chunky knitted scarf hugs snugly under his chin; on normal exit drops cleanly AFTER BRRR clears!
      float enter = clampf((t - 0.24f) / 0.50f, 0.0f, 1.0f);
      float leave = fmaxf(clampf((t - (dur - 0.44f)) / 0.34f, 0.0f, 1.0f), clampf(cutU / 0.72f, 0.0f, 1.0f));
      if (enter > 0.02f && leave < 0.99f) {
        drawWrapScarf(fx, fy + 2.0f, roll, (uint32_t)(t * 1000), enter, leave, true, false);
      }
      static const float FX[3] = {38, 202, 54}, FY[3] = {72, 76, 150};
      for (int i = 0; i < 3; i++) {
        float tw = 0.5f + 0.5f * sinf(t * 4.5f + i * 2.1f);
        sparkle(FX[i], FY[i], (5.5f + 2.5f * tw) * fxA, SKYBLUE, t * 2.0f + i, al(fxA * tw));
      }
      float capShiv = 2.2f * sinf(t * 48.0f) * beat(t, 1.02f, 1.22f, 1.62f, 2.02f);
      drawNewsWords(m, t, dur, 92.0f, 186.0f, env, capShiv);
      break;
    }
    case NEWS_WIND: {
      float gust = beat(t, 0.14f, 0.40f, dur - 0.90f, dur - 0.38f) * (1.0f - cutU);
      if (gust > 0.04f) {
        static const float WY[3] = {54.0f, 134.0f, 148.0f};
        for (int i = 0; i < 3; i++) {
          float cyc = fmodf(t * 1.35f + i * 0.37f, 1.0f);
          float wx = lerpf(-20.0f, 255.0f, cyc);
          float wa = sinf(cyc * 3.14159f) * gust * 0.85f;
          line(wx - 26.0f, WY[i], wx + 18.0f, WY[i] - 3.0f, 3.2f, CREAM, al(wa));
          if (i != 1) arc(wx + 20.0f, WY[i] - 9.0f, 4.5f, 7.5f, 30, 220, CREAM, al(wa));
        }
        float lu = fmodf(t * 0.72f + 0.15f, 1.0f);
        float lx = lerpf(8.0f, 236.0f, lu);
        float ly = 54.0f + 16.0f * sinf(lu * 6.283f);
        float la = sinf(lu * 3.14159f) * gust;
        ellipse(lx, ly, 9.5f, 4.6f, LEAF_D, lu * 12.0f, al(la));
        ellipse(lx, ly - 0.8f, 7.2f, 2.8f, LEAF_L, lu * 12.0f, al(la));
      }
      drawNewsWords(m, t, dur, 120.0f, wordY, env);
      break;
    }
    case NEWS_SUN: {
      // Sunbeams are drawn BEHIND his leaf & eyes via backdrop; outer sparkles sit strictly clear of his eyes!
      float ray = beat(t, 0.42f, 0.85f, dur - 0.85f, dur - 0.18f) * (1.0f - cutU);
      if (ray > 0.04f) {
        float p1 = 0.75f + 0.25f * sinf(t * 4.2f);
        sparkle(42,  66, 10.0f * ray * p1, GOLD,  t * 2.4f, al(ray));
        sparkle(194, 58, 7.8f  * ray,      CREAM, -t * 3.0f, al(ray));
        sparkle(198, 96, 7.2f  * ray * p1, GOLD,  t * 2.8f, al(ray));
      }
      drawNewsWords(m, t, dur, 120.0f, wordY, env);
      break;
    }
    default: break;
  }
}

}  // namespace

void yellowMoon(float x, float y, float r, uint32_t now, uint8_t a) { moon(x, y, r, now, a); }

uint32_t sceneLength(const Moment& m) {
  if (m.scene == SCENE_NONE) return 0;
  if (isNewsScene(m)) return 5600;
  if (m.quick) return 5500;
  if (m.scene == TRIP_SNAIL) return 13800;
  if (m.scene == TRIP_TEA)   return 15800;
  return 12000;
}

ScenePose scenePose(const Moment& m, uint32_t age) {
  uint32_t len = sceneLength(m);
  if (m.scene == SCENE_NONE || age == 0 || age >= len) return {108.0f, 1.0f, M_NEUTRAL};
  float t = age / 1000.0f;
  if (isNewsScene(m)) return poseNews(m, t, len / 1000.0f);
  if (m.scene == TRIP_SNAIL) return poseSnailTrip(m, t);
  if (m.scene == TRIP_TEA)   return poseTeaTrip(m, t);
  float T = tripStoryT(m, t);
  if (m.scene == TRIP_UMBRELLA)  return poseUmbrellaTrip(m, T);
  if (m.scene == TRIP_HOURGLASS) return poseHourglassTrip(m, T);
  return poseOrdinaryTrip(m, T, age);
}

void scene(const Moment& m, const struct tm& t, const Weather&, float fx, float fy, float roll, uint32_t age, float env) {
  uint32_t len = sceneLength(m);
  if (env <= 0.02f || m.scene == SCENE_NONE || age == 0 || age >= len) return;
  float sec = age / 1000.0f;
  if (isNewsScene(m)) {
    drawNews(m, fx, fy, roll, sec, len / 1000.0f, env);
    return;
  }
  if (m.scene == TRIP_SNAIL) { drawSnailTrip(m, t, sec, age, fy, env); return; }
  if (m.scene == TRIP_TEA)   { drawTeaTrip(m, t, sec, age, env); return; }
  float T = tripStoryT(m, sec);
  if (m.scene == TRIP_UMBRELLA)  { drawUmbrellaTrip(m, t, T, age, env); return; }
  if (m.scene == TRIP_HOURGLASS) { drawHourglassTrip(m, t, T, age, env); return; }
  drawOrdinaryTrip(m, t, T, age, env);
}
}  // namespace extras
