#pragma once
#include "core/constants.hpp"
#include "core/rng.hpp"
#include "core/types.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace ls {

inline constexpr int WAVES_PER_STAGE = 10;

struct DifficultySpec {
    const char* name;
    const char* desc;
    float hp_mult;
    float boss_hp_mult;
    float wall_dps_mult;
    float speed_mult;
    float boss_cd_mult;
    float elite_mult;
    float gem_mult;
};

inline constexpr std::array<DifficultySpec, static_cast<size_t>(DifficultyMode::Count)> DIFFICULTY_SPECS{{
    {"RECRUIT", "Relaxed pace: -20% foe HP, gentler bosses", 0.80f, 0.78f, 0.82f, 0.92f, 1.25f, 0.65f, 1.00f},
    {"VETERAN", "Balanced tactical challenge & multi-phase bosses", 1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f},
    {"NIGHTMARE", "Brutal foes, ruthless bosses (+50% GEMS!)", 1.58f, 1.70f, 1.40f, 1.12f, 0.78f, 1.65f, 1.50f},
}};

inline const DifficultySpec& difficulty_spec(DifficultyMode d) {
    size_t idx = std::min(static_cast<size_t>(d), DIFFICULTY_SPECS.size() - 1);
    return DIFFICULTY_SPECS[idx];
}

enum class WaveMod : uint8_t { None, Fast, Armored, Swarm, Elite, Giants, Regenerating, Siege, Ambush, Count };

struct WaveModDef {
    const char* name;
    const char* desc;
};

inline constexpr WaveModDef WAVE_MOD_DEFS[] = {
    {"", ""},
    {"FAST HORDE", "ENEMIES MOVE 35% FASTER"},
    {"IRONCLAD", "ENEMIES BLOCK 35% DAMAGE"},
    {"SWARM", "TWICE AS MANY, HALF AS TOUGH"},
    {"ELITE GUARD", "ELITES EVERYWHERE"},
    {"GIANTS", "FEWER, BIGGER, MEANER"},
    {"REGENERATION", "FOES MEND WOUNDS OVER TIME"},
    {"SIEGE COLUMN", "HEAVY BRUTES + EXTRA BARRELS"},
    {"SHADOW AMBUSH", "FLANKING ASSASSINS & RUNNERS"},
};

inline const WaveModDef& wave_mod_def(WaveMod m) {
    return WAVE_MOD_DEFS[static_cast<size_t>(m)];
}
inline constexpr int MINI_BOSS_WAVE = 5;

struct EnemyStats {
    float hp;
    float speed;
    float radius;
    float wall_dps;
    float knock_resist;
    int xp;
    int coins;
};

inline EnemyStats base_stats(EnemyType t) {
    switch (t) {
    case EnemyType::Walker:
        return {11, 48, 20, 4.5f, 0.0f, 1, 1};
    case EnemyType::Runner:
        return {8, 122, 16, 3.5f, 0.0f, 1, 1};
    case EnemyType::Brute:
        return {145, 31, 36, 15, 0.8f, 6, 5};
    case EnemyType::Exploder:
        return {34, 58, 25, 0, 0.3f, 3, 2};
    case EnemyType::Spitter:
        return {48, 40, 23, 0, 0.3f, 4, 3};
    case EnemyType::Shielder:
        return {38, 39, 22, 6, 0.6f, 3, 2};
    case EnemyType::Splitter:
        return {48, 43, 25, 5.5f, 0.2f, 3, 2};
    case EnemyType::Flyer:
        return {8, 98, 16, 3.5f, 0.0f, 1, 1};
    case EnemyType::Barrel:
        return {18, 34, 18, 0, 1.0f, 0, 2};
    case EnemyType::Boss:
        return {4800, 19, 86, 54, 1.0f, 75, 75};
    case EnemyType::Healer:
        return {54, 36, 23, 3.5f, 0.35f, 5, 4};
    case EnemyType::Burrower:
        return {42, 64, 21, 8, 0.4f, 4, 3};
    case EnemyType::Berserker:
        return {82, 56, 27, 12, 0.55f, 5, 4};
    case EnemyType::Warlord:
        return {128, 34, 30, 11, 0.7f, 7, 6};
    case EnemyType::Phantom:
        return {46, 76, 20, 9, 0.35f, 5, 4};
    case EnemyType::Juggernaut:
        return {230, 26, 40, 22, 0.95f, 9, 8};
    case EnemyType::Disruptor:
        return {66, 38, 24, 5, 0.4f, 6, 5};
    case EnemyType::Necromancer:
        return {72, 34, 25, 4, 0.4f, 7, 6};
    case EnemyType::Count:
        break;
    }
    return {1, 1, 1, 0, 0, 0, 0};
}

