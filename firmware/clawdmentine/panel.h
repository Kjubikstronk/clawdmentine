// Sends the finished picture to the display, but only the parts that changed.
#pragma once
#include "gfx.h"

template <class Display>
void present(Display& tft, bool all) {
  constexpr int TILES = 8, TW = gfx::W / TILES;
  constexpr int WINDOW = 38;  // opening a window takes as long as sending about this many pixels
  static uint32_t seen[gfx::H][TILES];
  int lo = 0, hi = -1, rows = 0;  // the block waiting to be sent, in tiles and rows
  auto send = [&](int end) {
    if (!rows) return;
    int x = lo * TW, w = (hi - lo + 1) * TW;
    tft.startWrite();
    tft.setAddrWindow(x, end - rows, w, rows);
    if (w == gfx::W) tft.writePixels(gfx::fb + (end - rows) * gfx::W, (uint32_t)rows * gfx::W);
    else for (int y = end - rows; y < end; y++) tft.writePixels(gfx::fb + y * gfx::W + x, (uint32_t)w);
    tft.endWrite();
    rows = 0;
  };
  for (int y = 0; y < gfx::H; y++) {
    const uint32_t* p = (const uint32_t*)(gfx::fb + y * gfx::W);
    int l = TILES, h = -1;
    for (int t = 0; t < TILES; t++) {
      uint32_t sum = 2166136261u;
      for (int i = 0; i < TW / 2; i++) {
        sum = (sum ^ *p++) * 0x9E3779B1u;
        sum ^= sum >> 15;  // lets high bits reach the low ones, so no change goes unseen
      }
      if (all || sum != seen[y][t]) {
        if (h < 0) l = t;
        h = t;
      }
      seen[y][t] = sum;
    }
    if (h < 0) { send(y); continue; }
    if (rows) {
      // Growing the block sends some unchanged pixels too. Is that cheaper than a new window?
      int nl = l < lo ? l : lo, nh = h > hi ? h : hi;
      int extra = ((nh - nl - hi + lo) * rows + (nh - nl - h + l)) * TW;
      if (extra < WINDOW) { lo = nl; hi = nh; rows++; continue; }
      send(y);
    }
    lo = l; hi = h; rows = 1;
  }
  send(gfx::H);
}
