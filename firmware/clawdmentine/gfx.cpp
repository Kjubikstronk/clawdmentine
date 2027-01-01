#include "gfx.h"
#include "fast_sin.h"
#undef sinf
#undef cosf
#include <math.h>
#include <stdlib.h>
#include <string.h>

// Drawing is most of the work per frame, so this file is built for speed.
#ifdef __riscv
#pragma GCC optimize("O2")
#endif

int32_t sinTable(uint32_t turn) {
  static int16_t tab[258];  // a quarter circle
  if (!tab[256]) for (int i = 0; i < 258; i++) tab[i] = (int16_t)lroundf(32767 * sinf(i * 0.00613592f));
  uint32_t a = turn & 32767;
  if (a > 16384) a = 32768 - a;
  int i = a >> 6;
  int32_t v = tab[i] + ((tab[i + 1] - tab[i]) * (int32_t)(a & 63) >> 6);
  return turn & 32768 ? -v : v;
}

namespace gfx {
alignas(4) uint16_t fb[W * H];

uint16_t mix(uint16_t a, uint16_t b, uint8_t t) {
  // Blend all three channels at once in a 32-bit word (5-bit precision).
  uint32_t k = (t + 4) >> 3;
  uint32_t x = (a | ((uint32_t)a << 16)) & 0x07E0F81F;
  uint32_t y = (b | ((uint32_t)b << 16)) & 0x07E0F81F;
  uint32_t r = ((x * (32 - k) + y * k) >> 5) & 0x07E0F81F;
  return (uint16_t)(r | (r >> 16));
}

void clear(uint16_t c) {
  uint32_t two = c * 0x10001u, *p = (uint32_t*)fb, *end = p + W * H / 2;
  for (; p < end; p += 8) p[0] = p[1] = p[2] = p[3] = p[4] = p[5] = p[6] = p[7] = two;
}

// A ball lit from the upper left. Colours come from a 64-step ramp with a 2x2
// dither. It works on four pixels at a time, because this runs for every frame
// and the ESP32-C3 has about 5 million cycles for each one.
constexpr int GLOW = 13;                    // steps of light bounced back from the desk
// Two dithered pixels for the even rows. The odd rows use the next step with its halves swapped, which
// gives exactly their own colours and needs half the memory.
typedef const uint32_t (*Shades)[65];
static inline uint32_t shadeOf(const uint32_t* steps, int k, bool odd) {
  uint32_t two = steps[k + odd];
  return odd ? two >> 16 | two << 16 : two;
}
// The colours of a ball, from its light side to its shadow.
static Shades shades(uint16_t hi, uint16_t mid, uint16_t shd, uint16_t bounce) {
  static uint32_t ramp[GLOW][65];
  static uint16_t was[4];
  static bool ready = false;
  if (!ready || was[0] != hi || was[1] != mid || was[2] != shd || was[3] != bounce) {
    for (int g = 0; g < GLOW; g++) {
      uint16_t c[64];
      for (int i = 0; i < 64; i++) {
        c[i] = i < 24 ? mix(hi, mid, (uint8_t)(i * 255 / 24)) : mix(mid, shd, (uint8_t)((i - 24) * 255 / 39));
        if (g) c[i] = mix(c[i], bounce, (uint8_t)(g * 8));
      }
      auto at = [&](int i) -> uint32_t { return c[i < 0 ? 0 : i > 63 ? 63 : i]; };
      for (int i = 0; i < 65; i++) ramp[g][i] = at(i - 2) | at(i + 1) << 16;
    }
    was[0] = hi; was[1] = mid; was[2] = shd; was[3] = bounce;
    ready = true;
  }
  return ramp;
}

// How far adjust() moves the picture. The ball goes on that far beyond the glass, or its dark
// outside would move into view: two dark spots on one side, with a gap between them.
static int moved = 0, movedRight = 0, movedDown = 0;

void clearSphere(uint16_t hi, uint16_t mid, uint16_t shd, uint16_t bounce,
                 int lx, int ly, int rad, uint16_t outside) {
  const Shades ramp = shades(hi, mid, shd, bounce);
  const int rad2 = rad * rad;
  const uint32_t out = (outside ? outside : shd) * 0x10001u;
  // The bounced light sits along the lower left edge.
  const int glowFrom = rad2 * 64 / 100;
  const int glowScale = (64 << 16) / (rad2 - glowFrom > 0 ? rad2 - glowFrom : 1);
  // Half the width of the ball, and of its part without glow, in pairs of pixels.
  static uint8_t ball[H], core[H];
  static int forRad = -1;
  const int drawn = rad >= 118 && !outside && moved ? rad + moved + 2 : rad;
  if (drawn != forRad) {
    auto halfWidth = [](int room) {
      int h = room > 0 ? (int)(sqrtf((float)room) * 0.5f + 0.5f) : 0;
      return (uint8_t)(h > W / 4 ? W / 4 : h);
    };
    for (int y = 0; y < H; y++) {
      ball[y] = halfWidth(drawn * drawn - (y - 120) * (y - 120));
      core[y] = halfWidth(glowFrom - (y - 120) * (y - 120));
    }
    forRad = drawn;
  }

  for (int y = 0; y < H; y++) {
    uint32_t* row = (uint32_t*)(fb + y * W);
    const int dy = y - 120, dl = y - ly;
    const int half = ball[y], from = W / 4 - half, to = W / 4 + half;
    for (int i = 0; i < from; i++) row[i] = out;
    for (int i = to; i < W / 2; i++) row[i] = out;
    int x = from * 2 - 118, xl = from * 2 + 2 - lx;  // middle of the first four pixels
    int r2 = x * x + dy * dy, l2 = xl * xl + dl * dl;
    int rStep = 8 * x + 16, lStep = 8 * xl + 16;
    const bool odd = y & 1;
    int i = from;
    auto plain = [&](int stop) {
      for (; i < stop; i += 2) {
        int k = (l2 >> 9) + (r2 >> 10);
        uint32_t two = shadeOf(ramp[0], k > 63 ? 63 : k, odd);
        row[i] = two;
        if (i + 1 < W / 2) row[i + 1] = two;
        r2 += rStep; rStep += 32;
        l2 += lStep; lStep += 32;
      }
    };
    const int rise = y < 184 ? (y - 136) * 256 / 48 : 256;  // no hard upper end
    auto glowing = [&](int stop) {
      for (; i < stop; i += 2) {
        int k = (l2 >> 9) + (r2 >> 10), g = (r2 - glowFrom) * glowScale >> 16;
        if (g > 48) g = 96 - g;
        g = g * rise >> 8;
        if (i > 67) g = g * (95 - i) * 2341 >> 16;  // fades out towards the right
        g = g > 0 ? (g + 2) >> 2 : 0;
        uint32_t two = shadeOf(ramp[g < GLOW ? g : GLOW - 1], k > 63 ? 63 : k, odd);
        row[i] = two;
        if (i + 1 < W / 2) row[i + 1] = two;
        r2 += rStep; rStep += 32;
        l2 += lStep; lStep += 32;
      }
    };
    if (y > 136 && rad >= 110) {
      int inner = core[y];
      glowing(W / 4 - inner);
      if (inner) plain(W / 4 + inner);
      glowing(to < 95 ? to : 95);
    }
    plain(to);
    if (i > to && to < W / 2) row[to] = out;  // the last four may reach over the edge
  }
}

// Non-zero winding polygon fill. Four sub-scanlines per row vertically and
// 1/64 pixel horizontally. The ESP32-C3 has no floating point hardware, so
// points become whole numbers (1/1024 pixel) straight away.
constexpr int MAX_PTS = 160;
constexpr int SUB = 4;

struct IPt { int32_t x, y; };  // 1/1024 pixel
static inline int32_t fix(float v) { return (int32_t)(v * 1024.0f); }

struct Edge { int32_t y0, y1, x, dx; int8_t dir; };

static inline void blend(uint16_t* d, int x0, int x1, uint16_t c, uint8_t alpha) {
  if (alpha >= 252) {
    if (x0 < x1 && (x0 & 1)) d[x0++] = c;
    uint32_t two = c * 0x10001u;
    for (; x0 + 1 < x1; x0 += 2) *(uint32_t*)(d + x0) = two;
    if (x0 < x1) d[x0] = c;
    return;
  }
  // The same sum as mix(), with everything that stays the same worked out once.
  const uint32_t M = 0x07E0F81F, k = (alpha + 4) >> 3, keep = 32 - k;
  const uint32_t add = ((c | ((uint32_t)c << 16)) & M) * k;
  for (uint16_t *q = d + x0, *end = d + x1; q < end; q++) {
    uint32_t v = ((((*q | ((uint32_t)*q << 16)) & M) * keep + add) >> 5) & M;
    *q = (uint16_t)(v | (v >> 16));
  }
}

static void fill(const IPt* p, int n, uint16_t c, uint8_t alpha) {
  if (n < 3 || n > MAX_PTS || !alpha) return;
  static Edge e[MAX_PTS];
  static uint8_t order[MAX_PTS];
  static Edge* live[MAX_PTS];  // the edges on this line
  static int16_t step[W + 3];  // change in coverage at each pixel, all zero between rows
  int ne = 0;
  int32_t bottom = 0;
  int32_t bx = p[n - 1].x, by = p[n - 1].y;
  for (int i = 0; i < n; i++) {
    int32_t ax = bx, ay = by;
    bx = p[i].x; by = p[i].y;
    int32_t x0 = ax, y0 = ay, x1 = bx, y1 = by;
    int8_t dir = 1;
    if (y0 > y1) { x0 = bx; y0 = by; x1 = ax; y1 = ay; dir = -1; }
    // Sub-scanline s samples at y = s * 256 + 128.
    int32_t s0 = (y0 + 127) >> 8, s1 = (y1 + 127) >> 8;
    if (s0 >= s1 || s1 <= 0 || s0 >= H * SUB) continue;
    int32_t dx = x1 - x0, dy = y1 - y0;
    // 16.16 pixels per sub-scanline. Edges this long are rare, so only they pay for 64 bits.
    int32_t slope = dx < 131072 && dx > -131072 ? dx * 16384 / dy : (int32_t)((int64_t)dx * 16384 / dy);
    if (s0 < 0) s0 = 0;
    if (s1 > H * SUB) s1 = H * SUB;
    int32_t x = x0 * 64 + (int32_t)((int64_t)slope * (s0 * 256 + 128 - y0) >> 8);
    int j = ne;  // keep the order sorted by first line
    while (j > 0 && e[order[j - 1]].y0 > s0) { order[j] = order[j - 1]; j--; }
    order[j] = ne;
    e[ne++] = {s0, s1, x, slope, dir};
    if (s1 > bottom) bottom = s1;
  }
  if (!ne) return;

  int next = 0, nl = 0;
  for (int row = e[order[0]].y0 / SUB; row <= (bottom - 1) / SUB; row++) {
    int lo = W, hi = -1;
    int inA = 0, inB = W, spans = 0;  // pixels that every sub-scanline covers fully
    for (int s = row * SUB; s < (row + 1) * SUB; s++) {
      while (next < ne && e[order[next]].y0 <= s) live[nl++] = &e[order[next++]];
      if (nl == 2) {  // almost every line of almost every shape: one span between two edges
        Edge &g = *live[0], &h = *live[1];
        if (s < g.y1 && s < h.y1 && g.dir != h.dir) {
          int32_t a = g.x >> 10, b = h.x >> 10;
          g.x += g.dx; h.x += h.dx;
          if (a > b) { int32_t t = a; a = b; b = t; }
          if (a < 0) a = 0;
          if (b > W * 64) b = W * 64;
          if (a >= b) continue;
          int pa = a >> 6, pb = b >> 6, fa = a & 63, fb64 = b & 63;
          step[pa] += 64 - fa; step[pa + 1] += fa;
          step[pb] += fb64 - 64; step[pb + 1] -= fb64;
          if (pa < lo) lo = pa;
          if (pb > hi) hi = pb;
          if (pa + 1 > inA) inA = pa + 1;
          if (pb < inB) inB = pb;
          spans++;
          continue;
        }
      }
      // Drop finished edges and keep the rest sorted from left to right. They rarely swap.
      int keep = 0;
      for (int i = 0; i < nl; i++) {
        Edge* g = live[i];
        if (s >= g->y1) continue;
        int32_t x = g->x;
        int j = keep++;
        while (j > 0 && live[j - 1]->x > x) { live[j] = live[j - 1]; j--; }
        live[j] = g;
      }
      nl = keep;
      int wind = 0;
      int32_t from = 0;
      for (int i = 0; i < nl; i++) {
        Edge* g = live[i];
        int32_t x = g->x;
        g->x = x + g->dx;
        if (!wind) from = x;
        wind += g->dir;
        if (wind) continue;  // touching spans are joined
        int32_t a = from >> 10, b = x >> 10;  // 1/64 pixel
        if (a < 0) a = 0;
        if (b > W * 64) b = W * 64;
        if (a >= b) continue;
        int pa = a >> 6, pb = b >> 6, fa = a & 63, fb64 = b & 63;
        step[pa] += 64 - fa; step[pa + 1] += fa;
        step[pb] += fb64 - 64; step[pb + 1] -= fb64;
        if (pa < lo) lo = pa;
        if (pb > hi) hi = pb;
        if (pa + 1 > inA) inA = pa + 1;
        if (pb < inB) inB = pb;
        spans++;
      }
    }
    if (hi < 0) continue;
    uint16_t* d = fb + row * W;
    // With one span per sub-scanline the middle is solid, so only the ends need care.
    if (spans != SUB || inB - inA < 4) inA = inB = hi + 1;
    int v = 0;
    auto soft = [&](int from, int to) {
      for (int x = from; x < to; x++) {
        v += step[x];
        step[x] = 0;
        if (!v || x >= W) continue;
        uint32_t w = v > 255 ? 255 : v;
        if (alpha != 255) w = w * alpha >> 8;
        d[x] = w >= 252 ? c : mix(d[x], c, w);
      }
    };
    soft(lo, inA + (inA <= hi));
    if (inA <= hi) {
      blend(d, inA + 1, inB, c, alpha);
      soft(inB, hi + 1);
    }
    step[hi + 1] = 0;
  }
}

void ball(float cx, float cy, float rx, float ry, uint16_t hi, uint16_t mid, uint16_t shd, uint16_t bounce) {
  if (rx < 1 || ry < 1) return;
  const Shades ramp = shades(hi, mid, shd, bounce);
  // Everything is worked out as if the ball had a radius of 122, like clearSphere().
  const float du = 122 / rx, dv = 122 / ry;
  const int n = rx > 80 ? 4 : 2;
  const int du2 = (int)(2 * n * n * du * du * 256), du16 = (int)(du * 65536);
  int y0 = (int)ceilf(cy - ry), y1 = (int)floorf(cy + ry);
  if (y0 < 0) y0 = 0;
  if (y1 > H - 1) y1 = H - 1;
  for (int y = y0; y <= y1; y++) {
    const float v = (y - cy) * dv, room = 1 - v * v * (1 / 14884.0f);
    if (room <= 0) continue;
    const float hw = rx * sqrtf(room), left = cx - hw, right = cx + hw;
    int from = (int)ceilf(left), to = (int)floorf(right);
    if (from > W - 1 || to < 0 || to < from) continue;
    uint16_t* row = fb + y * W;
    const bool odd = y & 1;
    // Whole numbers only from here to the end of the row.
    const bool low = v > 16;
    const int rise = v < 64 ? (int)(v - 16) : 48;
    auto shade = [&](int l2, int r2, int u) -> uint32_t {
      int k = (l2 >> 9) + (r2 >> 10), g = 0;
      if (k > 63) k = 63;
      if (low && r2 > 9526 && u < 70) {
        g = (r2 - 9526) * 783 >> 16;
        if (g > 48) g = 96 - g;
        g = g * rise / 48;
        if (u > 14) g = g * (70 - u) / 56;
        g = g > 0 ? (g + 2) >> 2 : 0;
        if (g > GLOW - 1) g = GLOW - 1;
      }
      return shadeOf(ramp[g], k < 0 ? 0 : k, odd);
    };
    // Single pixels, at the ends. Places on the ball are in 1/256 here.
    const int first = from, uFirst = (int)((from - cx) * du * 65536), v8 = (int)(v * 256);
    const int vv = v8 * v8 >> 8, vl = (v8 + 56 * 256) * (v8 + 56 * 256) >> 8;
    auto at = [&](int x) {
      const int u = (uFirst + (x - first) * du16) >> 8, ul = u + 38 * 256;
      return (uint16_t)shade(((ul * ul >> 8) + vl) >> 8, ((u * u >> 8) + vv) >> 8, u >> 8);
    };
    if (from > 0 && from - 1 < W) row[from - 1] = mix(row[from - 1], at(from), (uint8_t)((from - left) * 255));
    if (to < W - 1 && to + 1 >= 0) row[to + 1] = mix(row[to + 1], at(to), (uint8_t)((right - to) * 255));
    if (from < 0) from = 0;
    if (to > W - 1) to = W - 1;
    if (from & 1) row[from] = at(from), from++;
    // Two pixels at a time, or four on a big ball, in whole numbers.
    const float u0 = (from + (n - 1) * .5f - cx) * du;
    int r2 = (int)((u0 * u0 + v * v) * 256), l2 = (int)(((u0 + 38) * (u0 + 38) + (v + 56) * (v + 56)) * 256);
    int rs = (int)((2 * n * u0 + n * n * du) * du * 256), ls = (int)((2 * n * (u0 + 38) + n * n * du) * du * 256);
    int uq = (int)(u0 * 256), uStep = (int)(du * n * 256), x = from;
    for (; x + n - 1 <= to; x += n) {
      uint32_t two = shade(l2 >> 8, r2 >> 8, uq >> 8);
      row[x] = (uint16_t)two;
      row[x + 1] = two >> 16;
      if (n == 4) *(uint32_t*)(row + x + 2) = two;
      r2 += rs; rs += du2;
      l2 += ls; ls += du2;
      uq += uStep;
    }
    for (; x <= to; x++) row[x] = at(x);
  }
}

void poly(const Pt* p, int n, uint16_t c, uint8_t alpha) {
  if (n > MAX_PTS) return;
  IPt q[MAX_PTS];
  for (int i = 0; i < n; i++) q[i] = {fix(p[i].x), fix(p[i].y)};
  fill(q, n, c, alpha);
}

static int cornerPts(Pt* o, float cx, float cy, float r, float a0) {
  static const float C[5] = {1, 0.92388f, 0.70711f, 0.38268f, 0};
  float ca = a0 == 0 || a0 == 3 ? 1 : -1, sa = a0 < 2 ? 1 : -1;
  bool rev = a0 == 1 || a0 == 3;
  for (int i = 0; i < 5; i++) {
    int j = rev ? 4 - i : i;
    o[i] = {cx + ca * r * C[j], cy + sa * r * C[4 - j]};
  }
  return 5;
}

void roundRect(float cx, float cy, float w, float h, float r, uint16_t c,
               float rot, float clipTop, float clipSlope, uint8_t alpha) {
  if (w < 0.5f || h < 0.5f) return;
  float m = (w < h ? w : h) / 2;
  if (r > m) r = m;
  Pt a[20], b[44];
  int n = 0;
  float x = w / 2 - r, y = h / 2 - r;
  n += cornerPts(a + n, x, y, r, 0);
  n += cornerPts(a + n, -x, y, r, 1);
  n += cornerPts(a + n, -x, -y, r, 2);
  n += cornerPts(a + n, x, -y, r, 3);
  // Cut away everything above the eyelid line y = clipTop + clipSlope * x.
  int k = 0;
  for (int i = 0; i < n; i++) {
    Pt p = a[i], q = a[(i + 1) % n];
    if (clipTop < -900) { b[k++] = p; continue; }
    float dp = p.y - clipTop - clipSlope * p.x, dq = q.y - clipTop - clipSlope * q.x;
    if (dp >= 0) b[k++] = p;
    if ((dp >= 0) != (dq >= 0)) {
      float t = dp / (dp - dq);
      b[k++] = {p.x + (q.x - p.x) * t, p.y + (q.y - p.y) * t};
    }
  }
  float cs = rot ? fastCos(rot) : 1, sn = rot ? fastSin(rot) : 0;
  for (int i = 0; i < k; i++) {
    Pt p = b[i];
    b[i] = {cx + p.x * cs - p.y * sn, cy + p.x * sn + p.y * cs};
  }
  poly(b, k, c, alpha);
}

// Sine as a whole number, 4096 = 1. Angles are 256 to the degree.
constexpr int DEG = 256;
static int32_t isin(int32_t a) {
  static int16_t tab[92];
  if (!tab[90]) for (int i = 0; i < 92; i++) tab[i] = (int16_t)lroundf(4096 * sinf(i * 0.01745329f));
  a %= 360 * DEG;
  if (a < 0) a += 360 * DEG;
  bool neg = a >= 180 * DEG;
  if (neg) a -= 180 * DEG;
  if (a > 90 * DEG) a = 180 * DEG - a;
  int i = a >> 8;
  int32_t v = tab[i] + ((tab[i + 1] - tab[i]) * (a & 255) >> 8);
  return neg ? -v : v;
}
static inline int32_t icos(int32_t a) { return isin(a + 90 * DEG); }
static inline int32_t radians(float r) { return (int32_t)(r * (57.29578f * DEG)); }
static inline int32_t mul(int32_t v, int32_t q12) { return v * q12 >> 12; }

void ellipse(float cx, float cy, float rx, float ry, uint16_t c, float rot, uint8_t alpha) {
  if (rx <= 0.3f || ry <= 0.3f || !alpha) return;
  IPt p[48];
  int32_t x = fix(cx), y = fix(cy), ax = fix(rx), ay = fix(ry), big = ax > ay ? ax : ay;
  int n = big < 6 * 1024 ? 14 : big < 26 * 1024 ? 26 : 48;
  int32_t t = rot ? radians(rot) : 0, cs = icos(t), sn = isin(t);
  for (int i = 0; i < n; i++) {
    int32_t a = i * 360 * DEG / n, lx = mul(ax, isin(a)), ly = -mul(ay, icos(a));
    p[i] = {x + mul(lx, cs) - mul(ly, sn), y + mul(lx, sn) + mul(ly, cs)};
  }
  fill(p, n, c, alpha);
}

void circle(float cx, float cy, float r, uint16_t c, uint8_t alpha) { ellipse(cx, cy, r, r, c, 0, alpha); }

void line(float x0, float y0, float x1, float y1, float width, uint16_t c, uint8_t alpha) {
  if (width <= 0.2f || !alpha) return;
  float dx = x1 - x0, dy = y1 - y0, l = sqrtf(dx * dx + dy * dy);
  if (l <= 0.01f) return circle(x0, y0, width * 0.5f, c, alpha);
  // One capsule outline, so see-through lines have no darker ends.
  float k = width * 0.5f / l;
  int32_t ux = fix(dx * k), uy = fix(dy * k), ax = fix(x0), ay = fix(y0), bx = fix(x1), by = fix(y1);
  int n = width < 6 ? 4 : 8;  // steps around each end
  IPt p[18];
  for (int i = 0; i <= n; i++) {
    int32_t a = i * 180 * DEG / n, s = isin(a), q = icos(a);
    int32_t ox = mul(ux, s) + mul(uy, q), oy = mul(uy, s) - mul(ux, q);
    p[i] = {bx + ox, by + oy};
    p[n + 1 + i] = {ax - ox, ay - oy};
  }
  fill(p, 2 * n + 2, c, alpha);
}

void curve(float cx, float cy, float w, float arch, float thick, uint16_t c, float rot, uint8_t alpha) {
  if (w < 1 || thick < 0.5f || !alpha) return;
  // The middle line is y = arch * (0.5 - u * u) for u from -1 to 1, thinner towards the round ends.
  constexpr int N = 13;
  Pt top[N], bot[N], p[N * 2 + 6];
  float hw = w * 0.5f, cs = rot ? fastCos(rot) : 1, sn = rot ? fastSin(rot) : 0;
  for (int i = 0; i < N; i++) {
    float u = (i - 6) / 6.0f, lx = u * hw, ly = arch * (0.5f - u * u);
    float ty = -2 * arch * u, r = thick * 0.5f * (1 - 0.24f * u * u) / sqrtf(hw * hw + ty * ty);
    float nx = -ty * r, ny = hw * r, ox = nx * cs - ny * sn, oy = nx * sn + ny * cs;
    float mx = cx + lx * cs - ly * sn, my = cy + lx * sn + ly * cs;
    top[i] = {mx - ox, my - oy};
    bot[i] = {mx + ox, my + oy};
  }
  int k = 0;
  auto cap = [&](Pt a, Pt b) {  // round end from a to b
    float mx = (a.x + b.x) * 0.5f, my = (a.y + b.y) * 0.5f, rx = a.x - mx, ry = a.y - my;
    p[k++] = {mx + rx * 0.65f - ry * 0.75f, my + ry * 0.65f + rx * 0.75f};
    p[k++] = {mx - ry, my + rx};
    p[k++] = {mx - rx * 0.65f - ry * 0.75f, my - ry * 0.65f + rx * 0.75f};
  };
  for (int i = 0; i < N; i++) p[k++] = top[i];
  cap(top[N - 1], bot[N - 1]);
  for (int i = N - 1; i >= 0; i--) p[k++] = bot[i];
  cap(bot[0], top[0]);
  poly(p, k, c, alpha);
}

void sparkle(float cx, float cy, float r, uint16_t c, float rot, uint8_t alpha) {
  if (r < 0.8f || !alpha) return;
  IPt p[8];
  int32_t x = fix(cx), y = fix(cy), big = fix(r), small = big * 27 / 100, t = radians(rot);
  for (int i = 0; i < 8; i++) {
    int32_t a = t + i * 45 * DEG, q = i & 1 ? small : big;
    p[i] = {x + mul(q, isin(a)), y - mul(q, icos(a))};
  }
  fill(p, 8, c, alpha);
}

// Large rings on whole-pixel centres, such as the gauges at the edge. It works
// out each pixel's distance from the ring, which is much faster than polygons.
static void ring(int cx, int cy, float rIn, float rOut, int32_t a0, int32_t a1, uint16_t c, uint8_t alpha) {
  const bool full = a1 - a0 >= 360 * DEG, wide = a1 - a0 > 180 * DEG;
  a1 -= a0;
  a0 %= 360 * DEG;
  if (a0 < 0) a0 += 360 * DEG;
  a1 += a0;
  auto has = [&](int deg) { return full || (a0 <= deg * DEG && deg * DEG <= a1) || (deg + 360) * DEG <= a1; };
  const int32_t s0 = isin(a0), c0 = icos(a0), s1 = isin(a1), c1 = icos(a1);
  // Which rows and which halves does it touch?
  const int32_t in = fix(rIn), out = fix(rOut);
  int32_t hi = c0 > c1 ? c0 : c1, lo = c0 < c1 ? c0 : c1;
  int top = cy - (has(0) ? out : mul(hi > 0 ? out : in, hi)) / 1024 - 2;
  int end = cy + (has(180) ? out : -mul(lo < 0 ? out : in, lo)) / 1024 + 2;
  if (top < 0) top = 0;
  if (end > H) end = H;
  const bool right = full || s0 > 0 || s1 > 0 || has(90), left = full || s0 < 0 || s1 < 0 || has(270);

  // X and Y are twice the distance from the centre, so pixel middles are whole numbers.
  const int32_t in2 = (int32_t)(4 * rIn * rIn), out2 = (int32_t)(4 * rOut * rOut);
  const int32_t inK = (int32_t)(8192 / rIn), outK = (int32_t)(8192 / rOut);
  const int32_t from2 = (int32_t)((2 * rIn - 1) * (2 * rIn - 1)), to2 = (int32_t)((2 * rOut + 1) * (2 * rOut + 1));
  const uint32_t M = 0x07E0F81F, cc = (c | ((uint32_t)c << 16)) & M;
  int32_t XI = 1;  // first X outside the hole, always odd
  for (int y = top; y < end; y++) {
    const int32_t Y = 2 * (y - cy) + 1, YY = Y * Y;
    while (XI * XI + YY < from2) XI += 2;
    while (XI > 1 && (XI - 2) * (XI - 2) + YY >= from2) XI -= 2;
    uint16_t* row = fb + y * W;
    for (int side = left ? -1 : 1; side <= (right ? 1 : -1); side += 2) {
      // How far the pixel is past the start (p) and before the end (q), 256 = one pixel.
      int32_t p = 256, q = 256, pStep = 0, qStep = 0;
      if (!full) {
        p = s0 * Y + side * XI * c0 + 4096;
        q = -s1 * Y - side * XI * c1 + 4096;
        pStep = side * 2 * c0;
        qStep = side * -2 * c1;
      }
      int x = side > 0 ? cx + (XI >> 1) : cx - 1 - (XI >> 1);
      for (int32_t X = XI, d = XI * XI + YY; d < to2; d += 4 * X + 4, X += 2, x += side, p += pStep, q += qStep) {
        if ((unsigned)x >= (unsigned)W) break;
        int32_t v = 256;
        if (!full) {
          v = (wide ? (p > q ? p : q) : (p < q ? p : q)) >> 5;
          if (v <= 0) continue;
          if (v > 256) v = 256;
        }
        int32_t o = ((out2 - d) * outK >> 8) + 128, n = ((d - in2) * inK >> 8) + 128;
        if (n < o) o = n;
        if (o <= 0) continue;
        if (o < 256) v = v * o >> 8;
        uint32_t k = (v * alpha + 1024) >> 11;  // 0 to 32
        if (k > 31) { row[x] = c; continue; }
        uint32_t w = ((((row[x] | ((uint32_t)row[x] << 16)) & M) * (32 - k) + cc * k) >> 5) & M;
        row[x] = (uint16_t)(w | (w >> 16));
      }
    }
  }
}

float onGlass(float& x, float& y, float r) {
  if (!moved) return 0;
  x -= movedRight;
  y -= movedDown;
  const int most = abs(movedRight) > abs(movedDown) ? abs(movedRight) : abs(movedDown);
  return fmaxf(0, r - (118.5f - most));
}

void arc(float cx, float cy, float rIn, float rOut, float a0, float a1, uint16_t c, uint8_t alpha) {
  if (a1 <= a0 || !alpha) return;
  if (cx == 120 && cy == 120 && rOut > 110 && rOut - rIn < 10) {
    float in = onGlass(cx, cy, rOut);
    rIn -= in, rOut -= in;
  }
  if (rIn >= 60 && rOut <= 130 && cx == (int)cx && cy == (int)cy) {
    return ring((int)cx, (int)cy, rIn, rOut, (int32_t)(a0 * DEG), (int32_t)(a1 * DEG), c, alpha);
  }
  bool full = a1 - a0 >= 360;
  int32_t from = (int32_t)(a0 * DEG), to = full ? from + 360 * DEG : (int32_t)(a1 * DEG);
  int32_t x = fix(cx), y = fix(cy), in = fix(rIn), out = fix(rOut);
  IPt p[64];
  // Long arcs are drawn in pieces so that each polygon stays simple.
  while (from < to) {
    int32_t end = to - from > 90 * DEG ? from + 90 * DEG : to;
    int n = (end - from) / ((rOut < 50 ? 9 : 4) * DEG) + 2;  // small rings need fewer points
    // A little overlap hides the seam between solid pieces.
    int32_t stop = alpha == 255 && (end < to || full) ? end + DEG / 3 : end;
    for (int i = 0; i < n; i++) {
      int32_t a = from + (stop - from) * i / (n - 1), s = isin(a), k = icos(a);
      p[i] = {x + mul(out, s), y - mul(out, k)};
      p[2 * n - 1 - i] = {x + mul(in, s), y - mul(in, k)};
    }
    fill(p, 2 * n, c, alpha);
    from = end;
  }
}

static uint16_t nextCode(const char*& s) {
  uint8_t a = *s++;
  if (a < 0x80) return a;
  int more = a >= 0xF0 ? 3 : a >= 0xE0 ? 2 : a >= 0xC0 ? 1 : 0;
  uint32_t v = a & (0x3F >> more);
  while (more-- && (*s & 0xC0) == 0x80) v = v << 6 | (*s++ & 0x3F);
  return v > 0xFFFF ? '?' : v;
}

static const Glyph* find(const Font& f, uint16_t code) {
  int lo = 0, hi = f.count - 1;
  while (lo <= hi) {
    int m = (lo + hi) / 2;
    if (f.glyphs[m].code == code) return &f.glyphs[m];
    if (f.glyphs[m].code < code) lo = m + 1; else hi = m - 1;
  }
  return code == '?' ? nullptr : find(f, '?');
}

int textWidth(const Font& f, const char* s) {
  int w = 0;
  while (*s) if (const Glyph* g = find(f, nextCode(s))) w += g->adv;
  return w;
}

void text(const Font& f, float x, float y, const char* s, uint16_t c, Align al, uint8_t alpha) {
  if (!alpha) return;
  int px = (int)lroundf(x), base = (int)lroundf(y + f.cap / 2.0f);
  if (al != LEFT) px -= al == CENTER ? textWidth(f, s) / 2 : textWidth(f, s);
  while (*s) {
    const Glyph* g = find(f, nextCode(s));
    if (!g) continue;
    const uint8_t* b = f.bits + g->off;
    for (int j = 0; j < g->h; j++) {
      int yy = base + g->y + j;
      if (yy < 0 || yy >= H) continue;
      for (int i = 0; i < g->w; i++) {
        int k = j * g->w + i, xx = px + g->x + i;
        uint8_t v = k & 1 ? b[k >> 1] & 15 : b[k >> 1] >> 4;
        if (v && xx >= 0 && xx < W) {
          uint8_t a = alpha == 255 ? (uint8_t)(v * 17) : (uint8_t)((v * 17 * alpha) >> 8);
          fb[yy * W + xx] = a >= 252 ? c : mix(fb[yy * W + xx], c, a);
        }
      }
    }
    px += g->adv;
  }
}
// One row of the smaller ball. This runs for every pixel of him, and one comparison of two
// floats takes the ESP32-C3 longer than the rest of the pixel. So there are none in here, and
// everything that stays the same along the row is worked out before.
struct Strip {
  const uint16_t* line;  // his row in full size
  const int16_t* from;   // for a turned ball, see place()
  int l0, l1;            // first and last pixel, both only partly covered
  int32_t pos, step;     // where in line (or from) the first pixel comes from, in 1/65536
  int32_t hw;            // half the width of his row, in 1/16 pixel
  int near, far;         // the first and last column of him
  uint32_t in, out, keep, add;  // cover of the two ends, and the tint as in mix()
};
template <bool TURNED, bool HALVES>
static void strip(const Strip& s, uint16_t* row) {
  constexpr int32_t END = 128 * 65536;
  const uint32_t M = 0x07E0F81F, keep = s.keep, add = s.add;
  const uint16_t* const line = s.line;
  const int near = s.near, far = s.far, x0 = s.l0 < 0 ? 0 : s.l0, x1 = s.l1 >= W ? W - 1 : s.l1;
  uint32_t pos = (uint32_t)s.pos + (uint32_t)s.step * (uint32_t)(x0 - s.l0);
  const uint32_t step = (uint32_t)s.step;
  const uint16_t first = row[x0], last = row[x1];
  for (int x = x0; x <= x1; x++, pos += step) {
    int sx, part;  // the column, and how far he is into the next one, in quarters
    if (TURNED) {
      int32_t p = (int32_t)pos;
      p = p < 0 ? 0 : p > END ? END : p;
      const int16_t* f = s.from + (p >> 16);
      int32_t q = f[0] + ((f[1] - f[0]) * ((p & 65535) >> 6) >> 10);
      int32_t at = 480 - 2 + (q * s.hw >> 14);
      sx = at >> 2; part = at & 3;
    } else sx = (int32_t)pos >> 16, part = pos >> 14 & 3;
    if (sx < near) sx = near;
    if (sx > far) sx = far;
    uint32_t c = line[sx];
    if (HALVES || part) {
      uint32_t d = line[sx + 1];
      c = !HALVES && part == 3 ? d : (c & d) + (((c ^ d) & 0xF7DE) >> 1);
    }
    if (add | (keep ^ 32)) {
      c = (((c | c << 16) & M) * keep + add) >> 5 & M;
      c |= c >> 16;
    }
    row[x] = (uint16_t)c;
  }
  if (s.l0 >= 0) row[s.l0] = mix(first, row[s.l0], s.in);
  if (s.l1 < W && s.l1 != s.l0) row[s.l1] = mix(last, row[s.l1], s.out);
}

// Works inside the one frame buffer: every row comes from a row further away from the point that
// stays where it is, so going outwards from there never reads a row that is already painted over.
void place(float x, float y, float kx, float ky, float yaw, bool half, void (*behind)(int, uint16_t*),
           uint16_t tint, uint8_t shade) {
  constexpr float R = 118;
  constexpr int N = 128;
  static int16_t from[N + 2];   // where a column of the turned ball comes from, -4096 to 4096
  alignas(4) static uint16_t line[W + 2];  // the row he is taken from, two rows mixed
  if (ky > .985f) ky = .985f;
  if (ky < .01f) ky = .01f;
  if (kx < .01f) kx = .01f;
  bool turned = fabsf(yaw) > .01f;
  float s = sinf(yaw), c = cosf(yaw), lo = -1, hi = 1;
  if (turned && half) (s >= 0 ? lo : hi) = s >= 0 ? -c : c;
  static float last = 9;  // he often looks the same way for a while
  if (turned && yaw != last) {
    last = yaw;
    for (int i = 0; i <= N + 1; i++) {
      float p = i * (2.0f / N) - 1;
      if (p > 1) p = 1;
      float d = sqrtf(1 - p * p), q = p * c - d * s;
      if (p * s + d * c < 0) q = s > 0 ? -.98f : .98f;  // the back of the ball
      from[i] = (int16_t)(q * 4096);
    }
  }
  const bool halves = kx < .85f;
  void (*const paint)(const Strip&, uint16_t*) = turned ? halves ? strip<true, true> : strip<true, false>
                                                        : halves ? strip<false, true> : strip<false, false>;
  const uint32_t part = (shade + 4) >> 3, keep = 32 - part, add = ((tint | (uint32_t)tint << 16) & 0x07E0F81F) * part;
  float still = (y - 120 * ky) / (1 - ky), inv = 1 / ky;
  int start = still < 0 ? 0 : still > H ? H : (int)still;
  for (int i = 0; i < H; i++) {
    int yd = i < H - start ? start + i : H - 1 - i;
    uint16_t* row = fb + yd * W;
    float v = (yd + .5f - y) * inv;
    if (v <= -R || v >= R) { behind(yd, row); continue; }
    // Two rows are mixed when he falls between them, or the edges of his eyes get steps.
    float sf = 119.5f + v;
    int sy = (int)floorf(sf), sy2 = sy + 1;
    if (ky > .85f) {  // much smaller than that, always mix: it also evens out the fine pattern of his skin
      if (sf - sy < .3f) sy2 = sy;
      else if (sf - sy > .7f) sy = sy2;
    }
    if (yd >= start ? sy < yd : sy2 > yd) sy = sy2 = yd >= start ? (sy2 > yd ? sy2 : yd) : (sy < yd ? sy : yd);
    if (sy < 0) sy = 0;
    if (sy2 < 0) sy2 = 0;
    if (sy >= H) sy = H - 1;
    if (sy2 >= H) sy2 = H - 1;
    const uint32_t *a = (const uint32_t*)(fb + sy * W), *b = (const uint32_t*)(fb + sy2 * W);
    uint32_t* l = (uint32_t*)line;
    if (a == b) memcpy(line, a, W * sizeof(uint16_t));
    else for (int k = 0; k < W / 2; k++) l[k] = (a[k] & b[k]) + (((a[k] ^ b[k]) & 0xF7DEF7DE) >> 1);
    behind(yd, row);
    float h = sqrtf(R * R - v * v), w = h * kx, x0 = x + w * lo, x1 = x + w * hi;
    int l0 = (int)floorf(x0), l1 = (int)floorf(x1);
    if (l1 < 0 || l0 >= W) continue;
    uint8_t in = (uint8_t)(255 * (l0 + 1 - x0)), out = (uint8_t)(255 * (x1 - l1));
    int32_t pos = 0, step = 0;
    if (turned) {  // position along the row, -1 to 1, as an index into from[]
      step = (int32_t)(N / 2 / w * 65536);
      pos = (int32_t)(((l0 + .5f - x) / w + 1) * (N / 2) * 65536);
    } else {
      step = (int32_t)(65536 / kx);
      pos = (int32_t)((119.5f + (l0 + .5f - x) / kx) * 65536);
    }
    Strip cut = {line, from, l0, l1, pos, step, (int32_t)(h * 16), (int)(119 - h) + 1, (int)(120 + h) - 1, in, out, keep, add};
    paint(cut, row);
  }
}

// This runs on every picture at night, so all three colours are multiplied at once: spread
// out like this, each has five free bits above it. Four neighbours get slightly different
// factors and roundings, which hides the steps between dark colours.
void dim(int k) {
  if (k >= 256) return;
  static const uint8_t PART[4] = {1, 5, 7, 3}, ROUND[4] = {4, 20, 28, 12};
  const uint32_t MASK = 0x07E0F81F;
  for (int y = 0; y < H; y++) {
    int e = (y & 1) * 2;
    uint32_t k1 = (k + PART[e]) >> 3, k2 = (k + PART[e + 1]) >> 3;
    uint32_t d1 = ROUND[e] * 0x00200801u, d2 = ROUND[e + 1] * 0x00200801u;
    for (uint16_t *p = fb + y * W, *end = p + W; p < end; p += 2) {
      uint32_t a = p[0], b = p[1];
      a = ((((a | a << 16) & MASK) * k1 + d1) >> 5) & MASK;
      b = ((((b | b << 16) & MASK) * k2 + d2) >> 5) & MASK;
      p[0] = a | a >> 16;
      p[1] = b | b >> 16;
    }
  }
}
typedef uint32_t __attribute__((may_alias)) Pair;  // two pixels
// Mixes p with QUARTERS of q. Rounds up, and for a quarter down again, so the picture
// doesn't get darker.
template <int QUARTERS> static inline uint32_t mixPair(uint32_t p, uint32_t q) {
  const uint32_t EVEN = 0xF7DEF7DE;  // without the lowest bit of each colour
  if (QUARTERS == 0) return p;
  uint32_t mid = (p | q) - (((p ^ q) & EVEN) >> 1);
  if (QUARTERS == 1) return (p & mid) + (((p ^ mid) & EVEN) >> 1);
  if (QUARTERS == 3) return (q & mid) + (((q ^ mid) & EVEN) >> 1);
  return mid;
}
// Mixes each pixel with some of the one to its left.
template <int QUARTERS, bool ODD>
__attribute__((optimize("O2"))) static void slideRow(const Pair* in, Pair* out, Pair* end) {
  uint32_t last = ODD ? *in++ : in[-1];
  while (out < end) {
    uint32_t now = *in++, between = now << 16 | last >> 16;
    *out++ = mixPair<QUARTERS>(ODD ? between : now, ODD ? last : between);
    last = now;
  }
}
// The same for two columns: each pixel with some of the next one on the way, up or down.
template <int QUARTERS>
__attribute__((optimize("O2"))) static void slideColumns(const Pair* in, Pair* out, int count, int step) {
  uint32_t last = *in;
  for (; count > 0; count--, out += step) {
    in += step;
    uint32_t now = QUARTERS || count > 1 ? *in : 0;
    *out = mixPair<QUARTERS>(last, now);
    last = now;
  }
}

// Turns and moves the finished picture, for a display that sits a little crooked in its
// case. Two steps that need no second picture: slide the rows, then the columns. Up to 10
// degrees that is as good as a real turn (1.5% off). Rows slide by quarters of a pixel, and
// columns too, so edges stay soft. All of it takes two pixels at a time.
__attribute__((optimize("O2"))) void adjust(int halfDegrees, int right, int down) {
  moved = abs(movedRight = right) + abs(movedDown = down);
  if (!halfDegrees && !right && !down) return;
  const int EDGE = 36;               // the first and last pixel of a row go on this far
  alignas(4) static uint16_t line[W + 2 * EDGE];
  const float a = halfDegrees * (3.14159265f / 360);
  const int32_t rowStep = -(int32_t)(sinf(a) * 32768), colStep = (int32_t)(tanf(a) * 65536);
  // Only what can end up on the round glass, in half pixels from the middle.
  const int reach = 242 + (int)(120 * fabsf(tanf(a))) + 2 * (abs(right) + abs(down));
  int half = 0;
  for (int y = 0; y < H; y++) {
    int dy = 2 * y - (H - 1);
    while (half < W && half * half + dy * dy < reach * reach) half += 4;
    while (half > 0 && (half - 4) * (half - 4) + dy * dy >= reach * reach) half -= 4;
    int x0 = half >= W ? 0 : (W - half) / 2 & ~1, x1 = W - x0;
    int32_t d = dy * rowStep + right * 65536 + 8192;
    int n = d >> 16, quarters = d >> 14 & 3;
    memcpy(line + EDGE, fb + y * W, W * 2);
    for (int i = abs(n) + 4; i > 0; i--) line[EDGE - i] = line[EDGE], line[EDGE + W - 1 + i] = line[EDGE + W - 1];
    // Pixel x comes from x - n and, some quarters of it, from the one before that.
    const int odd = n & 1;
    const Pair* in = (const Pair*)(line + EDGE + x0 - n - odd);
    Pair *out = (Pair*)(fb + y * W + x0), *end = (Pair*)(fb + y * W + x1);
    switch (quarters * 2 + odd) {
      case 0: slideRow<0, false>(in, out, end); break;
      case 1: slideRow<0, true>(in, out, end); break;
      case 2: slideRow<1, false>(in, out, end); break;
      case 3: slideRow<1, true>(in, out, end); break;
      case 4: slideRow<2, false>(in, out, end); break;
      case 5: slideRow<2, true>(in, out, end); break;
      case 6: slideRow<3, false>(in, out, end); break;
      case 7: slideRow<3, true>(in, out, end); break;
    }
  }
  if (!halfDegrees && !down) return;  // every column stays where it is
  // The memory has no preferred direction, so columns are as quick as rows.
  half = 0;
  for (int x = 0; x < W; x += 2) {
    int dx = 2 * x - (W - 2);
    while (half < H && half * half + dx * dx < 244 * 244) half += 2;
    while (half > 0 && (half - 2) * (half - 2) + dx * dx >= 244 * 244) half -= 2;
    int y0 = half >= H ? 0 : (H - half) / 2, y1 = H - y0;
    int32_t d = (2 * (x - right) - (W - 2)) * (colStep / 2) + down * 65536 + 8192;
    int n = d >> 16, quarters = d >> 14 & 3;
    // Row y comes from y - n and some of y - n - 1. Rows from outside repeat the edge.
    Pair* column = (Pair*)(fb + x);
    const int ROW = W / 2;
    const Pair first = column[0], final = column[(H - 1) * ROW];
    int a0 = y0 < n + 1 ? n + 1 : y0, a1 = y1 > H + n ? H + n : y1;
    if (n >= 0) {  // down: from the bottom up, or it would read what it has written
      const Pair* in = column + (a1 - 1 - n) * ROW;
      Pair* out = column + (a1 - 1) * ROW;
      switch (quarters) {
        case 0: slideColumns<0>(in, out, a1 - a0, -ROW); break;
        case 1: slideColumns<1>(in, out, a1 - a0, -ROW); break;
        case 2: slideColumns<2>(in, out, a1 - a0, -ROW); break;
        case 3: slideColumns<3>(in, out, a1 - a0, -ROW); break;
      }
    } else {
      const Pair* in = column + (a0 - n - 1) * ROW;
      Pair* out = column + a0 * ROW;
      switch (quarters) {
        case 0: slideColumns<0>(in + ROW, out, a1 - a0, ROW); break;
        case 1: slideColumns<3>(in, out, a1 - a0, ROW); break;
        case 2: slideColumns<2>(in, out, a1 - a0, ROW); break;
        case 3: slideColumns<1>(in, out, a1 - a0, ROW); break;
      }
    }
    for (int y = y0; y < a0; y++) column[y * ROW] = first;
    for (int y = a1; y < y1; y++) column[y * ROW] = final;
  }
}
}  // namespace gfx
