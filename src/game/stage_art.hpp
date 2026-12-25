#pragma once
#include "core/rng.hpp"
#include "game/theme.hpp"

namespace ls {

struct Gfx;

// Which of the 20 hand-composed battlefields a theme uses. Campaign stages own one each;
// endless realms borrow a layout that fits their biome.
int stage_layout(const Theme& th);

// Paints the static battlefield into the ground texture.
void paint_stage(const Gfx& g, const Theme& th);
// Everything that moves on top of it: water, machinery, flames, wildlife, sky.
void animate_stage(const Gfx& g, const Theme& th, float time);

} // namespace ls
