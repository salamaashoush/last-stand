#pragma once
#include "game/hostile.hpp"

namespace ls {

struct Gfx;

// The mark on the deck where a shot will land.
void draw_hostile_mark(const Gfx& g, const HostileShot& s, float time);
void draw_hostile(const Gfx& g, const HostileShot& s, float time);

} // namespace ls
