#pragma once
#include "game/cards.hpp"
#include "game/oaths.hpp"
#include "game/ranks.hpp"
#include "game/skills.hpp"
#include "game/turrets.hpp"
#include "game/units.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <format>
#include <string>
#include <vector>

namespace ls {

enum class MetaId : uint8_t {
    Recruits,
    Firepower,
    RateOfFire,
    Fortress,
    WarChest,
    Lucky,
    TurretTech,
    Commander,
    Count
};

inline constexpr int META_COUNT = static_cast<int>(MetaId::Count);

struct MetaDef {
    MetaId id;
    const char* name;
    const char* desc;
    int max_level;
    int base_cost;
};

inline constexpr std::array<MetaDef, META_COUNT> META_DEFS{{
    {MetaId::Recruits, "RECRUITS", "+2 starting soldiers", 12, 20},
    {MetaId::Firepower, "FIREPOWER", "+12% bullet damage", 20, 25},
    {MetaId::RateOfFire, "TRIGGER DRILL", "+8% fire rate", 20, 25},
    {MetaId::Fortress, "FORTRESS", "+20% wall HP", 15, 20},
    {MetaId::WarChest, "WAR CHEST", "+40 starting coins", 10, 15},
    {MetaId::Lucky, "LUCKY CHARM", "+1 card reroll per run", 4, 60},
    {MetaId::TurretTech, "TURRET TECH", "+15% turret dmg, -5% cost", 12, 25},
    {MetaId::Commander, "COMMANDER", "+12% XP & hero charge", 12, 30},
}};

inline const MetaDef& meta_def(MetaId id) {
    return META_DEFS[static_cast<size_t>(id)];
}

enum class Lifetime : uint8_t {
    Kills,
    BossKills,
    EliteKills,
    GatesTaken,
    MostSoldiers,
    CardsTaken,
    TurretsBuilt,
    StagesCleared,
    BestEndlessWave,
    CoinsEarned,
    Count
};

inline constexpr int LIFETIME_COUNT = static_cast<int>(Lifetime::Count);

// Running totals add; records keep the best value seen.
inline constexpr bool lifetime_is_record(Lifetime l) {
    return l == Lifetime::MostSoldiers || l == Lifetime::StagesCleared || l == Lifetime::BestEndlessWave;
}

struct MissionDef {
    Lifetime stat;
    const char* name;
    std::array<long long, 5> tiers;
    int base_reward;
};

inline constexpr std::array<MissionDef, 10> MISSION_DEFS{{
    {Lifetime::Kills, "ZOMBIE SLAYER", {500, 2500, 10000, 40000, 150000}, 25},
    {Lifetime::BossKills, "GIANT KILLER", {1, 5, 15, 40, 100}, 40},
    {Lifetime::EliteKills, "ELITE HUNTER", {5, 25, 100, 300, 1000}, 30},
    {Lifetime::GatesTaken, "GATE CRASHER", {10, 50, 200, 600, 2000}, 25},
    {Lifetime::MostSoldiers, "ARMY OF MANY", {30, 80, 200, 500, 999}, 35},
    {Lifetime::CardsTaken, "COLLECTOR", {20, 100, 300, 800, 2000}, 25},
    {Lifetime::TurretsBuilt, "ENGINEER", {5, 25, 80, 200, 500}, 25},
    {Lifetime::StagesCleared, "CONQUEROR", {1, 5, 10, 15, 20}, 60},
    {Lifetime::BestEndlessWave, "ENDLESS", {10, 20, 30, 45, 60}, 60},
    {Lifetime::CoinsEarned, "TREASURER", {1000, 5000, 20000, 80000, 250000}, 25},
}};

inline constexpr int MISSION_COUNT = static_cast<int>(MISSION_DEFS.size());
inline constexpr int MAX_STAGE = 20;

struct StageReward {
    TurretType turret{TurretType::None};
    UnitType unit{UnitType::Count};
    int new_slot{0};
    int bonus_gems{0};
    bool endless{false};
    bool free_upgrade{false};
};

// Every single stage clear hands the player exciting new weapons, turrets, squad slots, or free upgrades!
inline StageReward stage_clear_reward(int cleared_stage) {
    switch (cleared_stage) {
    case 1:
        return {TurretType::Tesla, UnitType::Gunner, 2, 0, false, false};
    case 2:
        return {TurretType::Frost, UnitType::Shotgunner, 0, 0, false, false};
    case 3:
        return {TurretType::Laser, UnitType::Sniper, 3, 0, true, false};
    case 4:
        return {TurretType::Missile, UnitType::Grenadier, 0, 0, false, false};
    case 5:
        return {TurretType::None, UnitType::Cryo, 4, 0, false, false};
    case 6:
        return {TurretType::None, UnitType::Flamer, 0, 50, false, false};
    case 7:
        return {TurretType::None, UnitType::Volt, 0, 75, false, false};
    case 8:
        return {TurretType::None, UnitType::Count, 0, 100, false, true};
    case 9:
        return {TurretType::None, UnitType::Count, 0, 150, false, true};
    case 10:
        return {TurretType::None, UnitType::Count, 0, 250, false, true};
    case 11:
        return {TurretType::None, UnitType::Count, 0, 180, false, true};
    case 12:
        return {TurretType::None, UnitType::Count, 0, 200, false, true};
    case 13:
        return {TurretType::None, UnitType::Count, 0, 220, false, true};
    case 14:
        return {TurretType::None, UnitType::Count, 0, 240, false, true};
    case 15:
        return {TurretType::None, UnitType::Count, 0, 320, false, true};
    case 16:
        return {TurretType::None, UnitType::Count, 0, 280, false, true};
    case 17:
        return {TurretType::None, UnitType::Count, 0, 320, false, true};
    case 18:
        return {TurretType::None, UnitType::Count, 0, 360, false, true};
    case 19:
        return {TurretType::None, UnitType::Count, 0, 420, false, true};
    case 20:
        return {TurretType::None, UnitType::Count, 0, 600, false, true};
    default:
        return {TurretType::None, UnitType::Count, 0, 0, false, false};
    }
}

// Which stage clear unlocks this unit for free (0 = starter). Players can also unlock early with gems!
inline int unit_free_clear_stage(UnitType u) {
    switch (u) {
    case UnitType::Rifleman:
        return 0;
    case UnitType::Gunner:
        return 1;
    case UnitType::Shotgunner:
        return 2;
    case UnitType::Sniper:
        return 3;
    case UnitType::Grenadier:
        return 4;
    case UnitType::Cryo:
        return 5;
    case UnitType::Flamer:
        return 6;
    case UnitType::Volt:
        return 7;
    case UnitType::Count:
        return 0;
    }
    return 0;
}

inline std::string stage_reward_preview(int stage) {
    StageReward rw = stage_clear_reward(stage);
    std::string out;
    auto add = [&](const std::string& s) {
        if (!out.empty()) out += " + ";
        out += s;
    };
    if (rw.turret != TurretType::None) add(std::format("{} TURRET", turret_def(rw.turret).name));
    if (rw.unit != UnitType::Count) add(unit_def(rw.unit).name);
    if (rw.new_slot > 0) add(std::format("SLOT {}", rw.new_slot));
    if (rw.endless) add("ENDLESS");
    if (rw.bonus_gems > 0) add(std::format("{} GEMS", rw.bonus_gems));
    if (rw.free_upgrade) add("FREE SQUAD LV UP!");
    return out;
}

struct ChestPrize {
    std::string label;
    int gems{0};
    UnitType unit{UnitType::Count};
    bool jackpot{false};
};

struct MetaProgress {
    int gems{0};
    int unlocked_stage{1};
    std::array<int, META_COUNT> levels{};
    std::array<int, MAX_STAGE + 1> stars{};
    std::array<int, UNIT_COUNT> unit_levels{1, 0, 0, 0, 0, 0, 0, 0};
    std::array<int, LOADOUT_SLOTS> loadout{0, -1, -1, -1};
    std::array<long long, LIFETIME_COUNT> lifetime{};
    std::array<int, MISSION_COUNT> missions_claimed{};
    long long last_daily_day{-1};
    int daily_streak{0};
    float music_volume{0.5f};
    float sfx_volume{0.8f};
    bool tutorial_done{false};
    DifficultyMode difficulty{DifficultyMode::Veteran};
    int rank{1};
    int rank_xp{0};
    uint32_t relics_found{0};
    OathMask sworn{0};
    std::array<int, MAX_STAGE + 1> best_oaths{};
    long long last_challenge_day{-1};
    SkillMask skills{0};
    std::array<int, HERO_COUNT> hero_casts{};

