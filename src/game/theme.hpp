#pragma once
#include "core/rng.hpp"
#include "core/types.hpp"
#include "game/boss_patterns.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <string>

namespace ls {

inline constexpr int BIOME_COUNT = 10;

enum class Weather : uint8_t {
    Clear,
    Snow,
    Rain,
    Leaves,
    Embers,
    Dust,
    Fireflies,
    Spores,
    Starlight,
    Bubbles,
    Sparks,
    Souls,
    Meteors
};
enum class LockKind : uint8_t { Ice, Crate, Stone, Cage, Crystal };
enum class Decor : uint8_t { Trees, Rocks, Bones, Crystals, Ruins, Obelisks, Coral, Gears, Graves, Asteroids };
enum class StageHazard : uint8_t {
    Bountiful,
    Sandstorm,
    Permafrost,
    Magma,
    ToxicMire,
    Leylines,
    TidalSurge,
    ConveyorGrid,
    CursedGround,
    GravityRift
};

struct StageHazardDef {
    const char* name;
    const char* short_desc;
    Color accent;
};

inline constexpr std::array<StageHazardDef, BIOME_COUNT> STAGE_HAZARD_DEFS{{
    {"BOUNTIFUL LAND", "+25% coins & bonus supply crates", {120, 220, 100, 255}},
    {"SANDSTORM", "Gusts sweep foes & boost shot range", {238, 194, 110, 255}},
    {"PERMAFROST", "Ice slicks chill & slow advancing hordes", {130, 215, 255, 255}},
    {"MAGMA FISSURES", "Lava geysers erupt & scorch the horde", {255, 115, 50, 255}},
    {"TOXIC MIRE", "Spore pods burst into armor-melting fog", {160, 235, 90, 255}},
    {"ARCANE LEYLINES", "Rune circles supercharge bullets +35%", {175, 125, 255, 255}},
    {"TIDAL SURGE", "Riptides sweep lanes & coral pools zap foes", {70, 215, 220, 255}},
    {"CONVEYOR GRID", "Belt lanes speed foes; forge pads ignite shots", {255, 165, 65, 255}},
    {"CURSED GROUND", "Soul altars shield undead; shoot to shatter", {125, 245, 195, 255}},
    {"GRAVITY RIFT", "Chrono-wells slow lanes & rifts warp foes", {235, 115, 255, 255}},
}};

inline const StageHazardDef& stage_hazard_def(StageHazard h) {
    return STAGE_HAZARD_DEFS[static_cast<size_t>(h)];
}

inline const char* biome_name(int biome) {
    static const char* names[BIOME_COUNT] = {
        "VERDANT FRONTIER", "SCORCHED BADLANDS", "GLACIAL RIFT", "ASHEN CALDERA", "BLIGHTED MIRE",
        "ASTRAL CITADEL",   "SUNKEN ABYSS",      "IRON FOUNDRY", "NECROPOLIS",    "COSMIC RIFT",
    };
    return names[std::clamp(biome, 0, BIOME_COUNT - 1)];
}

struct Theme {
    int key{0};
    int biome{0};
    std::string name;
    std::string tagline;
    Color ground{};
    Color dark{};
    Color light{};
    Color stone{};
    Color court{};
    Color fog{};
    Color accent{};
    Color enemy_tint{};
    float enemy_tint_amount{0.0f};
    Weather weather{Weather::Clear};
    LockKind lock{LockKind::Crate};
    Decor decor{Decor::Rocks};
    StageHazard hazard{StageHazard::Bountiful};
    float night{0.0f};
    // 0=normal, 1=Blood Moon Blitz, 2=Cursed Phalanx, 3=Hellfire Cataclysm, 4=Eclipse Reckoning,
    // 5=Absolute Zero, 6=Overclocked Forge, 7=Whirlpool Maelstrom, 8=Blight Surge, 9=Spectral Eclipse, 10=Singularity
    int stage_twist{0};
};

inline Color jitter(Color c, Rng& rng, int amount) {
    auto j = [&](unsigned char v) {
        return static_cast<unsigned char>(std::clamp(v + rng.range(-amount, amount), 0, 255));
    };
    return {j(c.r), j(c.g), j(c.b), c.a};
}

inline Color blend(Color a, Color b, float t) {
    auto l = [t](unsigned char x, unsigned char y) {
        return static_cast<unsigned char>(static_cast<float>(x) + (static_cast<float>(y) - static_cast<float>(x)) * t);
    };
    return {l(a.r, b.r), l(a.g, b.g), l(a.b, b.b), l(a.a, b.a)};
}

// Handcrafted 20-stage campaign across 10 unique biomes (each with bespoke mood, palette, twist & landmark feel),
// plus deterministic procedural themes for Endless Mode (key > 20).
inline Theme make_theme(int key) {
    Theme t;
    t.key = key;
    if (key >= 1 && key <= 20) {
        switch (key) {
        case 1: // Stage 1: Sunlit Outpost — bright welcoming frontier
            t.biome = 0;
            t.name = "SUNLIT OUTPOST";
            t.tagline = "FRONTIER DEFENSE - LEARN THE WALL";
            t.ground = {96, 156, 74, 255};
            t.dark = {72, 128, 54, 255};
            t.light = {132, 184, 92, 255};
            t.stone = {170, 162, 150, 255};
            t.court = {88, 86, 80, 255};
            t.fog = {20, 38, 22, 255};
            t.accent = {140, 225, 96, 255};
            t.weather = Weather::Leaves;
            t.lock = LockKind::Crate;
            t.decor = Decor::Trees;
            t.hazard = StageHazard::Bountiful;
            t.night = 0.0f;
            return t;
        case 2: // Stage 2: Golden Dunes — aerial & tunneling desert ambush
            t.biome = 1;
            t.name = "GOLDEN DUNES";
            t.tagline = "SKY & SAND AMBUSH - FLYERS & BURROWERS";
            t.ground = {218, 186, 122, 255};
            t.dark = {190, 154, 94, 255};
            t.light = {240, 212, 154, 255};
            t.stone = {200, 170, 124, 255};
            t.court = {120, 98, 72, 255};
            t.fog = {68, 44, 18, 255};
            t.accent = {248, 198, 96, 255};
            t.enemy_tint = {235, 205, 110, 255};
            t.enemy_tint_amount = 0.14f;
            t.weather = Weather::Dust;
            t.lock = LockKind::Crate;
            t.decor = Decor::Bones;
            t.hazard = StageHazard::Sandstorm;
            t.night = 0.0f;
            return t;
        case 3: // Stage 3: Crystal Glacier — shielded frost phalanx & splitters
            t.biome = 2;
            t.name = "CRYSTAL GLACIER";
            t.tagline = "FROST PHALANX - SHIELDERS & SPLITTERS";
            t.ground = {214, 228, 244, 255};
            t.dark = {180, 200, 224, 255};
            t.light = {242, 248, 255, 255};
            t.stone = {146, 166, 190, 255};
            t.court = {76, 92, 116, 255};
            t.fog = {22, 38, 66, 255};
            t.accent = {115, 220, 255, 255};
            t.enemy_tint = {135, 215, 245, 255};
            t.enemy_tint_amount = 0.20f;
            t.weather = Weather::Snow;
            t.lock = LockKind::Ice;
            t.decor = Decor::Crystals;
            t.hazard = StageHazard::Permafrost;
            t.night = 0.0f;
            return t;
        case 4: // Stage 4: Obsidian Caldera — volatile volcanic stampede
            t.biome = 3;
            t.name = "OBSIDIAN CALDERA";
            t.tagline = "VOLCANIC STAMPEDE - EXPLODERS & BERSERKERS";
            t.ground = {84, 72, 72, 255};
            t.dark = {58, 48, 50, 255};
            t.light = {118, 94, 86, 255};
            t.stone = {104, 92, 90, 255};
            t.court = {50, 44, 46, 255};
            t.fog = {26, 8, 8, 255};
            t.accent = {255, 112, 42, 255};
            t.enemy_tint = {245, 115, 75, 255};
            t.enemy_tint_amount = 0.22f;
            t.weather = Weather::Embers;
            t.lock = LockKind::Crystal;
            t.decor = Decor::Bones;
            t.hazard = StageHazard::Magma;
            t.night = 0.14f;
            return t;
        case 5: // Stage 5: Venom Hollow — backline spitters & shaman healers
            t.biome = 4;
            t.name = "VENOM HOLLOW";
            t.tagline = "PLAGUE COVEN - SPITTERS & HEALERS";
            t.ground = {68, 96, 72, 255};
            t.dark = {46, 70, 54, 255};
            t.light = {98, 130, 86, 255};
            t.stone = {114, 126, 110, 255};
            t.court = {52, 64, 56, 255};
            t.fog = {14, 28, 18, 255};
            t.accent = {158, 238, 86, 255};
            t.enemy_tint = {150, 235, 105, 255};
            t.enemy_tint_amount = 0.20f;
            t.weather = Weather::Spores;
            t.lock = LockKind::Cage;
            t.decor = Decor::Trees;
            t.hazard = StageHazard::ToxicMire;
            t.night = 0.30f;
            return t;
        case 6: // Stage 6: Twilight Citadel — arcane warlords & phase phantoms
            t.biome = 5;
            t.name = "TWILIGHT CITADEL";
            t.tagline = "ARCANE LEGION - WARLORDS & PHASE PHANTOMS";
            t.ground = {68, 62, 98, 255};
            t.dark = {46, 42, 74, 255};
            t.light = {98, 90, 138, 255};
            t.stone = {108, 100, 134, 255};
            t.court = {46, 42, 70, 255};
            t.fog = {14, 10, 34, 255};
            t.accent = {180, 122, 255, 255};
            t.enemy_tint = {190, 120, 240, 255};
            t.enemy_tint_amount = 0.22f;
            t.weather = Weather::Starlight;
            t.lock = LockKind::Crystal;
            t.decor = Decor::Obelisks;
            t.hazard = StageHazard::Leylines;
            t.night = 0.34f;
            return t;
        case 7: // Stage 7: Blood-Moon Woods — frantic high-speed night blitz
            t.biome = 0;
            t.name = "BLOOD-MOON WOODS";
            t.tagline = "NIGHT BLITZ - FAST HORDE & +35% HERO CHARGE";
            t.ground = {76, 98, 66, 255};
            t.dark = {52, 70, 48, 255};
            t.light = {108, 126, 82, 255};
            t.stone = {126, 110, 114, 255};
            t.court = {64, 54, 58, 255};
            t.fog = {48, 10, 18, 255};
            t.accent = {255, 78, 92, 255};
            t.enemy_tint = {255, 95, 110, 255};
            t.enemy_tint_amount = 0.28f;
            t.weather = Weather::Fireflies;
            t.lock = LockKind::Stone;
            t.decor = Decor::Ruins;
            t.hazard = StageHazard::Bountiful;
            t.night = 0.42f;
            t.stage_twist = 1;
            return t;
        case 8: // Stage 8: Pharaoh's Crypt — heavily armored tomb siege & Juggernauts
            t.biome = 1;
            t.name = "PHARAOH'S CRYPT";
            t.tagline = "CURSED PHALANX - JUGGERNAUTS & RELIC GOLD";
            t.ground = {178, 134, 82, 255};
            t.dark = {144, 102, 58, 255};
            t.light = {212, 168, 108, 255};
            t.stone = {166, 134, 88, 255};
            t.court = {86, 66, 46, 255};
            t.fog = {46, 24, 10, 255};
            t.accent = {255, 185, 65, 255};
            t.enemy_tint = {245, 185, 70, 255};
            t.enemy_tint_amount = 0.26f;
            t.weather = Weather::Dust;
            t.lock = LockKind::Cage;
            t.decor = Decor::Rocks;
            t.hazard = StageHazard::Sandstorm;
            t.night = 0.28f;
            t.stage_twist = 2;
            return t;
        case 9: // Stage 9: Inferno Abyss — relentless molten cataclysm
            t.biome = 3;
            t.name = "INFERNO ABYSS";
            t.tagline = "HELLFIRE CATACLYSM - RAPID ERUPTIONS & DEMONS";
            t.ground = {56, 42, 46, 255};
            t.dark = {38, 28, 32, 255};
            t.light = {92, 62, 58, 255};
            t.stone = {78, 64, 66, 255};
            t.court = {38, 30, 34, 255};
            t.fog = {36, 6, 4, 255};
            t.accent = {255, 78, 36, 255};
            t.enemy_tint = {255, 85, 45, 255};
            t.enemy_tint_amount = 0.30f;
            t.weather = Weather::Embers;
            t.lock = LockKind::Crystal;
            t.decor = Decor::Ruins;
            t.hazard = StageHazard::Magma;
            t.night = 0.40f;
            t.stage_twist = 3;
            return t;
        case 10: // Stage 10: Eclipse Throne — Act II Sovereign Climax
            t.biome = 5;
            t.name = "ECLIPSE THRONE";
            t.tagline = "ACT II CLIMAX - THE SOVEREIGN'S LEGION";
            t.ground = {52, 42, 84, 255};
            t.dark = {34, 26, 60, 255};
            t.light = {86, 70, 126, 255};
            t.stone = {94, 82, 124, 255};
            t.court = {36, 30, 58, 255};
            t.fog = {18, 6, 36, 255};
            t.accent = {255, 205, 75, 255};
            t.enemy_tint = {225, 130, 255, 255};
            t.enemy_tint_amount = 0.25f;
            t.weather = Weather::Starlight;
            t.lock = LockKind::Crystal;
            t.decor = Decor::Obelisks;
            t.hazard = StageHazard::Leylines;
            t.night = 0.42f;
            t.stage_twist = 4;
            return t;

        // ==================== ACT III: THE DEEP & THE FORGE (STAGES 11-15) ====================
        case 11: // Stage 11: Coral Trench — Brand-new Sunken Abyss biome + Disruptors!
            t.biome = 6;
            t.name = "CORAL TRENCH";
            t.tagline = "SUNKEN ABYSS - TIDAL RIPTIDES & EMP DISRUPTORS";
            t.ground = {36, 98, 114, 255};
            t.dark = {22, 68, 86, 255};
            t.light = {58, 138, 152, 255};
            t.stone = {86, 132, 144, 255};
            t.court = {34, 62, 74, 255};
            t.fog = {8, 32, 46, 255};
            t.accent = {72, 232, 224, 255};
            t.enemy_tint = {82, 225, 220, 255};
            t.enemy_tint_amount = 0.24f;
            t.weather = Weather::Bubbles;
            t.lock = LockKind::Cage;
            t.decor = Decor::Coral;
            t.hazard = StageHazard::TidalSurge;
            t.night = 0.16f;
            return t;
        case 12: // Stage 12: Ironwork Foundry — Brand-new Iron Foundry steampunk citadel!
            t.biome = 7;
            t.name = "IRONWORK FOUNDRY";
            t.tagline = "CLOCKWORK FORGE - CONVEYOR BELTS & MECH SIEGE";
            t.ground = {92, 82, 76, 255};
            t.dark = {64, 56, 54, 255};
            t.light = {126, 112, 98, 255};
            t.stone = {112, 108, 116, 255};
            t.court = {58, 56, 62, 255};
            t.fog = {34, 20, 12, 255};
            t.accent = {255, 170, 56, 255};
            t.enemy_tint = {225, 165, 90, 255};
            t.enemy_tint_amount = 0.22f;
            t.weather = Weather::Sparks;
            t.lock = LockKind::Stone;
            t.decor = Decor::Gears;
            t.hazard = StageHazard::ConveyorGrid;
            t.night = 0.18f;
            return t;
        case 13: // Stage 13: Bone Catacombs — Brand-new Crimson Necropolis biome + Necromancers!
            t.biome = 8;
            t.name = "BONE CATACOMBS";
            t.tagline = "HAUNTED OSSUARY - SOUL ALTARS & NECROMANCERS";
            t.ground = {64, 56, 70, 255};
            t.dark = {42, 36, 50, 255};
            t.light = {94, 84, 102, 255};
            t.stone = {114, 106, 120, 255};
            t.court = {44, 40, 52, 255};
            t.fog = {18, 14, 28, 255};
            t.accent = {115, 245, 195, 255};
            t.enemy_tint = {130, 235, 190, 255};
            t.enemy_tint_amount = 0.24f;
            t.weather = Weather::Souls;
            t.lock = LockKind::Stone;
            t.decor = Decor::Graves;
            t.hazard = StageHazard::CursedGround;
            t.night = 0.36f;
            return t;
        case 14: // Stage 14: Shattered Glacier — Absolute Zero Arctic Whiteout!
            t.biome = 2;
            t.name = "SHATTERED GLACIER";
            t.tagline = "ABSOLUTE ZERO - BLIZZARD SURGES & FROST TITANS";
            t.ground = {174, 208, 236, 255};
            t.dark = {132, 168, 208, 255};
            t.light = {226, 242, 255, 255};
            t.stone = {114, 148, 186, 255};
            t.court = {56, 78, 110, 255};
            t.fog = {14, 34, 68, 255};
            t.accent = {95, 235, 255, 255};
            t.enemy_tint = {115, 225, 255, 255};
            t.enemy_tint_amount = 0.30f;
            t.weather = Weather::Snow;
            t.lock = LockKind::Ice;
            t.decor = Decor::Crystals;
            t.hazard = StageHazard::Permafrost;
            t.night = 0.24f;
            t.stage_twist = 5;
            return t;
        case 15: // Stage 15: Clockwork Citadel — Overclocked Forge Fortress!
            t.biome = 7;
            t.name = "CLOCKWORK CITADEL";
            t.tagline = "OVERCLOCKED FORGE - DUAL BELTS & IRON ARMADA";
            t.ground = {76, 66, 70, 255};
            t.dark = {50, 44, 50, 255};
            t.light = {114, 96, 88, 255};
            t.stone = {98, 96, 112, 255};
            t.court = {46, 44, 56, 255};
            t.fog = {28, 14, 16, 255};
            t.accent = {255, 130, 55, 255};
            t.enemy_tint = {245, 145, 70, 255};
            t.enemy_tint_amount = 0.26f;
            t.weather = Weather::Sparks;
            t.lock = LockKind::Cage;
            t.decor = Decor::Gears;
            t.hazard = StageHazard::ConveyorGrid;
            t.night = 0.30f;
            t.stage_twist = 6;
            return t;

        // ==================== ACT IV: THE CATACLYSM (STAGES 16-20) ====================
        case 16: // Stage 16: Abyssal Maelstrom — Violent Deep-Sea Whirlpool Storm!
            t.biome = 6;
            t.name = "ABYSSAL MAELSTROM";
            t.tagline = "DEEP STORM - VIOLENT RIPTIDES & ABYSSAL AMBUSH";
            t.ground = {24, 62, 86, 255};
            t.dark = {14, 40, 62, 255};
            t.light = {42, 96, 126, 255};
            t.stone = {64, 102, 124, 255};
            t.court = {24, 44, 60, 255};
            t.fog = {6, 16, 36, 255};
            t.accent = {80, 215, 255, 255};
            t.enemy_tint = {85, 185, 255, 255};
            t.enemy_tint_amount = 0.28f;
            t.weather = Weather::Bubbles;
            t.lock = LockKind::Ice;
            t.decor = Decor::Coral;
            t.hazard = StageHazard::TidalSurge;
            t.night = 0.38f;
            t.stage_twist = 7;
            return t;
        case 17: // Stage 17: Plague Sanctum — Overgrown Blighted Cathedral!
            t.biome = 4;
            t.name = "PLAGUE SANCTUM";
            t.tagline = "BLIGHT SURGE - TOXIC CLOUDS & UNDYING COVEN";
            t.ground = {50, 78, 54, 255};
            t.dark = {32, 54, 38, 255};
            t.light = {84, 118, 66, 255};
            t.stone = {94, 108, 92, 255};
            t.court = {38, 52, 42, 255};
            t.fog = {10, 26, 12, 255};
            t.accent = {178, 255, 76, 255};
            t.enemy_tint = {170, 250, 80, 255};
            t.enemy_tint_amount = 0.28f;
            t.weather = Weather::Spores;
            t.lock = LockKind::Cage;
            t.decor = Decor::Ruins;
            t.hazard = StageHazard::ToxicMire;
            t.night = 0.40f;
            t.stage_twist = 8;
            return t;
        case 18: // Stage 18: Soul Citadel — Spectral Necropolis Fortress!
            t.biome = 8;
            t.name = "SOUL CITADEL";
            t.tagline = "SPECTRAL ECLIPSE - SOUL-SHIELDED PHALANX";
            t.ground = {52, 40, 68, 255};
            t.dark = {32, 24, 48, 255};
            t.light = {86, 66, 108, 255};
            t.stone = {96, 84, 118, 255};
            t.court = {36, 30, 52, 255};
            t.fog = {20, 8, 34, 255};
            t.accent = {155, 255, 210, 255};
            t.enemy_tint = {160, 245, 215, 255};
            t.enemy_tint_amount = 0.28f;
            t.weather = Weather::Souls;
            t.lock = LockKind::Crystal;
            t.decor = Decor::Graves;
            t.hazard = StageHazard::CursedGround;
            t.night = 0.44f;
            t.stage_twist = 9;
            return t;
        case 19: // Stage 19: Starfall Bastion — Brand-new Cosmic Rift biome!
            t.biome = 9;
            t.name = "STARFALL BASTION";
            t.tagline = "COSMIC RIFT - CHRONO-WELLS & WARP PORTALS";
            t.ground = {34, 28, 66, 255};
            t.dark = {20, 16, 44, 255};
            t.light = {66, 52, 112, 255};
            t.stone = {86, 76, 126, 255};
            t.court = {28, 24, 52, 255};
            t.fog = {12, 6, 30, 255};
            t.accent = {235, 115, 255, 255};
            t.enemy_tint = {225, 125, 255, 255};
            t.enemy_tint_amount = 0.26f;
            t.weather = Weather::Meteors;
            t.lock = LockKind::Crystal;
            t.decor = Decor::Asteroids;
            t.hazard = StageHazard::GravityRift;
            t.night = 0.34f;
            return t;
        case 20: // Stage 20: The Singularity — Ultimate 20-Stage Campaign Finale!
            t.biome = 9;
            t.name = "THE SINGULARITY";
            t.tagline = "GRAND FINALE - TWIN WARDENS & VOID EMPEROR";
            t.ground = {26, 18, 48, 255};
            t.dark = {14, 10, 30, 255};
            t.light = {64, 42, 98, 255};
            t.stone = {94, 78, 122, 255};
            t.court = {24, 18, 42, 255};
            t.fog = {22, 6, 32, 255};
            t.accent = {255, 208, 76, 255};
            t.enemy_tint = {255, 145, 220, 255};
            t.enemy_tint_amount = 0.28f;
            t.weather = Weather::Meteors;
            t.lock = LockKind::Crystal;
            t.decor = Decor::Asteroids;
            t.hazard = StageHazard::GravityRift;
            t.night = 0.38f;
            t.stage_twist = 10;
            return t;
        }
    }

    Rng rng{static_cast<uint64_t>(key) * 2654435761ull + 0x51ED27ull};
    t.biome = (std::max(key, 1) - 1) % BIOME_COUNT;
    struct Base {
        Color ground, dark, light, stone, court, fog, accent;
    };
    static const Base bases[BIOME_COUNT] = {
        {{94, 152, 72, 255},
         {72, 126, 54, 255},
         {128, 178, 88, 255},
         {168, 160, 150, 255},
         {86, 84, 80, 255},
         {20, 36, 20, 255},
         {140, 220, 96, 255}},
        {{214, 182, 120, 255},
         {188, 152, 94, 255},
         {236, 208, 150, 255},
         {196, 166, 122, 255},
         {118, 96, 72, 255},
         {64, 42, 18, 255},
         {245, 195, 95, 255}},
        {{214, 226, 240, 255},
         {182, 200, 222, 255},
         {240, 246, 254, 255},
         {146, 164, 186, 255},
         {78, 92, 114, 255},
         {24, 38, 62, 255},
         {115, 215, 255, 255}},
        {{82, 74, 74, 255},
         {58, 52, 54, 255},
         {112, 94, 88, 255},
         {106, 96, 94, 255},
         {52, 46, 48, 255},
         {22, 8, 8, 255},
         {255, 110, 42, 255}},
        {{72, 96, 74, 255},
         {50, 72, 56, 255},
         {100, 128, 88, 255},
         {116, 126, 112, 255},
         {56, 66, 58, 255},
         {16, 28, 20, 255},
         {156, 232, 86, 255}},
        {{68, 64, 96, 255},
         {48, 44, 74, 255},
         {98, 92, 134, 255},
         {108, 102, 132, 255},
         {48, 44, 68, 255},
         {14, 10, 32, 255},
         {176, 120, 255, 255}},
        {{34, 92, 110, 255},
         {20, 62, 82, 255},
         {56, 130, 148, 255},
         {84, 128, 142, 255},
         {32, 58, 72, 255},
         {8, 28, 44, 255},
         {72, 228, 224, 255}},
        {{88, 78, 74, 255},
         {60, 54, 52, 255},
         {122, 108, 94, 255},
         {110, 106, 116, 255},
         {56, 54, 62, 255},
         {32, 18, 12, 255},
         {255, 168, 56, 255}},
        {{60, 52, 68, 255},
         {38, 32, 48, 255},
         {90, 78, 102, 255},
         {110, 100, 118, 255},
         {42, 36, 52, 255},
         {18, 12, 28, 255},
         {120, 245, 195, 255}},
        {{32, 26, 62, 255},
         {18, 14, 40, 255},
         {62, 48, 106, 255},
         {86, 74, 122, 255},
         {26, 22, 48, 255},
         {14, 6, 30, 255},
         {235, 115, 255, 255}},
    };
    const auto& b = bases[t.biome];
    t.ground = jitter(b.ground, rng, 12);
    t.dark = jitter(b.dark, rng, 12);
    t.light = jitter(b.light, rng, 12);
    auto neutral = [&](Color c, int amount) {
        int d = rng.range(-amount, amount);
        auto j = [d](unsigned char v) { return static_cast<unsigned char>(std::clamp(v + d, 0, 255)); };
        return Color{j(c.r), j(c.g), j(c.b), c.a};
    };
    t.stone = neutral(b.stone, 14);
    t.court = neutral(b.court, 10);
    t.fog = b.fog;
    t.accent = b.accent;
    t.hazard = static_cast<StageHazard>(t.biome);
    t.stage_twist = key > 100 ? ((key - 101) % 6) : 0;
    static const char* twist_tags[6] = {
        "ENDLESS REALM - ESCALATING HORDE",      "ENDLESS BLITZ - +18% SPEED & +35% CHARGE",
        "ENDLESS PHALANX - ARMORED FOES & GOLD", "ENDLESS CATACLYSM - RAPID ERUPTIONS",
        "ENDLESS ECLIPSE - OVERLORD LEGION",     "ENDLESS SINGULARITY - COSMIC STORM",
    };
    t.tagline = twist_tags[t.stage_twist];

    static const char* adjectives[BIOME_COUNT][6] = {
        {"VERDANT", "WHISPERING", "SUNLIT", "MISTY", "EMERALD", "WILD"},
        {"SCORCHED", "BLEACHED", "SHIFTING", "GOLDEN", "SUNKEN", "BLISTERING"},
        {"FROZEN", "SILENT", "BITTER", "CRYSTAL", "HOWLING", "GLACIAL"},
        {"BURNING", "ASHEN", "CINDER", "OBSIDIAN", "MOLTEN", "SCARRED"},
        {"BLIGHTED", "VENOM", "SHROUDED", "ROTTING", "SPORE", "MURKY"},
        {"ASTRAL", "TWILIGHT", "RUNIC", "ECLIPSE", "STARLIT", "VOID"},
        {"ABYSSAL", "CORAL", "SUNKEN", "TIDAL", "PELAGIC", "TRENCH"},
        {"IRON", "CLOCKWORK", "SMELTER", "FORGED", "BRASS", "STEAM"},
        {"CURSED", "OSSUARY", "SPECTRAL", "HOLLOW", "CRYPT", "GRAVE"},
        {"COSMIC", "NEBULA", "QUANTUM", "STARFALL", "SINGULARITY", "AETHER"},
    };
    static const char* places[BIOME_COUNT][6] = {
        {"MEADOW", "HOLLOW", "VALE", "FIELDS", "GROVE", "CROSSING"},
        {"DUNES", "MESA", "WASTES", "CANYON", "OASIS", "SANDS"},
        {"PASS", "TUNDRA", "PEAKS", "FJORD", "DRIFTS", "GLACIER"},
        {"PITS", "CALDERA", "RIDGE", "FORGE", "CRATER", "BADLANDS"},
        {"MIRE", "BOG", "FEN", "MARSH", "SWAMP", "BASIN"},
        {"CITADEL", "SANCTUM", "SPIRE", "RIFT", "BASTION", "KEEP"},
        {"REEF", "TRENCH", "ABYSS", "DEEP", "SHOALS", "MAELSTROM"},
        {"FOUNDRY", "WORKS", "MILL", "CITADEL", "FORGE", "YARD"},
        {"CATACOMBS", "CRYPT", "TOMB", "VAULT", "OSSUARY", "CITADEL"},
        {"RIFT", "NEXUS", "BASTION", "HORIZON", "CORE", "THRONE"},
    };
    t.name = std::string(adjectives[t.biome][rng.range(0, 5)]) + " " + places[t.biome][rng.range(0, 5)];
    t.night = rng.chance(t.biome >= 5 ? 0.65f : 0.30f) ? rng.uniform(0.24f, 0.44f) : 0.0f;
    switch (t.biome) {
    case 0:
        t.weather = t.night > 0.0f ? Weather::Fireflies : (rng.chance(0.55f) ? Weather::Leaves : Weather::Rain);
        t.lock = rng.chance(0.5f) ? LockKind::Crate : LockKind::Stone;
        t.decor = rng.chance(0.6f) ? Decor::Trees : Decor::Ruins;
        break;
    case 1:
        t.weather = rng.chance(0.75f) ? Weather::Dust : Weather::Clear;
        t.lock = rng.chance(0.5f) ? LockKind::Crate : LockKind::Cage;
        t.decor = rng.chance(0.5f) ? Decor::Bones : Decor::Rocks;
        break;
    case 2:
        t.weather = Weather::Snow;
        t.lock = rng.chance(0.7f) ? LockKind::Ice : LockKind::Crystal;
        t.decor = rng.chance(0.55f) ? Decor::Crystals : Decor::Rocks;
        break;
    case 3:
        t.weather = Weather::Embers;
        t.lock = rng.chance(0.5f) ? LockKind::Crystal : LockKind::Cage;
        t.decor = rng.chance(0.5f) ? Decor::Bones : Decor::Ruins;
        break;
    case 4:
        t.weather = Weather::Spores;
        t.lock = rng.chance(0.5f) ? LockKind::Cage : LockKind::Crate;
        t.decor = rng.chance(0.5f) ? Decor::Trees : Decor::Ruins;
        break;
    case 5:
        t.weather = Weather::Starlight;
        t.lock = LockKind::Crystal;
        t.decor = rng.chance(0.6f) ? Decor::Obelisks : Decor::Crystals;
        break;
    case 6:
        t.weather = Weather::Bubbles;
        t.lock = rng.chance(0.5f) ? LockKind::Cage : LockKind::Ice;
        t.decor = Decor::Coral;
        break;
    case 7:
        t.weather = Weather::Sparks;
        t.lock = rng.chance(0.5f) ? LockKind::Stone : LockKind::Cage;
        t.decor = Decor::Gears;
        break;
    case 8:
        t.weather = Weather::Souls;
        t.lock = rng.chance(0.5f) ? LockKind::Stone : LockKind::Crystal;
        t.decor = Decor::Graves;
        break;
    default:
        t.weather = Weather::Meteors;
        t.lock = LockKind::Crystal;
        t.decor = Decor::Asteroids;
        break;
    }
    static const Color tints[] = {{120, 220, 200, 255}, {230, 210, 90, 255},  {200, 120, 220, 255},
                                  {240, 120, 90, 255},  {120, 150, 240, 255}, {170, 230, 110, 255}};
    t.enemy_tint = tints[rng.range(0, 5)];
    t.enemy_tint_amount = rng.uniform(0.14f, 0.30f);
    return t;
}

inline Color lock_color(LockKind k) {
    switch (k) {
    case LockKind::Ice:
        return {150, 214, 245, 255};
    case LockKind::Crate:
        return {196, 140, 80, 255};
    case LockKind::Stone:
        return {170, 164, 156, 255};
    case LockKind::Cage:
        return {150, 156, 170, 255};
    case LockKind::Crystal:
        return {230, 70, 150, 255};
    }
    return {255, 255, 255, 255};
}

inline Color tint_enemy(const Theme& t, Color c) {
    return blend(c, t.enemy_tint, t.enemy_tint_amount);
}

enum class BossPower : uint8_t {
    Summoner,
    Charger,
    Shielded,
    Splitter,
    Barrage,
    Healer,
    Enrage,
    Shockwave,
    Vortex,
    Necromancer,
    LaserSweep,
    Teleport,
    Meteor,
    EMP,
    ArmorPlating,
    FrostNova,
    Clone,
    Count
};

inline const char* boss_power_name(BossPower p) {
    static const char* names[] = {"SUMMONER",    "CHARGER",   "SHIELDED", "SPLITTER",  "BARRAGE",     "HEALER",
                                  "ENRAGE",      "SHOCKWAVE", "VORTEX",   "NECRO",     "EYE BEAM",    "PHASE BLINK",
                                  "METEOR RAIN", "EMP JAM",   "IRONCLAD", "CRYO NOVA", "MIRAGE CLONE"};
    return names[static_cast<size_t>(p)];
}

inline Color boss_power_color(BossPower p) {
    switch (p) {
    case BossPower::Summoner:
        return {190, 120, 255, 255};
    case BossPower::Charger:
        return {255, 120, 70, 255};
    case BossPower::Shielded:
        return {110, 200, 255, 255};
    case BossPower::Splitter:
        return {245, 165, 70, 255};
    case BossPower::Barrage:
        return {185, 245, 90, 255};
    case BossPower::Healer:
        return {100, 240, 140, 255};
    case BossPower::Enrage:
        return {255, 70, 60, 255};
    case BossPower::Shockwave:
        return {255, 195, 75, 255};
    case BossPower::Vortex:
        return {165, 95, 255, 255};
    case BossPower::Necromancer:
        return {110, 235, 195, 255};
    case BossPower::LaserSweep:
        return {255, 80, 160, 255};
    case BossPower::Teleport:
        return {210, 115, 255, 255};
    case BossPower::Meteor:
        return {255, 115, 55, 255};
    case BossPower::EMP:
        return {95, 230, 255, 255};
    case BossPower::ArmorPlating:
        return {215, 190, 120, 255};
    case BossPower::FrostNova:
        return {135, 235, 255, 255};
    case BossPower::Clone:
        return {230, 140, 255, 255};
    case BossPower::Count:
        break;
    }
    return WHITE;
}

// A boss is grown from its stage seed: silhouette, colours, face, armour and a set of powers.
struct BossGenome {
    std::string name;
    BossBody shape{BossBody::Brute};
    Color body{};
    Color accent{};
    int horns{2};
    int eyes{2};
    int spikes{0};
    bool plates{false};
    bool crown{true};
    float girth{1.0f};
    std::array<BossPower, 4> powers{};
    int power_count{1};

