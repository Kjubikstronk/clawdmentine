// Small anti-aliased software renderer. Plain C++, so it also runs on a PC
// (see tools/preview.cpp).
#pragma once
#include <stdint.h>
#include "font.h"

namespace gfx {
constexpr int W = 240, H = 240;
alignas(4) extern uint16_t fb[W * H];  // RGB565
void dim(int level);                   // darkens the whole picture, 256 leaves it as it is
// Turns the finished picture clockwise (-20 to 20) and moves it by up to 8 pixels.
void adjust(int halfDegrees, int right, int down);

struct Pt { float x, y; };
// Shows the finished picture of him as a smaller ball somewhere else: his middle at x, y, and
// kx, ky (below 1) as his size. yaw turns the ball around its upright axis like a real one.
// half: he is cut in half behind his face, so from the back only his rim shows.
// behind paints row y of whatever is around him. tint and shade (0 to 255) darken him.
void place(float x, float y, float kx, float ky, float yaw, bool half, void (*behind)(int y, uint16_t* row),
           uint16_t tint = 0, uint8_t shade = 0);
enum Align { LEFT, CENTER, RIGHT };

constexpr uint16_t hex(uint32_t c) {
  return ((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x001F);
}
uint16_t mix(uint16_t a, uint16_t b, uint8_t t);  // t = 0 gives a, 255 gives b

void clear(uint16_t c);
// Fills the screen with a shaded, dithered ball: light side, middle, shadow, bounced light.
void clearSphere(uint16_t hi, uint16_t mid, uint16_t shd, uint16_t bounce,
                 int lx = 82, int ly = 64, int rad = 122, uint16_t outside = 0);
// The same ball anywhere, any size and squashed, on top of the picture. Smooth edge.
void ball(float cx, float cy, float rx, float ry, uint16_t hi, uint16_t mid, uint16_t shd, uint16_t bounce);
void poly(const Pt* p, int n, uint16_t c, uint8_t alpha = 255);
void roundRect(float cx, float cy, float w, float h, float r, uint16_t c,
               float rot = 0, float clipTop = -999, float clipSlope = 0, uint8_t alpha = 255);
void circle(float cx, float cy, float r, uint16_t c, uint8_t alpha = 255);
void ellipse(float cx, float cy, float rx, float ry, uint16_t c, float rot = 0, uint8_t alpha = 255);
void line(float x0, float y0, float x1, float y1, float width, uint16_t c, uint8_t alpha = 255);
// A tapered curved stroke. arch < 0 bends like ^, arch > 0 like a smile.
void curve(float cx, float cy, float w, float arch, float thick, uint16_t c,
           float rot = 0, uint8_t alpha = 255);
void sparkle(float cx, float cy, float r, uint16_t c, float rot = 0, uint8_t alpha = 255);
// Moves x and y so that a ring of radius r stays in the middle of the glass when adjust() moves
// the picture, or the glass would cut it off on one side. Gives how much smaller it has to be.
// arc() does this by itself for thin rings along the rim around 120, 120.
float onGlass(float& x, float& y, float r);
// Angles are in degrees, clockwise, with 0 at 12 o'clock.
void arc(float cx, float cy, float rIn, float rOut, float a0, float a1, uint16_t c, uint8_t alpha = 255);

int textWidth(const Font& f, const char* utf8);
// y is the vertical centre of the capital letters.
void text(const Font& f, float x, float y, const char* utf8, uint16_t c, Align a = CENTER, uint8_t alpha = 255);
}  // namespace gfx
