#pragma once
#include <algorithm>
#include <array>
#include <cstdint>

namespace ls {

// The War Tree: three branches climbed bottom to top. Stat nodes are bought with gems and
// levelled many times; keystones cost skill points and change how a run plays.
enum class Skill : uint8_t {
    OpeningSalvo,
    DeadlyFocus,
    Cataclysm,
    Onslaught,
    FirstTurret,
    NightRepairs,
    LastBastion,
    SharpenedWall,
    HeadStart,
    HeroReady,
    Reserves,
    SixthSlot,
    Count
};

inline constexpr int SKILL_COUNT = static_cast<int>(Skill::Count);

enum class Branch : uint8_t { Assault, Bastion, Command, Count };

struct SkillDef {
    Skill id;
    const char* name;
    const char* desc;
    Branch branch;
    int cost;
};

inline constexpr std::array<SkillDef, SKILL_COUNT> SKILL_DEFS{{
    {Skill::OpeningSalvo, "OPENING SALVO", "Start with a random ability", Branch::Assault, 2},
    {Skill::DeadlyFocus, "DEADLY FOCUS", "+10% crit chance", Branch::Assault, 3},
    {Skill::Cataclysm, "CATACLYSM", "Abilities deal +35% damage", Branch::Assault, 5},
    {Skill::Onslaught, "ONSLAUGHT", "+30% fire rate above 100 combo", Branch::Assault, 8},
    {Skill::FirstTurret, "HOME GUARD", "Start with a cannon on the wall", Branch::Bastion, 2},
    {Skill::NightRepairs, "NIGHT REPAIRS", "Wall mends 8% after each wave", Branch::Bastion, 3},
    {Skill::LastBastion, "LAST BASTION", "+40% damage while the wall is under 35%", Branch::Bastion, 5},
    {Skill::SharpenedWall, "RAZOR WALL", "The wall cuts anything touching it", Branch::Bastion, 8},
    {Skill::HeadStart, "HEAD START", "Pick a card before wave 1", Branch::Command, 2},
    {Skill::HeroReady, "HEROES READY", "Heroes start fully charged", Branch::Command, 3},
    {Skill::Reserves, "RESERVES", "+15 soldiers at wave 6", Branch::Command, 5},
    {Skill::SixthSlot, "SIXTH SENSE", "A sixth ability slot", Branch::Command, 8},
}};

inline const SkillDef& skill_def(Skill s) {
    return SKILL_DEFS[static_cast<size_t>(s)];
}

using SkillMask = uint32_t;

inline constexpr bool has_skill(SkillMask m, Skill s) {
    return (m >> static_cast<int>(s)) & 1u;
}

// A keystone opens once the one below it in its branch is owned.
inline bool skill_reachable(SkillMask m, Skill s) {
    int i = static_cast<int>(s);
    if (i % 4 == 0) return true;
    return has_skill(m, static_cast<Skill>(i - 1));
}

inline int skill_points_spent(SkillMask m) {
    int n = 0;
    for (const auto& d : SKILL_DEFS) n += has_skill(m, d.id) ? d.cost : 0;
    return n;
}

// Heroes grow by being used. Levels 3 and 5 evolve the power itself.
inline constexpr int HERO_COUNT = 3; // Ali, Salama, Omar
inline constexpr int HERO_MAX_LEVEL = 5;
inline constexpr std::array<int, HERO_MAX_LEVEL> HERO_XP{0, 12, 40, 90, 180};

inline int hero_level(int casts) {
    int l = 1;
    while (l < HERO_MAX_LEVEL && casts >= HERO_XP[static_cast<size_t>(l)]) l++;
    return l;
}

inline float hero_power(int level) {
    return 1.0f + 0.15f * static_cast<float>(level - 1);
}

} // namespace ls
