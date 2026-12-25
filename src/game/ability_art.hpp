#pragma once
#include "game/world.hpp"

namespace ls {

struct Gfx;

// Mines, wells and impact markers: drawn before the horde walks over them.
void draw_abilities_ground(const Gfx& g, const Run& run, float time);
// Blades, orbs, wolves and falling rocks: drawn above it.
void draw_abilities_air(const Gfx& g, const Run& run, float time);

} // namespace ls
