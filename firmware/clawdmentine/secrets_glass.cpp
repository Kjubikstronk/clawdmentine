// Two of his secrets, both drawn by Antigravity: the glass check and the fireflies.
#include "secret_scenes.h"

#ifdef __riscv
#define NOINL __attribute__((noinline))
#else
#define NOINL
#endif

namespace secrets {
namespace {
NOINL float bump(float t, float a, float b) {
  if (t <= a || t >= b) return 0.0f;
  return sinf((t - a) / (b - a) * 3.1415926f);
}

const uint16_t INK = hex(0x1E1310), CREAM = hex(0xFFF6EC);
const uint16_t FROST = hex(0xF0F7FC), FROST_EDGE = hex(0xCBE0EE), GLASS_HI = hex(0xFFFFFF);
const uint16_t MOON_RIM = hex(0xD9C98C), MOON_DISC = hex(0xFFF3C2), MOON_CRAT = hex(0xE9D89C), MOON_HALO = hex(0x9A93C8);
const uint16_t FF_CORE = hex(0xFFFEE8), FF_BODY = hex(0xFFE95C), FF_HALO = hex(0xFFE048), FF_WING = hex(0xE8F6FF);

// ============================================================================
// SECRET 1: GLASS CHECK ("Just checking!") — 14.0 s
// 0.0-0.8:   normal rest -> blink stops, eyes lock straight onto viewer
// 0.8-3.1:   smooth eerie cool twilight + slow close-up lean against the glass (1.0 -> 1.28x)
// 3.1-4.8:   two soft forehead knocks on the glass with concentric ripple rings
// 4.8-8.6:   exhales smooth frosted breath-condensation onto lens; "Hey." ... "Still there?"
// 8.6-11.1:  snaps into bashful warm blush, squishes cheek side-to-side TWICE wiping frost clean!
// 11.1-12.7: proud happy ^ ^ grin + "Just checking!"
// 12.7-14.0: leans smoothly back to 1.0x rest, innocent blink
// ============================================================================
static float glassBackdropEnv = 0.0f;

NOINL void paintGlassBackdrop() {
  int maxK = (int)(16.0f * glassBackdropEnv);  // 0..16 out of 32 (~50% edge vignette)
  if (maxK < 1) return;
  const uint32_t M = 0x07E0F81Fu;
  const uint32_t tint = (hex(0x162234) | ((uint32_t)hex(0x162234) << 16)) & M;
  int x0 = 74, x1 = 120;
  for (int dy = 0; dy < 120; dy++) {
    int dy2 = dy * dy;
    while (x0 > 0 && x0 * x0 + dy2 > 5476) x0--;
    while (x1 > 0 && x1 * x1 + dy2 > 14400) x1--;
    uint16_t* r[2] = {fb + (119 - dy) * W, fb + (120 + dy) * W};
    for (int dx = x0; dx < x1; dx++) {
      int t = (dx * dx + dy2 - 5476) >> 5;
      uint32_t k = ((uint32_t)(t * t) * (uint32_t)maxK) >> 16;
      if (!k) continue;
      if (k > 18u) k = 18u;
      uint32_t add = tint * k, keep = 32u - k;
      for (int j = 0; j < 2; j++) {
        for (int s = 0; s < 2; s++) {
          uint16_t& px = r[j][s ? 120 + dx : 119 - dx];
          uint32_t v = ((((px | ((uint32_t)px << 16)) & M) * keep + add) >> 5) & M;
          px = (uint16_t)(v | (v >> 16));
        }
      }
    }
  }
}

// Progress of his two squeaky cheek-wipes (t = 9.15..11.00): returns cheek X (-1..1) and cleared 0..1.
NOINL void wipeState(float t, float& wipeX, float& clearP) {
  wipeX = 0.0f;
  clearP = 0.0f;
  if (t < 9.15f) return;
  if (t < 10.10f) {
    float u = smooth((t - 9.15f) / 0.95f);
    wipeX = -1.0f + 2.0f * u;
    clearP = 0.54f * u;
  } else if (t < 11.00f) {
    float u = smooth((t - 10.10f) / 0.90f);
    wipeX = 1.0f - 2.0f * u;
    clearP = 0.54f + 0.46f * u;
  } else {
    clearP = 1.0f;
  }
}

NOINL void poseGlassCheck(float t, float env, float& cy, float& scale, Mood& mood) {
  float lean = beat(t, 0.85f, 3.05f, 11.75f, 13.55f);
  float eerie = beat(t, 0.90f, 2.50f, 8.40f, 9.05f);
  float knock1 = bump(t, 3.25f, 3.68f);
  float knock2 = bump(t, 4.05f, 4.48f);
  float knocks = knock1 + knock2;
  float exhale = beat(t, 4.75f, 5.05f, 5.55f, 5.95f);
  float snap = beat(t, 8.60f, 8.82f, 9.15f, 9.35f);
  float wipeEnv = beat(t, 9.12f, 9.28f, 10.90f, 11.12f);
  float grin = beat(t, 10.95f, 11.20f, 12.65f, 13.25f);
  float wipeX = 0, clearP = 0;
  wipeState(t, wipeX, clearP);

  mood = M_NEUTRAL;
  cy = 108.0f + (5.0f * lean + 18.0f * wipeEnv) * env;
  scale = 1.0f + (0.27f * lean + 0.05f * knocks) * env;

  face::Act a;
  a.amount = beat(t, 0.25f, 0.65f, 13.30f, 13.85f) * env;
  a.allowBlink = (t < 0.55f || t > 12.75f);
  a.coolTint = 0.70f * eerie;
  a.glossDim = 0.48f * eerie;
  a.warmGlow = 0.26f * grin;

  // Dead-still curious stare -> slow head tilt while reading you -> bashful snap -> cheek scrub -> proud grin!
  float tiltWatch = 0.085f * sinf((t - 5.2f) * 1.15f) * beat(t, 5.20f, 5.80f, 8.20f, 8.65f);
  a.roll = tiltWatch + 0.24f * wipeX * wipeEnv + 0.06f * sinf((t - 11.0f) * 5.2f) * grin;
  a.offsetX = 28.0f * wipeX * wipeEnv + (knock1 ? 1.8f * sinf(t * 60.0f) : 0.0f);
  a.bounceY = -3.0f * knocks + 5.0f * fabsf(wipeX) * wipeEnv - 6.0f * bump(t, 10.95f, 11.55f);
  a.stretch = 1.0f - 0.09f * knocks + 0.10f * snap - 0.12f * wipeEnv + 0.10f * bump(t, 10.95f, 11.45f);

  // Eyes: focused close-up (never angry — no slanted lids!), clean surprised snap, squished > < wipe, happy ^ ^ grin!
  a.gx = (t > 5.0f && t < 8.6f) ? 1.5f * sinf((t - 5.0f) * 0.9f) : 0.0f;
  a.gy = (exhale > 0.1f) ? 4.0f * exhale : -3.5f * lean * (1.0f - wipeEnv);
  a.wScale = 1.0f - 0.13f * eerie + 0.09f * snap;
  a.hScale = 1.0f - 0.07f * eerie + 0.10f * snap;
  a.glintBoost = 0.72f * eerie + (1.0f - eerie) * (1.0f + 0.45f * (snap + grin));

  if (wipeEnv > 0.45f) a.shape = 4;       // cute squished > < while scrubbing his cheek on the glass!
  else if (grin > 0.45f) a.shape = 1;     // bright happy ^ ^ grin!

  // Subtle curious 'o' mouth during knocks & exhale, rosy blush on snap/wipe/grin!
  a.smile = (1.0f - eerie) * (0.20f + 0.72f * grin + 0.35f * wipeEnv) + 0.04f * eerie;
  a.mouthO = 3.2f * knocks + 6.0f * exhale + 4.8f * snap;
  a.blush = 0.05f * eerie + 0.95f * fmaxf(fmaxf(snap, wipeEnv), grin * 0.85f);

  // Crown leaf reacts physically: perked while peering, bounces on knock, flops during squeaky cheek-scrub!
  a.leafExtra = 0.20f * eerie - 0.22f * knocks + 0.32f * snap + 0.30f * grin;
  a.leafWag = 0.42f * wipeX * wipeEnv + 0.14f * sinf(t * 7.0f) * grin;

  face::act(a);
  glassBackdropEnv = eerie * env;
  if (glassBackdropEnv > 0.02f) face::backdrop(paintGlassBackdrop);
}

NOINL void drawGlassCheck(float t, float env) {
  if (env <= 0.02f) return;

  // 1. Two glass-knock ripple rings (t = 3.35 & 4.15): concentric pale-ice arcs expanding across lens!
  for (int k = 0; k < 2; k++) {
    float tk = t - (k ? 4.15f : 3.35f);
    if (tk > 0.0f && tk < 0.85f) {
      float u = tk / 0.85f;
      float r = 10.0f + 86.0f * (1.0f - (1.0f - u) * (1.0f - u));
      float a = (1.0f - u) * (1.0f - u) * env;
      arc(120, 112, r - 3.6f, r, 0, 360, GLASS_HI, al(0.78f * a));
      if (u > 0.14f) {
        float r2 = r * 0.64f;
        arc(120, 112, r2 - 2.0f, r2, 0, 360, FROST, al(0.45f * a));
      }
      if (tk < 0.22f) circle(120, 112, 7.0f * (1.0f - tk / 0.22f), GLASS_HI, al(0.82f * env));
    }
  }

  // 2. Smooth layered breath-condensation mist (ZERO Venn-diagram seams — just 3 feathered ellipses!)
  //    Clears dynamically as his cheek scrubs across twice (t = 9.15 .. 11.00).
  float fogGrow = ramp(t, 4.90f, 5.65f);
  float wipeX = 0, clearP = 0;
  wipeState(t, wipeX, clearP);
  float remain = 1.0f - clearP;
  if (fogGrow > 0.02f && remain > 0.04f) {
    float fb = fogGrow * env;
    float sc = (0.42f + 0.58f * fb) * (0.35f + 0.65f * remain);
    // Mist shifts slightly opposite the active wipe direction as he scrubs it away!
    float mx = 120.0f + (clearP > 0.0f ? (clearP < 0.54f ? 18.0f * clearP : -22.0f * (clearP - 0.54f)) : 0.0f);
    float my = 171.0f;
    float ma = fb * (0.35f + 0.65f * remain);
    static const struct { uint8_t rx, ry, a; uint16_t c; } MIST[3] = {
      {84, 32, 71, FROST_EDGE}, {74, 28, 173, FROST}, {56, 20, 115, GLASS_HI}
    };
    for (int i = 0; i < 3; i++)
      ellipse(mx, my - (i == 2), MIST[i].rx * sc, MIST[i].ry * sc, MIST[i].c, 0, (uint8_t)(MIST[i].a * ma));

    // 7 glossy condensation beads glistening on the misty glass (2 slowly roll downward!)
    if (remain > 0.22f) {
      static const int8_t DX[7] = {-62, -38, -14,  18,  44,  62,  -4};
      static const int8_t DY[7] = { -6,  14, -14,  16, -10,   6,  19};
      float dFade = fb * ((remain - 0.22f) / 0.78f);
      float drip = clampf((t - 5.4f) * 1.5f, 0.0f, 7.0f);
      for (int i = 0; i < 7; i++) {
        float x = mx + DX[i] * sc, y = my + DY[i] * sc + drip * (i == 1 || i == 3 ? 0.9f : 0.25f);
        float r = (i % 2 ? 2.6f : 1.9f) * (0.6f + 0.4f * sc);
        circle(x, y + 0.6f, r + 0.5f, FROST_EDGE, al(0.65f * dFade));
        circle(x - 0.5f, y - 0.5f, r * 0.55f, GLASS_HI, al(0.95f * dFade));
      }
    }
  }

  // 3. Squeaky-clean comic motion marks & glass glints during his cheek-scrub!
  if (t > 9.20f && t < 11.45f) {
    float wEnv = beat(t, 9.20f, 9.38f, 10.82f, 11.00f) * env;
    if (wEnv > 0.08f) {
      float side = (t < 10.10f) ? -1.0f : 1.0f;
      float sx = 120.0f + wipeX * 26.0f + side * 66.0f;
      line(sx, 146, sx + side * 8.0f, 140, 2.8f, GLASS_HI, al(0.85f * wEnv));
      line(sx + side * 2.0f, 158, sx + side * 11.0f, 157, 2.8f, GLASS_HI, al(0.85f * wEnv));
    }
    static const int8_t SX[3] = {-52, 4, 52};
    static const uint8_t SY[3] = {158, 174, 156};
    static const float ST[3] = {9.45f, 9.95f, 10.45f};
    for (int i = 0; i < 3; i++) {
      float p = bump(t, ST[i], ST[i] + 0.78f) * env;
      if (p > 0.08f) sparkle(120.0f + SX[i], SY[i], 10.5f * p, GLASS_HI, t * 2.6f + i, al(0.95f * p));
    }
  }

  // 4. Bold FONT_M words traced in the frost ("Hey." -> "Still there?") + "Just checking!"
  if (env > 0.72f) {
    float tEnv = (env - 0.72f) / 0.28f;
    static const struct { float a, b, c, d, y; const char* s; } W[3] = {
      {5.45f, 5.80f, 6.45f, 6.80f, 171, "Hey."},
      {6.85f, 7.20f, 8.45f, 8.90f, 171, "Still there?"},
      {11.05f, 11.35f, 12.60f, 13.05f, 186, "Just checking!"}
    };
    for (int i = 0; i < 3; i++) {
      float a = beat(t, W[i].a, W[i].b, W[i].c, W[i].d) * tEnv;
      float rise = i == 2 ? 7.0f * (1.0f - smooth((t - 11.05f) / 0.30f)) : 0.0f;
      if (a > 0.04f) text(FONT_M, 120, W[i].y + rise, W[i].s, INK, CENTER, al(a));
    }
  }
}

// ============================================================================
// SECRET 2: FULL MOON FIREFLY — 15.0 s (purely sweet, dim & quiet-hours safe!)
// 0.0-1.8:  velvet moonrise in upper-left sky + staggered quiet stars
// 1.8-4.8:  golden firefly with fluttering wings & stardust trail loops gracefully in; eyes track it
// 4.8-7.9:  lands RIGHT on his green crown leaf tip! Leaf dips with spring bounce; cross-eyed wonder!
// 7.9-12.0: takes off (leaf springs up!) + 3 companion fireflies orbit cleanly around him (eyes stay free!)
// 12.0-15.0: gentle farewell drift up into the full moon beam -> smooth glide back to rest
// ============================================================================
static float moonSkyEnv = 0.0f;
static float moonTime = 0.0f;
static bool moonQuiet = false;

NOINL void paintMoonBackdrop() {
  if (moonSkyEnv <= 0.02f) return;
  float dimK = moonQuiet ? 0.88f : 1.0f;
  float rise = smooth(clampf(moonSkyEnv * 1.15f, 0.0f, 1.0f));
  float mx = 52.0f + 11.0f * rise;
  float my = 84.0f - 25.0f * rise;
  float r = 19.5f * (0.74f + 0.26f * rise), rk = r / 19.5f;

  // Unified honey-cream full moon matching High Tide (lavender halo + warm rim + butter-cream face)
  circle(mx, my, r + 6.5f, MOON_HALO, al(0.36f * moonSkyEnv * dimK));
  circle(mx, my, r, MOON_RIM, al(0.95f * moonSkyEnv * dimK));
  circle(mx - 1.3f * rk, my - 1.3f * rk, r - 1.7f * rk, MOON_DISC, al(0.96f * moonSkyEnv * dimK));
  uint8_t ca = al(0.88f * moonSkyEnv * dimK);
  static const int8_t CR[3][3] = {{-6, -6, 4}, {7, -4, 3}, {2, 7, 2}};
  for (int i = 0; i < 3; i++)
    circle(mx + CR[i][0] * rk, my + CR[i][1] * rk, CR[i][2] * rk, MOON_CRAT, ca);

  // 7 gentle stars waking up around the upper dome at independent paces
  static const int8_t SX[7] = {-78, -22, 18, 66, 86, -88, 42};
  static const int8_t SY[7] = {-24, -84, -88, -68, -28, 12, -82};
  for (int i = 0; i < 7; i++) {
    float tw = 0.45f + 0.55f * sinf(moonTime * (1.7f + i * 0.37f) + i * 1.9f);
    float sx = 120.0f + SX[i], sy = 120.0f + SY[i];
    float sr = (i % 3 == 0 ? 3.8f : 2.2f) * (0.7f + 0.3f * tw) * moonSkyEnv;
    uint8_t sa = al((0.40f + 0.55f * tw) * moonSkyEnv * dimK);
    if (i % 3 == 0) sparkle(sx, sy, sr, CREAM, moonTime * 0.25f + i, sa);
    else circle(sx, sy, sr * 0.7f, CREAM, sa);
  }
}

// Leaf tip dip spring when the firefly lands at t = 4.85 and lifts off at t = 7.85
NOINL float leafDipOffset(float t) {
  float hold = beat(t, 4.78f, 5.05f, 7.65f, 7.98f);
  float landBounce = (t > 4.82f && t < 6.0f) ? expf(-(t - 4.82f) * 4.5f) * sinf((t - 4.82f) * 15.0f) * 0.26f : 0.0f;
  float liftBounce = (t > 7.82f && t < 9.0f) ? expf(-(t - 7.82f) * 4.5f) * sinf((t - 7.82f) * 14.0f) * 0.28f : 0.0f;
  return -0.82f * hold - landBounce + liftBounce;
}

// Exact screen coordinates of the hero firefly at time t (in seconds).
// Matches face.cpp's right crown leaf tip while perched (t = 4.85 .. 7.80), and stays clear of eyes!
NOINL Pt heroFireflyPos(float t, float leafTipX, float leafTipY) {
  if (t < 4.85f) {
    float u = clampf((t - 1.80f) / 3.05f, 0.0f, 1.0f);
    float s = smooth(u);
    // Graceful loop entering from right rim -> arcing high-right -> landing softly on leaf tip!
    float x = 222.0f + (leafTipX - 222.0f) * s + 18.0f * sinf(u * 6.283f) * (1.0f - s);
    float y = 136.0f + (leafTipY - 136.0f) * s - 28.0f * sinf(u * 3.1416f) * (1.0f - s * 0.45f);
    return {x, y};
  }
  if (t < 7.85f) {
    float bob = 0.7f * sinf((t - 4.85f) * 4.2f);
    return {leafTipX, leafTipY - 3.2f + bob};
  }
  if (t < 12.20f) {
    // Wide outer-rim halo arc (100% clear of his shifted right eye!)
    float u = (t - 7.85f) / 4.35f;
    float a = -0.35f + u * 6.60f;
    float blend = smooth(clampf(u / 0.22f, 0.0f, 1.0f));
    float ox = 122.0f + 94.0f * cosf(a);
    float oy = 104.0f + 74.0f * sinf(a);
    return {leafTipX + (ox - leafTipX) * blend, (leafTipY - 3.2f) + (oy - (leafTipY - 3.2f)) * blend};
  }
  // Continuous farewell swoop arcing high above his leaf straight into the full moon!
  float u = clampf((t - 12.20f) / 1.65f, 0.0f, 1.0f);
  float s = smooth(u);
  float x = 216.0f + (64.0f - 216.0f) * s;
  float y = 101.0f + (52.0f - 101.0f) * s - 64.0f * sinf(u * 3.1416f);
  return {x, y};
}

NOINL Pt companionPos(int i, float uu) {
  static const float PHASE[3] = {1.2f, 1.9f, 4.6f};
  float lift = smooth(clampf(uu / 0.22f, 0.0f, 1.0f));
  float exitUp = smooth(clampf((uu - 0.72f) / 0.28f, 0.0f, 1.0f));
  float ang = PHASE[i] + uu * (4.4f + i * 0.6f);
  float ox = 122.0f + (90.0f + i * 3.0f) * cosf(ang);
  float oy = 120.0f + (78.0f + i * 3.0f) * sinf(ang);
  float x = (i == 1 ? 26.0f : 214.0f) * (1.0f - lift) + ox * lift;
  float y = 212.0f * (1.0f - lift) + oy * lift;
  x += (64.0f - x) * exitUp;
  y += (52.0f - y) * exitUp - 60.0f * sinf(exitUp * 3.1416f);
  return {x, y};
}

// Luminous yellow-gold firefly (crisp fluttering wings + bright twinkling lantern tail, zero muddy halo!).
NOINL void oneFirefly(float x, float y, float sc, float t, float phaseOff, bool perched, float alpha) {
  if (alpha <= 0.03f || sc <= 0.05f) return;
  float pulse = perched
                    ? (0.68f + 0.32f * powf(0.5f + 0.5f * sinf((t - 4.85f) * 4.4f), 2.0f))
                    : (0.76f + 0.24f * sinf(t * 5.8f + phaseOff));
  float wingFlap = perched ? (0.14f + 0.12f * sinf(t * 6.0f)) : (0.52f + 0.48f * sinf(t * 28.0f + phaseOff));
  // Crisp bioluminescent sparkle + luminous yellow-gold halo (stays bright yellow on deep indigo!)
  sparkle(x, y + 1.0f * sc, 9.8f * sc * (0.85f + 0.25f * pulse), FF_HALO, t * 1.4f + phaseOff, al(0.55f * alpha * pulse));
  circle(x, y + 1.0f * sc, 6.2f * sc * (0.90f + 0.16f * pulse), FF_BODY, al(0.42f * alpha * pulse));
  // Distinct pale-cyan fluttering wings perched clearly above the tiny thorax
  float wy = y - 3.0f * sc - 1.5f * sc * wingFlap;
  float wrx = 4.4f * sc, wry = (1.5f + 1.0f * wingFlap) * sc;
  for (int s = -1; s <= 1; s += 2)
    ellipse(x + s * 3.8f * sc, wy, wrx, wry, FF_WING, s * (0.42f + 0.34f * wingFlap), al(0.86f * alpha));
  // Tiny dark thorax dot + bright glowing golden lantern tail below!
  circle(x, y - 1.2f * sc, 1.8f * sc, hex(0x3A2616), al(0.92f * alpha));
  circle(x, y + 1.3f * sc, 2.9f * sc, FF_BODY, al(0.98f * alpha));
  circle(x, y + 1.0f * sc, 1.6f * sc, FF_CORE, al(1.00f * alpha));
}

NOINL void poseMoonFirefly(float t, float env, float& cy, float& scale, Mood& mood, bool quietNow) {
  float nightEnv = beat(t, 0.35f, 1.85f, 13.00f, 14.65f);
  float settle   = beat(t, 0.55f, 1.95f, 13.10f, 14.55f);
  float perch    = beat(t, 4.75f, 5.15f, 7.65f, 8.05f);
  float dance    = beat(t, 8.05f, 8.60f, 11.75f, 12.30f);

  mood = M_NEUTRAL;
  float offX = 8.0f * settle;
  cy = 108.0f + 18.0f * settle * env;
  scale = 1.0f - 0.06f * settle * env;

  float dip = leafDipOffset(t);
  float perk = 0.24f * beat(t, 2.0f, 2.6f, 4.7f, 4.9f) + dip + 0.32f * dance;
  float tipX, tipY;
  face::leafTip(tipX, tipY);  // of the last picture
  Pt ff = heroFireflyPos(t, tipX, tipY);

  face::night((quietNow ? 0.34f : 0.78f) * nightEnv * env);

  face::Act a;
  a.amount = beat(t, 0.20f, 0.65f, 14.20f, 14.85f) * env;
  a.offsetX = offX;
  a.glossDim = 0.72f * nightEnv;
  a.allowBlink = (t < 1.8f || t > 12.8f);

  // Eyes track the live firefly smoothly, then look adorably up-right & cross-eyed at his glowing leaf!
  float track = beat(t, 1.85f, 2.30f, 8.35f, 8.75f) + beat(t, 11.85f, 12.25f, 13.55f, 14.00f);
  float dx = clampf((ff.x - (120.0f + offX)) * 0.20f, -15.0f, 15.0f);
  float dy = clampf((ff.y - cy) * 0.20f, -16.0f, 12.0f);
  a.gx = dx * track;
  a.gy = dy * track - 5.0f * dance;
  a.crossEye = 0.48f * perch;

  a.roll = (0.0022f * (ff.x - 120.0f)) * track + 0.09f * sinf((t - 8.1f) * 2.8f) * dance;
  a.bounceY = -3.5f * fabsf(sinf((t - 8.1f) * 2.8f)) * dance;
  a.stretch = 1.0f + 0.05f * sinf((t - 8.1f) * 5.6f) * dance;

  a.wScale = 1.0f + 0.11f * track;
  a.hScale = 1.0f + 0.14f * track;
  a.glintBoost = 1.0f + 0.60f * fmaxf(track, perch);
  if (dance > 0.45f) a.shape = 1;  // radiant happy ^ ^

  a.mouthO = 5.4f * perch;
  a.smile = 0.35f * settle + 0.58f * dance - 0.15f * perch;
  a.blush = 0.25f * settle + 0.62f * perch + 0.68f * dance;

  a.leafExtra = perk;
  a.leafWag = 0.14f * sinf((t - 4.85f) * 9.0f) * bump(t, 4.80f, 5.55f) + 0.16f * sinf((t - 8.1f) * 4.5f) * dance;

  face::act(a);
  moonSkyEnv = nightEnv * env;
  moonTime = t;
  moonQuiet = quietNow;
  if (moonSkyEnv > 0.02f) face::backdrop(paintMoonBackdrop);
}

NOINL void drawMoonFirefly(float t, float env, bool quietNow) {
  if (env <= 0.02f) return;
  float dimK = quietNow ? 0.88f : 1.0f;
  float tipX, tipY;
  face::leafTip(tipX, tipY);  // of the last picture

  // 1. Hero firefly + 5 trailing golden stardust motes
  float heroA = beat(t, 1.75f, 2.15f, 13.25f, 13.85f) * env * dimK;
  if (heroA > 0.03f) {
    bool perched = (t >= 4.82f && t <= 7.85f);
    if (!perched) {
      for (int k = 1; k <= 5; k++) {
        float tk = t - k * 0.11f;
        if (tk < 1.80f) continue;
        Pt tp = heroFireflyPos(tk, tipX, tipY);
        float fade = (1.0f - k * 0.17f) * heroA;
        circle(tp.x, tp.y + k * 0.7f, 2.2f - k * 0.26f, k <= 2 ? FF_CORE : FF_BODY, al(0.82f * fade));
      }
    }
    Pt ff = heroFireflyPos(t, tipX, tipY);
    oneFirefly(ff.x, ff.y, 1.08f, t, 0.0f, perched, heroA);
  }

  // 2. Three companion fireflies orbiting in a wide eye-free halo ring around his head & moon!
  static const float START_T[3] = {8.15f, 8.55f, 9.05f};
  static const float END_T[3]   = {13.15f, 13.45f, 13.70f};
  for (int i = 0; i < 3; i++) {
    float ca = beat(t, START_T[i], START_T[i] + 0.55f, END_T[i] - 0.70f, END_T[i]) * env * dimK;
    if (ca <= 0.03f) continue;
    float u = (t - START_T[i]) / (END_T[i] - START_T[i]);
    for (int k = 1; k <= 3; k++) {
      float uk = u - k * 0.024f;
      if (uk <= 0.0f) continue;
      Pt tp = companionPos(i, uk);
      circle(tp.x, tp.y, 1.9f - k * 0.35f, FF_BODY, al(0.72f * (1.0f - k * 0.24f) * ca));
    }
    Pt p = companionPos(i, u);
    oneFirefly(p.x, p.y, 0.84f + 0.08f * (i % 2), t, i * 1.7f, false, ca);
  }
}

}  // namespace

ScenePose poseGlass(float t, float env) {
  ScenePose p = {108, 1, M_NEUTRAL};
  poseGlassCheck(t, env, p.y, p.scale, p.mood);
  return p;
}
void drawGlass(float t, float env) { drawGlassCheck(t, env); }
ScenePose poseFirefly(float t, float env, bool quiet) {
  ScenePose p = {108, 1, M_NEUTRAL};
  poseMoonFirefly(t, env, p.y, p.scale, p.mood, quiet);
  return p;
}
void drawFirefly(float t, float env, bool quiet) { drawMoonFirefly(t, env, quiet); }
}  // namespace secrets