    bool has(BossPower p) const {
        for (int i = 0; i < power_count; ++i) {
            if (powers[static_cast<size_t>(i)] == p) return true;
        }
        return false;
    }
};

inline BossGenome make_boss_genome(int key, bool mini) {
    // 20 handcrafted signature campaign bosses (+ 20 tailored mini-bosses), with procedural bosses for Endless (>20).
    if (key >= 1 && key <= 20) {
        auto mk = [](const char* name, Color body, Color acc, int horns, int eyes, int spikes, bool plates, bool crown,
                     float girth, std::initializer_list<BossPower> ps) {
            BossGenome g;
            g.name = name;
            g.body = body;
            g.accent = acc;
            g.horns = horns;
            g.eyes = eyes;
            g.spikes = spikes;
            g.plates = plates;
            g.crown = crown;
            g.girth = girth;
            g.power_count = 0;
            for (BossPower p : ps) {
                if (g.power_count < 4) g.powers[static_cast<size_t>(g.power_count++)] = p;
            }
            return g;
        };
        if (mini) {
            switch (key) {
            case 1:
                return mk("KRUNG THE RAIDER", {104, 134, 78, 255}, {255, 205, 65, 255}, 2, 2, 2, false, false, 0.96f,
                          {BossPower::Charger});
            case 2:
                return mk("DUSTCLAW STALKER", {176, 126, 68, 255}, {255, 185, 75, 255}, 2, 2, 3, false, false, 0.94f,
                          {BossPower::Barrage});
            case 3:
                return mk("RIMEGUARD CRUSHER", {82, 132, 168, 255}, {140, 230, 255, 255}, 2, 2, 4, true, false, 1.06f,
                          {BossPower::Shielded});
            case 4:
                return mk("MAGMA HOUND", {168, 66, 48, 255}, {255, 140, 50, 255}, 3, 2, 4, false, false, 1.00f,
                          {BossPower::Enrage});
            case 5:
                return mk("SPORE SHAMAN", {76, 122, 82, 255}, {170, 255, 95, 255}, 1, 3, 2, false, false, 0.95f,
                          {BossPower::Healer});
            case 6:
                return mk("ASTRAL WARDEN", {112, 82, 164, 255}, {210, 140, 255, 255}, 2, 1, 3, true, false, 1.02f,
                          {BossPower::Vortex});
            case 7:
                return mk("CRIMSON HOWLER", {148, 48, 64, 255}, {255, 95, 115, 255}, 3, 2, 4, false, false, 0.96f,
                          {BossPower::Teleport});
            case 8:
                return mk("TOMB COLOSSUS", {156, 118, 66, 255}, {255, 215, 85, 255}, 2, 2, 4, true, true, 1.12f,
                          {BossPower::Shockwave});
            case 9:
                return mk("PYRO EXECUTIONER", {134, 46, 44, 255}, {255, 110, 45, 255}, 4, 2, 5, true, false, 1.05f,
                          {BossPower::Meteor});
            case 10:
                return mk("ECLIPSE HARBINGER", {92, 62, 148, 255}, {255, 210, 80, 255}, 3, 3, 5, true, true, 1.08f,
                          {BossPower::Necromancer});
            case 11:
                return mk("REEF CRUSHER", {48, 134, 146, 255}, {90, 240, 235, 255}, 2, 3, 4, true, false, 1.06f,
                          {BossPower::Shockwave});
            case 12:
                return mk("STEAM JUGGERNAUT", {128, 108, 92, 255}, {255, 175, 65, 255}, 2, 1, 4, true, false, 1.14f,
                          {BossPower::ArmorPlating});
            case 13:
                return mk("CRYPT REAPER", {86, 72, 104, 255}, {125, 250, 200, 255}, 2, 2, 3, false, false, 0.96f,
                          {BossPower::Necromancer});
            case 14:
                return mk("GLACIAL STALKER", {94, 152, 198, 255}, {150, 240, 255, 255}, 3, 2, 5, true, false, 1.04f,
                          {BossPower::FrostNova});
            case 15:
                return mk("GEAR-SMITH MK.IV", {112, 98, 108, 255}, {255, 140, 60, 255}, 2, 2, 5, true, true, 1.12f,
                          {BossPower::EMP});
            case 16:
                return mk("SIREN MAW", {42, 98, 138, 255}, {100, 225, 255, 255}, 3, 3, 4, false, false, 1.00f,
                          {BossPower::Vortex});
            case 17:
                return mk("BLIGHT MATRON", {68, 114, 66, 255}, {180, 255, 85, 255}, 2, 3, 3, false, false, 1.06f,
                          {BossPower::Summoner});
            case 18:
                return mk("PHANTOM KNIGHT", {78, 62, 118, 255}, {165, 255, 215, 255}, 3, 2, 4, true, true, 1.02f,
                          {BossPower::Clone});
            case 19:
                return mk("STAR-BREAKER", {74, 52, 128, 255}, {240, 125, 255, 255}, 3, 1, 5, true, false, 1.06f,
                          {BossPower::Meteor});
            case 20:
                return mk("VOID WARDEN", {66, 42, 114, 255}, {255, 210, 80, 255}, 4, 3, 5, true, true, 1.08f,
                          {BossPower::Teleport});
            }
        }
        switch (key) {
        case 1:
            return mk("GRUK WALLBREAKER", {94, 134, 72, 255}, {255, 205, 60, 255}, 2, 2, 3, true, true, 1.08f,
                      {BossPower::Charger, BossPower::Shockwave});
        case 2:
            return mk("SKARN DUNE-RIPPER", {176, 114, 58, 255}, {255, 190, 70, 255}, 3, 2, 4, false, true, 1.02f,
                      {BossPower::Charger, BossPower::Barrage, BossPower::Teleport});
        case 3:
            return mk("FROSTMAW IRONHIDE", {68, 122, 162, 255}, {135, 232, 255, 255}, 2, 2, 5, true, true, 1.14f,
                      {BossPower::Shielded, BossPower::Splitter, BossPower::FrostNova});
        case 4:
            return mk("IGNIS CINDERLORD", {166, 52, 46, 255}, {255, 130, 45, 255}, 4, 2, 5, true, true, 1.06f,
                      {BossPower::Enrage, BossPower::Shockwave, BossPower::Meteor});
        case 5:
            return mk("MORVEX PLAGUEBRINGER", {72, 118, 76, 255}, {175, 255, 95, 255}, 2, 3, 3, false, true, 1.04f,
                      {BossPower::Healer, BossPower::Summoner, BossPower::Barrage});
        case 6:
            return mk("ZORBO THE VOID-EYE", {112, 74, 166, 255}, {225, 130, 255, 255}, 2, 1, 4, true, true, 1.05f,
                      {BossPower::Vortex, BossPower::LaserSweep, BossPower::Shielded});
        case 7:
            return mk("VEXX NIGHTSTALKER", {148, 38, 56, 255}, {255, 85, 110, 255}, 3, 3, 5, false, true, 0.98f,
                      {BossPower::Charger, BossPower::Teleport, BossPower::Clone});
        case 8:
            return mk("AMON-RAKH THE UNDYING", {166, 122, 58, 255}, {255, 218, 75, 255}, 2, 2, 4, true, true, 1.15f,
                      {BossPower::Necromancer, BossPower::Shielded, BossPower::Shockwave});
        case 9:
            return mk("GOROTH HELLFORGED", {126, 40, 40, 255}, {255, 95, 40, 255}, 4, 2, 6, true, true, 1.14f,
                      {BossPower::Enrage, BossPower::Meteor, BossPower::LaserSweep});
        case 10:
            return mk("MALAKOR, ECLIPSE SOVEREIGN", {86, 52, 142, 255}, {255, 215, 70, 255}, 4, 3, 6, true, true, 1.18f,
                      {BossPower::Vortex, BossPower::LaserSweep, BossPower::Necromancer, BossPower::Clone});
        case 11:
            return mk("KRAKENOS TIDE-BREAKER", {34, 116, 136, 255}, {80, 245, 235, 255}, 4, 3, 5, true, true, 1.16f,
                      {BossPower::Shockwave, BossPower::Barrage, BossPower::Vortex});
        case 12:
            return mk("VULCANUS MECH-LORD", {122, 98, 86, 255}, {255, 175, 58, 255}, 2, 1, 6, true, true, 1.18f,
                      {BossPower::ArmorPlating, BossPower::EMP, BossPower::Meteor});
        case 13:
            return mk("MALGRIM GRAVE-KING", {76, 64, 96, 255}, {125, 255, 200, 255}, 3, 2, 5, true, true, 1.08f,
                      {BossPower::Necromancer, BossPower::Clone, BossPower::Healer});
        case 14:
            return mk("BOREALIS FROST-TITAN", {78, 136, 186, 255}, {135, 242, 255, 255}, 4, 2, 6, true, true, 1.16f,
                      {BossPower::FrostNova, BossPower::Shielded, BossPower::LaserSweep});
        case 15:
            return mk("ARCH-AUTOMATON OMEGA", {98, 92, 110, 255}, {255, 130, 52, 255}, 4, 1, 6, true, true, 1.20f,
                      {BossPower::EMP, BossPower::LaserSweep, BossPower::ArmorPlating, BossPower::Shockwave});
        case 16:
            return mk("LEVIATHAN DREAD-MAW", {28, 78, 116, 255}, {90, 225, 255, 255}, 4, 3, 6, true, true, 1.18f,
                      {BossPower::Vortex, BossPower::Charger, BossPower::Meteor});
        case 17:
            return mk("XYLA BROOD-EMPRESS", {56, 108, 58, 255}, {185, 255, 80, 255}, 3, 3, 5, false, true, 1.12f,
                      {BossPower::Summoner, BossPower::Healer, BossPower::Splitter});
        case 18:
            return mk("AZRAEL DREAD-LICH", {68, 48, 106, 255}, {160, 255, 215, 255}, 4, 2, 6, true, true, 1.10f,
                      {BossPower::Necromancer, BossPower::Teleport, BossPower::EMP});
        case 19:
            return mk("ASTRALIS STAR-DEVOURER", {64, 42, 122, 255}, {240, 120, 255, 255}, 4, 3, 6, true, true, 1.16f,
                      {BossPower::Meteor, BossPower::Teleport, BossPower::Clone, BossPower::Vortex});
        case 20:
            return mk("CHRONOS, VOID EMPEROR", {52, 30, 96, 255}, {255, 215, 75, 255}, 4, 3, 6, true, true, 1.22f,
                      {BossPower::Vortex, BossPower::Meteor, BossPower::LaserSweep, BossPower::EMP});
        }
    }

    Rng rng{static_cast<uint64_t>(key) * 0x9E3779B1ull + (mini ? 77ull : 991ull)};
    BossGenome g;
    static const char* first[] = {"GRUK",  "MORGASH", "VEXX",  "THRALL", "ZORBO",  "KRAGG",
                                  "ULVAR", "BLORT",   "SKARN", "NUXX",   "GOROTH", "MAWL"};
    static const char* titles[] = {"THE ROTTEN", "THE UNDYING",         "BONECRUSHER", "THE VAST", "WALLBREAKER",
                                   "THE HUNGRY", "OF A THOUSAND TEETH", "THE BLIGHT",  "IRONHIDE", "THE ENDLESS"};
    g.name = std::string(first[rng.range(0, 11)]) + " " + titles[rng.range(0, 9)];
    static const Color bodies[] = {{156, 56, 62, 255},  {84, 126, 72, 255},  {116, 78, 162, 255},
                                   {66, 112, 148, 255}, {166, 108, 56, 255}, {84, 84, 102, 255}};
    g.body = bodies[rng.range(0, 5)];
    static const Color accents[] = {
        {255, 205, 60, 255}, {120, 230, 255, 255}, {255, 90, 60, 255}, {180, 255, 120, 255}, {230, 110, 255, 255}};
    g.accent = accents[rng.range(0, 4)];
    g.horns = rng.range(1, 4);
    g.eyes = rng.range(1, 3);
    g.spikes = rng.range(2, 6);
    g.plates = rng.chance(0.55f);
    g.crown = rng.chance(0.65f);
    g.girth = rng.uniform(0.94f, 1.16f);
    g.power_count = mini ? 1 : 3;
    std::array<bool, static_cast<size_t>(BossPower::Count)> used{};
    for (int i = 0; i < g.power_count; ++i) {
        BossPower p;
        do {
            p = static_cast<BossPower>(rng.range(0, static_cast<int>(BossPower::Count) - 1));
        } while (used[static_cast<size_t>(p)]);
        used[static_cast<size_t>(p)] = true;
        g.powers[static_cast<size_t>(i)] = p;
    }
    return g;
}

// Each campaign boss owns a body that matches its name; endless bosses draw one from the seed.
inline BossBody boss_body_for(int key, bool mini) {
    using B = BossBody;
    static constexpr std::array<BossBody, 20> full{B::Brute,   B::Serpent, B::Golem,   B::Demon,    B::Toad,
                                                   B::Eye,     B::Stalker, B::Pharaoh, B::Demon,    B::Sovereign,
                                                   B::Kraken,  B::Mech,    B::Lich,    B::Golem,    B::Mech,
                                                   B::Serpent, B::Spider,  B::Lich,    B::Devourer, B::Sovereign};
    static constexpr std::array<BossBody, 20> minis{B::Brute,   B::Stalker, B::Golem,   B::Demon,   B::Toad,
                                                    B::Eye,     B::Stalker, B::Golem,   B::Demon,   B::Lich,
                                                    B::Kraken,  B::Mech,    B::Lich,    B::Stalker, B::Mech,
                                                    B::Serpent, B::Spider,  B::Stalker, B::Eye,     B::Devourer};
    if (key >= 1 && key <= 20) return (mini ? minis : full)[static_cast<size_t>(key - 1)];
    return static_cast<BossBody>((key * 5 + (mini ? 3 : 0)) % BOSS_BODY_COUNT);
}

inline BossGenome make_boss(int key, bool mini) {
    BossGenome g = make_boss_genome(key, mini);
    g.shape = boss_body_for(key, mini);
    return g;
}

} // namespace ls
