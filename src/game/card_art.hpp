#pragma once
#include "core/types.hpp"
#include "game/cards.hpp"

namespace ls {

struct Game;

// The emblem for a card, centred on `c` and roughly `s` tall in each direction.
void draw_card_icon(Game& game, CardId id, Vec2 c, float s);

} // namespace ls