    int level(MetaId id) const { return levels[static_cast<size_t>(id)]; }

    int cost(MetaId id) const {
        const auto& d = meta_def(id);
        return static_cast<int>(std::round(d.base_cost * std::pow(1.55, level(id))));
    }

    bool maxed(MetaId id) const { return level(id) >= meta_def(id).max_level; }
    bool can_buy(MetaId id) const { return !maxed(id) && gems >= cost(id); }

    bool buy(MetaId id) {
        if (!can_buy(id)) return false;
        gems -= cost(id);
        levels[static_cast<size_t>(id)]++;
        return true;
    }

    int unit_level(UnitType u) const { return unit_levels[static_cast<size_t>(u)]; }
    bool owns(UnitType u) const { return unit_level(u) > 0; }

    int loadout_slots() const {
        return unlocked_stage >= 6 ? 4 : unlocked_stage >= 4 ? 3 : unlocked_stage >= 2 ? 2 : 1;
    }

    bool in_loadout(UnitType u) const {
        for (int i = 0; i < loadout_slots(); ++i) {
            if (loadout[static_cast<size_t>(i)] == static_cast<int>(u)) return true;
        }
        return false;
    }

    bool buy_unit(UnitType u) {
        int c = unit_def(u).unlock_cost;
        if (owns(u) || gems < c) return false;
        gems -= c;
        unit_levels[static_cast<size_t>(u)] = 1;
        toggle_loadout(u);
        return true;
    }