// Smooth, monotonic 20-stage campaign curve (plus Endless past Stage 20) aligned with Armory + turret progression.
inline float stage_hp_mult(int stage) {
    if (stage <= 1) return 1.6f;
    if (stage == 2) return 3.0f;
    if (stage <= 10) return 5.5f * std::pow(1.34f, static_cast<float>(stage - 3));
    float s10 = 5.5f * std::pow(1.34f, 7.0f);
    return s10 * std::pow(1.29f, static_cast<float>(stage - 10));
}

inline float wave_hp_mult(int wave) {
    return std::pow(1.28f, static_cast<float>(std::max(wave, 1) - 1));
}

inline float enemy_hp(EnemyType t, int stage, int wave, bool mini_boss = false) {
    float hp = base_stats(t).hp * stage_hp_mult(stage) * wave_hp_mult(wave);
    return mini_boss ? hp * 0.50f : hp;
}

inline float xp_mult(int wave) {
    return 1.0f + 0.03f * static_cast<float>(std::max(wave, 1) - 1);
}

inline int xp_for_level(int level) {
    return 25 + 15 * level + 3 * level * level + level * level * level / 8;
}

inline int gems_for_run(int stage, int waves_cleared, int bosses_killed, bool won) {
    int gems = waves_cleared * (3 + 2 * stage) + bosses_killed * 15 * stage;
    if (won) gems += 40 * stage;
    return gems;
}

struct SpawnEvent {
    float time;
    EnemyType type;
    float x;
    bool mini_boss{false};
};

struct WaveCounts {
    int walkers{};
    int runners{};
    int brutes{};
    int exploders{};
    int spitters{};
    int shielders{};
    int splitters{};
    int flyers{};
    int barrels{};
    int healers{};
    int burrowers{};
    int berserkers{};
    int warlords{};
    int phantoms{};
    int juggernauts{};
    int disruptors{};
    int necromancers{};
    int bosses{};
    bool mini_boss{false};

    int total() const {
        return walkers + runners + brutes + exploders + spitters + shielders + splitters + flyers + barrels + healers +
               burrowers + berserkers + warlords + phantoms + juggernauts + disruptors + necromancers + bosses;
    }
};

