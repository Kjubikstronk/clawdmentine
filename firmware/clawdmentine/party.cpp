// "Big one done!": a surprise party, only for him.
//  0.3 the light goes out    1.1 a spotlight finds him. What?    2.2 the bunting drops
//  2.8 one guest after the other    5.6 a hat, and everybody dances    8.4 one, two, three...
//  10.1 up he goes, and the confetti too    11.4 he lands, and his hat is over his eyes
//  12.2 he blows it off, and somebody else has it now
// Everything moves on one beat. The guests stand at different distances, each a little different.
#include "party.h"
#include <math.h>
#include "face.h"
#include "font.h"
#include "gfx.h"
#include "stage.h"
#include "fast_sin.h"
using namespace gfx;
using namespace stage;

namespace {
const float B = .56f, TOSS = 15 * B, FLY = 18 * B, LAND = FLY + 1.35f, PUFF = 12.2f;
const uint16_t CORAL = hex(0xFF6B5A), SKY = hex(0x6CC6F0), MINT = hex(0x7FDCA4), PINK = hex(0xFF9CC2);
const uint16_t COLOURS[5] = {CORAL, GOLD, SKY, PINK, MINT};
float lerpf(float a, float b, float t) { return a + (b - a) * t; }
float arc01(float u) { return u <= 0 || u >= 1 ? 0 : 4 * u * (1 - u); }
float frac(float x) { return x - floorf(x); }
float after(float t, float speed, float calm) { return t < 0 || t * calm > 1 ? 0 : cosf(t * speed) * (1 - t * calm); }

// ---- Light: beams from the ceiling, and where they reach the floor ----
struct Beam { float x0, x1, a; uint16_t c; } beams[3];
// Where each beam is on each row. It only changes when the light or the camera moves.
struct Reach { uint8_t left[3][H], right[3][H], strong[3][H]; }* reach = nullptr;  // made for the first party
void aim() {
  if (!reach && !(reach = (Reach*)calloc(1, sizeof(Reach)))) return;
  auto& [left, right, strong] = *reach;
  static Beam was[3];
  static float view[3];
  const float now[3] = {cam.zoom, cam.mx, cam.my};
  bool moved = memcmp(view, now, sizeof view);
  memcpy(view, now, sizeof view);
  for (int i = 0; i < 3; i++) {
    const Beam& b = beams[i];
    if (!moved && !memcmp(&was[i], &b, sizeof b)) continue;
    was[i] = b;
    for (int y = 0; y < H; y++) {
      float v = (cam.hy + (y - cam.my) / cam.zoom + 24) * (1 / 196.f);
      if (b.a < .03f || v < 0 || v > 1.05f) { left[i][y] = right[i][y] = 0; continue; }
      float mid = lerpf(b.x0, b.x1, v), half = 4 + 40 * v * (i ? .55f : 1.15f);
      left[i][y] = (uint8_t)clampf(cam.x(mid - half), 0, W);
      right[i][y] = (uint8_t)clampf(cam.x(mid + half), 0, W);
      strong[i][y] = al(b.a * (1 - .45f * v));
    }
  }
}
void lights(int y, uint16_t* row) {
  if (!reach) return;
  auto& [left, right, strong] = *reach;
  for (int i = 0; i < 3; i++) veil(row, left[i][y], right[i][y], beams[i].c, strong[i][y]);
}

// ---- The guests ----
struct Guest { float x, y, r, come, late; uint8_t extra; };  // late: how far behind the beat it is
enum { PLAIN, HAT, BLOWER, GLASSES, SILLY, BOW };
const Guest GUESTS[6] = {
  {80, 173, 10, 5, .12f, GLASSES}, {163, 172, 9, 6, .35f, PLAIN},     // far away
  {49, 187, 14.5f, 7, 0, BLOWER}, {191, 186, 14, 8, .5f, BOW},        // next to him
  {74, 211, 17, 9, .25f, SILLY}, {171, 212, 18, 10, .06f, HAT},       // close to us
};
void hat(float x, float y, float w, float tall, float tilt, uint16_t a, uint16_t b) {
  float cs = cosf(tilt), sn = sinf(tilt);
  auto at = [&](float px, float py) -> Pt { return {x + px * cs - py * sn, y + px * sn + py * cs}; };
  for (int i = 0; i < 4; i++) {
    float u = i / 4.f, v = (i + 1) / 4.f;
    Pt p[4] = {at(-w * (1 - u), -tall * u), at(w * (1 - u), -tall * u), at(w * (1 - v), -tall * v), at(-w * (1 - v), -tall * v)};
    shape(p, 4, i & 1 ? b : a);
  }
  Pt top = at(0, -tall), c = at(0, 0);
  oval(c.x, c.y, w, w * .2f, a, tilt);
  dot(top.x, top.y, w * .24f, CREAM);
}
void guest(int i, float t, float lookX, float lookY, bool wow, float landed) {
  const Guest& g = GUESTS[i];
  float in = t - g.come * B;
  if (in < 0) return;
  float pop = springy(in / .5f), out = glide(t, 13.6f, 14.3f);
  bool dancing = t > 10 * B && t < TOSS, helps = i == 2 || i == 3;
  float beatAt = frac(t / B - g.late), h = dancing ? arc01(beatAt * 1.35f) * (i == 4 ? 10 : 7) : 0;
  if (t < 10 * B && in > .5f) h = 4 * arc01(beatAt * 1.6f);
  h += 9 * arc01((landed - .02f - g.late * .12f) / .4f);  // the floor shakes
  if (t > PUFF + .9f && t < 13.6f) h = 5 * arc01(beatAt * 1.6f);
  float x = g.x, y = g.y, r = g.r;
  // Two of them get under him to throw him.
  float under = helps ? beat(t, TOSS - .5f, TOSS - .1f, LAND - .75f, LAND - .35f) : 0;
  x += under * (120 + (i == 2 ? -31 : 31) - x);
  float n = 0;
  for (int k = 0; k < 4; k++) n += beat(t, TOSS + k * B - .16f, TOSS + k * B - .05f, TOSS + k * B, TOSS + k * B + .10f);
  float sq = 1 - .22f * n * (helps ? 1 : .4f) + .010f * h - .10f * (dancing && beatAt > .8f ? 1 : 0);
  // The silly one falls out of the wings upside down, and later wears a hat that is much too big.
  bool silly = g.extra == SILLY, hidden = silly && t > PUFF + .72f;
  float roll = silly ? 3.14f * (1 - glide(in, .9f, 1.25f)) + (dancing ? .5f * sinf(turn(t, 2 * B)) : 0) : .12f * sinf(turn(t + g.late, 2 * B));
  if (silly) h += 11 * arc01((in - .9f) / .35f);
  y += (1 - pop) * (r * 2 + 12) + 60 * out;
  oval(x, g.y + 1 + 60 * out, r * (1.02f - .012f * h) * pop, r * .24f, hex(0x1A0E22), 0, 120);
  if (hidden) x += 7 * sinf(turn(t - PUFF, 1.1f));
  float cy = y - r * sq - h, cs = cosf(roll), sn = sinf(roll);
  auto at = [&](float px, float py) -> Pt { return {x + (px * cs - py * sn) * r, cy + (px * sn + py * cs) * r * sq}; };
  float far = i < 2 ? .45f : 0;  // the light doesn't reach them all
  auto shade = [&](uint32_t c) { return mix(hex(c), hex(0x35183A), al(far)); };
  ball(cam.x(x), cam.y(cy), cam.s(r * (2 - sq)), cam.s(r * sq), shade(0xFFB65C), shade(0xF07E32), shade(0xB4431E), shade(0xD8602A));
  Pt l1 = at(.30f, -1.10f), l2 = at(-.24f, -1.05f);
  oval(l1.x, l1.y, r * .42f, r * .20f, shade(0x6EC249), roll - .35f);
  oval(l2.x, l2.y, r * .28f, r * .15f, shade(0x3F8F3A), roll + .5f);
  if (hidden) return;
  float ex = lookX * .16f, ey = lookY * .14f;
  bool laugh = !wow && (dancing || landed > 0) && i != 1, shut = frac(t * .31f + i * .23f) < .05f;
  for (int s = -1; s <= 1; s += 2) {
    Pt e = at(s * .36f + ex, -.06f + ey);
    if (laugh || shut) {  // ^ ^
      float w = r * .19f, up = shut ? 0 : r * .20f, th = r * .13f;
      auto off = [&](float px, float py) -> Pt { return {e.x + px * cs - py * sn, e.y + px * sn + py * cs}; };
      Pt q[6] = {off(-w, up * .5f), off(0, -up * .6f), off(w, up * .5f), off(w * .8f, up * .5f + th), off(0, -up * .6f + th * 1.3f), off(-w * .8f, up * .5f + th)};
      shape(q, 6, INK);
    }
    else {
      oval(e.x, e.y, r * .13f, r * (wow ? .25f : .21f), INK, roll);
      dot(e.x - r * .03f, e.y - r * .08f, r * .055f, CREAM);
    }
    if (g.extra == GLASSES) arc(cam.x(e.x), cam.y(e.y), cam.s(r * .27f), cam.s(r * .36f), 0, 360, CREAM);
  }
  Pt m = at(ex, .34f + ey);
  if (g.extra == BLOWER) {  // toot, on every second beat
    float len = r * (.35f + 1.1f * (dancing || landed > .2f ? smooth(arc01(frac(t / (2 * B)) * 1.8f)) : 0));
    stick(m.x, m.y, m.x - len, m.y - len * .2f, r * .26f, CORAL);
    dot(m.x - len, m.y - len * .2f - r * .07f, r * .20f, GOLD);
  } else if (wow || laugh) oval(m.x, m.y, r * .15f, r * (wow ? .17f : .13f), hex(0x6A1C1C), roll);
  else curve(cam.x(m.x), cam.y(m.y), cam.s(r * .34f), cam.s(r * .10f), cam.s(r * .10f), INK, roll);
  Pt top = at(0, -.92f);
  if (g.extra == HAT) hat(top.x, top.y, r * .5f, r * 1.0f, roll + .1f, SKY, CREAM);
  if (g.extra == BOW) { Pt a[3] = {at(-.45f, -1.15f), at(-.45f, -.70f), at(0, -.92f)}, b[3] = {at(.45f, -1.15f), at(.45f, -.70f), at(0, -.92f)}; shape(a, 3, PINK); shape(b, 3, PINK); dot(top.x, top.y, r * .13f, CREAM); }
}

void bunting(float t, float landed, float beatNow, float up) {
  static const struct { float x0, y0, x1, y1, sag, at; } ROPE[2] = {{-8, 46, 120, 56, 27, 4 * B}, {120, 56, 248, 46, 27, 4.5f * B}};
  int c = 0;
  float hang = 56 - 80 * (1 - springy((t - 4 * B) / .7f)) - 90 * glide(t, 13.4f, 14.1f);
  hang -= .75f * fmaxf(0, up - 16);  // he takes the middle of it up with him
  if (t > 4 * B) stick(120, -4, 120, hang, 1.8f, hex(0xE8D8C0));
  for (const auto& r : ROPE) {
    float in = t - r.at;
    if (in < 0) { c += 5; continue; }
    float drop = -80 * (1 - springy(in / .7f)) - 90 * glide(t, 13.4f, 14.1f);
    float swing = .30f * after(in - .1f, 9, .7f) + .42f * after(landed, 9.5f, .55f) + .07f * beatNow;
    auto on = [&](float u) -> Pt { return {lerpf(r.x0, r.x1, u) + 8 * swing, lerpf(r.y0, r.y1, u) - .75f * fmaxf(0, up - 16) * (r.x0 < 0 ? u : 1 - u) + r.sag * 4 * u * (1 - u) * (1 + .12f * after(landed, 12, .8f)) + drop}; };
    Pt was = on(0);
    for (int i = 1; i <= 5; i++) { Pt p = on(i / 5.f); stick(was.x, was.y, p.x, p.y, 1.8f, hex(0xE8D8C0)); was = p; }
    for (int i = 0; i < 5; i++, c++) {
      float u = .15f + i * .175f, a = swing * (1 + .25f * (i & 1)) + (r.y1 - r.y0) * .0008f;
      Pt p = on(u);
      Pt f[3] = {{p.x - 9, p.y - (r.y1 - r.y0) * .05f}, {p.x + 9, p.y + (r.y1 - r.y0) * .05f}, {p.x + 21 * sinf(a), p.y + 21 * cosf(a)}};
      shape(f, 3, COLOURS[c % 5]);
    }
  }
}
}  // namespace