    bool can_upgrade_unit(UnitType u) const {
        return owns(u) && unit_level(u) < UNIT_MAX_LEVEL && gems >= unit_upgrade_cost(unit_level(u));
    }

    bool upgrade_unit(UnitType u) {
        if (!can_upgrade_unit(u)) return false;
        gems -= unit_upgrade_cost(unit_level(u));
        unit_levels[static_cast<size_t>(u)]++;
        return true;
    }

    // Tapping a fielded unit benches it (never the last one); tapping a benched unit fields it,
    // taking the first free slot or replacing the last slot when the squad is full.
    void toggle_loadout(UnitType u) {
        if (!owns(u)) return;
        int n = loadout_slots();
        int id = static_cast<int>(u);
        int fielded = 0;
        for (int i = 0; i < n; ++i) fielded += loadout[static_cast<size_t>(i)] >= 0 ? 1 : 0;
        for (int i = 0; i < n; ++i) {
            if (loadout[static_cast<size_t>(i)] == id) {
                if (fielded > 1) loadout[static_cast<size_t>(i)] = -1;
                return;
            }
        }
        for (int i = 0; i < n; ++i) {
            if (loadout[static_cast<size_t>(i)] < 0) {
                loadout[static_cast<size_t>(i)] = id;
                return;
            }
        }
        loadout[static_cast<size_t>(n - 1)] = id;
    }

    std::vector<UnitType> squad() const {
        std::vector<UnitType> out;
        for (int i = 0; i < loadout_slots(); ++i) {
            int id = loadout[static_cast<size_t>(i)];
            if (id >= 0 && id < UNIT_COUNT && owns(static_cast<UnitType>(id))) out.push_back(static_cast<UnitType>(id));
        }
        if (out.empty()) out.push_back(UnitType::Rifleman);
        return out;
    }

    long long stat(Lifetime l) const { return lifetime[static_cast<size_t>(l)]; }

    void record(Lifetime l, long long v) {
        auto& slot = lifetime[static_cast<size_t>(l)];
        slot = lifetime_is_record(l) ? std::max(slot, v) : slot + v;
    }

    int mission_tier(int i) const { return missions_claimed[static_cast<size_t>(i)]; }

    bool mission_claimable(int i) const {
        int t = mission_tier(i);
        if (t >= 5) return false;
        const auto& m = MISSION_DEFS[static_cast<size_t>(i)];
        return stat(m.stat) >= m.tiers[static_cast<size_t>(t)];
    }

    int mission_reward(int i) const { return MISSION_DEFS[static_cast<size_t>(i)].base_reward * (mission_tier(i) + 1); }

    int claim_mission(int i) {
        if (!mission_claimable(i)) return 0;
        int r = mission_reward(i);
        gems += r;
        missions_claimed[static_cast<size_t>(i)]++;
        return r;
    }

