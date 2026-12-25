#pragma once
#include "core/rng.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <raylib.h>
#include <vector>

namespace ls {

// Relics bend a rule for the rest of the run, where cards only raise numbers.
enum class RelicId : uint8_t {
    GlassCannon,
    LoneWolves,
    ComboEngine,
    GoldenRounds,
    StormFlask,
    BloodPact,
    PhoenixBanner,
    MirrorShield,
    TimeCrystal,
    Overkill,
    EchoDrum,
    BountyBoard,
    WarForge,
    PowderKeg,
    ToothedWall,
    WarHorn,
    Count
};

inline constexpr int RELIC_COUNT = static_cast<int>(RelicId::Count);

struct RelicDef {
    RelicId id;
    const char* name;
    const char* desc;
    int unlock_rank;
    Color color;
};

inline constexpr std::array<RelicDef, RELIC_COUNT> RELIC_DEFS{{
    {RelicId::GlassCannon, "GLASS CANNON", "+60% bullet damage\n-35% wall HP", 1, {255, 110, 90, 255}},
    {RelicId::LoneWolves, "LONE WOLVES", "+80% damage while\n25 soldiers or fewer", 1, {150, 190, 255, 255}},
    {RelicId::ComboEngine, "COMBO ENGINE", "+1% damage per 5\ncombo, up to +50%", 1, {255, 170, 60, 255}},
    {RelicId::GoldenRounds, "GOLDEN ROUNDS", "+1% damage per 40\ncoins held, up to +50%", 1, {255, 215, 80, 255}},
    {RelicId::StormFlask, "STORM FLASK", "Every 25th kill\ncalls down lightning", 1, {170, 160, 255, 255}},
    {RelicId::BloodPact, "BLOOD PACT", "Fallen soldiers\nheal the wall", 1, {230, 60, 80, 255}},
    {RelicId::PhoenixBanner, "PHOENIX BANNER", "The wall rises once\nat 40% HP", 1, {255, 140, 50, 255}},
    {RelicId::MirrorShield, "MIRROR SHIELD", "Dodging a strike\ncharges every hero", 1, {130, 230, 255, 255}},
    {RelicId::TimeCrystal, "TIME CRYSTAL", "Bosses break faster\nand freeze the horde", 3, {120, 240, 230, 255}},
    {RelicId::Overkill, "OVERKILL", "Excess damage leaps\nto the next foe", 5, {255, 90, 60, 255}},
    {RelicId::EchoDrum, "ECHO DRUM", "Each hero power\ncharges the others", 7, {255, 150, 200, 255}},
    {RelicId::BountyBoard, "BOUNTY BOARD", "Twice the elites,\ntwice their gems", 9, {110, 225, 255, 255}},
    {RelicId::WarForge, "WAR FORGE", "Turrets gain +8%\ndamage every wave", 12, {240, 150, 70, 255}},
    {RelicId::PowderKeg, "POWDER KEG", "Double barrels,\nbigger blasts", 15, {250, 90, 50, 255}},
    {RelicId::ToothedWall, "TOOTHED WALL", "Kills at the wall\nrepair it", 18, {150, 220, 130, 255}},
    {RelicId::WarHorn, "WAR HORN", "Each new wave opens\nwith a free rally", 22, {255, 200, 110, 255}},
}};

inline const RelicDef& relic_def(RelicId id) {
    return RELIC_DEFS[static_cast<size_t>(id)];
}

// Waves whose clear hands out a relic: one to shape the build, one for the mini-boss, one before
// the finale. Endless keeps the same rhythm inside every ten waves.
inline bool relic_wave(int wave_in_stage) {
    return wave_in_stage == 2 || wave_in_stage == 5 || wave_in_stage == 8;
}

// Offers up to three relics the player has unlocked and does not already carry.
inline std::vector<RelicId> roll_relics(const std::array<bool, RELIC_COUNT>& owned, int rank, Rng& rng) {
    std::vector<RelicId> pool;
    for (const auto& def : RELIC_DEFS) {
        if (def.unlock_rank <= rank && !owned[static_cast<size_t>(def.id)]) pool.push_back(def.id);
    }
    size_t n = std::min<size_t>(3, pool.size());
    for (size_t i = 0; i < n; ++i) {
        std::swap(pool[i],
                  pool[static_cast<size_t>(rng.range(static_cast<int>(i), static_cast<int>(pool.size()) - 1))]);
    }
    pool.resize(n);
    return pool;
}

} // namespace ls