namespace party {
void draw(uint32_t age, uint32_t now, float env, bool work) {
  float t = age * .001f, far = smooth(env) * beat(t, .45f, 1.15f, 13.1f, 14.2f);
  hurry = work;
  cam.set(120, 136, .34f, far);
  float beats = t / B, pulse = arc01(frac(beats) * 1.3f), side = sinf(turn(t, 4 * B));
  float landed = t - LAND, spot = glide(t, 2 * B, 2 * B + .18f), out = 1 - glide(t, 13.2f, 14.0f);
  bool dancing = t > 10 * B && t < TOSS;

  // ---- The room ----
  float warm = spot * (.55f + .45f * glide(t, 4 * B, 10 * B));
  backdrop(mix(hex(0x0D0816), hex(0x2A1436), al(warm)), mix(hex(0x1A1024), hex(0x5A2C4C), al(warm)));
  pattern = lights;
  // The beams turn on the beat and then rest, or the whole wall would have to be sent every time.
  float over = glide(frac(beats), 0, .3f), swing = 0;
  if (dancing) swing = 12 * ((int)beats & 1 ? 2 * over - 1 : 1 - 2 * over) * glide(t, 10 * B, 10.3f * B) * (1 - glide(t, TOSS - .3f, TOSS));
  swing = floorf(swing);
  float gather = glide(t, TOSS - .2f, TOSS + .4f) * (1 - glide(t, LAND, LAND + .5f));
  beams[0] = {120, 120, .36f * spot * out, hex(0xFFD08A)};
  beams[1] = {64 - 20 * gather, 44 + swing + 20 * gather, .22f * glide(t, 5 * B, 5.4f * B) * out, PINK};
  beams[2] = {176 + 20 * gather, 196 + swing - 20 * gather, .22f * glide(t, 6 * B, 6.4f * B) * out, SKY};
  aim();
  hill(120, 164, 700, mix(hex(0x1C1122), hex(0x6E3340), al(warm)));
  flat(120, 180, 60, 12, hex(0xFFD694), .42f * spot * out, 0);

  // ---- Him ----
  float up = 0, squash = 0;
  static const float HIGH[4] = {13, 22, 32, 58};
  for (int i = 0; i < 4; i++) {
    float at = TOSS + i * B, len = i == 3 ? LAND - FLY : B * .92f, u = (t - at) / len;
    float a = arc01(u);
    if (i == 3) a = powf(a, .72f);  // he hangs up there for a moment
    up += HIGH[i] * a;
    squash += beat(t, at - .15f, at - .04f, at, at + .10f) * (i == 3 ? 1 : .6f);
  }
  if (dancing) up += 11 * pulse;
  float hit = after(landed, 15, 1.4f), flying = beat(t, FLY, FLY + .15f, LAND - .1f, LAND);
  float shock = beat(t, 2 * B + .12f, 2 * B + .24f, 3.6f * B, 4 * B);
  float hatOver = beat(t, LAND, LAND + .07f, PUFF + .08f, PUFF + .16f), blow = beat(t, PUFF - .12f, PUFF, PUFF + .22f, PUFF + .4f), breath = beat(t, PUFF - .55f, PUFF - .2f, PUFF - .14f, PUFF);
  float pant = beat(t, PUFF + .5f, PUFF + .7f, 13.4f, 13.7f), hatAt = t - (9.2f * B);
  // He looks at every guest that comes.
  static const float LOOK[6] = {-13, 13, -17, 17, -13, 13};
  float gx = 0, gy = 0;
  for (int i = 0; i < 6; i++) {
    float in = beat(t, GUESTS[i].come * B + .05f, GUESTS[i].come * B + .16f, GUESTS[i].come * B + .42f, GUESTS[i].come * B + .56f);
    gx += LOOK[i] * in; gy += (i > 3 ? 11 : 5) * in;
  }
  Him h;
  h.up = up;
  h.a.gx = gx + (dancing ? 7 * side : 0);
  h.a.gy = 2 + gy - 15 * beat(t, 4 * B, 4 * B + .15f, 4.9f * B, 5.1f * B) + 9 * flying;
  h.yaw = gx * .014f + (dancing ? .16f * side : 0);
  h.a.allowBlink = t > 5 * B && t < TOSS;
  float proud = glide(t, 9.6f * B, 10 * B) * (1 - glide(t, TOSS - .3f, TOSS));
  h.a.smile = .25f + .5f * glide(t, 4 * B, 6 * B) + .2f * proud;
  h.a.mouthO = 8 * shock + 5 * beat(t, 4 * B + .1f, 4 * B + .25f, 5 * B, 5 * B + .2f) + 6 * hatOver * (1 - breath) + 5 * breath + 9 * blow;
  h.a.hScale = 1 + .22f * shock + .08f * beat(t, 4 * B, 4.3f * B, 5 * B, 5.3f * B);
  h.a.blush = .25f + .5f * glide(t, 5 * B, 9 * B);
  h.a.glintBoost = 1 + .5f * spot;
  if (t > 2 * B + .5f && t < 2 * B + .6f) h.a.shape = 5;                      // blink
  if (t > 2 * B + .72f && t < 2 * B + .82f) h.a.shape = 5;                    // and again
  if (dancing && frac(beats / 4) > .5f) h.a.shape = 1, h.a.jaw = 15;
  if (t > TOSS && t < FLY) h.a.jaw = 12 + 6 * pulse, h.a.hScale = 1.12f, h.a.shape = 0;
  if (flying > .5f) h.a.jaw = 21, h.a.smile = 1, h.a.shape = t < FLY + .35f ? 0 : 1, h.a.hScale = 1.15f;
  if (pant > .2f) h.a.shape = t < 13.0f ? 1 : -1, h.a.jaw = 9 + 6 * fabsf(sinf(turn(t, .62f))), h.a.tongue = .8f * pant;
  h.a.roll = (dancing ? .13f * sinf(turn(t, 2 * B)) : 0) + .20f * flying * sinf(turn(t - FLY, 1.35f)) + .12f * hatOver * sinf(turn(t - LAND, .5f));
  float sway = .02f * sinf(turn(t, 2.2f)) + .06f * pant * sinf(turn(t, .31f));
  h.ky = 1 - .24f * squash - .27f * hit + .10f * flying * arc01((t - FLY) / .5f) + .05f * breath - .05f * blow + sway - (dancing ? .11f * (1 - pulse) : 0) + .07f * shock;
  h.kx = 1 + .14f * squash + .16f * hit - .05f * flying * arc01((t - FLY) / .5f) + .08f * breath - sway * .6f + (dancing ? .06f * (1 - pulse) : 0);
  h.perk = .4f * shock + .3f * flying - .3f * hit;
  h.wag = .12f * (dancing ? side : 0);
  h.night = hex(0x0E0818);
  h.dark = (.72f - .66f * spot) * glide(t, .4f, .9f) * out;
  h.a.warmGlow = .28f * spot * out;
  h.light = hex(0xFFE0A0);
  h.lit = .42f * spot * out;
  // His shadow stays on the floor and gets small and weak when he is up there.
  shadow(120, 178, (42 + 6 * squash) * (1 - up * .0065f), 8 * (1 - up * .0065f), hex(0x1A0A1C), .80f * (1 - up * .008f));
  him(h, now, work ? 0 : env * fminf(glide(t, 0, .3f), 1 - glide(t, 14.2f, 14.5f)), nullptr);

  static const char WORDS[] = "Big one done!";
  float first = 1 - glide(t, .42f, .58f);
  if (first > .03f && !work) text(FONT_M, 120, 189, WORDS, INK, CENTER, al(first * glide(t, 0, .2f)));
  if (cam.k > .985f) return;

  bunting(t, landed, dancing ? side : 0, up);
  bool wow = t > FLY - .1f && t < LAND + .1f;
  auto crowd = [&](int from, int to) {
    for (int i = from; i < to; i++) {
      float dx = clampf((120 - GUESTS[i].x) * .03f, -1, 1), dy = clampf((136 - up - GUESTS[i].y) * .012f, -1.3f, .4f);
      guest(i, t, dx, dy, wow, landed);
    }
  };
  crowd(0, 4);

  // ---- The hat ----
  if (hatAt > 0 && t < 14.2f) {
    const float TOP = 136 + 40 * (1 - h.ky) - 38 * h.ky - up;
    float x = 120, y = TOP + 2, tilt = .16f + h.a.roll * .7f, size = 1;
    if (hatAt < .62f) {  // somebody throws it to him
      float u = hatAt / .62f;
      x = lerpf(222, 120, u); y = lerpf(150, TOP + 2, u) - 62 * arc01(u); tilt += 6.28f * (1 - u);
    }
    y -= 10 * flying * arc01((t - FLY - .3f) / .95f);  // it's lighter than he is
    y += (27 + 3 * fabsf(hit)) * hatOver;
    if (hatOver > .1f) tilt = lerpf(tilt, -.22f, hatOver);
    float go = clampf((t - PUFF - .12f) / .62f, 0, 1);
    if (go > 0) {
      x = lerpf(120, GUESTS[4].x, go); y = lerpf(TOP + 10, GUESTS[4].y - 5, go) - 66 * arc01(go); tilt = -6.28f * go; size = 1 + .12f * go;
    }
    if (go >= 1) x += 7 * sinf(turn(t - PUFF, 1.1f)), y += 60 * glide(t, 13.6f, 14.3f) - 3 * pulse, tilt = .10f * sinf(turn(t, .55f));
    if (go >= 1) crowd(4, 5);
    hat(x, y, 19 * size + 9 * hatOver, 34 * size, tilt, CORAL, CREAM);
    if (go < 1) crowd(4, 5);
  } else crowd(4, 5);
  crowd(5, 6);

  // ---- Confetti, from two cannons ----
  float c = t - FLY - .28f;
  if (c > 0 && c < 3.6f)
    for (int i = 0; i < 26; i++) {
      float d = c - i % 5 * .035f, s = i & 1 ? 1 : -1;
      if (d <= 0) continue;
      float slow = 1 - expf(-2.6f * d), x = 120 + s * (128 - (26 + i * 37 % 96) * slow) + 6 * sinf(d * 3 + i), y = 196 - (120 + i * 53 % 92) * slow + 30 * d * d * (.8f + i % 3 * .2f);
      if (y > 205 || (y > 120 && d < .05f)) continue;
      float ca = cosf(d * 3 + i) * 3.2f, sa = sinf(d * 3 + i) * 3.2f, th = .3f + .55f * fabsf(cosf(d * 5 + i));
      Pt q[4] = {{x - ca + sa * th, y - sa - ca * th}, {x + ca + sa * th, y + sa - ca * th}, {x + ca - sa * th, y + sa + ca * th}, {x - ca - sa * th, y - sa + ca * th}};
      shape(q, 4, COLOURS[i % 5]);
    }
  if (landed > 0 && landed < .4f)
    for (int s = -1; s <= 1; s += 2) dot(120 + s * (46 + 50 * landed), 176 - 8 * landed, 6 * (1 - landed / .4f), hex(0xE8C0A0), 130);
  float words = beat(t, 10 * B, 10 * B + .3f, TOSS - .4f, TOSS - .1f) + beat(t, PUFF + .6f, PUFF + .8f, 13.2f, 13.5f);
  if (words > .03f && !work) {
    text(FONT_M, 120, 34 + 1.5f, WORDS, hex(0x1A0A1C), CENTER, al(words * .6f));
    text(FONT_M, 120, 34, WORDS, CREAM, CENTER, al(words));
  }
}
}  // namespace party