// Handcrafted 20-stage enemy composition: paced enemy introductions across Stages 1-13,
// distinct tactical battle archetypes across all 20 stages, plus full Endless scaling past 20!
inline WaveCounts wave_counts(int stage, int wave) {
    // Sublinear count scale past Stage 10 so later stages challenge with smarter/deadlier elites rather than 800-entity
    // lag.
    float eff_s =
        stage <= 10 ? static_cast<float>(std::max(stage, 1) - 1) : 9.0f + 0.55f * static_cast<float>(stage - 10);
    float scale = 1.0f + 0.20f * eff_s;
    auto sc = [&](float n) { return std::max(0, static_cast<int>(std::round(n * scale))); };
    WaveCounts c;
    c.walkers = sc(20.0f + 9.0f * static_cast<float>(wave));
    c.runners = wave >= 2 ? sc(6.0f + 3.2f * static_cast<float>(wave)) : 0;
    c.brutes = wave >= 3 ? sc(static_cast<float>((wave - 1) / 2)) : 0;
    c.barrels = wave >= 2 ? 2 + wave / 3 : 0;

    switch (stage) {
    case 1: // Sunlit Outpost: Classic frontier — Walkers, Runners, Brutes + Barrels (Splitters late)
        c.splitters = wave >= 7 ? sc(static_cast<float>(wave / 3)) : 0;
        break;
    case 2: // Golden Dunes: Sky & Sand Ambush — introduces Flyers & Burrowers!
        c.flyers = wave >= 2 ? sc(8.0f + 2.5f * static_cast<float>(wave)) : 0;
        c.burrowers = wave >= 3 ? sc(2.0f + static_cast<float>(wave) * 0.45f) : 0;
        break;
    case 3: // Crystal Glacier: Frost Phalanx — introduces Shielders & Splitters!
        c.shielders = wave >= 2 ? sc(2.0f + static_cast<float>(wave) * 0.65f) : 0;
        c.splitters = wave >= 3 ? sc(2.0f + static_cast<float>(wave) * 0.55f) : 0;
        c.flyers = wave >= 5 ? sc(4.0f + static_cast<float>(wave)) : 0;
        break;
    case 4: // Obsidian Caldera: Volcanic Stampede — introduces Exploders & Berserkers!
        c.exploders = wave >= 2 ? sc(3.0f + static_cast<float>(wave) * 0.6f) : 0;
        c.berserkers = wave >= 3 ? sc(2.0f + static_cast<float>(wave) * 0.45f) : 0;
        c.shielders = wave >= 4 ? sc(1.0f + static_cast<float>(wave) * 0.35f) : 0;
        c.burrowers = wave >= 6 ? sc(1.0f + static_cast<float>(wave) * 0.3f) : 0;
        break;
    case 5: // Venom Hollow: Plague Coven — introduces Spitters & Healers!
        c.spitters = wave >= 2 ? sc(1.5f + static_cast<float>(wave) * 0.45f) : 0;
        c.healers = wave >= 3 ? sc(1.5f + static_cast<float>(wave) * 0.35f) : 0;
        c.splitters = wave >= 3 ? sc(1.5f + static_cast<float>(wave) * 0.4f) : 0;
        c.exploders = wave >= 5 ? sc(2.0f + static_cast<float>(wave) * 0.35f) : 0;
        c.flyers = wave >= 4 ? sc(4.0f + static_cast<float>(wave)) : 0;
        break;
    case 6: // Twilight Citadel: Arcane Legion — introduces Warlords & Phase Phantoms!
        c.warlords = wave >= 3 ? sc(1.0f + static_cast<float>(wave - 2) * 0.36f) : 0;
        c.phantoms = wave >= 2 ? sc(2.0f + static_cast<float>(wave) * 0.50f) : 0;
        c.shielders = wave >= 2 ? sc(2.0f + static_cast<float>(wave) * 0.45f) : 0;
        c.healers = wave >= 4 ? sc(1.0f + static_cast<float>(wave) * 0.3f) : 0;
        c.spitters = wave >= 4 ? sc(1.0f + static_cast<float>(wave) * 0.35f) : 0;
        c.flyers = wave >= 3 ? sc(4.0f + static_cast<float>(wave) * 1.2f) : 0;
        break;
    case 7: // Blood-Moon Woods: Night Blitz — hyper-fast Runners, Flyers, Phantoms, Burrowers & Berserkers!
        c.walkers = sc(12.0f + 5.0f * static_cast<float>(wave));
        c.runners = sc(12.0f + 5.0f * static_cast<float>(wave));
        c.flyers = sc(8.0f + 2.5f * static_cast<float>(wave));
        c.phantoms = wave >= 2 ? sc(2.5f + static_cast<float>(wave) * 0.55f) : 0;
        c.burrowers = wave >= 2 ? sc(2.0f + static_cast<float>(wave) * 0.45f) : 0;
        c.berserkers = wave >= 3 ? sc(2.0f + static_cast<float>(wave) * 0.45f) : 0;
        c.warlords = wave >= 6 ? sc(1.0f + static_cast<float>(wave - 4) * 0.22f) : 0;
        break;
    case 8: // Pharaoh's Crypt: Cursed Phalanx — introduces Juggernauts + Shielders, Warlords & Healers!
        c.walkers = sc(14.0f + 6.0f * static_cast<float>(wave));
        c.brutes = wave >= 2 ? sc(1.5f + static_cast<float>(wave) * 0.55f) : 0;
        c.juggernauts = wave >= 3 ? sc(0.8f + static_cast<float>(wave - 2) * 0.34f) : 0;
        c.shielders = sc(3.0f + static_cast<float>(wave) * 0.65f);
        c.warlords = wave >= 2 ? sc(1.2f + static_cast<float>(wave) * 0.35f) : 0;
        c.healers = wave >= 3 ? sc(1.4f + static_cast<float>(wave) * 0.32f) : 0;
        c.spitters = wave >= 4 ? sc(1.2f + static_cast<float>(wave) * 0.35f) : 0;
        break;
    case 9: // Inferno Abyss: Hellfire Cataclysm — Exploders, Berserkers, Splitters, Juggernauts & Healers!
        c.exploders = sc(3.5f + static_cast<float>(wave) * 0.6f);
        c.berserkers = wave >= 2 ? sc(2.5f + static_cast<float>(wave) * 0.48f) : 0;
        c.splitters = wave >= 2 ? sc(2.0f + static_cast<float>(wave) * 0.42f) : 0;
        c.spitters = wave >= 3 ? sc(1.5f + static_cast<float>(wave) * 0.38f) : 0;
        c.juggernauts = wave >= 4 ? sc(0.8f + static_cast<float>(wave - 3) * 0.28f) : 0;
        c.healers = wave >= 4 ? sc(1.4f + static_cast<float>(wave) * 0.32f) : 0;
        c.warlords = wave >= 4 ? sc(1.0f + static_cast<float>(wave - 2) * 0.30f) : 0;
        c.barrels = 4 + wave / 2;
        break;
    case 10: // Eclipse Throne: Act II Climax — full combined-arms Sovereign's Legion!
        c.exploders = wave >= 2 ? sc(2.2f + static_cast<float>(wave) * 0.45f) : 0;
        c.spitters = wave >= 3 ? sc(1.4f + static_cast<float>(wave) * 0.38f) : 0;
        c.splitters = wave >= 2 ? sc(1.5f + static_cast<float>(wave) * 0.42f) : 0;
        c.shielders = wave >= 2 ? sc(2.0f + static_cast<float>(wave) * 0.50f) : 0;
        c.flyers = wave >= 2 ? sc(5.0f + static_cast<float>(wave) * 1.6f) : 0;
        c.healers = wave >= 3 ? sc(1.4f + static_cast<float>(wave) * 0.32f) : 0;
        c.phantoms = wave >= 2 ? sc(2.0f + static_cast<float>(wave) * 0.45f) : 0;
        c.juggernauts = wave >= 4 ? sc(1.0f + static_cast<float>(wave - 3) * 0.32f) : 0;
        c.warlords = wave >= 3 ? sc(1.2f + static_cast<float>(wave - 1) * 0.34f) : 0;
        break;
    case 11: // Coral Trench: Sunken Abyss — introduces EMP Disruptors + Flyers, Spitters, Burrowers!
        c.walkers = sc(14.0f + 6.0f * static_cast<float>(wave));
        c.disruptors = wave >= 2 ? sc(1.4f + static_cast<float>(wave) * 0.36f) : 0;
        c.spitters = wave >= 2 ? sc(2.0f + static_cast<float>(wave) * 0.42f) : 0;
        c.flyers = sc(6.0f + static_cast<float>(wave) * 1.8f);
        c.burrowers = wave >= 2 ? sc(2.0f + static_cast<float>(wave) * 0.45f) : 0;
        c.shielders = wave >= 3 ? sc(1.8f + static_cast<float>(wave) * 0.45f) : 0;
        c.healers = wave >= 4 ? sc(1.2f + static_cast<float>(wave) * 0.3f) : 0;
        break;
    case 12: // Ironwork Foundry: Clockwork Siege — heavy Juggernauts, Shielders, Disruptors, Exploders!
        c.walkers = sc(12.0f + 5.0f * static_cast<float>(wave));
        c.juggernauts = wave >= 2 ? sc(1.4f + static_cast<float>(wave) * 0.38f) : 0;
        c.shielders = sc(2.8f + static_cast<float>(wave) * 0.60f);
        c.disruptors = wave >= 2 ? sc(1.5f + static_cast<float>(wave) * 0.38f) : 0;
        c.exploders = wave >= 3 ? sc(2.5f + static_cast<float>(wave) * 0.50f) : 0;
        c.warlords = wave >= 3 ? sc(1.2f + static_cast<float>(wave - 1) * 0.30f) : 0;
        c.barrels = 4 + wave / 2;
        break;
    case 13: // Bone Catacombs: Haunted Ossuary — introduces Necromancers + Phantoms, Healers & Burrowers!
        c.walkers = sc(14.0f + 6.0f * static_cast<float>(wave));
        c.necromancers = wave >= 2 ? sc(1.2f + static_cast<float>(wave) * 0.34f) : 0;
        c.phantoms = wave >= 2 ? sc(2.4f + static_cast<float>(wave) * 0.50f) : 0;
        c.healers = wave >= 3 ? sc(1.4f + static_cast<float>(wave) * 0.32f) : 0;
        c.burrowers = wave >= 3 ? sc(1.8f + static_cast<float>(wave) * 0.40f) : 0;
        c.shielders = wave >= 3 ? sc(2.0f + static_cast<float>(wave) * 0.42f) : 0;
        c.warlords = wave >= 5 ? sc(1.0f + static_cast<float>(wave - 4) * 0.28f) : 0;
        break;
    case 14: // Shattered Glacier: Absolute Zero — Shielders, Splitters, Juggernauts, Phantoms & Flyers!
        c.walkers = sc(13.0f + 5.5f * static_cast<float>(wave));
        c.shielders = sc(3.0f + static_cast<float>(wave) * 0.60f);
        c.splitters = sc(2.4f + static_cast<float>(wave) * 0.50f);
        c.juggernauts = wave >= 2 ? sc(1.2f + static_cast<float>(wave) * 0.35f) : 0;
        c.phantoms = wave >= 3 ? sc(2.0f + static_cast<float>(wave) * 0.45f) : 0;
        c.flyers = wave >= 2 ? sc(6.0f + static_cast<float>(wave) * 1.6f) : 0;
        c.disruptors = wave >= 4 ? sc(1.2f + static_cast<float>(wave - 2) * 0.30f) : 0;
        break;
    case 15: // Clockwork Citadel: Overclocked Forge — Industrial Armada!
        c.walkers = sc(12.0f + 5.0f * static_cast<float>(wave));
        c.runners = sc(8.0f + 3.5f * static_cast<float>(wave));
        c.juggernauts = sc(1.5f + static_cast<float>(wave) * 0.42f);
        c.disruptors = sc(1.8f + static_cast<float>(wave) * 0.42f);
        c.shielders = wave >= 2 ? sc(2.5f + static_cast<float>(wave) * 0.55f) : 0;
        c.berserkers = wave >= 3 ? sc(2.0f + static_cast<float>(wave) * 0.42f) : 0;
        c.warlords = wave >= 2 ? sc(1.4f + static_cast<float>(wave) * 0.35f) : 0;
        c.barrels = 4 + wave / 2;
        break;
    case 16: // Abyssal Maelstrom: Deep Storm — Phantoms, Burrowers, Spitters, Disruptors & Flyers!
        c.walkers = sc(12.0f + 5.0f * static_cast<float>(wave));
        c.flyers = sc(9.0f + static_cast<float>(wave) * 2.2f);
        c.phantoms = sc(2.6f + static_cast<float>(wave) * 0.55f);
        c.burrowers = sc(2.2f + static_cast<float>(wave) * 0.48f);
        c.spitters = wave >= 2 ? sc(2.0f + static_cast<float>(wave) * 0.42f) : 0;
        c.disruptors = wave >= 2 ? sc(1.5f + static_cast<float>(wave) * 0.38f) : 0;
        c.berserkers = wave >= 3 ? sc(2.0f + static_cast<float>(wave) * 0.42f) : 0;
        break;
    case 17: // Plague Sanctum: Blight Surge — Healers, Necromancers, Splitters, Exploders & Warlords!
        c.walkers = sc(14.0f + 5.5f * static_cast<float>(wave));
        c.healers = sc(2.0f + static_cast<float>(wave) * 0.42f);
        c.necromancers = wave >= 2 ? sc(1.6f + static_cast<float>(wave) * 0.38f) : 0;
        c.splitters = sc(2.6f + static_cast<float>(wave) * 0.50f);
        c.exploders = sc(3.0f + static_cast<float>(wave) * 0.55f);
        c.spitters = wave >= 2 ? sc(1.8f + static_cast<float>(wave) * 0.40f) : 0;
        c.warlords = wave >= 3 ? sc(1.4f + static_cast<float>(wave - 1) * 0.34f) : 0;
        break;
    case 18: // Soul Citadel: Spectral Eclipse — Necromancers, Phantoms, Juggernauts, Shielders & Warlords!
        c.walkers = sc(12.0f + 5.0f * static_cast<float>(wave));
        c.necromancers = sc(1.8f + static_cast<float>(wave) * 0.40f);
        c.phantoms = sc(2.8f + static_cast<float>(wave) * 0.55f);
        c.juggernauts = wave >= 2 ? sc(1.4f + static_cast<float>(wave) * 0.38f) : 0;
        c.shielders = sc(2.6f + static_cast<float>(wave) * 0.52f);
        c.healers = wave >= 3 ? sc(1.5f + static_cast<float>(wave) * 0.34f) : 0;
        c.warlords = wave >= 2 ? sc(1.4f + static_cast<float>(wave) * 0.36f) : 0;
        break;
    case 19: // Starfall Bastion: Cosmic Rift — High-Mobility Elite Combined-Arms!
        c.walkers = sc(12.0f + 5.0f * static_cast<float>(wave));
        c.phantoms = sc(2.8f + static_cast<float>(wave) * 0.55f);
        c.disruptors = sc(1.8f + static_cast<float>(wave) * 0.40f);
        c.juggernauts = wave >= 2 ? sc(1.4f + static_cast<float>(wave) * 0.38f) : 0;
        c.necromancers = wave >= 3 ? sc(1.4f + static_cast<float>(wave - 1) * 0.34f) : 0;
        c.berserkers = wave >= 2 ? sc(2.2f + static_cast<float>(wave) * 0.45f) : 0;
        c.flyers = sc(7.0f + static_cast<float>(wave) * 1.8f);
        c.warlords = wave >= 3 ? sc(1.4f + static_cast<float>(wave - 1) * 0.36f) : 0;
        break;
    default: // Stage 20 (The Singularity) & Endless: Full Supreme Combined-Arms Gauntlet!
        c.walkers = sc(14.0f + 5.5f * static_cast<float>(wave));
        c.exploders = wave >= 2 ? sc(2.4f + static_cast<float>(wave) * 0.48f) : 0;
        c.spitters = wave >= 2 ? sc(1.6f + static_cast<float>(wave) * 0.38f) : 0;
        c.splitters = wave >= 2 ? sc(1.8f + static_cast<float>(wave) * 0.42f) : 0;
        c.shielders = wave >= 2 ? sc(2.2f + static_cast<float>(wave) * 0.48f) : 0;
        c.flyers = wave >= 2 ? sc(6.0f + static_cast<float>(wave) * 1.8f) : 0;
        c.healers = wave >= 3 ? sc(1.4f + static_cast<float>(wave) * 0.32f) : 0;
        c.burrowers = wave >= 3 ? sc(1.6f + static_cast<float>(wave) * 0.34f) : 0;
        c.berserkers = wave >= 2 ? sc(1.8f + static_cast<float>(wave) * 0.40f) : 0;
        c.warlords = wave >= 2 ? sc(1.5f + static_cast<float>(wave) * 0.36f) : 0;
        c.phantoms = wave >= 2 ? sc(2.2f + static_cast<float>(wave) * 0.45f) : 0;
        c.juggernauts = wave >= 3 ? sc(1.4f + static_cast<float>(wave - 1) * 0.36f) : 0;
        c.disruptors = wave >= 2 ? sc(1.6f + static_cast<float>(wave) * 0.36f) : 0;
        c.necromancers = wave >= 3 ? sc(1.4f + static_cast<float>(wave - 1) * 0.34f) : 0;
        c.barrels = 4 + wave / 2;
        break;
    }

    if (wave == MINI_BOSS_WAVE) {
        // Stage 20 Grand Finale Wave 5 unleashes Twin Void Wardens!
        c.bosses = (stage == 20) ? 2 : 1;
        c.mini_boss = true;
    } else if (wave == WAVES_PER_STAGE) {
        c.bosses = 1;
    }
    return c;
}

