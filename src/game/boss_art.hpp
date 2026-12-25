#pragma once
#include "game/theme.hpp"

namespace ls {

struct Gfx;

// Paints the bespoke body for a boss. Returns false for the Brute, which draw_boss builds itself.
bool draw_boss_body(const Gfx& g, const BossGenome& gen, Vec2 p, float r, float anim, bool enraged, float time,
                    bool phase2);

} // namespace ls
