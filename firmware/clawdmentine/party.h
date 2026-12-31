// The party after a huge task, 14.5 seconds. party.cpp draws it, screens.cpp plays it.
#pragma once
#include <stdint.h>

namespace party {
constexpr uint32_t LENGTH = 14500;
// Draws one whole picture. env and work are as in nights::draw.
void draw(uint32_t age, uint32_t now, float env, bool work);
}  // namespace party