inline float wave_duration(int wave) {
    return 18.0f + 1.6f * static_cast<float>(wave);
}

inline std::vector<SpawnEvent> build_wave(int stage, int wave, Rng& rng) {
    constexpr float margin = 40.0f;
    constexpr float lo_x = margin;
    constexpr float hi_x = VIRTUAL_W - margin;
    auto counts = wave_counts(stage, wave);
    float duration = wave_duration(wave);
    std::vector<SpawnEvent> out;
    out.reserve(static_cast<size_t>(counts.total()));

    // Tactical formation patterns make every wave read like a coordinated battle plan!
    int archetype = (stage * 3 + wave) % 4; // 0=Pincer Flanks, 1=Shield Phalanx, 2=Siege Column, 3=Aerial V-Sweep

    auto emit = [&](EnemyType type, int count) {
        if (count <= 0) return;
        int surged = count * 2 / 3;
        int trickle = count - surged;
        int surges = std::max(1, std::min(4, surged / 7));
        for (int s = 0; s < surges && surged > 0; ++s) {
            int in_surge = (s == surges - 1) ? surged : surged / (surges - s);
            surged -= in_surge;
            float t0 = duration * (0.06f + 0.84f * (static_cast<float>(s) + rng.unit()) / static_cast<float>(surges));
            if (archetype == 0 && (type == EnemyType::Runner || type == EnemyType::Phantom)) {
                // Pincer Flank: split the rush simultaneously down the far left and far right flanks!
                for (int i = 0; i < in_surge; ++i) {
                    bool left = (i % 2 == 0);
                    float x = left ? rng.uniform(lo_x, lo_x + 115.0f) : rng.uniform(hi_x - 115.0f, hi_x);
                    float t = t0 + static_cast<float>(i / 2) * 0.12f;
                    out.push_back({std::min(t, duration), type, std::clamp(x, lo_x, hi_x)});
                }
            } else if (archetype == 3 && type == EnemyType::Flyer) {
                // Aerial V-Formation chevron swoop!
                float cx = rng.uniform(lo_x + 150.0f, hi_x - 150.0f);
                for (int i = 0; i < in_surge; ++i) {
                    int rank = (i + 1) / 2;
                    float side = (i % 2 == 0) ? -1.0f : 1.0f;
                    float x = cx + side * static_cast<float>(rank) * 32.0f;
                    float t = t0 + static_cast<float>(rank) * 0.14f;
                    out.push_back({std::min(t, duration), type, std::clamp(x, lo_x, hi_x)});
                }
            } else if ((archetype == 1 && type == EnemyType::Shielder) || rng.chance(0.32f)) {
                // Disciplined horizontal shield-wall line across the field!
                for (int i = 0; i < in_surge; ++i) {
                    float x = lo_x + (hi_x - lo_x) * (static_cast<float>(i) + 0.5f) / static_cast<float>(in_surge);
                    float t = t0 + rng.uniform(0.0f, 0.28f);
                    out.push_back({std::min(t, duration), type, std::clamp(x, lo_x, hi_x)});
                }
            } else {
                float cx = rng.uniform(lo_x + 90.0f, hi_x - 90.0f);
                for (int i = 0; i < in_surge; ++i) {
                    float x = cx + rng.uniform(-110.0f, 110.0f);
                    float t = t0 + rng.uniform(0.0f, 1.6f);
                    out.push_back({std::min(t, duration), type, std::clamp(x, lo_x, hi_x)});
                }
            }
        }
        for (int i = 0; i < trickle; ++i) {
            out.push_back({rng.uniform(0.0f, duration), type, rng.uniform(lo_x, hi_x)});
        }
    };

    emit(EnemyType::Walker, counts.walkers);
    emit(EnemyType::Runner, counts.runners);
    emit(EnemyType::Splitter, counts.splitters);
    emit(EnemyType::Shielder, counts.shielders);
    emit(EnemyType::Flyer, counts.flyers);
    emit(EnemyType::Phantom, counts.phantoms);

    // Siege Column: group heavy Juggernauts/Brutes with Warlords in coherent pushes!
    float col_x = rng.uniform(lo_x + 130.0f, hi_x - 130.0f);
    for (int i = 0; i < counts.brutes; ++i) {
        float x =
            (archetype == 2 && i % 2 == 0) ? col_x + rng.uniform(-75.0f, 75.0f) : rng.uniform(lo_x + 40, hi_x - 40);
        out.push_back({duration * (0.18f + 0.72f * rng.unit()), EnemyType::Brute, std::clamp(x, lo_x, hi_x)});
    }
    for (int i = 0; i < counts.juggernauts; ++i) {
        float x = (archetype == 2) ? col_x + rng.uniform(-80.0f, 80.0f) : rng.uniform(lo_x + 60, hi_x - 60);
        out.push_back({duration * (0.20f + 0.65f * rng.unit()), EnemyType::Juggernaut, std::clamp(x, lo_x, hi_x)});
    }
    for (int i = 0; i < counts.exploders; ++i) {
        out.push_back({duration * (0.15f + 0.8f * rng.unit()), EnemyType::Exploder, rng.uniform(lo_x, hi_x)});
    }
    for (int i = 0; i < counts.healers; ++i) {
        out.push_back({duration * (0.18f + 0.65f * rng.unit()), EnemyType::Healer, rng.uniform(lo_x + 50, hi_x - 50)});
    }
    for (int i = 0; i < counts.burrowers; ++i) {
        out.push_back(
            {duration * (0.12f + 0.75f * rng.unit()), EnemyType::Burrower, rng.uniform(lo_x + 30, hi_x - 30)});
    }
    for (int i = 0; i < counts.berserkers; ++i) {
        out.push_back(
            {duration * (0.16f + 0.72f * rng.unit()), EnemyType::Berserker, rng.uniform(lo_x + 30, hi_x - 30)});
    }
    for (int i = 0; i < counts.warlords; ++i) {
        float x = (archetype == 2) ? col_x + rng.uniform(-50.0f, 50.0f) : rng.uniform(lo_x + 60, hi_x - 60);
        out.push_back({duration * (0.22f + 0.6f * rng.unit()), EnemyType::Warlord, std::clamp(x, lo_x, hi_x)});
    }
    for (int i = 0; i < counts.disruptors; ++i) {
        out.push_back(
            {duration * (0.16f + 0.66f * rng.unit()), EnemyType::Disruptor, rng.uniform(lo_x + 50, hi_x - 50)});
    }
    for (int i = 0; i < counts.necromancers; ++i) {
        out.push_back(
            {duration * (0.18f + 0.62f * rng.unit()), EnemyType::Necromancer, rng.uniform(lo_x + 60, hi_x - 60)});
    }
    // Barrels drift in the thick of a surge, where a well-timed shot clears the most.
    for (int i = 0; i < counts.barrels; ++i) {
        out.push_back({duration * (0.14f + 0.72f * rng.unit()), EnemyType::Barrel, rng.uniform(lo_x + 60, hi_x - 60)});
    }
    for (int i = 0; i < counts.spitters; ++i) {
        out.push_back({duration * (0.1f + 0.6f * rng.unit()), EnemyType::Spitter, rng.uniform(lo_x, hi_x)});
    }
    if (counts.bosses == 1) {
        out.push_back({duration * 0.30f, EnemyType::Boss, VIRTUAL_W * 0.5f, counts.mini_boss});
    } else if (counts.bosses >= 2) {
        for (int b = 0; b < counts.bosses; ++b) {
            float bx =
                lo_x + 150.0f + (hi_x - lo_x - 300.0f) * static_cast<float>(b) / static_cast<float>(counts.bosses - 1);
            out.push_back({duration * (0.28f + 0.08f * static_cast<float>(b)), EnemyType::Boss, bx, counts.mini_boss});
        }
    }

    std::ranges::sort(out, {}, &SpawnEvent::time);
    return out;
}

