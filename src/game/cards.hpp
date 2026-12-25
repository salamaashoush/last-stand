#pragma once
#include "core/rng.hpp"
#include <algorithm>
#include <array>
#include <cstdint>

namespace ls {

enum class CardId : uint8_t {
    Multishot,
    RapidFire,
    HeavyRounds,
    Piercing,
    Ricochet,
    Incendiary,
    Cryo,
    Explosive,
    Critical,
    ChainLightning,
    Airstrike,
    Reinforcements,
    Fortify,
    Plunder,
    GateMaster,
    CallIn,
    BulletStorm,
    Inferno,
    ThunderGod,
    Shatter,
    Overclock,
    FieldRepair,
    Executioner,
    ShockwaveRounds,
    Adrenaline,
    PhantomBarrage,
    OrbitalStrike,
    FortressOverdrive,
    Skyfall,
    SawDrone,
    FrostOrb,
    GravityWell,
    Minefield,
    WolfPack,
    Armageddon,
    Buzzstorm,
    WinterStar,
    BlackHole,
    Doomfield,
    AlphaPack,
    Count
};

inline constexpr int CARD_COUNT = static_cast<int>(CardId::Count);

// Abilities act on the field by themselves, passives sharpen everything else. A run has room for
// a handful of each, so every pick shapes the build.
enum class CardKind : uint8_t { Ability, Passive, Instant, Evolution };

inline constexpr int PASSIVE_SLOTS = 5;

enum class Rarity : uint8_t { Common, Rare, Epic, Evolution };

struct Requirement {
    CardId card;
    int level;
};

struct CardDef {
    CardId id;
    const char* name;
    const char* desc;
    int max_level; // 0 = unlimited
    int weight;
    Rarity rarity;
    std::array<Requirement, 2> needs{{{CardId::Count, 0}, {CardId::Count, 0}}};
};

inline constexpr std::array<CardDef, CARD_COUNT> CARD_DEFS{{
    {CardId::Multishot, "MULTISHOT", "+1 bullet\nper shot", 5, 7, Rarity::Rare},
    {CardId::RapidFire, "RAPID FIRE", "+25% fire\nrate", 6, 10, Rarity::Common},
    {CardId::HeavyRounds, "HEAVY ROUNDS", "+35% bullet\ndamage", 8, 10, Rarity::Common},
    {CardId::Piercing, "PIERCING", "Bullets pass\nthrough +1", 4, 7, Rarity::Rare},
    {CardId::Ricochet, "RICOCHET", "Bullets bounce\nto +1 target", 3, 5, Rarity::Rare},
    {CardId::Incendiary, "INCENDIARY", "Hits set\nenemies ablaze", 4, 6, Rarity::Rare},
    {CardId::Cryo, "CRYO ROUNDS", "Hits slow\nenemies", 3, 6, Rarity::Common},
    {CardId::Explosive, "EXPLOSIVE", "Bullets burst\non impact", 4, 4, Rarity::Epic},
    {CardId::Critical, "DEADEYE", "+12% crit,\ncrits x3", 4, 7, Rarity::Common},
    {CardId::ChainLightning, "STORMCALLER", "Lightning arcs\nthrough hordes", 5, 4, Rarity::Epic},
    {CardId::Airstrike, "BOMBER PILOT", "Stronger, faster\nairstrikes", 4, 5, Rarity::Rare},
    {CardId::Reinforcements, "REINFORCEMENTS", "+6 soldiers\nright now", 0, 8, Rarity::Common},
    {CardId::Fortify, "FORTIFY", "+30% wall HP\nand full repair", 4, 6, Rarity::Common},
    {CardId::Plunder, "PLUNDER", "+50% coins\nfrom kills", 3, 5, Rarity::Common},
    {CardId::GateMaster, "GATE MASTER", "Gates grow\ntwice as fast", 2, 4, Rarity::Rare},
    {CardId::CallIn, "CALL IN", "A new unit type\njoins the squad", 4, 6, Rarity::Epic},
    {CardId::BulletStorm,
     "BULLET STORM",
     "+2 bullets and\n+50% fire rate",
     1,
     30,
     Rarity::Evolution,
     {{{CardId::Multishot, 3}, {CardId::RapidFire, 3}}}},
    {CardId::Inferno,
     "INFERNO",
     "Burning foes\nexplode in fire",
     1,
     30,
     Rarity::Evolution,
     {{{CardId::Incendiary, 2}, {CardId::Explosive, 1}}}},
    {CardId::ThunderGod,
     "THUNDER GOD",
     "Lightning crits\nand forks twice",
     1,
     30,
     Rarity::Evolution,
     {{{CardId::ChainLightning, 2}, {CardId::Critical, 2}}}},
    {CardId::Shatter,
     "SHATTER",
     "Chilled foes burst\ninto ice shards",
     1,
     30,
     Rarity::Evolution,
     {{{CardId::Cryo, 2}, {CardId::Piercing, 2}}}},
    {CardId::Overclock, "OVERCLOCK", "+35% turret dmg\n& +25% speed", 4, 6, Rarity::Rare},
    {CardId::FieldRepair, "ENGINEERS", "Kills heal wall\n& +30% repairs", 3, 5, Rarity::Rare},
    {CardId::Executioner, "EXECUTIONER", "+45% vs low HP\n& +25% vs Boss", 3, 6, Rarity::Rare},
    {CardId::ShockwaveRounds, "PULSE ROUNDS", "Every 20th shot\nblasts shockwave", 3, 4, Rarity::Epic},
    {CardId::Adrenaline, "ADRENALINE", "Hero powers charge\n+35% faster", 3, 5, Rarity::Rare},
    {CardId::PhantomBarrage,
     "PHANTOM SPLIT",
     "Shots split into\n2 seeking rounds",
     1,
     30,
     Rarity::Evolution,
     {{{CardId::Ricochet, 2}, {CardId::Piercing, 2}}}},
    {CardId::OrbitalStrike,
     "ORBITAL FURY",
     "Airstrikes drop\nplasma napalm",
     1,
     30,
     Rarity::Evolution,
     {{{CardId::Airstrike, 2}, {CardId::Explosive, 2}}}},
    {CardId::FortressOverdrive,
     "AEGIS WALL",
     "Energy wall shield\n& super turrets",
     1,
     30,
     Rarity::Evolution,
     {{{CardId::Fortify, 2}, {CardId::Overclock, 2}}}},
    {CardId::Skyfall, "SKYFALL", "Meteors hunt\nthe thickest pack", 5, 6, Rarity::Epic},
    {CardId::SawDrone, "SAW DRONE", "A blade sweeps\nthe field", 5, 6, Rarity::Epic},
    {CardId::FrostOrb, "FROST ORB", "Drifting orb\nsprays ice", 5, 6, Rarity::Epic},
    {CardId::GravityWell, "GRAVITY WELL", "Drags foes into\none spot", 5, 6, Rarity::Epic},
    {CardId::Minefield, "MINEFIELD", "Mines guard\nthe wall", 5, 6, Rarity::Rare},
    {CardId::WolfPack, "WOLF PACK", "Spirit wolves\nrun them down", 5, 6, Rarity::Epic},
    {CardId::Armageddon,
     "ARMAGEDDON",
     "The sky burns",
     1,
     30,
     Rarity::Evolution,
     {{{CardId::Skyfall, 3}, {CardId::HeavyRounds, 1}}}},
    {CardId::Buzzstorm,
     "BUZZSTORM",
     "Three golden blades",
     1,
     30,
     Rarity::Evolution,
     {{{CardId::SawDrone, 3}, {CardId::Plunder, 1}}}},
    {CardId::WinterStar,
     "WINTER STAR",
     "The orb bursts\nand freezes all",
     1,
     30,
     Rarity::Evolution,
     {{{CardId::FrostOrb, 3}, {CardId::ShockwaveRounds, 1}}}},
    {CardId::BlackHole,
     "BLACK HOLE",
     "The well collapses",
     1,
     30,
     Rarity::Evolution,
     {{{CardId::GravityWell, 3}, {CardId::Executioner, 1}}}},
    {CardId::Doomfield,
     "DOOMFIELD",
     "Mines chain and\nre-arm",
     1,
     30,
     Rarity::Evolution,
     {{{CardId::Minefield, 3}, {CardId::FieldRepair, 1}}}},
    {CardId::AlphaPack,
     "ALPHA PACK",
     "Golden wolves lead",
     1,
     30,
     Rarity::Evolution,
     {{{CardId::WolfPack, 3}, {CardId::Adrenaline, 1}}}},
}};

inline CardKind card_kind(CardId id) {
    switch (id) {
    case CardId::Explosive:
    case CardId::Incendiary:
    case CardId::Cryo:
    case CardId::ChainLightning:
    case CardId::Airstrike:
    case CardId::ShockwaveRounds:
    case CardId::Skyfall:
    case CardId::SawDrone:
    case CardId::FrostOrb:
    case CardId::GravityWell:
    case CardId::Minefield:
    case CardId::WolfPack:
        return CardKind::Ability;
    case CardId::Reinforcements:
    case CardId::CallIn:
        return CardKind::Instant;
    default:
        return CARD_DEFS[static_cast<size_t>(id)].rarity == Rarity::Evolution ? CardKind::Evolution : CardKind::Passive;
    }
}

inline const CardDef& card_def(CardId id) {
    return CARD_DEFS[static_cast<size_t>(id)];
}

// True when taking `id` next completes an evolution recipe.
inline bool completes_evolution(const std::array<int, CARD_COUNT>& levels, CardId id) {
    for (const auto& def : CARD_DEFS) {
        if (def.rarity != Rarity::Evolution || levels[static_cast<size_t>(def.id)] > 0) continue;
        bool uses = false, ready = true;
        for (const auto& req : def.needs) {
            int have = levels[static_cast<size_t>(req.card)] + (req.card == id ? 1 : 0);
            uses |= req.card == id && have == req.level;
            ready &= have >= req.level;
        }
        if (uses && ready) return true;
    }
    return false;
}

// Finds an Evolution card that uses `id` as one of its ingredients (returns Count if none).
inline CardId evolution_for(CardId id) {
    for (const auto& def : CARD_DEFS) {
        if (def.rarity != Rarity::Evolution) continue;
        for (const auto& req : def.needs) {
            if (req.card == id) return def.id;
        }
    }
    return CardId::Count;
}

inline CardId evolution_partner(CardId id) {
    CardId evo = evolution_for(id);
    if (evo == CardId::Count) return CardId::Count;
    const auto& def = card_def(evo);
    for (const auto& req : def.needs) {
        if (req.card != CardId::Count && req.card != id) return req.card;
    }
    return CardId::Count;
}

struct RunStats {
    int multishot{1};
    float fire_rate{2.0f};
    float damage{10.0f};
    int pierce{0};
    int ricochet{0};
    float burn_ratio{0.0f};
    float slow{0.0f};
    float explosive_radius{0.0f};
    float crit_chance{0.05f};
    float crit_mult{2.0f};
    int chain_level{0};
    int airstrike_level{1};
    float coin_mult{1.0f};
    float gate_growth{1.0f};
    float wall_max{1000.0f};
    float turret_damage_mult{1.0f};
    float turret_rate_mult{1.0f};
    int field_repair_level{0};
    float execute_bonus{0.0f};
    float boss_bonus{0.0f};
    int shockwave_level{0};
    float ability_charge_mult{1.0f};
    bool inferno{false};
    bool thunder_god{false};
    bool shatter{false};
    bool phantom_barrage{false};
    bool orbital_strike{false};
    bool aegis_wall{false};
    int ability_slots{5};
    std::array<int, CARD_COUNT> card_levels{};