    int claimable_missions() const {
        int n = 0;
        for (int i = 0; i < MISSION_COUNT; ++i) n += mission_claimable(i) ? 1 : 0;
        return n;
    }

    bool daily_available(long long today) const { return today != last_daily_day; }

    static int daily_reward_for(int streak) { return 20 + 10 * std::min(streak, 6); }

    // Days are whole days since the epoch; missing one resets the streak.
    int claim_daily(long long today) {
        if (!daily_available(today)) return 0;
        daily_streak = (last_daily_day == today - 1) ? daily_streak + 1 : 0;
        last_daily_day = today;
        int r = daily_reward_for(daily_streak);
        gems += r;
        return r;
    }

    int total_stars() const {
        int s = 0;
        for (int v : stars) s += v;
        return s;
    }

    std::vector<std::string> finish_stage(int stage, int earned_stars) {
        std::vector<std::string> unlocked;
        if (stage < 1 || stage > MAX_STAGE) return unlocked;
        auto& s = stars[static_cast<size_t>(stage)];
        bool first_clear = s == 0;
        s = std::max(s, earned_stars);
        int prev_stage = unlocked_stage;
        unlocked_stage = std::max(unlocked_stage, std::min(stage + 1, MAX_STAGE));
        record(Lifetime::StagesCleared, stage);
        if (!first_clear) return unlocked;

        StageReward rw = stage_clear_reward(stage);
        if (rw.turret != TurretType::None && prev_stage < turret_def(rw.turret).unlock_stage &&
            unlocked_stage >= turret_def(rw.turret).unlock_stage) {
            unlocked.push_back(std::format("NEW TURRET: {}", turret_def(rw.turret).name));
        }
        if (rw.unit != UnitType::Count) {
            if (!owns(rw.unit)) {
                unit_levels[static_cast<size_t>(rw.unit)] = 1;
                // Auto-deploy into an open squad slot so the player immediately uses their new weapon!
                int n = loadout_slots();
                for (int i = 0; i < n; ++i) {
                    if (loadout[static_cast<size_t>(i)] < 0) {
                        loadout[static_cast<size_t>(i)] = static_cast<int>(rw.unit);
                        break;
                    }
                }
                unlocked.push_back(std::format("NEW WEAPON: {}", unit_def(rw.unit).name));
            } else if (unit_level(rw.unit) < UNIT_MAX_LEVEL) {
                // Already bought early with gems? Reward a free level-up instead!
                unit_levels[static_cast<size_t>(rw.unit)]++;
                unlocked.push_back(std::format("FREE UPGRADE: {} LV {}", unit_def(rw.unit).name, unit_level(rw.unit)));
            }
        }
        if (rw.new_slot > 0) unlocked.push_back(std::format("SQUAD SLOT {} UNLOCKED!", rw.new_slot));
        if (rw.endless) unlocked.emplace_back("ENDLESS MODE UNLOCKED!");
        if (rw.bonus_gems > 0) {
            gems += rw.bonus_gems;
            unlocked.push_back(std::format("CLEAR BONUS: +{} GEMS", rw.bonus_gems));
        }
        if (stage == MAX_STAGE) {
            unlocked.emplace_back("CAMPAIGN CHAMPION!");
        }
        if (rw.free_upgrade) {
            UnitType boosted = UnitType::Count;
            for (auto u : squad()) {
                if (unit_level(u) < UNIT_MAX_LEVEL) {
                    unit_levels[static_cast<size_t>(u)]++;
                    boosted = u;
                    break;
                }
            }
            if (boosted != UnitType::Count) {
                unlocked.push_back(std::format("FREE UPGRADE: {} LV {}", unit_def(boosted).name, unit_level(boosted)));
            } else {
                gems += 100;
                unlocked.emplace_back("MASTERY BONUS: +100 GEMS");
            }
        }
        return unlocked;
    }

    bool relic_found(RelicId id) const { return (relics_found >> static_cast<int>(id)) & 1u; }

    // Returns every rank reached; each one pays its gems on the spot.
    std::vector<int> add_rank_xp(int xp) {
        std::vector<int> reached;
        rank_xp += std::max(0, xp);
        while (rank < MAX_RANK && rank_xp >= rank_xp_needed(rank)) {
            rank_xp -= rank_xp_needed(rank);
            rank++;
            gems += rank_reward_gems(rank);
            reached.push_back(rank);
        }
        return reached;
    }

