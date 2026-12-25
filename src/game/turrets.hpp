#pragma once
#include "core/types.hpp"
#include "game/balance.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <raylib.h>

namespace ls {

inline constexpr int TURRET_MAX_LEVEL = 5;
inline constexpr int TURRET_KINDS = static_cast<int>(TurretType::Count) - 1;

struct TurretDef {
    TurretType type;
    const char* name;
    const char* blurb;
    const char* apex; // what the last level adds
    const char* ultimate;
    int unlock_stage;
    int base_cost;
    float range;
    float interval;
    float damage;
    Color color;
};

inline constexpr std::array<TurretDef, TURRET_KINDS> TURRET_DEFS{{
    {TurretType::Cannon,
     "CANNON",
     "Splash artillery",
     "One more shell every shot",
     "ROLLING BARRAGE",
     1,
     60,
     820.0f,
     1.5f,
     48.0f,
     {230, 120, 60, 255}},
    {TurretType::Tesla,
     "TESLA",
     "Chain lightning",
     "Strikes end in a storm nova",
     "THUNDERHEAD",
     2,
     90,
     560.0f,
     0.95f,
     24.0f,
     {120, 200, 255, 255}},
    {TurretType::Flamer,
     "FLAMER",
     "Burns the front",
     "Fiercer burn, burning pools",
     "FIREWALL",
     1,
     75,
     360.0f,
     0.1f,
     5.8f,
     {255, 150, 40, 255}},
    {TurretType::Laser,
     "RAILBEAM",
     "Pierces a line",
     "Beams always crit",
     "SUNBURST",
     4,
     140,
     1000.0f,
     2.6f,
     95.0f,
     {255, 70, 140, 255}},
    {TurretType::Frost,
     "CRYO NOVA",
     "Freezes & shreds",
     "Twin shells, ice shards",
     "ABSOLUTE ZERO",
     3,
     85,
     640.0f,
     1.35f,
     34.0f,
     {110, 232, 255, 255}},
    {TurretType::Missile,
     "MISSILE POD",
     "Homing rocket swarm",
     "Rockets split on impact",
     "SKYFUL",
     5,
     120,
     980.0f,
     1.85f,
     52.0f,
     {255, 105, 75, 255}},
}};

inline constexpr std::array<TurretType, TURRET_KINDS> TURRET_DISPLAY_ORDER{{
    TurretType::Cannon,
    TurretType::Flamer,
    TurretType::Tesla,
    TurretType::Frost,
    TurretType::Laser,
    TurretType::Missile,
}};

inline const TurretDef& turret_def(TurretType t) {
    return TURRET_DEFS[static_cast<size_t>(t) - 1];
}

inline bool turret_unlocked(TurretType t, int unlocked_stage) {
    if (t == TurretType::None || t == TurretType::Count) return false;
    return unlocked_stage >= turret_def(t).unlock_stage;
}

inline int turret_upgrade_cost(TurretType t, int current_level, float cost_mult = 1.0f) {
    const auto& d = turret_def(t);
    float raw = current_level <= 0
                    ? static_cast<float>(d.base_cost)
                    : static_cast<float>(d.base_cost) * 0.9f * std::pow(1.7f, static_cast<float>(current_level));
    return std::max(10, static_cast<int>(std::round(raw * cost_mult)));
}

inline int turret_refund(TurretType t, int level, float cost_mult = 1.0f) {
    int spent = 0;
    for (int l = 0; l < level; ++l) spent += turret_upgrade_cost(t, l, cost_mult);
    return spent / 2;
}

// At level 3 a turret commits to one of two masteries for the rest of the run.
struct SpecDef {
    const char* name;
    const char* desc;
    float interval_mult;
    float damage_mult;
};

inline constexpr int TURRET_SPEC_LEVEL = 3;

inline constexpr std::array<std::array<SpecDef, 2>, TURRET_KINDS> TURRET_SPECS{{
    {{{"MORTAR", "Slow, huge craters", 1.7f, 1.6f}, {"GATLING", "A storm of armor-piercing shells", 0.24f, 0.5f}}},
    {{{"STORM", "Lightning runs through crowds", 1.0f, 0.95f},
      {"OVERLOAD", "One stunning bolt, breaks bosses", 2.2f, 5.0f}}},
    {{{"DRAGON", "Long breath, burning ground", 1.0f, 1.0f}, {"FURNACE", "Bakes everything at the wall", 1.0f, 1.45f}}},
    {{{"PRISM", "Three beams at once", 1.0f, 0.62f}, {"LANCE", "One devastating line", 1.8f, 1.9f}}},
    {{{"BLIZZARD", "Freezes whole packs", 1.0f, 0.85f}, {"SHATTER", "Leaves foes brittle", 1.0f, 1.2f}}},
    {{{"SWARM", "Eight hunting rockets", 1.0f, 0.62f}, {"NUKE", "One warhead", 1.7f, 1.9f}}},
}};

inline const SpecDef& turret_spec(TurretType t, int spec) {
    return TURRET_SPECS[static_cast<size_t>(t) - 1][static_cast<size_t>(std::clamp(spec, 1, 2) - 1)];
}

// Neighbours that work together. Order does not matter.
enum class Link : uint8_t { None, Battery, Incendiary, Brittle, Superconductor, IonBeam, PaintedTarget, Firebomb };

struct LinkDef {
    const char* name;
    const char* desc;
    Color color;
};

inline constexpr std::array<LinkDef, 8> LINK_DEFS{{
    {"", "", {0, 0, 0, 0}},
    {"BATTERY", "Twins fire 20% faster", {240, 210, 120, 255}},
    {"INCENDIARY", "Shells +30%, light the ground", {255, 130, 50, 255}},
    {"DEEP FREEZE", "Shells +30%, chill what they hit", {130, 220, 255, 255}},
    {"SUPERCONDUCTOR", "+30% bolts, +4 freezing arcs", {150, 190, 255, 255}},
    {"ION BEAM", "Beams throw lightning", {210, 130, 255, 255}},
    {"PAINTED TARGET", "Rockets hit 50% harder", {255, 100, 150, 255}},
    {"FIREBOMB", "Rockets +30%, leave fire", {255, 90, 50, 255}},
}};

inline const LinkDef& link_def(Link l) {
    return LINK_DEFS[static_cast<size_t>(l)];
}

inline Link turret_link(TurretType a, TurretType b) {
    if (a == TurretType::None || b == TurretType::None) return Link::None;
    if (a == b) return Link::Battery;
    auto pair = [&](TurretType x, TurretType y) { return (a == x && b == y) || (a == y && b == x); };
    if (pair(TurretType::Cannon, TurretType::Flamer)) return Link::Incendiary;
    if (pair(TurretType::Cannon, TurretType::Frost)) return Link::Brittle;
    if (pair(TurretType::Tesla, TurretType::Frost)) return Link::Superconductor;
    if (pair(TurretType::Laser, TurretType::Tesla)) return Link::IonBeam;
    if (pair(TurretType::Laser, TurretType::Missile)) return Link::PaintedTarget;
    if (pair(TurretType::Flamer, TurretType::Missile)) return Link::Firebomb;
    return Link::None;
}

inline float turret_damage(TurretType t, int level, int stage) {
    // Turrets keep their own stage curve so tuning enemy HP does not buff them in step.
    return turret_def(t).damage * std::pow(1.6f, static_cast<float>(level - 1)) *
           std::pow(1.24f, static_cast<float>(std::max(stage, 1) - 1));
}

inline float turret_interval(TurretType t, int level) {
    return turret_def(t).interval * (1.0f - 0.06f * static_cast<float>(level - 1));
}

inline int tesla_chains(int level) {
    return 4 + level;
}

} // namespace ls
