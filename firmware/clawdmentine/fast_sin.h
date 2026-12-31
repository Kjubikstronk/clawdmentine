// The ESP32-C3 has no floating point hardware, so the normal sinf() is slow and the
// animations use it a lot. This one looks the value up in a small table. The error is
// below 0.0001. Include it last, and sinf() and cosf() use it from there on.
#pragma once
#include <math.h>
#include <stdint.h>

int32_t sinTable(uint32_t turn);  // turn: 65536 is a full circle. Result: 32767 is 1.
inline float fastSin(float x) { return sinTable((uint32_t)(int32_t)(x * 10430.378f)) * (1 / 32767.0f); }
inline float fastCos(float x) { return sinTable((uint32_t)(int32_t)(x * 10430.378f) + 16384) * (1 / 32767.0f); }
#define sinf fastSin
#define cosf fastCos
