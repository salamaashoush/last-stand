#pragma once
#include "core/types.hpp"
#include "game/relics.hpp"

namespace ls {

struct Gfx;

// A relic medallion of radius r. `found` false draws an undiscovered silhouette.
void draw_relic(const Gfx& g, RelicId id, Vec2 c, float r, float time, bool found = true);

} // namespace ls