    int level_of(CardId id) const { return card_levels[static_cast<size_t>(id)]; }

    int slots_used(CardKind k) const {
        int n = 0;
        for (const auto& d : CARD_DEFS) n += level_of(d.id) > 0 && card_kind(d.id) == k ? 1 : 0;
        return n;
    }

    float airstrike_cooldown() const { return std::max(8.0f, 26.0f - 4.0f * static_cast<float>(airstrike_level - 1)); }
    int airstrike_bombs() const { return (6 + 3 * (airstrike_level - 1)) + (orbital_strike ? 4 : 0); }
    float airstrike_damage() const {
        return damage * (8.0f + 4.0f * static_cast<float>(airstrike_level - 1)) * (orbital_strike ? 1.75f : 1.0f);
    }
    float chain_interval() const { return std::max(0.35f, 1.4f - 0.2f * static_cast<float>(chain_level)); }
    int chain_targets() const { return (3 + 2 * chain_level) * (thunder_god ? 2 : 1); }
    float burn_dps() const { return damage * burn_ratio; }
};

struct CardEffect {
    int soldiers{0};
    float repair_fraction{0.0f};
    bool call_in{false};
    bool grant_shield{false};
};

inline bool card_available(const RunStats& s, CardId id) {
    const auto& def = card_def(id);
    if (def.max_level != 0 && s.level_of(id) >= def.max_level) return false;
    for (const auto& req : def.needs) {
        if (req.card != CardId::Count && s.level_of(req.card) < req.level) return false;
    }
    if (s.level_of(id) == 0) {
        CardKind k = card_kind(id);
        if (k == CardKind::Ability && s.slots_used(k) >= s.ability_slots) return false;
        if (k == CardKind::Passive && s.slots_used(k) >= PASSIVE_SLOTS) return false;
    }
    return true;
}

inline CardEffect apply_card(RunStats& s, CardId id) {
    CardEffect fx;
    s.card_levels[static_cast<size_t>(id)]++;
    switch (id) {
    case CardId::Multishot:
        s.multishot += 1;
        break;
    case CardId::RapidFire:
        s.fire_rate *= 1.25f;
        break;
    case CardId::HeavyRounds:
        s.damage *= 1.35f;
        break;
    case CardId::Piercing:
        s.pierce += 1;
        break;
    case CardId::Ricochet:
        s.ricochet += 1;
        break;
    case CardId::Incendiary:
        s.burn_ratio += 0.6f;
        break;
    case CardId::Cryo:
        s.slow = std::min(0.65f, s.slow + 0.30f);
        break;
    case CardId::Explosive:
        s.explosive_radius += 26.0f;
        break;
    case CardId::Critical:
        s.crit_chance += 0.12f;
        s.crit_mult = 3.0f;
        break;
    case CardId::ChainLightning:
        s.chain_level += 1;
        break;
    case CardId::Airstrike:
        s.airstrike_level += 1;
        break;
    case CardId::Reinforcements:
        fx.soldiers = 6;
        break;
    case CardId::Fortify:
        s.wall_max *= 1.3f;
        fx.repair_fraction = 1.0f;
        break;
    case CardId::Plunder:
        s.coin_mult += 0.5f;
        break;
    case CardId::GateMaster:
        s.gate_growth *= 2.0f;
        break;
    case CardId::CallIn:
        fx.call_in = true;
        fx.soldiers = 4;
        break;
    case CardId::BulletStorm:
        s.multishot += 2;
        s.fire_rate *= 1.5f;
        break;
    case CardId::Inferno:
        s.inferno = true;
        s.burn_ratio += 0.4f;
        break;
    case CardId::ThunderGod:
        s.thunder_god = true;
        break;
    case CardId::Shatter:
        s.shatter = true;
        s.slow = std::min(0.7f, s.slow + 0.1f);
        break;
    case CardId::Overclock:
        s.turret_damage_mult *= 1.35f;
        s.turret_rate_mult *= 1.25f;
        break;
    case CardId::FieldRepair:
        s.field_repair_level += 1;
        fx.repair_fraction = 0.2f;
        break;
    case CardId::Executioner:
        s.execute_bonus += 0.45f;
        s.boss_bonus += 0.25f;
        break;
    case CardId::ShockwaveRounds:
        s.shockwave_level += 1;
        break;
    case CardId::Adrenaline:
        s.ability_charge_mult += 0.35f;
        break;
    case CardId::PhantomBarrage:
        s.phantom_barrage = true;
        s.ricochet += 1;
        break;
    case CardId::OrbitalStrike:
        s.orbital_strike = true;
        s.airstrike_level += 1;
        break;
    case CardId::FortressOverdrive:
        s.aegis_wall = true;
        s.turret_damage_mult *= 1.4f;
        s.turret_rate_mult *= 1.25f;
        fx.grant_shield = true;
        break;
    case CardId::Skyfall:
    case CardId::SawDrone:
    case CardId::FrostOrb:
    case CardId::GravityWell:
    case CardId::Minefield:
    case CardId::WolfPack:
    case CardId::Armageddon:
    case CardId::Buzzstorm:
    case CardId::WinterStar:
    case CardId::BlackHole:
    case CardId::Doomfield:
    case CardId::AlphaPack:
        break; // the simulation reads their level directly
    case CardId::Count:
        break;
    }
    return fx;
}

inline std::array<CardId, 3> roll_cards(const RunStats& s, Rng& rng) {
    std::array<CardId, 3> picked{CardId::Reinforcements, CardId::Reinforcements, CardId::Reinforcements};
    std::array<bool, CARD_COUNT> taken{};
    int first = 0;
    // A finished recipe always gets the first seat: evolving is earned, not rolled.
    for (const auto& def : CARD_DEFS) {
        if (def.rarity != Rarity::Evolution || !card_available(s, def.id)) continue;
        picked[0] = def.id;
        taken[static_cast<size_t>(def.id)] = true;
        first = 1;
        break;
    }
    for (int slot = first; slot < 3; ++slot) {
        int total = 0;
        for (const auto& def : CARD_DEFS) {
            if (!taken[static_cast<size_t>(def.id)] && card_available(s, def.id)) total += def.weight;
        }
        if (total == 0) break;
        int roll = rng.range(0, total - 1);
        for (const auto& def : CARD_DEFS) {
            if (taken[static_cast<size_t>(def.id)] || !card_available(s, def.id)) continue;
            roll -= def.weight;
            if (roll < 0) {
                picked[static_cast<size_t>(slot)] = def.id;
                taken[static_cast<size_t>(def.id)] = true;
                break;
            }
        }
    }
    return picked;
}

} // namespace ls
