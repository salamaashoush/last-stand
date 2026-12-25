#pragma once
#include "core/rng.hpp"
#include <algorithm>
#include <array>
#include <cstdint>

namespace ls {

// Opt-in handicaps a player swears before a run. Each changes how the run plays and raises
// the gems and rank XP it pays, so a cleared stage stays worth replaying.
enum class Oath : uint8_t { Iron, Swift, Famine, ThinWall, EliteBlood, CruelGates, Fury, CostlySteel, Count };

inline constexpr int OATH_COUNT = static_cast<int>(Oath::Count);

struct OathDef {
    Oath id;
    const char* name;
    const char* desc;
    int bonus; // percent
};

inline constexpr std::array<OathDef, OATH_COUNT> OATH_DEFS{{
    {Oath::Iron, "OATH OF IRON", "Every foe wears armor", 15},
    {Oath::Swift, "OATH OF HASTE", "Foes move 20% faster", 20},
    {Oath::Famine, "OATH OF FAMINE", "Choose from 2 cards, not 3", 15},
    {Oath::ThinWall, "OATH OF GLASS", "The wall has 40% less HP", 20},
    {Oath::EliteBlood, "OATH OF BLOOD", "Far more elites", 20},
    {Oath::CruelGates, "OATH OF THORNS", "Gates charge at half speed", 10},
    {Oath::Fury, "OATH OF FURY", "Bosses strike faster, break slower", 25},
    {Oath::CostlySteel, "OATH OF RUST", "Turrets cost 60% more", 15},
}};

using OathMask = uint32_t;

inline constexpr bool has_oath(OathMask m, Oath o) {
    return (m >> static_cast<int>(o)) & 1u;
}

inline constexpr OathMask toggle_oath(OathMask m, Oath o) {
    return m ^ (1u << static_cast<int>(o));
}

inline int oath_count(OathMask m) {
    int n = 0;
    for (const auto& d : OATH_DEFS) n += has_oath(m, d.id) ? 1 : 0;
    return n;
}

inline int oath_bonus_percent(OathMask m) {
    int b = 0;
    for (const auto& d : OATH_DEFS) b += has_oath(m, d.id) ? d.bonus : 0;
    return b;
}

inline float oath_reward_mult(OathMask m) {
    return 1.0f + static_cast<float>(oath_bonus_percent(m)) / 100.0f;
}

// One shared battle a day: the same stage, oaths and dice for the whole day.
struct DailyChallenge {
    int stage{1};
    OathMask oaths{0};
    uint64_t seed{0};
};

inline DailyChallenge daily_challenge(long long day, int unlocked_stage) {
    Rng rng{static_cast<uint64_t>(day) * 0x9E3779B97F4A7C15ull + 17ull};
    DailyChallenge d;
    d.seed = static_cast<uint64_t>(day) * 6364136223846793005ull + 1442695040888963407ull;
    int hi = std::max(1, unlocked_stage);
    d.stage = rng.range(std::max(1, hi - 5), hi);
    while (oath_count(d.oaths) < 2) d.oaths |= 1u << rng.range(0, OATH_COUNT - 1);
    return d;
}

inline int daily_challenge_reward(int stage) {
    return 60 + 30 * stage;
}

} // namespace ls
