#pragma once
#include <stdint.h>
struct Glyph { uint16_t code; uint8_t w, h; int8_t x, y; uint8_t adv; uint32_t off; };
struct Font { const Glyph* glyphs; uint16_t count; const uint8_t* bits; uint8_t cap; };
extern const Font FONT_S, FONT_M, FONT_B, FONT_L, FONT_XL;  // FONT_B: capitals and digits only
