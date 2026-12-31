#include "startup.h"
#include <math.h>
#include <string.h>
#include "face.h"
#include "gfx.h"
#include "fast_sin.h"
using namespace gfx;

namespace {
const uint16_t INK = hex(0x1E1310), CREAM = hex(0xFFF6EC), GOLD = hex(0xFFE066);
const uint16_t RIM = hex(0x5A1C0E), UNDER = hex(0xFFC98F);
const uint16_t STEEL_D = hex(0x17191F), STEEL_M = hex(0x5C6470), STEEL_L = hex(0xA9B4C2);

float phase(uint32_t now, uint32_t period) { return (now % period) * 6.28319f / period; }
float clampf(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }
float smooth(float x) { x = clampf(x, 0, 1); return x * x * (3 - 2 * x); }
float beat(float t, float a, float b, float c, float d) {
  return t <= a || t >= d ? 0 : t < b ? smooth((t - a) / (b - a)) : t <= c ? 1 : 1 - smooth((t - c) / (d - c));
}
float springy(float u) {
  if (u <= 0) return 0;
  if (u >= 1) return 1;
  float d = 1 - u;
  return 1 - d * d * d * cosf(u * 8.2f);
}
uint8_t al(float a) { return (uint8_t)(255 * clampf(a, 0, 1)); }

// A rough mark without smooth edges, w pixels wide. Fine for scratches in the dark, and
// much faster than line().
void mark(float x0, float y0, float x1, float y1, uint16_t c, int w = 2) {
  int32_t x = (int32_t)(x0 * 1024), y = (int32_t)(y0 * 1024), dx = (int32_t)(x1 * 1024) - x, dy = (int32_t)(y1 * 1024) - y;
  int32_t ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
  bool flat = ax > ay;  // a flat mark gets its width downwards, a steep one sideways
  int n = ((flat ? ax : ay) >> 10) + 1, next = flat ? W : 1;
  dx /= n; dy /= n;
  x -= flat ? 0 : (w - 1) * 512; y -= flat ? (w - 1) * 512 : 0;
  for (int i = 0; i <= n; i++, x += dx, y += dy) {
    int px = x >> 10, py = y >> 10;
    if (px < 0 || px > W - w || py < 0 || py > H - w) continue;
    uint16_t* p = fb + py * W + px;
    for (int k = 0; k < w; k++, p += next) *p = c;
  }
}

// ---- The bars ----
void steel(Pt a, Pt b, float w) {
  float dx = b.x - a.x, dy = b.y - a.y, k = 1 / fmaxf(1, sqrtf(dx * dx + dy * dy));
  float nx = -dy * k, ny = dx * k;  // light comes from the left
  if (nx > 0) nx = -nx, ny = -ny;
  line(a.x, a.y, b.x, b.y, w + 5, STEEL_D);
  line(a.x, a.y, b.x, b.y, w, STEEL_M);
  line(a.x + nx * w * .22f, a.y + ny * w * .22f, b.x + nx * w * .22f, b.y + ny * w * .22f, w * .28f, STEEL_L);
}
const float BAR_X[4] = {26, 103, 137, 214};
const float GRIP_Y = 139, RAIL_Y = 164;

float barX(int i, float y, float bow) {
  if (i == 0 || i == 3) return BAR_X[i];
  float d = (y - GRIP_Y) / 46;
  return BAR_X[i] + (i == 1 ? -bow : bow) / (1 + d * d * d * d);
}
// Straight into the picture, column by column, because lines this long are slow.
const uint16_t STEEL[14] = {STEEL_D, STEEL_D, hex(0x454C57), STEEL_M, STEEL_L, hex(0xC4CDD8), STEEL_L,
                            STEEL_M, STEEL_M, STEEL_M, hex(0x4E5560), hex(0x3C424C), STEEL_D, STEEL_D};
void cage(float bow, float shake, float shine = 1) {
  uint16_t tone[14];
  for (int k = 0; k < 14; k++) tone[k] = mix(hex(0x050506), STEEL[k], al(shine));
  int rail = (int)(RAIL_Y + shake * .5f) - 7, bottom = rail + 18;
  for (int i = 0; i < 4; i++) {
    bool bent = bow > .3f && (i == 1 || i == 2);
    int32_t x = (int32_t)((barX(i, 0, bow) + shake - 6.5f) * 1024), dx = 0;
    uint16_t* row = fb;
    for (int y = 0; y < bottom; y++, row += W, x += dx) {
      if (bent && y % 8 == 0) dx = ((int32_t)((barX(i, y + 8, bow) + shake - 6.5f) * 1024) - x) / 8;
      int px = x >> 10;
      if (px < 0 || px > W - 14) continue;
      for (int k = 0; k < 14; k++) row[px + k] = tone[k];
    }
  }
  for (int k = 0; k < 14; k++) {
    uint16_t *p = fb + (rail + k) * W, c = tone[k];
    for (int x = 0; x < W; x += 4) p[x] = p[x + 1] = p[x + 2] = p[x + 3] = c;
  }
}
// The bars fly off. t is in seconds since they broke.
void debris(float t) {
  if (t > .95f) return;
  static const float VX[4] = {-190, -150, 165, 200}, VY[4] = {-60, -330, -300, -40}, SPIN[4] = {-2.2f, -6.5f, 5.8f, 2.5f};
  for (int i = 0; i < 4; i++) {
    float x = BAR_X[i] + VX[i] * t, y = 86 + VY[i] * t + 720 * t * t, r = SPIN[i] * t;
    float half = i == 0 || i == 3 ? 90 : 62, dx = half * sinf(r), dy = half * cosf(r);
    if (y - half < 260) steel({x - dx, y - dy}, {x + dx, y + dy}, 9);
  }
  float y = RAIL_Y + 60 * t + 620 * t * t, r = .5f * t;
  if (y < 260) steel({120 - 124 * cosf(r), y - 124 * sinf(r)}, {120 + 124 * cosf(r), y + 124 * sinf(r)}, 9);
}

// ---- The words ----
// "FREE!" in fat hand-drawn letters, far bigger than any font on board.
struct Stroke { int8_t x0, y0, x1, y1; };
void bigLetter(char c, float x, float y, float s, float rot) {
  static const Stroke F[] = {{-8, -15, -8, 15}, {-8, -15, 9, -15}, {-8, -1, 6, -1}};
  static const Stroke R[] = {{-8, -15, -8, 15}, {-8, -15, 3, -15}, {3, -15, 9, -8}, {9, -8, 3, 0}, {3, 0, -8, 0}, {0, 0, 9, 15}};
  static const Stroke E[] = {{-8, -15, -8, 15}, {-8, -15, 9, -15}, {-8, 0, 6, 0}, {-8, 15, 9, 15}};
  static const Stroke X[] = {{0, -15, 0, 4}, {0, 15, 0, 15}};
  const Stroke* k = c == 'F' ? F : c == 'R' ? R : c == 'E' ? E : X;
  int n = c == 'F' ? 3 : c == 'R' ? 6 : c == 'E' ? 4 : 2;
  float cs = cosf(rot) * s, sn = sinf(rot) * s;
  static const float WIDE[3] = {15.5f, 9.4f, 8.6f}, DOWN[3] = {2, 1.4f, -.4f};
  const uint16_t COL[3] = {RIM, hex(0xFFB53C), CREAM};
  // The rims of E, F and R close up between the strokes, so a few blocks draw them faster.
  auto block = [&](float x0, float y0, float x1, float y1) {
    float mx = (x0 + x1) * .5f, my = (y0 + y1) * .5f, w = WIDE[0];
    roundRect(x + mx * cs - my * sn, y + mx * sn + my * cs + DOWN[0], (x1 - x0 + w) * s, (y1 - y0 + w) * s, w * .5f * s, RIM, rot);
  };
  if (c == 'E') block(-8, -15, 9, 15);
  else if (c != '!') block(-8, -15, 9, c == 'F' ? -1 : 0);
  for (int p = 0; p < 3; p++)
    for (int i = 0; i < n; i++) {
      bool flat = k[i].y0 == k[i].y1;
      if (p == 0 && c != '!' && (c == 'E' || (i && !(c == 'R' && i == 5)))) continue;  // inside a block
      if (p == 1 && !flat) {  // only its lower end shows under the light one
        if (c == 'E' || (c == 'R' && i && i != 5)) continue;
        circle(x + k[i].x1 * cs - k[i].y1 * sn, y + k[i].x1 * sn + k[i].y1 * cs + DOWN[1], WIDE[1] * .5f * s, COL[1]);
        continue;
      }
      line(x + k[i].x0 * cs - k[i].y0 * sn, y + k[i].x0 * sn + k[i].y0 * cs + DOWN[p],
           x + k[i].x1 * cs - k[i].y1 * sn, y + k[i].x1 * sn + k[i].y1 * cs + DOWN[p], WIDE[p] * s, COL[p]);
    }
}
void freeWord(float t, float out) {
  static const char W5[] = "FREE!";
  static const float X[5] = {48, 84, 120, 155, 186}, Y[5] = {187, 194, 197, 194, 187}, R[5] = {.13f, .06f, 0, -.06f, .08f};
  for (int i = 0; i < 5; i++) {
    float u = clampf((t - i * .075f) / .55f, 0, 1);
    if (u <= 0) continue;
    float hop = 5 * fmaxf(0, sinf(t * 9 - i * .8f)) * clampf((t - .7f) * 3, 0, 1);
    bigLetter(W5[i], X[i], Y[i] - hop + 85 * out * out, 1.02f * springy(u), R[i] + .05f * sinf(t * 7 + i));
  }
}

float rayAmt = 0, rayTurn = 0;
void rays() {  // short beams around the edge, behind his leaf and face
  for (int i = 0; i < 12; i++) {
    float a = rayTurn + i * .5236f, cs = cosf(a), sn = sinf(a), r = i & 1 ? 99 : 91;
    Pt p[3] = {{120 + r * cs, 120 + r * sn}, {120 + 128 * cosf(a - .11f * rayAmt), 120 + 128 * sinf(a - .11f * rayAmt)},
               {120 + 128 * cosf(a + .11f * rayAmt), 120 + 128 * sinf(a + .11f * rayAmt)}};
    poly(p, 3, i & 1 ? hex(0xFFD85E) : hex(0xFFE9AC), rayAmt > .97f ? 255 : al(rayAmt));
  }
}

void burstRing(float t, float x, float y) {
  if (t < 0 || t > .5f) return;
  float u = t / .5f, r = 20 + 120 * (1 - (1 - u) * (1 - u));
  arc(x, y, r - 11 * (1 - u), r, 0, 360, CREAM, al((1 - u) * .95f));
}
void sparks(float t, uint32_t ms) {
  static const uint16_t C[4] = {hex(0xFFF6EC), hex(0xFFE066), hex(0xFF9AB0), hex(0x8FE0FF)};
  if (t < 0 || t > 1.5f) return;
  for (int i = 0; i < 12; i++) {
    float a = i * .5236f + .2f, v = 118 + 34 * (i % 3), k = 1 - (1 - t / 1.5f) * (1 - t / 1.5f);
    float x = 120 + v * k * cosf(a), y = 112 + v * k * sinf(a) * .85f + 46 * t * t;
    if (y > 160) continue;  // leaves the word alone
    sparkle(x, y, (i & 1 ? 9 : 7) * (1 - t / 1.5f) + 2, C[i & 3], phase(ms + i * 90, 1300), al((1.5f - t) * 2));
  }
}

// ---- The broken screen ----
// Dim grain, 8 times a second. It only gets lighter where the picture is dark.
void grain(uint32_t ms, int strong) {
  uint32_t r = (ms / 120 + 1) * 2654435761u | 1;
  int roll = (int)(ms / 120 % 28) * 13 - 45;  // a slow, slightly lighter band wanders down
  uint16_t add[32];
  int last = -1;
  for (int y = 0; y < H; y++) {
    int k = strong + (y > roll && y < roll + 40 ? 2 : 0);
    if (k != last) {
      last = k;
      for (int v = 0; v < 32; v++) { int l = v * k >> 5; add[v] = l << 11 | l << 6 | l; }
    }
    uint16_t *p = fb + y * W, *end = p + W;
    while (p < end) {
      r ^= r << 13; r ^= r >> 17; r ^= r << 5;
      uint32_t bits = r;
      for (int i = 0; i < 6 && p < end; i++, p += 2, bits >>= 5) {
        uint16_t c = p[0];
        if (c < 0x4000) p[0] = p[1] = c + add[bits & 31];
      }
    }
  }
}
// Slides a strip of the picture sideways, like a bad cable.
void tear(int y0, int y1, int dx) {
  if (!dx) return;
  for (int y = y0 < 0 ? 0 : y0; y < y1 && y < H; y++) {
    uint16_t* p = fb + y * W;
    if (dx > 0) memmove(p + dx, p, (W - dx) * 2), memset(p, 0, dx * 2);
    else memmove(p, p - dx, (W + dx) * 2), memset(p + W + dx, 0, -dx * 2);
  }
}
const uint16_t RED = hex(0xAE1418), RED_D = hex(0x6E0A0E);
// Something red runs down. (It's juice. He's a mandarin.)
void run(float x, float y, float len, uint16_t c, int w = 3) {
  if (len < 1) return;
  mark(x, y, x, y + len, c, w);
  if (len > 5) circle(x + .5f, y + len, w * .5f + 1, c);
}
// Words scratched into the dark stroke by stroke, never quite still. x is the first letter.
void scratched(const char* words, float x, float t, uint32_t ms, float a) {
  static const Stroke ONE[] = {{-4, -7, 1, -11}, {1, -11, 0, 11}};
  static const Stroke NIL[] = {{0, -11, -6, -4}, {-6, -4, -5, 7}, {-5, 7, 1, 11}, {1, 11, 6, 4}, {6, 4, 5, -7}, {5, -7, 0, -11}};
  static const Stroke Y[] = {{-6, -11, 0, 0}, {6, -11, -1, 11}};
  static const Stroke E[] = {{-5, -11, -5, 11}, {-5, -11, 6, -10}, {-5, 0, 4, -1}, {-5, 11, 6, 10}};
  static const Stroke A[] = {{0, -11, -6, 11}, {0, -11, 6, 11}, {-4, 4, 5, 3}};
  static const Stroke R[] = {{-5, -11, -5, 11}, {-5, -11, 5, -7}, {5, -7, -5, 1}, {-5, 1, 6, 11}};
  static const Stroke S[] = {{6, -9, -4, -10}, {-4, -10, -5, -2}, {-5, -2, 5, 2}, {5, 2, 4, 10}, {4, 10, -6, 9}};
  static const Stroke F[] = {{-5, -11, -5, 11}, {-5, -11, 6, -10}, {-5, 0, 4, -1}};
  static const Stroke I[] = {{0, -11, -1, 11}};
  static const Stroke N[] = {{-5, 11, -6, -11}, {-6, -11, 5, 11}, {5, 11, 6, -11}};
  static const Stroke L[] = {{-5, -11, -5, 11}, {-5, 11, 6, 10}};
  static const Stroke DOT[] = {{-1, 9, 0, 11}};
  static const struct { char c; uint8_t n; const Stroke* k; } SET[] = {{'1', 2, ONE}, {'0', 6, NIL}, {'Y', 2, Y}, {'E', 4, E}, {'A', 3, A},
    {'R', 4, R}, {'S', 5, S}, {'F', 3, F}, {'I', 1, I}, {'N', 3, N}, {'L', 2, L}, {'.', 1, DOT}};
  if (a < .03f) return;
  uint32_t r = ms / 190 * 2654435761u | 1;
  uint16_t ink = mix(hex(0x0C0A0C), hex(0xC9191D), al(a)), wet = mix(hex(0x0C0A0C), hex(0x8E1013), al(a));
  int at = 0;
  for (const char* c = words; *c; x += *c == ' ' ? 13 : *c == '.' ? 10 : 17.8f, c++) {
    const Stroke* k = DOT;
    int n = 0;
    for (auto& l : SET) if (l.c == *c) k = l.k, n = l.n;
    int nth = c - words;
    if (nth % 3 != 2 && *c != ' ' && *c != '.')  // still wet
      run(x + (nth & 1 ? 3 : -5), 202, fminf((t - at * .042f - .15f) * (9 + nth * 7 % 5 * 2), 11 + nth * 5 % 9), wet);
    for (int i = 0; i < n; i++, at++) {
      float u = clampf((t - at * .042f) / .06f, 0, 1);
      if (u <= 0) return;
      r = r * 1103515245u + 12345;
      float jx = (int)(r >> 28) * .12f - .9f, jy = (int)(r >> 24 & 15) * .12f - .9f, y = 193 + (at % 3) - 1;
      float x0 = x + k[i].x0 + jx, y0 = y + k[i].y0 + jy;
      float x1 = x + k[i].x0 + (k[i].x1 - k[i].x0) * u * 1.08f - jy, y1 = y + k[i].y0 + (k[i].y1 - k[i].y0) * u * 1.08f + jx;
      mark(x0, y0, x1, y1, ink, 4);
    }
  }
}
const uint16_t BONE = hex(0xD2CFAE), BONE_D = hex(0x8F8E70), HOLLOW = hex(0x24261F);
// A dark ball with a thin lit edge.
void shadowBall(float cx, float cy, float r, uint16_t edge, uint16_t in) {
  for (int y = (int)fmaxf(0, cy - r); y < H && y <= cy + r; y++) {
    float d = y + .5f - cy, h = r * r - d * d;
    if (h <= 0) continue;
    h = sqrtf(h);
    int a = (int)(cx - h), b = (int)(cx + h), e = 2 + (int)((r - h) * .06f);
    if (d < 2 - r) e = W;
    int from = a < 0 ? 0 : a, to = b >= W ? W - 1 : b;
    uint16_t* p = fb + y * W;
    for (int x = from; x <= to && x < a + e; x++) p[x] = edge;
    int x = a + e < from ? from : a + e;
    for (; x + 3 <= to; x += 4) p[x] = p[x + 1] = p[x + 2] = p[x + 3] = in;
    for (; x <= to; x++) p[x] = in;
  }
}
// An eye deep in its socket, lit from below. drip: something runs out of it, 0 to 1.
void oddEye(float x, float y, float r, float open, float px, float py, float pr, uint16_t rim, float drip = 0) {
  if (r < 2) return;
  shadowBall(x, y - r * .12f, r * 1.35f, rim, 0);
  if (open < .04f) return;
  if (drip > .02f) {
    static const float DX[3] = {-.45f, .1f, .5f}, DL[3] = {.8f, 1.5f, .55f};
    for (int i = 0; i < 3; i++) {
      float x0 = x + DX[i] * r, y0 = y + r * open * .7f, y1 = y0 + r * (.25f + DL[i] * drip);
      run(x0, y0, y1 - y0, i == 1 ? RED : RED_D, r > 26 ? 4 : 3);
    }
  }
  ellipse(x, y, r, r * open, hex(0x55543F));  // the brow throws a shadow on it
  ellipse(x, y + r * .13f * open, r * .95f, r * .86f * open, BONE_D);
  ellipse(x, y + r * .22f * open, r * .86f, r * .74f * open, BONE);
  if (open > .5f && r > 9)
    for (int i = 0; i < 7; i += r > 26 ? 1 : 2) {
      float a = i * .9f + .5f, b = a + (i & 1 ? .22f : -.2f), c = b - (i & 1 ? .3f : -.26f);
      float r1 = r * .70f, r2 = r * (i % 3 ? .52f : .42f);
      mark(x + r * .92f * cosf(a), y + r * .88f * open * sinf(a), x + r1 * cosf(b), y + r1 * open * sinf(b), BONE_D);
      if (r > 26) mark(x + r1 * cosf(b), y + r1 * open * sinf(b), x + r2 * cosf(c), y + r2 * open * sinf(c), BONE_D, 1);
    }
  ellipse(x + px, y + py * open, pr, fminf(pr, r * open - .5f), INK);
}
// Far too wide, with long teeth that don't match. gape: the jaw drops, further than a jaw can.
void maw(float x, float y, float grin, float gape, float s, float rot) {
  if (grin < .05f) return;
  float half = (14 + 50 * grin) * s, sag = (4 + 22 * grin) * s, drop = (7 * grin + 44 * gape) * s, cs = cosf(rot), sn = sinf(rot);
  half *= 1 - .22f * gape;
  auto at = [&](float u, float down) -> Pt {  // u from -1 to 1 along the mouth, down from the upper lip to the lower
    float lx = u * half, ly = sag * (.5f - u * u) - 5 * grin * s + down;
    return {x + lx * cs - ly * sn, y + lx * sn + ly * cs};
  };
  Pt lip[18];
  for (int k = 0; k < 2; k++) {  // a pale lip, and the dark behind it
    float m = k ? 0 : 2.4f * s;
    for (int i = 0; i < 9; i++) {
      float u = (i - 4) / 4.f, w = 1 - u * u;
      lip[i] = at(u * (1 + m / half), -m);
      lip[17 - i] = at(u * (1 + m / half), (4 * grin * s + drop * (.35f + .65f * w)) + m);
    }
    poly(lip, 18, k ? 0 : HOLLOW);
  }
  static const float AT[10] = {-.9f, -.72f, -.55f, -.34f, -.14f, .05f, .24f, .46f, .63f, .85f};
  static const uint8_t LEN[9] = {7, 10, 8, 12, 9, 13, 8, 11, 7}, LOW[9] = {8, 6, 10, 7, 11, 6, 9, 8, 6};
  for (int i = 0; i < 9; i++) {
    float a = AT[i] + .015f, b = AT[i + 1] - .015f, m = (a + b) * .5f, w = 1 - m * m, deep = 4 * grin * s + drop * (.35f + .65f * w);
    float up = fminf(LEN[i] * grin * s * (1 + .5f * gape), deep * .56f), low = fminf(LOW[i] * grin * s * (1 + .4f * gape), deep * .40f);
    float thin = .28f * gape * (b - a);  // pointed once it's open
    Pt t[4] = {at(a, 0), at(b, 0), at(b - thin, up), at(a + thin * 1.4f, up * (i & 1 ? .9f : 1))};
    poly(t, 4, i % 4 == 2 ? BONE_D : BONE);
    Pt l[4] = {at(a, deep), at(b, deep), at(b - thin * 1.3f, deep - low), at(a + thin, deep - low)};
    poly(l, 4, i % 3 ? BONE_D : BONE);
  }
  // Red gums, streaks on the teeth, and it runs over the lip.
  if (s < .5f) return;
  static const uint8_t WET[9] = {5, 9, 0, 11, 6, 13, 0, 8, 6};
  for (int i = 0; i < 9; i++) {
    float a = AT[i], b = AT[i + 1], m = (a + b) * .5f, len = WET[i] * grin * s;
    Pt p = at(a, 0), q = at(b, 0), e = at(m, len);
    mark(p.x, p.y, q.x, q.y, RED, 3);
    if (len > 0) mark((p.x + q.x) * .5f, (p.y + q.y) * .5f, e.x, e.y, i & 1 ? RED : RED_D, i & 1 ? 3 : 2);
  }
  for (int i = 0; i < 4; i++) {
    float u = -.62f + i * .39f, w = 1 - u * u;
    Pt p = at(u, 4 * grin * s + drop * (.35f + .65f * w));
    run(p.x, p.y, (8 + i * 7 % 10) * s * clampf(grin * 2 - 1, 0, 1), i & 1 ? RED_D : RED);
  }
}
// Something is in there. It's far away, and with every glitch it's closer. 0 to 4 s.
void creep(float t, uint32_t ms) {
  clear(0);
  float gone = smooth((t - 3.8f) / .15f);
  int step = t < 1.0f ? 0 : t < 1.75f ? 1 : t < 2.4f ? 2 : 3;
  static const float NEAR[4] = {.10f, .30f, .58f, 1}, TILT[4] = {0, .22f, -.5f, .06f}, X[4] = {128, 96, 140, 120}, Y[4] = {104, 100, 104, 96};
  float s = NEAR[step] + (step == 3 ? .05f * smooth((t - 2.4f) / 1.3f) : 0), rot = TILT[step] + (step == 2 ? -.25f * smooth((t - 1.9f) / .4f) : 0);
  float x = X[step], y = Y[step], cs = cosf(rot) * s, sn = sinf(rot) * s;
  auto at = [&](float ax, float ay) -> Pt { return {x + ax * cs - ay * sn, y + ax * sn + ay * cs}; };
  float in = smooth((t - .25f) / .3f) * (1 - gone);
  Pt a = at(-42, -4), b = at(50, -28), m = at(2, 40);
  if (step == 0) {  // only two points of light, not even level
    uint16_t c = mix(0, BONE, al(in * .9f));
    circle(a.x - 6, a.y, 2.2f, c);
    circle(b.x + 6, b.y - 2, 1.5f, c);
  } else {
    shadowBall(x, y + 6 * s, 104 * s, hex(0x2E160B), hex(0x060302));
    uint16_t rim = hex(0x3A1B0E);
    float wake = step == 3 ? smooth((t - 2.62f) / .10f) * (1 - gone) : 0, shiver = 1.2f * sinf(phase(ms, 90));
    wake *= 1 - .9f * beat(t, 3.12f, 3.18f, 3.22f, 3.32f);
    oddEye(a.x, a.y, 31 * s, wake, shiver, 0, 3.2f, rim, smooth((t - 2.7f) / 1.0f));
    oddEye(b.x, b.y, 21 * s, step == 3 ? smooth((t - 2.72f) / .10f) * (1 - gone) : 0, -shiver, 0, 2.2f, rim, smooth((t - 2.9f) / .8f));
    if (step < 3 || t < 2.62f) {  // empty sockets, and far inside something shines
      circle(a.x + 2 * s, a.y, 1.6f + 1.2f * s, BONE);
      circle(b.x - 2 * s, b.y, 1.2f + .9f * s, BONE);
    }
    maw(m.x, m.y, step == 1 ? 0 : step == 2 ? .6f : .75f + .25f * smooth((t - 2.7f) / .7f), step == 3 ? .34f * smooth((t - 3.2f) / .5f) : 0, s, rot);
  }
  scratched("FINALLY...", 50, t - 2.1f, ms, .95f * (1 - smooth((t - 3.75f) / .2f)));
  grain(ms, 7);
  // Every jump hides in a slow glitch. No flashing: the picture stays dark all the time.
  float hit = beat(t, .85f, .97f, 1.03f, 1.2f) - beat(t, 1.6f, 1.72f, 1.78f, 1.95f) + 1.4f * beat(t, 2.25f, 2.37f, 2.43f, 2.65f) + 2 * gone;
  tear(56, 88, (int)(28 * hit));
  tear(88, 118, (int)(-40 * hit));
  tear(118, 150, (int)(22 * hit));
  tear(176, 192, (int)(-16 * hit));
}

// ---- The cell ----
// Thin, bony fingers creep around a bar, one after the other, high up so the grin stays free.
// side: -1 left hand, 1 right hand.
void fingers(float x, float y, int n, float t, float side, float shine) {
  uint16_t skin = mix(0, hex(0xA8562C), al(shine)), edge = mix(0, hex(0x180806), al(shine)), nail = mix(0, BONE_D, al(shine));
  for (int i = 0; i < n; i++) {
    float u = smooth((t - i * .19f) / .16f);
    if (u < .05f) continue;
    // Out from behind the bar, over it, and then a long last bone that hangs down.
    float y0 = y + i * 11, dip = 1.5f * sinf(t * 2 + i), ax = x + side * 9, bx = ax - side * 17 * u, by = y0 - 3 + i * 2 + dip;
    float tx = bx - side * (5 - i) * u, ty = by + (15 - i * 2) * u;
    line(ax, y0, bx, by, 7, edge);
    line(bx, by, tx, ty, 6, edge);
    line(ax, y0, bx, by, 4, skin);
    line(bx, by, tx, ty, 3, skin);
    circle(ax, y0, 3, skin);  // knuckles
    circle(bx, by, 2.8f, skin);
    line(tx, ty, tx + side * 1.5f * u, ty + 5 * u, 2, nail);
  }
}
// It's still there, and every time the light comes back it is closer. 0 to 4.5 s.
const float CELL = 4.5f;
void cell(float t, uint32_t ms) {
  // The lamp dies slowly and comes back. It never gets bright in here.
  float lamp = 1 - .92f * beat(t, 1.05f, 1.3f, 1.4f, 1.65f) - .92f * beat(t, 2.25f, 2.5f, 2.6f, 2.85f);
  lamp *= 1 - .95f * smooth((t - 4.1f) / .3f);  // then it goes out for good
  lamp *= smooth(t / .3f) * (.93f + .07f * sinf(t * 3.7f));
  int step = t < 1.35f ? 0 : t < 2.55f ? 1 : 2;
  if (step == 1) lamp *= .72f;
  static const float NEAR[3] = {.50f, 0, 1.10f};
  float s = NEAR[step] + .012f * sinf(t * 2.1f);
  // The head tilts, and keeps tilting, further than it should.
  float tilt = step == 0 ? .12f + .55f * smooth((t - .5f) / .6f) : -.16f * (1 - smooth((t - 3.1f) / .4f));
  float pull = smooth((t - 3.35f) / 1.1f), shake = pull * 1.6f * sinf(phase(ms, 110));

  clear(mix(0, hex(0x17161B), al(lamp)));
  uint16_t wall = mix(0, hex(0x302E37), al(lamp)), chalk = mix(0, hex(0x6E6C72), al(lamp));
  for (int i = 0; i < 4; i++)
    for (int x = 0; x < W * 2; x++) fb[(27 + i * 34) * W + x] = wall;
  // Days, counted on the wall.
  static const uint8_t TALLY[4][2] = {{44, 58}, {44, 92}, {196, 58}, {196, 92}};
  for (auto& m : TALLY) {
    for (int k = 0; k < 4; k++) mark(m[0] - 11 + k * 7, m[1] - 9 + k % 2 * 2, m[0] - 12 + k * 7, m[1] + 9, chalk);
    mark(m[0] - 16, m[1] + 6, m[0] + 15, m[1] - 6, chalk);
  }
  if (step < 2) {  // somebody leaned on the wall, and slid down
    static const int8_t TIP[5][4] = {{-8, -5, -12, -16}, {-3, -8, -5, -23}, {3, -8, 3, -24}, {8, -5, 11, -18}, {9, 3, 18, -4}};
    uint16_t red = mix(0, hex(0x8A1014), al(lamp)), old = mix(0, hex(0x470A0D), al(lamp));
    for (int i = 0; i < 6; i++) mark(55 + i * 4, 118, 53 + i * 4 + i % 2, 134 + i * 11 % 17, old, 3);
    for (auto& f : TIP) mark(66 + f[0], 116 + f[1], 66 + f[2], 116 + f[3], red, 5);
    ellipse(67, 116, 11, 10, red);
  }
  // Him: only a shape in the dark, with a thin edge of light. When the lamp comes back the first
  // time, he isn't there anymore. The second time he's right at the bars.
  if (step != 1) {
  float cx = (step ? 120 : 140) + shake, cy = 112 + 14 * (1 - s), cs = cosf(tilt) * s, sn = sinf(tilt) * s;
  auto at = [&](float x, float y) -> Pt { return {cx + x * cs - y * sn, cy + x * sn + y * cs}; };
  shadowBall(cx, cy, 98 * s, mix(0, hex(0x7A3413), al(lamp * .8f)), mix(0, hex(0x140805), al(lamp)));
  Pt stem = at(0, -92), l1 = at(-22, -103), l2 = at(24, -106);
  line(stem.x, stem.y, l1.x, l1.y, 12 * s, mix(0, hex(0x1B3A16), al(lamp)));
  line(stem.x, stem.y, l2.x, l2.y, 14 * s, mix(0, hex(0x24491C), al(lamp)));

  // His skin has cracked in all that time.
  static const Stroke CRACK[] = {{-20, -88, -8, -68}, {-8, -68, -16, -52}, {-8, -68, 6, -58}, {84, 6, 66, 14}, {66, 14, 70, 30},
                                 {66, 14, 52, 10}, {-82, 34, -62, 30}, {-62, 30, -54, 44}};
  uint16_t crack = mix(0, hex(0x9A4A1C), al(lamp * .75f));
  for (auto& k : CRACK) {
    Pt p = at(k.x0, k.y0), q = at(k.x1, k.y1);
    mark(p.x, p.y, q.x, q.y, crack);
  }

  // Slow blinks, one eye after the other, never both.
  float openL = 1 - beat(t, .45f, .62f, .68f, .9f) - beat(t, 2.95f, 3.1f, 3.16f, 3.35f), openR = 1 - beat(t, .75f, .9f, .98f, 1.2f);
  float glow = .3f + .7f * clampf(lamp * 1.6f, 0, 1);  // even with the lamp out they don't quite go away
  Pt a = at(-42, -22), b = at(49, -28), m = at(3, 20);
  uint16_t rim = mix(0, hex(0x4A2110), al(lamp * .8f));
  float shiver = step == 2 ? 1.3f * sinf(phase(ms, 90)) : 0, gape = smooth((t - 3.3f) / .9f);
  if (step == 0) openL = openR = 0;  // back there he only has sockets
  oddEye(a.x, a.y, 33 * s, openL * glow, shiver, 0, 3.4f * s, rim, .4f + .5f * smooth(t / CELL));
  oddEye(b.x, b.y, 21 * s, openR * glow, -shiver, 0, 2.4f * s, rim, .3f + .5f * smooth(t / CELL));
  if (step == 0) {
    circle(a.x, a.y, 2.2f, mix(0, BONE, al(glow)));
    circle(b.x, b.y, 1.6f, mix(0, BONE, al(glow)));
  }
  maw(m.x, m.y, step == 0 ? .5f * smooth((t - .6f) / .5f) : .95f, gape, s, tilt);
  }

  float bow = 21 * pull, shine = .16f + .44f * lamp;
  cage(bow, shake, shine);
  if (t > 1.7f) fingers(barX(1, 48, bow) + shake, 36, 3, t - 1.75f, -1, shine);
  if (t > 2.6f) fingers(barX(2, 76, bow) + shake, 70, 2, t - 2.75f, 1, shine);
  scratched("1000 YEARS", 41, t - .35f, ms, .95f * fmaxf(lamp, .25f) * (1 - smooth((t - 3.6f) / .3f)));
  grain(ms, 4);
  float left = 1 - smooth(t / .3f);
  if (left > .03f) tear(66, 98, (int)(60 * left)), tear(120, 146, (int)(-50 * left));
}

// ---- The whole story, 11.8 s ----
//  0.0 a broken screen, and two points of light far away. With every glitch it's closer
//  2.6 the eyes open, and it grins. "FINALLY..."
//  4.0 a dark cell. The lamp dies: he's gone. It dies again: he's right at the bars. "1000 YEARS"
//  7.3 it bends the bars apart, and its jaw drops    8.5 they fly off, and it's only him: "FREE!"
// 10.2 he notices you. "Oh. Hi!" And the red stuff? "Just juice!"
// After the cell, t is 2 s less, so the bars break at 6.5.
const float BREAK = 6.5f;
void story(float t, uint32_t now) {
  if (t < 4) return creep(t, now);
  if (t < 4 + CELL) return cell(t - 4, now);
  t -= 2;
  face::Act a;
  a.amount = 1;
  a.allowBlink = false;
  float joy = beat(t, BREAK, BREAK + .1f, 8.05f, 8.3f), shy = beat(t, 8.15f, 8.4f, 9.45f, 9.8f);

  a.blush = .2f;
  if (joy > 0) {
    float j = t - BREAK, hop = fabsf(sinf(j * 5.4f)) * clampf(1.9f - j, 0, 1);
    a.shape = j < .16f ? -1 : 1;
    a.jaw = 12 * beat(j, .08f, .25f, 1.5f, 1.8f);
    a.smile = .95f;
    a.bounceY = -13 * hop * joy;
    a.stretch = 1 + .11f * (hop - .4f) * joy;
    a.roll = .08f * sinf(j * 5.4f) * joy;
    a.leafExtra = .5f * joy;
    a.leafWag = .25f * sinf(j * 11) * joy;
    a.blush = .8f;
    a.warmGlow = .75f * joy;
  }
  if (shy > 0) {  // the show is over, and somebody was watching
    a.shape = -1;
    a.gx = shy * 14 * beat(t, 8.3f, 8.42f, 8.6f, 8.7f);
    a.gy = -2 * shy;
    a.blush = .4f + .5f * shy;
    a.smile = .62f;
    a.roll = .05f * shy * beat(t, 8.75f, 8.9f, 9.4f, 9.7f);
    a.hScale = a.wScale = 1 + .06f * shy;
  }
  if (t > 9.45f) a.amount = 1 - smooth((t - 9.45f) / .35f);
  face::act(a);

  rayAmt = beat(t, BREAK + .05f, BREAK + .3f, 7.8f, 8.1f);
  rayTurn = t * .35f;
  if (rayAmt > .02f) face::backdrop(rays);
  float up = 14 * beat(t, BREAK, BREAK + .15f, 8.0f, 8.4f);  // room for the big word
  face::setMood(M_NEUTRAL, now);
  face::draw(now, 108 - up, 1);

  dim((int)(256 * (.15f + .85f * smooth((t - BREAK) / .28f))));
  float b = t - BREAK, fx, fy, roll;
  face::anchor(fx, fy, roll);
  burstRing(b, 120, 140);
  burstRing(b - .12f, 120, 140);
  sparks(b - .05f, now);
  debris(b);
  if (t < 8.2f) freeWord(b - .12f, smooth((t - 7.85f) / .3f));
  float hi = beat(t, 8.4f, 8.55f, 9.55f, 9.78f), juice = beat(t, 8.85f, 9.0f, 9.55f, 9.78f);
  if (hi > 0) text(FONT_M, 120, 186 - 12 * smooth((t - 8.8f) / .15f) + 8 * (1 - hi), "Oh. Hi!", INK, CENTER, al(hi));
  if (juice > 0) {  // so that's what it was
    text(FONT_M, 110, 199 + 8 * (1 - juice), "Just juice!", INK, CENTER, al(juice));
    float x = 181, y = 186 + 8 * (1 - juice);
    uint8_t in = al(juice);
    line(x + 2, y + 4, x + 7, y - 15, 3.5f, hex(0xE2383C), in);
    roundRect(x, y + 2, 19, 23, 4, CREAM, 0, -999, 0, in);
    roundRect(x, y + 4.5f, 14, 15, 3, hex(0xFF9A1F), 0, -999, 0, in);
  }
}

// ---- Every normal start, 3.92 s ----
//  0.0 a gold spark flies one loop through the dark    0.9 where it lands, his segments open one
//  by one, round and round, like a loading circle    1.7 pith and peel close around them
//  1.9 half a mandarin spins up like a coin: juice, face, juice, face, closer every time
//  2.9 there he is, a bit dizzy. He shakes it off, and his leaf pops up. Ping!
const float HIT = .90f, NEXT = .086f, SPIN = 1.88f, LAND = 2.94f, BOOT = 3.92f;  // NEXT: from one segment to the next
const uint16_t PEEL = hex(0xE97848), PITH = hex(0xFFE9C9), JUICE = hex(0xFF9A2B), JUICE_D = hex(0xE8741A), JUICE_L = hex(0xFFC364);
void black(int, uint16_t* row) { memset(row, 0, W * 2); }

// The cut side, squeezed to wide of its width. t is the time since the first segment.
void slice(float cx, float cy, float r, float wide, float turn, float t, float shell, float glow = 1) {
  uint8_t lit = al(glow);
  auto tone = [&](uint16_t c) { return mix(hex(0x4A1C08), c, lit); };
  if (shell > .02f) {
    ellipse(cx, cy, r * wide * (.80f + .20f * shell), r * (.80f + .20f * shell), tone(PEEL));
    ellipse(cx, cy, r * wide * .92f * fminf(1, shell), r * .92f * fminf(1, shell), tone(PITH));
  }
  for (int i = 0; i < 9; i++) {
    float u = springy((t - i * NEXT) / .40f);
    if (u <= 0.02f) continue;
    float a = turn + i * .69813f, cs = cosf(a), sn = sinf(a);
    // Pushed out of the middle, then snapping back into its place.
    float away = r * (.10f + .16f * (1 - u)), big = r * .74f * u;
    auto at = [&](float along, float across) -> Pt {
      float x = away + along * big, y = across * big;
      return {cx + (x * cs - y * sn) * wide, cy + x * sn + y * cs};
    };
    static const float SHAPE[9][2] = {{0, 0}, {.30f, -.115f}, {.66f, -.262f}, {.88f, -.265f}, {.985f, -.13f}, {.985f, .13f}, {.88f, .265f}, {.66f, .262f}, {.30f, .115f}};
    Pt p[9], q[5];
    for (int k = 0; k < 9; k++) p[k] = at(SHAPE[k][0], SHAPE[k][1]);
    poly(p, 9, tone(i & 1 ? JUICE : hex(0xFFA338)));
    if (r * wide < 14) continue;
    q[0] = at(.12f, .03f); q[1] = at(.66f, .235f); q[2] = at(.86f, .24f); q[3] = at(.95f, .11f); q[4] = at(.7f, .12f);
    poly(q, 5, tone(JUICE_D));  // the shady side
    Pt s0 = at(.40f, -.05f), s1 = at(.74f, -.13f);
    line(s0.x, s0.y, s1.x, s1.y, r * .055f * fminf(1, u), tone(JUICE_L));
    Pt g = at(.86f, -.10f);
    circle(g.x, g.y, r * .028f, tone(CREAM));
  }
}

// Where the spark is: once around the whole glass, then down into the middle.
Pt sparkAt(float t) {
  float u = clampf(t / HIT, 0, 1), a = 3.05f - 7.6f * (.75f * u + .25f * u * u), in = smooth((u - .52f) / .48f);
  float r = (124 - 40 * smooth(u / .45f)) * (1 - in);
  return {120 + r * cosf(a), 120 + r * sinf(a) * .94f};
}

void quick(float t, uint32_t now) {
  if (t < SPIN) {
    clear(0);
    for (int i = 17; i >= 0; i--) {  // the gold it leaves behind, thin and red at the end
      float at = t - i * .021f;
      if (at <= 0 || at >= HIT) continue;
      Pt p = sparkAt(at), q = sparkAt(fminf(at + .021f, HIT));
      if (i) line(p.x, p.y, q.x, q.y, (18 - i) * .52f, mix(hex(0xF36131), GOLD, 255 - 14 * i));
      else circle(p.x, p.y, 14, GOLD, 50), sparkle(p.x, p.y, 19, GOLD, t * 5), sparkle(p.x, p.y, 11, CREAM, t * 5);
    }
    if (t < HIT) return;
    float swell = springy((t - HIT) / .5f), curl = beat(t, SPIN - .24f, SPIN - .06f, SPIN - .05f, SPIN + .02f);
    float cy = 120 + 5 * curl, turn = -1.5708f - 1.1f * (1 - smooth((t - HIT) / 1.0f));
    float ring = (t - HIT) / .5f;
    if (ring < 1) arc(120, 120, 6 + 84 * ring, 9 + 84 * ring, 0, 360, GOLD, al((1 - ring) * .7f));
    for (int i = 0; i < 6; i++) {  // the splash
      float s = t - HIT, a = -2.75f + i * .47f, v = 88 + i * 37 % 30;
      if (s < .55f) circle(120 + v * s * cosf(a), 120 + v * s * sinf(a) * 1.5f + 330 * s * s, 3.4f * (1 - s / .55f) + .6f, i & 1 ? GOLD : JUICE);
    }
    // Every segment that opens gives the whole circle a small push.
    float beatNow = (t - HIT) / NEXT, push = beatNow < 9.6f ? .03f * sinf(beatNow * 6.2832f) : 0;
    float shell = springy((t - SPIN + .26f) / .32f);
    slice(120, cy, 64.9f * (.9f + .1f * swell + push) * (1 - .10f * curl), 1 + .12f * curl, turn, t - HIT, shell);
    if (t < HIT + .3f) sparkle(120, 120, 22 * (1 - (t - HIT) / .3f), CREAM, t * 5);
    return;
  }
  float u = clampf((t - SPIN) / (LAND - SPIN), 0, 1), j = t - LAND;
  float yaw = 3.14159f * (1 + 3 * (.62f * u * u * (3 - 2 * u) + .38f * (1 - (1 - u) * (1 - u))));  // from behind, one and a half turns
  float k = .55f * (1 - .10f * (1 - smooth(u * 6))) + .375f * smooth((u - .45f) / .55f) + .075f * smooth((t - LAND + .06f) / .2f);

  face::Act a;
  a.amount = t < BOOT - .32f ? 1 : 1 - smooth((t - BOOT + .32f) / .3f);
  a.allowBlink = false;
  a.drawLeaf = false;
  a.gx = 0; a.gy = 3;
  a.smile = .3f;
  float dizzy = 1 - smooth((j - .12f) / .42f), shake = beat(j, .40f, .47f, .60f, .72f), ping = j - .66f;
  if (j < .06f) a.shape = 4;
  if (j >= 0) {
    a.gx = 15 * dizzy * cosf(j * 15) + 9 * shake * sinf(j * 34);
    a.gy = 3 + 9 * dizzy * sinf(j * 15);
    a.roll = .16f * dizzy * sinf(j * 9 + .6f) + .09f * shake * sinf(j * 34 + 1);
    a.stretch = 1 - .14f * beat(j, -.02f, .06f, .08f, .22f) - .10f * beat(j, .50f, .62f, .64f, .74f) + .10f * beat(j, .66f, .74f, .78f, .95f);
    a.mouthO = 5 * beat(j, .08f, .16f, .34f, .46f);
    a.bounceY = -8 * beat(j, .66f, .76f, .78f, .94f);
    if (shake > .3f) a.shape = 4;
    if (ping > 0) a.smile = .3f + .5f * beat(ping, 0, .08f, .22f, .4f), a.blush = .22f + .5f * beat(ping, 0, .1f, .2f, .4f);
  }
  if (t > BOOT - .06f) a.drawLeaf = true;
  face::act(a);
  face::setMood(M_NEUTRAL, now);
  face::draw(now, 108, 1);
  if (!a.drawLeaf && ping > 0) {
    float g = springy(ping / .36f);
    if (g > 1) g = 1 + (g - 1) * .4f;  // stays inside the round display
    float in = clampf(ping * 9, 0, 1);
    ellipse(120, 35.4f, 20.2f * in, 6.9f * in, hex(0x8C3216), 0, 118);
    ellipse(120, 34.5f, 12 * in, 4 * in, hex(0x8C3216), 0, 145);
    face::leafAt(120, 33.5f, .96f * g, .9f * (1 - smooth(ping / .3f)) + .16f * sinf(ping * 30) * (1 - smooth(ping / .36f)));
  }
  float c = cosf(yaw);
  if (k < .985f) {
    float hop = 9 * sinf(u * 3.14159f);
    place(120, 120 - hop, k, k, yaw, true, black, 0, al(.22f * (1 - smooth((u - .35f) / .65f))));
    float r = 118 * k + .8f;
    if (c < -.015f) {
      slice(120, 120 - hop, r, -c, -1.5708f + 2.4f * u, 9, 1, 1 - .45f * smooth(u * 3));  // dimmer while it spins, so it never flickers
    }
    for (int i = 0; i < 9; i++) {  // juice flies off while he spins
      float f = t - SPIN - i * .055f, ang = i * 2.4f + .5f;
      if (f <= 0 || f > .5f) continue;
      float d = r * .8f + 170 * f;
      circle(120 + d * cosf(ang), 120 + d * sinf(ang) * .8f + 120 * f * f, 3.6f * (1 - f * 2) + .5f, i & 1 ? JUICE_L : JUICE);
    }
  }
  if (ping > 0 && ping < .34f) {  // ping!
    float p = ping / .34f;
    for (int i = -2; i <= 2; i++) {
      float ang = -1.5708f + i * .62f, r0 = 34 + 12 * p, r1 = r0 + 13 * (1 - p);
      line(120 + r0 * cosf(ang), 40 + r0 * sinf(ang) * .72f, 120 + r1 * cosf(ang), 40 + r1 * sinf(ang) * .72f, 3.6f * (1 - p) + .6f, CREAM, al(1.4f - p));
    }
  }
}
}  // namespace


bool startup(bool big, uint32_t ms, uint32_t now) {
  if (ms >= (big ? 11800u : 3920u)) return false;
  (big ? story : quick)(ms / 1000.0f, now);
  return true;
}
