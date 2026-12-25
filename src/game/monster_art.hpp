#pragma once
#include "core/types.hpp"
#include <raylib.h>

namespace ls {

struct Gfx;

struct MonsterPose {
    EnemyType type{};
    Vec2 at{};
    float r{};
    float anim{};
    float time{};
    Color body{}; // already tinted by the stage and by status effects
    int variant{0};
    float hurt{0.0f};
    float rage{0.0f};
    bool frozen{false};
};

// Draws one creature and returns where its head sits, so hats, crowns and halos land on it.
struct MonsterHead {
    Vec2 at{};
    float r{};
};
MonsterHead draw_creature(const Gfx& g, const MonsterPose& m);

} // namespace ls