inline WaveMod roll_wave_mod(int stage, int wave, Rng& rng) {
    if (wave < 3 || wave == MINI_BOSS_WAVE || wave == WAVES_PER_STAGE) return WaveMod::None;
    float chance = std::min(0.82f, 0.24f + 0.05f * static_cast<float>(wave) + 0.06f * static_cast<float>(stage - 1));
    if (!rng.chance(chance)) return WaveMod::None;
    return static_cast<WaveMod>(rng.range(1, static_cast<int>(WaveMod::Count) - 1));
}

// The director's threat level stretches a wave: harder enemies, and more of them.
inline float threat_hp_mult(float threat) {
    return threat;
}

// How much a run is expected to snowball from its opening firepower by a given wave.
inline float expected_growth(int wave) {
    return std::pow(1.45f, static_cast<float>(std::max(wave, 1) - 1));
}

// Enemies answer the in-run snowball only (gates, cards, levels), measured against the power
// the run opened with. Permanent upgrades raise that opening power, so they stay a real edge
// instead of being scaled away.
inline float power_hp_mult(float player_power, float start_power, int wave) {
    float ratio = player_power / (std::max(1.0f, start_power) * expected_growth(wave));
    return ratio > 1.0f ? std::pow(ratio, 0.75f) : 1.0f;
}
// The shortest a boss fight can be, however strong the player is: long enough to see every move
// the body has. Damage past that pace is turned aside, except while the boss is broken or has
// just overreached, so skill still shortens the fight.
inline float boss_min_seconds(bool mini, bool capstone, DifficultyMode mode) {
    float base = mini ? 17.0f : capstone ? 34.0f : 27.0f;
    return base * (mode == DifficultyMode::Recruit ? 0.85f : mode == DifficultyMode::Nightmare ? 1.15f : 1.0f);
}

// `heat` is the share of its health the boss has lost lately, bled off at the pace above.
inline float boss_guard_mult(float heat) {
    return std::exp(-30.0f * std::max(0.0f, heat - 0.04f));
}

inline float threat_count_mult(float threat) {
    return std::sqrt(threat);
}

} // namespace ls
