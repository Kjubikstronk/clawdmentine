// Two of his secrets, the back of his head and high tide, and what all of them share.
#include "secret_scenes.h"

namespace secrets {
__attribute__((noinline)) float clampf(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }
__attribute__((noinline)) float smooth(float x) { x = clampf(x, 0, 1); return x * x * (3 - 2 * x); }
__attribute__((noinline)) float ramp(float t, float a, float b) { return smooth((t - a) / (b - a)); }
__attribute__((noinline)) float beat(float t, float a, float b, float c, float d) { return ramp(t, a, b) * (1 - ramp(t, c, d)); }
__attribute__((noinline)) uint8_t al(float a) { return (uint8_t)(255 * clampf(a, 0, 1)); }

namespace {
const uint16_t INK = hex(0x1E1310), CREAM = hex(0xFFF9F2), AMBER = hex(0x4F2A1C), BLUSH = hex(0xFF7D78);
const uint16_t BONE = hex(0xF1E9C6), BONE_D = hex(0xC2B78C), HOLE = hex(0x1A0907), SOCKET = hex(0x5E2816), GUM = hex(0xE8697C);
const float PI_ = 3.14159f;

float mixf(float a, float b, float u) { return a + (b - a) * u; }

// ---- Drawing on a ball that turns ----
// Everything is given as if it were at the front, x from the middle. Then the ball turns by
// yaw, so shapes get narrow near the edge and disappear behind it.
struct Globe {
  float s, c, zoom = 1, tilt = 0;
  explicit Globe(float yaw) : s(sinf(yaw)), c(cosf(yaw)) {}
  __attribute__((noinline)) Pt at(float x, float y) const {
    if (zoom != 1 || tilt) {
      float dx = x * zoom, dy = (y - 112) * zoom;
      x = dx - dy * tilt; y = 112 + dy + dx * tilt;
    }
    if (c > .9999f) return {120 + x, y};  // facing you, most of the time
    float d = clampf(y, 2, 238) - 120, r = sqrtf(14884 - d * d), a = clampf(x / r, -.99f, .99f), b = sqrtf(1 - a * a);
    float X = a * c + b * s;
    if (b * c - a * s < 0) X = s < 0 ? -1 : 1;  // behind the edge it went over
    return {120 + r * X, y};
  }
  bool sees(float x) const { float a = x / 122; return sqrtf(1 - a * a) * c - a * s > -.3f; }
  // A box with round corners. With r as half its size it's an ellipse.
  __attribute__((noinline)) void box(float x, float y, float w, float h, float r, uint16_t col, uint8_t alpha = 255) const {
    if (w < .6f || h < .6f || !sees(x)) return;
    static const float C[5] = {1, .92388f, .70711f, .38268f, 0};
    float rx = fminf(r, w * .5f), ry = fminf(r, h * .5f);
    Pt p[20];
    for (int i = 0; i < 20; i++) {
      int q = i / 5, j = i % 5;
      float u = q & 1 ? C[4 - j] : C[j], v = q & 1 ? C[j] : C[4 - j];
      float sx = q == 0 || q == 3 ? 1 : -1, sy = q < 2 ? 1 : -1;
      p[i] = at(x + sx * (w * .5f - rx + rx * u), y + sy * (h * .5f - ry + ry * v));
    }
    poly(p, 20, col, alpha);
  }
  __attribute__((noinline)) void oval(float x, float y, float rx, float ry, uint16_t col, uint8_t alpha = 255) const { box(x, y, rx * 2, ry * 2, 99, col, alpha); }
  // A curved stroke like gfx::curve. wob makes it wavy.
  void mouth(float x, float y, float w, float arch, float thick, float wob = 0) const {
    if (!sees(x)) return;
    Pt p[22];
    for (int i = 0; i < 11; i++) {
      float u = (i - 5) / 5.f, h = thick * .5f * sqrtf(1 - .8f * u * u * u * u), m = y + arch * (.5f - u * u) + wob * sinf(i * 1.25f);
      p[i] = at(x + u * w * .5f, m - h);
      p[21 - i] = at(x + u * w * .5f, m + h);
    }
    poly(p, 22, INK);
  }
};

// His own face, like face::draw has it at rest.
void ownEye(const Globe& g, float x, float y, float h = 72) {
  g.box(x, y, 38, h, 15.8f, INK);
  if (h < 30) return;
  g.oval(x, y + h * .23f, 11, h * .15f, AMBER, 170);
  g.oval(x + 6, y - h * .17f, 6.4f, 8, CREAM);
  g.oval(x - 6.4f, y + h * .28f, 2.7f, 2.7f, CREAM, 215);
}
void ownFace(const Globe& g, float fx, float fy) {
  float x = fx - 120;
  for (int i = -1; i <= 1; i += 2) {
    g.oval(x + i * 65, fy + 29, 18, 10, BLUSH, 34);
    ownEye(g, x + i * 45, fy);
  }
  g.mouth(x, fy + 31, 20, 5.9f, 5);
}
// Pores of the peel. Without them nobody could see the bare ball turn.
void pores(const Globe& g, float a) {
  static const int16_t AT[9][2] = {{-88, 60}, {-20, 74}, {30, 58}, {84, 84}, {-60, 156}, {0, 176}, {62, 164}, {-96, 112}, {98, 128}};
  if (a < .05f) return;
  Globe back = g;
  back.s = -g.s; back.c = -g.c;
  for (int i = 0; i < 18; i++) {
    const Globe& b = i < 9 ? g : back;
    int k = i % 9;
    if (b.c * 122 - AT[k][0] * b.s > 10) {
      Pt p = b.at(AT[k][0], AT[k][1] + (i < 9 ? 0 : 9));
      ellipse(p.x, p.y, 3.2f * (b.c * 122 - AT[k][0] * b.s) / 122, 2.3f, hex(0x7A2C12), 0, al(a * .42f));
    }
  }
}

// ---- 1. The back of his head ----
struct Back { float yaw, dusk; };
Back backAt(float t) {
  float yaw = PI_ * ramp(t, 1.7f, 3.5f);
  if (t > 9.5f) { float u = clampf((t - 9.5f) / 1.0f, 0, 1); yaw = PI_ + 3 * PI_ * (1 - (1 - u) * (1 - u) * (1 - u)); }
  return {yaw, .82f * ramp(t, 1.6f, 4.0f) * (1 - ramp(t, 7.75f, 8.65f))};
}

// The other one's teeth, once they are out: a chattering set, w pixels wide.
void denture(float x, float y, float w, float rot, float open) {
  float cs = cosf(rot), sn = sinf(rot), k = w / 60;
  auto put = [&](float lx, float ly, float bw, float bh, float r, uint16_t c) {
    lx *= k; ly *= k;
    roundRect(x + lx * cs - ly * sn, y + lx * sn + ly * cs, bw * k, bh * k, r * k, c, rot);
  };
  float gap = 7 + open * 7;
  put(0, 0, 50, 2 * gap + 8, 8, HOLE);
  for (int s = -1; s <= 1; s += 2) {
    put(0, s * (gap + 5), 64, 17, 8, INK);
    put(0, s * (gap + 6), 59, 11, 5.5f, GUM);
    put(-9, s * (gap + 6) - 2.5f, 26, 2.6f, 1.3f, hex(0xFFB4BC));
    for (int i = 0; i < 6; i++) {
      static const uint8_t LEN[6] = {10, 13, 11, 14, 10, 12};
      float h = LEN[s < 0 ? i : 5 - i];
      put(-22.5f + i * 9, s * (gap + 2 - h * .5f), 8.2f, h, 2.6f, i % 4 == 2 ? BONE_D : BONE);
    }
  }
}
// Where the teeth are after they fell out, from 7.7 s on.
void teethAt(float t, float& x, float& y, float& w, float& rot, float& open) {
  float f = t - 7.7f;
  x = 122; w = mixf(104, 60, ramp(f, 0, .35f)); rot = .10f * sinf(f * 11) * (1 - ramp(f, .3f, 1.1f));
  if (f < .42f) y = 146 + 62 * (f / .42f) * (f / .42f);
  else y = 208 - 20 * fmaxf(0, sinf(clampf((f - .42f) / .36f, 0, 1) * PI_)) - 6 * fmaxf(0, sinf(clampf((f - .78f) / .2f, 0, 1) * PI_));
  open = f < .42f ? .5f : beat(f, .42f, .55f, .6f, .75f);
  open += beat(t, 10.95f, 11.02f, 11.04f, 11.12f) + beat(t, 11.16f, 11.23f, 11.25f, 11.33f);  // clack, clack
  if (t > 11.75f) {  // and off they go, a hop for every bite
    float u = (t - 11.75f) / .3f, step = u - floorf(u), hop = 4 * step * (1 - step);
    x += 17 * (floorf(u) + smooth(step)); y -= 8 * hop + .0005f * (x - 122) * (x - 122); open = .8f * hop; rot = -.12f * sinf(step * 2 * PI_) - .0015f * (x - 122);
  }
}

void otherOne(const Globe& g, float t) {
  float shut = beat(t, 6.95f, 7.03f, 7.06f, 7.16f), out = ramp(t, 7.7f, 7.85f);
  float openL = ramp(t, 4.4f, 5.0f) * (1 - shut), openR = ramp(t, 4.95f, 5.3f) * (1 - shut);
  float grin = ramp(t, 5.55f, 6.7f), jitter = (1 - out) * sinf(t * 47);
  // Eyes: two that don't match, in dark hollows.
  float down = beat(t, 7.8f, 8.0f, 8.55f, 8.75f), aside = beat(t, 8.98f, 9.08f, 9.3f, 9.4f), hollow = ramp(t, 3.9f, 4.9f);
  for (int i = 0; i < 2; i++) {
    float x = i ? 47 : -43, y = i ? 82 : 90, r = i ? 19 : 28, open = (i ? openR : openL) * mixf(1, .86f, out);
    g.oval(x, y - 1, (r + 7) * mixf(.6f, 1, hollow), (r + 6) * mixf(.1f, 1, hollow), SOCKET, al(hollow * .85f));
    g.oval(x, y, r + 1.5f, fmaxf(1.6f * hollow, (r + 1.5f) * open), HOLE);
    if (open < .08f) continue;
    g.oval(x, y + r * .06f, r * .93f, r * .9f * open, hex(0xE4D2BA));
    g.oval(x, y + r * .16f, r * .84f, r * .76f * open, CREAM);
    float pr = mixf(3.2f, r * .42f, out), px = jitter * .9f + 9 * aside, py = 2 + r * .42f * down;  // tiny pupils, until he is embarrassed
    g.oval(x + px, y + py * open, pr, fminf(pr, r * open * .8f), INK);
    if (out > .5f) g.oval(x + px + pr * .3f, y + py - pr * .35f, pr * .32f, pr * .32f, CREAM);
  }
  if (out > 0) for (int i = -1; i <= 1; i += 2) g.oval(i * 72, 124, 17, 10, hex(0xFF6E6E), al(.75f * ramp(t, 8.5f, 8.9f)));
  if (grin < .03f) return;
  if (t < 7.72f) {  // far too wide
    float half = 12 + 62 * grin, gape = beat(t, 7.36f, 7.5f, 7.9f, 8);
    auto lip = [&](float u, float v) -> Pt {  // u from -1 to 1 along the mouth, v from the upper lip to the lower
      float w = 1 - u * u;
      return g.at(2 + u * half, 146 + 30 * grin * (.45f - u * u) + (v - .3f) * (6 + 24 * grin + 16 * gape) * sqrtf(w + .02f));
    };
    Pt p[22];
    for (int i = 0; i < 11; i++) { float u = (i - 5) / 5.f; p[i] = lip(u, -.12f); p[21 - i] = lip(u, 1.12f); }
    poly(p, 22, SOCKET);
    for (int i = 0; i < 11; i++) { float u = (i - 5) / 5.f; p[i] = lip(u, 0); p[21 - i] = lip(u, 1); }
    poly(p, 22, HOLE);
    static const uint8_t UP[9] = {30, 46, 40, 52, 44, 54, 38, 48, 32}, LOW[9] = {34, 30, 42, 32, 44, 30, 44, 34, 30};
    float slip = .10f * beat(t, 7.36f, 7.44f, 7.9f, 8);  // they come loose
    for (int i = 0; i < 9; i++) {
      float a = -.93f + i * .207f, b = a + .185f, m = .055f, up = UP[i] * .01f * grin + slip, low = 1 - LOW[i] * .01f * grin;
      Pt q[4] = {lip(a, slip + .02f), lip(b, slip + .02f), lip(b - m, up), lip(a + m, up)};
      poly(q, 4, i % 4 == 2 ? BONE_D : BONE);
      Pt l[4] = {lip(a, .98f), lip(b, .98f), lip(b - m, low + gape * .1f), lip(a + m, low + gape * .1f)};
      poly(l, 4, i % 3 ? BONE_D : BONE);
    }
  } else {  // nothing left in there
    float o = 1 - ramp(t, 8.15f, 8.6f);
    if (o > .05f) g.oval(2, 146, 14 + 24 * o, 5 + 13 * o, HOLE);
    else g.mouth(2, 146, 40, -3, 6, 2.6f * sinf(t * 9));
  }
}

void drawBack(float t, float fx, float fy, float env) {
  float home = smooth((1 - env) * 2);  // interrupted, he whips round again
  Back b = backAt(t);
  if (t > 1.7f && t < 10.5f && env > .5f) {
    float left = b.yaw > PI_ * 1.001f ? 4 * PI_ : b.yaw > PI_ * .6f ? 2 * PI_ : 0;  // the shortest way that looks like a turn
    float yaw = mixf(b.yaw, left, home);
    Globe g(yaw);
    pores(g, ramp(t, 1.7f, 2.2f) * (1 - ramp(t, 10.1f, 10.5f)));
    ownFace(g, fx, fy);
    if (t > 3.9f) {
      Globe o(yaw - PI_);
      float near = ramp(t, 6.2f, 7.3f) * (1 - ramp(t, 7.7f, 7.95f));
      o.zoom = 1 + .13f * near;
      o.tilt = .13f * near + .05f * beat(t, 8.7f, 8.9f, 9.3f, 9.5f);
      otherOne(o, t);
    }
  }
  if (t > 7.7f) {
    float x, y, w, rot, open;
    teethAt(t, x, y, w, rot, open);
    y += 90 * (1 - env);
    if (x < 275 && y < 275) denture(x, y, w, rot, open);
  }
}

// ---- 2. High tide ----
// His juice sinks, and the moon pulls it up into a hill. The ball itself is the juice: only
// the sky above it is painted.
struct Tide {
  float t, home;            // home: 1 = the juice is back up, because work cut in
  float level, moonX, moonY, pull, wide, slosh;
};
const float FULL = -16;
Tide tideAt(float t, float env) {
  Tide d;
  d.t = t;
  d.home = smooth((1 - env) * 2);
  float low = 126 - 10 * beat(t, 1.0f, 3.4f, 3.5f, 4.6f);
  d.level = mixf(FULL, low, ramp(t, 1.0f, 3.4f));
  d.level = mixf(d.level, FULL, ramp(t, 12.5f, 14.3f));
  d.level = mixf(d.level, FULL, d.home);
  float in = ramp(t, 3.0f, 7.0f), off = clampf((t - 9.3f) / 2.0f, 0, 1);
  d.moonX = -34 + 154 * in + 170 * off * off;
  float dx = (d.moonX - 120) / 120;
  d.moonY = 46 + 34 * dx * dx + 2 * sinf(t * 1.7f) - 5 * beat(t, 8.55f, 8.75f, 8.8f, 9.2f) - 110 * d.home;
  float kiss = beat(t, 7.3f, 8.45f, 8.75f, 9.15f);
  d.pull = (22 * beat(t, 3.2f, 5, 9.0f, 11.0f) + 36 * kiss) * (1 - d.home);
  d.wide = mixf(1 / 56.f, 1 / 40.f, kiss);
  // It falls back down and swings from side to side until it's calm.
  float f = t - 9.0f;
  d.slosh = f > 0 ? 20 * sinf(f * 4.4f) * expf(-f * .9f) * (1 - d.home) : 0;
  return d;
}
__attribute__((noinline)) float surface(const Tide& d, float x) {
  float u = (x - d.moonX) * d.wide, v = (x - 120) / 120, calm = 1 - d.home;
  float hill = u > -2.6f && u < 2.6f ? 1 / (1 + u * u * (1 + .55f * u * u)) : 0;
  return d.level - d.pull * hill + d.slosh * v + calm * (2.6f * sinf(x * .042f + d.t * 2.3f) + 1.5f * sinf(x * .075f - d.t * 3.1f));
}

void moon(const Tide& d) {
  float x = d.moonX, y = d.moonY, r = 25;
  if (x < -30 || x > 270) return;
  circle(x, y, r + 7, hex(0x9A93C8), 90);
  circle(x, y, r, hex(0xD9C98C));
  circle(x - 1.5f, y - 1.5f, r - 2, hex(0xFFF3C2));
  circle(x - 11, y - 11, 4.2f, hex(0xE9D89C));
  circle(x + 12, y - 9, 3, hex(0xE9D89C));
  circle(x + 3, y - 16, 2.4f, hex(0xE9D89C));
  // It has a face too, and it's shy.
  float shy = ramp(d.t, 8.45f, 8.7f);
  uint16_t c = hex(0x6B5638);
  for (int i = -1; i <= 1; i += 2) {
    if (shy < .5f) circle(x + i * 8, y + 1, 2.1f, c);
    else curve(x + i * 8, y + 1, 9, -4, 2.6f, c);
    if (shy > .05f) ellipse(x + i * 14, y + 7, 5, 3.2f, hex(0xFF8FA0), 0, al(shy * .85f));
  }
  curve(x, y + 8, 7, 2.6f, 2.4f, c);
}

void drawTide(float t, float fx, float fy, float env) {
  if (t < 1.0f || t > 14.35f || env <= .5f) return;
  Tide d = tideAt(t, env);
  // How high the juice stands in each column, in 1/16 pixels.
  static int16_t top[W + 8];
  float a = surface(d, 0);
  int highest = 9999, lowest = -9999;
  for (int x = 0; x < W; x += 8) {
    float b = surface(d, x + 8);
    for (int i = 0; i < 8; i++) top[x + i] = (int16_t)((a + (b - a) * i * .125f) * 16);
    if (top[x] < highest) highest = top[x];
    if (top[x] > lowest) lowest = top[x];
    a = b;
  }
  if (lowest > 0) {
    uint16_t line[W][2];
    int end = (lowest >> 4) + 2 > H ? H : (lowest >> 4) + 2;
    for (int y = 0; y < end; y++) {
      uint8_t k = (uint8_t)(y * 255 / 170 > 255 ? 255 : y * 255 / 170);
      line[y][0] = mix(hex(0x262A66), hex(0x8C83C6), k);
      line[y][1] = mix(hex(0x262A66), hex(0x8C83C6), k > 251 ? 255 : k + 4);
    }
    for (int y = 0; y < end; y++) {
      uint16_t* p = fb + y * W;
      if ((y + 1) * 16 <= highest) { for (int x = 0; x < W; x += 2) p[x] = line[y][y & 1], p[x + 1] = line[y][~y & 1]; continue; }
      for (int x = 0; x < W; x++) {
        int left = top[x] - y * 16;
        if (left >= 16) p[x] = line[y][(x + y) & 1];
        else if (left > 0) p[x] = mix(p[x], line[y][0], (uint8_t)(left * 15));
      }
    }
    static const uint8_t STAR[7][2] = {{52, 60}, {84, 30}, {150, 24}, {196, 66}, {176, 44}, {66, 84}, {216, 96}};
    for (int i = 0; i < 7; i++)
      if (STAR[i][1] + 6 < top[STAR[i][0]] >> 4) sparkle(STAR[i][0], STAR[i][1], 3.4f + 1.5f * sinf(t * (1.6f + i * .23f) + i), hex(0xFFF3D6), i * .4f);
    moon(d);
    // The rim of light on the juice, and a paler layer under it.
    for (int x = 2; x < W - 2; x++) {
      int y = top[x] >> 4;
      if (y < 1 || y > H - 14) continue;
      uint8_t f = (top[x] & 15) * 16;
      uint16_t* p = fb + y * W + x;
      const uint16_t L = hex(0xFFE9B8);
      p[0] = mix(L, p[0], f);
      p[W] = p[2 * W] = L;
      p[3 * W] = mix(p[3 * W], L, f);
      for (int k = 4; k < 13; k++) p[k * W] = mix(p[k * W], hex(0xFFC27A), (uint8_t)(130 - k * 9));
    }
    // The glass he is.
    float shine = ramp(d.level, 10, 90);
    arc(120, 120, 107, 111, 296, 322, hex(0xFFFFFF), al(shine * .42f));
    arc(120, 120, 107, 110, 40, 52, hex(0xFFFFFF), al(shine * .3f));
  }

  // The kiss: drops, and a heart that floats away.
  float k = t - 8.5f;
  if (k > 0 && k < .8f && !d.home)
    for (int i = 0; i < 6; i++) {
      float s = i - 2.5f, v = s * 34;
      circle(d.moonX + s * 5 + v * k, d.moonY + 30 - 60 * k + 190 * k * k + fabsf(s) * 3, 3.6f - 2.6f * k, i & 1 ? hex(0xFFE9B8) : hex(0xFFB060));
    }
  if (k > .05f && k < 2.2f && !d.home) {
    float u = k / 2.2f, s = 9 * smooth(k * 4), x = 74 - 8 * u + 6 * sinf(k * 4), y = 66 - 34 * u;
    Pt h[16];
    for (int i = 0; i < 16; i++) {
      float a = i * .3927f, sn = sinf(a);
      h[i] = {x + s * sn * sn * sn, y - s * (.81f * cosf(a) - .31f * cosf(2 * a) - .13f * cosf(3 * a) - .06f * cosf(4 * a))};
    }
    poly(h, 16, hex(0xFF6F8E), al((1 - u) * 3));
  }

  // His face floats: eyes like two corks, each on its own wave, and the mouth hangs below.
  float loose = smooth((d.level - 40) / 60);
  float lean = (clampf(d.moonX, 20, 220) - 120) * .13f * loose * ramp(t, 3.2f, 4.2f) * (1 - ramp(t, 9.6f, 10.8f));
  float squeeze = 8 * beat(t, 7.5f, 8.4f, 8.8f, 9.3f), mid = 0;
  // The leaf is a little boat. When the hill grows it slides down on the left. It's behind
  // his eyes, and when work cuts in face::draw has it back already.
  if (!d.home) {
    float away = beat(t, 7.2f, 8.1f, 9.5f, 11.0f), x = 120 + (lean - 8) * loose * (1 - away) - 84 * away + 3 * loose * sinf(t);
    face::leafAt(x, fmaxf(33.5f, surface(d, x) - 4), .96f - .24f * loose, .05f * sinf(t * 2.4f), 0, clampf((surface(d, x + 14) - surface(d, x - 14)) / 28, -.5f, .5f) * loose);
  }
  bool joy = t > 8.25f && t < 9.5f;
  float hic = beat(t, 11.55f, 11.63f, 11.66f, 11.95f);
  for (int i = -1; i <= 1; i += 2) {
    float x = fx + i * (45 - squeeze) + lean + loose * 4.5f * sinf(t * 1.3f + i * 1.1f);
    float s = surface(d, x), slope = (surface(d, x + 14) - surface(d, x - 14)) / 28;
    float y = fmaxf(fy, s + 17 + 3 * sinf(t * 2.6f + i)) - 9 * hic * loose, rot = clampf(slope * .6f, -.4f, .4f) * loose + .05f * i * loose * sinf(t * 1.9f);
    mid += y * .5f;
    ellipse(x + i * 20, y + 29, 18, 10, BLUSH, 0, al(.13f + .45f * beat(t, 8.3f, 8.6f, 11, 12)));
    if (joy) {
      curve(x, y - 4, 48, -23, 12, INK, .25f * rot);
    } else {
      // Looking up at the moon, then after it.
      float shut = beat(t, 6.1f, 6.16f, 6.2f, 6.3f) + beat(t, 12.2f, 12.26f, 12.3f, 12.4f), h = 72 * (1 - .92f * clampf(shut, 0, 1)) + 7 * hic;
      float gx = 6 + 5 * clampf((d.moonX - x) / 70, -1, 1) * loose, cs = cosf(rot), sn = sinf(rot);
      auto spot = [&](float lx, float ly, float rx, float ry, uint16_t c, uint8_t a) { ellipse(x + lx * cs - ly * sn, y + lx * sn + ly * cs, rx, ry, c, rot, a); };
      roundRect(x, y, 38, h, 15.8f, INK, rot);
      if (h > 40) {
        spot(0, h * .23f, 11, h * .15f, AMBER, 170);
        spot(gx, -h * .17f - 2 * loose, 6.4f, 8, CREAM, 255);
        spot(gx - 12.4f, h * .28f, 2.7f, 2.7f, CREAM, 215);
      }
    }
    // The juice closes around it: a small ring where it comes out.
    if (!joy && loose > .1f && s > y - 34) curve(x, s + 3, 52, 5, 3.4f, hex(0xFFE9B8), slope, al(loose * .9f));
  }
  float mx = fx + lean * .8f, my = mid + 31 + 3 * loose * sinf(t * 2.1f);
  float pout = beat(t, 7.6f, 8.2f, 8.5f, 8.6f) + hic;
  float wow = beat(t, 1.3f, 1.8f, 5.6f, 6.2f);
  if (pout > .3f || wow > .3f) ellipse(mx, my, 5.6f, 4 + 3.4f * fmaxf(pout, wow), INK);
  else curve(mx, my, 18 + 10 * (float)joy, 5.3f + 3 * (float)joy, 5.2f, INK);

  // Bubbles from his mouth, up to the surface. The hiccup makes a big one.
  for (int i = 0; i < 4; i++) {
    static const float AT[4] = {2.2f, 4.3f, 6.0f, 11.6f};
    float f = t - AT[i], x = mx + 9 + 5 * sinf(f * 6 + i), y = my - 4 - 46 * f, r = (i == 3 ? 7.5f : 4.5f) * smooth(f * 5);
    if (f < 0 || f > 2 || d.home > 0 || y - r < surface(d, x)) continue;
    circle(x, y, r, hex(0xFFE2AE), 235);
    circle(x + .4f, y + .6f, r - 1.7f, hex(0xF08A50));
    circle(x - r * .3f, y - r * .35f, r * .24f, CREAM);
  }
}

ScenePose poseOwn(Secret s, float t, float env) {
  face::Act a;
  a.amount = env;
  a.allowBlink = false;
  if (s == SECRET_BACK) {
    Back b = backAt(t);
    // Did you hear that? He looks right, left, and behind him.
    a.amount *= ramp(t, .1f, .4f) * (1 - ramp(t, 14.9f, 15.4f));
    a.gx = 17 * beat(t, .4f, .6f, .9f, 1.05f) - 17 * beat(t, 1.0f, 1.2f, 1.45f, 1.7f);
    a.faceless = t > 1.7f && t < 10.5f && env > .5f;
    a.leafTurn = a.faceless && env >= 1 ? b.yaw : 0;
    if (b.dusk * a.amount > .01f) face::dusk(b.dusk * a.amount);
    a.smile = .4f;
    if (t >= 10.5f) {  // he has no idea
      float x, y, w, rot, open, see = ramp(t, 11.1f, 11.35f) * (1 - ramp(t, 13.9f, 14.1f));
      teethAt(t, x, y, w, rot, open);
      a.gx = 20 * clampf((x - 120) / 90, -1, 1) * see;
      a.gy = 5 * see - 6 * beat(t, 14.0f, 14.2f, 14.7f, 15.0f);
      a.roll = .07f * clampf((x - 120) / 90, 0, 1) * see;
      a.mouthO = 6 * beat(t, 11.2f, 11.4f, 14.3f, 14.5f);
      a.hScale = 1 + .12f * beat(t, 11.1f, 11.3f, 14.3f, 14.6f);
      a.bounceY = -8 * beat(t, 11.0f, 11.12f, 11.16f, 11.4f);
      a.smile = .55f;
      a.blush = .5f;
      a.leafExtra = .35f * beat(t, 11.0f, 11.15f, 13.0f, 13.6f);
      a.allowBlink = t > 14.2f;
    }
  } else {
    a.amount *= ramp(t, .1f, .4f) * (1 - ramp(t, 14.8f, 15.2f));
    a.faceless = t > 1.0f && t < 14.35f && env > .5f;
    a.drawLeaf = !(a.faceless && env >= 1);
    a.gy = -14 * beat(t, .3f, .5f, .75f, .98f);
    a.leafWag = .22f * sinf(t * 22) * beat(t, .35f, .45f, .8f, 1.0f);
    a.smile = .6f;
    a.blush = .22f + .5f * beat(t, 14.0f, 14.4f, 14.7f, 15.2f);
    if (t > 14.35f) a.shape = t < 14.9f ? 1 : -1;
    a.glossDim = beat(t, .9f, 1.2f, 13.9f, 14.3f);
  }
  face::act(a);
  return {108, 1, M_NEUTRAL};
}
}  // namespace

uint32_t length(Secret s) {
  static const uint16_t MS[SECRET_COUNT] = {0, 15400, 15000, 15600, 13900, 14000};
  return MS[s];
}

ScenePose pose(Secret s, float t, float env, bool quiet) {
  if (s == SECRET_GLASS) return poseGlass(t, smooth(env));
  if (s == SECRET_FIREFLY) return poseFirefly(t, smooth(env), quiet);
  if (s == SECRET_POCKET) return posePocket(t, smooth(env));
  return poseOwn(s, t, env);
}

void draw(Secret s, float t, float fx, float fy, float env, bool quiet) {
  if (s == SECRET_BACK) drawBack(t, fx, fy, env);
  else if (s == SECRET_TIDE) drawTide(t, fx, fy, env);
  else if (s == SECRET_POCKET) drawPocket(t, smooth(env));
  else if (s == SECRET_GLASS) drawGlass(t, smooth(env));
  else if (s == SECRET_FIREFLY) drawFirefly(t, smooth(env), quiet);
}
}  // namespace secrets
