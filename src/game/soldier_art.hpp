#pragma once
#include "game/units.hpp"
#include "game/world.hpp"

namespace ls {

struct Gfx;

// One soldier seen from behind, gun up. `p` is where the squad grid puts them; the barrel tip
// lands on muzzle_offset() so shots leave the gun that is drawn.
void draw_trooper(const Gfx& g, Vec2 p, float recoil, UnitType u, float scale, float time, int biome, int level);

// A round in flight. Call inside an additive blend.
void draw_round(const Gfx& g, const Bullet& b, float time);

// Muzzle flash shaped by the weapon that made it.
void draw_muzzle(const Gfx& g, Vec2 tip, UnitType u, float recoil, float scale, float time);

} // namespace ls