    // One point per rank gained, one per two stars.
    int skill_points() const { return (rank - 1) + total_stars() / 2 - skill_points_spent(skills); }
    bool can_learn(Skill s) const {
        return !has_skill(skills, s) && skill_reachable(skills, s) && skill_points() >= skill_def(s).cost;
    }
    bool learn(Skill s) {
        if (!can_learn(s)) return false;
        skills |= 1u << static_cast<int>(s);
        return true;
    }
    // Points come back in full, so trying another branch costs nothing.
    void reset_skills() { skills = 0; }
    int hero_lv(int hero) const { return hero_level(hero_casts[static_cast<size_t>(hero)]); }

    bool oaths_unlocked() const { return stat(Lifetime::StagesCleared) >= 2; }

    bool record_oaths(int stage, int count) {
        if (stage < 1 || stage > MAX_STAGE) return false;
        auto& best = best_oaths[static_cast<size_t>(stage)];
        if (count <= best) return false;
        best = count;
        return true;
    }

    bool challenge_available(long long today) const { return last_challenge_day != today; }

    int claim_daily_challenge(long long today, int stage) {
        if (!challenge_available(today)) return 0;
        last_challenge_day = today;
        int r = daily_challenge_reward(stage);
        gems += r;
        return r;
    }

    // Better stars and more oaths buy more prizes; the contents stay a surprise.
    std::vector<ChestPrize> open_chest(int stage, int earned_stars, int sworn_oaths, Rng& rng) {
        std::vector<ChestPrize> prizes;
        int rolls = 1 + (earned_stars >= 3 ? 1 : 0) + (sworn_oaths >= 3 ? 1 : 0);
        for (int i = 0; i < rolls; ++i) {
            std::vector<UnitType> pool;
            for (int u = 0; u < UNIT_COUNT; ++u) {
                auto ut = static_cast<UnitType>(u);
                if (owns(ut) && unit_level(ut) < UNIT_MAX_LEVEL) pool.push_back(ut);
            }
            if (!pool.empty() && rng.chance(0.22f)) {
                UnitType u = pool[static_cast<size_t>(rng.range(0, static_cast<int>(pool.size()) - 1))];
                unit_levels[static_cast<size_t>(u)]++;
                prizes.push_back({std::format("{} LV {}", unit_def(u).name, unit_level(u)), 0, u, false});
                continue;
            }
            bool jackpot = rng.chance(0.06f);
            int amount = (12 + 5 * stage) * rng.range(70, 130) / 100 * (jackpot ? 6 : 1);
            gems += amount;
            prizes.push_back({std::format("{} GEMS", amount), amount, UnitType::Count, jackpot});
        }
        return prizes;
    }

    bool endless_unlocked() const { return stat(Lifetime::StagesCleared) >= 3; }

    int starting_soldiers() const { return 5 + 2 * level(MetaId::Recruits); }
    int starting_coins() const { return 40 * level(MetaId::WarChest); }
    int rerolls() const { return level(MetaId::Lucky); }
    float turret_cost_mult() const {
        return std::max(0.5f, 1.0f - 0.05f * static_cast<float>(level(MetaId::TurretTech)));
    }
    float xp_gain_mult() const { return 1.0f + 0.12f * static_cast<float>(level(MetaId::Commander)); }

    RunStats initial_stats() const {
        RunStats s;
        s.damage *= 1.0f + 0.12f * static_cast<float>(level(MetaId::Firepower));
        s.fire_rate *= 1.0f + 0.08f * static_cast<float>(level(MetaId::RateOfFire));
        s.wall_max *= 1.0f + 0.2f * static_cast<float>(level(MetaId::Fortress));
        s.turret_damage_mult *= 1.0f + 0.15f * static_cast<float>(level(MetaId::TurretTech));
        s.ability_charge_mult *= 1.0f + 0.12f * static_cast<float>(level(MetaId::Commander));
        if (has_skill(skills, Skill::DeadlyFocus)) s.crit_chance += 0.10f;
        if (has_skill(skills, Skill::SixthSlot)) s.ability_slots = 6;
        return s;
    }
};

inline int stars_for_wall(float wall_ratio) {
    if (wall_ratio >= 0.75f) return 3;
    if (wall_ratio >= 0.4f) return 2;
    return 1;
}

} // namespace ls
