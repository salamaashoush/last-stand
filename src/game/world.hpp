#pragma once
#include "core/constants.hpp"
#include "core/rng.hpp"
#include "core/types.hpp"
#include "game/balance.hpp"
#include "game/boss_patterns.hpp"
#include "game/cards.hpp"
#include "game/gates.hpp"
#include "game/hostile.hpp"
#include "game/oaths.hpp"
#include "game/relics.hpp"
#include "game/skills.hpp"
#include "game/theme.hpp"
#include "game/units.hpp"
#include <array>
#include <string>
#include <vector>

namespace ls {

enum PTex : int { PDisc, PSmoke, PFire, PGlow, PStar, PRing, PTexCount };

inline Color enemy_body_color(EnemyType t) {
    switch (t) {
    case EnemyType::Walker:
        return {122, 178, 92, 255};
    case EnemyType::Runner:
        return {214, 96, 84, 255};
    case EnemyType::Brute:
        return {120, 104, 150, 255};
    case EnemyType::Exploder:
        return {198, 210, 70, 255};
    case EnemyType::Spitter:
        return {170, 92, 196, 255};
    case EnemyType::Shielder:
        return {96, 140, 150, 255};
    case EnemyType::Splitter:
        return {230, 140, 60, 255};
    case EnemyType::Flyer:
        return {96, 70, 120, 255};
    case EnemyType::Barrel:
        return {200, 60, 40, 255};
    case EnemyType::Boss:
        return {150, 60, 60, 255};
    case EnemyType::Healer:
        return {76, 176, 134, 255};
    case EnemyType::Burrower:
        return {164, 130, 88, 255};
    case EnemyType::Berserker:
        return {196, 68, 72, 255};
    case EnemyType::Warlord:
        return {114, 82, 136, 255};
    case EnemyType::Phantom:
        return {128, 86, 212, 255};
    case EnemyType::Juggernaut:
        return {98, 102, 118, 255};
    case EnemyType::Disruptor:
        return {66, 168, 206, 255};
    case EnemyType::Necromancer:
        return {82, 128, 112, 255};
    case EnemyType::Count:
        break;
    }
    return {255, 255, 255, 255};
}

inline Color enemy_blood_color(EnemyType t) {
    switch (t) {
    case EnemyType::Exploder:
        return {170, 200, 40, 255};
    case EnemyType::Spitter:
        return {140, 60, 170, 255};
    case EnemyType::Healer:
        return {60, 180, 110, 255};
    case EnemyType::Phantom:
        return {145, 80, 230, 255};
    case EnemyType::Disruptor:
        return {70, 210, 245, 255};
    case EnemyType::Necromancer:
        return {80, 225, 165, 255};
    default:
        return {120, 20, 24, 255};
    }
}

inline constexpr float SHOVE_LIMIT = 45.0f;

struct Enemy {
    EnemyType type{};
    Vec2 pos{};
    float hp{};
    float max_hp{};
    float speed{};
    float radius{};
    float wall_dps{};
    float knock_resist{};
    int xp{};
    int coins{};
    bool mini_boss{false};
    bool elite{false};
    bool at_wall{false};
    bool dead{false};
    float anim{};
    float flash{};
    float slow_timer{};
    float slow_factor{1.0f};
    float freeze_timer{};
    float frost_stacks{};
    float burn_timer{};
    float burn_dps{};
    float corrode_timer{};
    float knock{};
    float shoved{}; // recent knockback; the closer to SHOVE_LIMIT, the firmer it stands
    float action_timer{};
    float stop_y{};
    float wobble_seed{};
    float shield_hp{};
    float shield_max{};
    float armor{};
    float shield_flash{};
    float power_timer{};
    float hurt{};
    float charm{};
    float dash{};
    float telegraph_t{};
    int telegraph_kind{}; // 0=none, 1=charge, 2=slam, 3=beam, 4=meteor, 5=emp, 6=frostnova, 7=blink
    float telegraph_x{};
    bool burrowed{false};
    float burrow_timer{};
    float warlord_buff{};
    bool phase2{false};
    bool phase3{false};
    bool enraged{false};
    bool entering{false};
    float phase_invuln{};
    float freeze_immune{};
    float plate_timer{};
    float phase_blink_t{};
    float phase_ghost_t{};
    float soul_shield_t{};
    float rift_cd{};
    int power_cycle{};
    bool is_clone{false};
    float decoy_life{};
    float ai_target_x{VIRTUAL_W * 0.5f};
    float ai_rethink_t{};
    float recent_dmg{};
    float power_cds[4]{};
    int combo_next{-1};
    float poise{};
    float poise_max{1.0f};
    float broken_t{};
    float rally_t{};
    float heat{};    // bosses: see boss_guard_mult
    float fight_t{}; // seconds since the boss landed
    int assault{};   // 0 none, 1 running at the wall, 2 stuck in it, 3 leaping back
    float assault_t{};
    float exposed_t{}; // overreached: takes full damage, breaks faster
    float cast_t{};    // winding up a throw
    float throw_t{};
    bool leapt{false};
};

struct Bullet {
    Vec2 pos{};
    Vec2 prev{};
    Vec2 vel{};
    float damage{};
    int pierce{};
    int ricochet{};
    int last_hit{-1};
    bool alive{true};
    bool crit{false};
    float radius{BULLET_RADIUS};
    float life{1.4f};
    float splash{};
    float knock{14.0f};
    bool shard{false};
    bool flame{false};
    bool cryo{false};
    bool volt{false};
    bool supercharged{false};
    bool phantom{false};
    bool armor_pierce{false};
    int gate_uid{-1};
    int crate_uid{-1};
    uint8_t prism{0}; // PrismKind + 1 once a prism has changed this shot
    UnitType unit{UnitType::Rifleman};
};

struct Gate {
    GateState state{};
    float x{};
    float y{};
    float w{GATE_W};
    int row{};
    int uid{};
    float pulse{};
    float hit_flash{};
    bool alive{true};
};

enum class LootKind : uint8_t { Soldiers, Turret, Card, Coins, Gems };

// A reward sealed in the stage's lock material (ice, crate, bricks, cage, crystal) drifting
// through the horde; every bullet spent breaking it open is a bullet not spent on enemies.
// A drifting frame that rewrites every shot fired through it.
enum class PrismKind : uint8_t { Split, Blast, Frost, Rail, Seek, Count };

struct Prism {
    PrismKind kind{PrismKind::Split};
    Vec2 pos{};
    float t{};
    float life{12.0f};
    float w{196.0f};
    float seed{};
    float pulse{};
};

struct Loot {
    int uid{};
    float ground_y{560.0f}; // parachutes down to here, then sits among the horde
    float life{14.0f};
    bool goblin{false};
    float run_dir{1.0f};
    int leaks{0};
    Vec2 pos{};
    float hp{};
    float max_hp{};
    LootKind kind{LootKind::Coins};
    LockKind lock{LockKind::Crate};
    UnitType unit{UnitType::Rifleman};
    TurretType turret{TurretType::Cannon};
    int amount{};
    float hit_flash{};
    float seed{};
    bool alive{true};
};

inline constexpr float LOOT_SIZE = 70.0f;
inline constexpr float LOOT_SPEED = 150.0f;

// Environmental zone placed by the stage's biome hazard or explosive/elemental abilities.
enum class ZoneKind : uint8_t {
    IceSlick,
    LavaFissure,
    SporeCloud,
    Leyline,
    NapalmPool,
    Vortex,
    TidePool,
    ConveyorLane,
    ForgePad,
    SoulAltar,
    ChronoWell,
    RiftPortal
};

struct StageZone {
    ZoneKind kind{ZoneKind::IceSlick};
    Vec2 pos{};
    float radius{64.0f};
    float timer{0.0f};     // active countdown or eruption cycle
    float max_life{-1.0f}; // < 0 means persistent for the stage
    float charge{0.0f};    // 0..1 telegraph fill (e.g., lava eruption)
    float seed{0.0f};
    bool active{true};
    float hp{0.0f};
    float max_hp{0.0f};
    float hit_flash{0.0f};
    float respawn_t{0.0f};
};

// Telegraphed boss skyfall meteor/ice-lance strike with ground reticle warning.
struct BossMeteor {
    Vec2 target{};
    float t{0.0f};
    float duration{1.15f};
    float radius{78.0f};
    float damage{55.0f};
    Color color{255, 115, 50, 255};
    bool frost{false};
    bool alive{true};
};

// Electric disruptor pulse fired at a wall turret by Disruptor enemies or EMP bosses.
struct EmpBolt {
    Vec2 pos{};
    Vec2 target{};
    int slot{0};
    float speed{360.0f};
    float jam_duration{3.5f};
    Color color{90, 235, 255, 255};
    bool alive{true};
};

// Telegraphed boss shockwave traveling down toward the wall or eye-beam sweep.
struct BossWave {
    Vec2 pos{};
    float width{120.0f};
    float speed{320.0f};
    float damage{60.0f};
    Color color{255, 170, 60, 255};
    bool alive{true};
};

struct BossBeam {
    Vec2 origin{};
    float angle{PI * 0.5f};
    float sweep_dir{1.0f};
    float t{0.0f};
    float duration{1.4f};
    float dps{45.0f};
    Color color{255, 80, 160, 255};
    bool alive{true};
    float squad_tick{};
};

struct Shell {
    Vec2 from{};
    Vec2 to{};
    float t{};
    float duration{0.6f};
    float damage{};
    float radius{};
    bool bomb{false};
    bool grenade{false};
    bool frost{false};
    bool napalm{false};
    bool shred{false};
    bool shards{false};
    bool missile{false};
    Vec2 pos{};
    Vec2 vel{};
    int target{-1};
    bool cluster{false};
};

// Giant bouncing, spinning, laughing Dad Salama head that explodes on zombies!
struct SalamaHead {
    Vec2 from{};
    Vec2 to{};
    float t{};
    float duration{0.85f};
    float damage{};
    float radius{150.0f};
    float rot{};
    float spin{560.0f};
    int bounces{1};
};

struct Bolt {
    std::vector<Vec2> points;
    float life{0.18f};
    float max_life{0.18f};
    Color color{WHITE};
    float width{3.0f};
};

struct Particle {
    Vec2 pos{};
    Vec2 vel{};
    float life{};
    float max_life{};
    float size{};
    float size_end{};
    Color color{WHITE};
    float drag{2.0f};
    float gravity{0.0f};
    int tex{0};
    float rot{};
    float spin{};
    float z{};
    float vz{};
    float zgrav{};
    bool additive{false};
    bool streak{false};
};

struct FloatText {
    std::string text;
    Vec2 pos{};
    Color color{WHITE};
    float life{};
    float max_life{};
    float size{};
    float vy{-60.0f};
};

struct CoinFly {
    Vec2 pos{};
    Vec2 vel{};
    float t{};
    int value{};
};

// A boss does not vanish on its last hit: it shudders, cracks open with explosions and then
// bursts, while the run carries on around it.
struct BossDeath {
    Vec2 pos{};
    float radius{};
    float t{};
    bool mini{false};
    int gems{};
    float next_blast{};
};

// A fallen soldier tumbling away from the squad.
struct Corpse {
    Vec2 pos{};
    Vec2 vel{};
    float rot{};
    float spin{};
    float z{};
    float vz{};
    float life{};
    UnitType unit{UnitType::Rifleman};
};

struct Decal {
    Vec2 pos{};
    float radius{};
    Color color{};
    float rot{};
    int kind{};
};

struct Turret {
    TurretType type{TurretType::None};
    int level{0};
    float cooldown{};
    float aim{-PI / 2};
    float recoil{};
    float flame_timer{};
    float jam_timer{};
    int target{-1};
    float overdrive_t{};
    int spec{0};
    float charge{0.0f}; // fills while the turret fights; a full one arms its ultimate
    float ult_flash{};
};

enum class PickKind : uint8_t { Card, Relic };

// The horde breathes: pressure builds, peaks, then eases off before the next push.
enum class Pace : uint8_t { Build, Peak, Relax };

enum class WavePhase : uint8_t { Intro, Fighting, Break, Won, Lost };

struct Banner {
    std::string title;
    std::string subtitle;
    Color color{WHITE};
    float timer{};
    float duration{};
    bool slim{false}; // a caption, not a curtain: used for things that happen every few seconds
};

struct SkyRock {
    Vec2 target{};
    float t{};
    float radius{};
    float damage{};
};

struct IceOrb {
    Vec2 pos{};
    float life{};
    float spit{};
    float spin{};
};

struct Well {
    Vec2 pos{};
    float t{};
    float tick{};
    float radius{};
};

struct Mine {
    Vec2 pos{};
    float arm{0.6f};
    float seed{};
};

struct Wolf {
    Vec2 pos{};
    Vec2 vel{};
    float life{};
    float bite{};
    float gait{};
    bool alpha{false};
};

struct Abilities {
    std::array<float, CARD_COUNT> cd{};
    std::vector<SkyRock> rocks;
    std::vector<IceOrb> orbs;
    std::vector<Well> wells;
    std::vector<Mine> mines;
    std::vector<Wolf> wolves;
    float saw_tick{};
};

struct RunStatsTally {
    int kills{};
    int bosses{};
    int elites{};
    int coins_earned{};
    int gates_taken{};
    int max_soldiers{};
    int cards_taken{};
    int max_combo{};
    int breaks{};
    int assaults{};
    int shot_down{};
    int squad_lost{};
    std::array<int, HERO_COUNT> hero_casts{};
    int dodges{};
    float time{};
    double damage_dealt{};
    double wall_damage_taken{};
};

struct Run {
    int stage{1};
    int wave{0};
    DifficultyMode difficulty{DifficultyMode::Veteran};
    WavePhase phase{WavePhase::Intro};
    float phase_timer{2.2f};
    float wave_time{};
    std::vector<SpawnEvent> spawns;
    size_t spawn_cursor{};
    bool endless{false};
    bool endless_record_announced{false};
    int unlocked_stage{10};
    bool finished{false};
    bool wave_theme_pending{false};
    bool ground_reset{false};
    WaveMod mod{WaveMod::None};
    Theme theme;
    BossGenome boss;
    BossGenome mini_boss;
    float threat{1.0f};
    float start_power{100.0f};
    int threat_tier{0};
    float wall_damage_rate{};
    double wave_damage_start{};

    RunStats stats;
    Abilities abil;
    SkillMask skills{0};
    std::array<int, HERO_COUNT> hero_lv{1, 1, 1};
    float evolve_t{};
    CardId evolved{CardId::Count};
    SquadSynergies synergies;
    float turret_cost_mult{1.0f};
    float xp_gain_mult{1.0f};
    std::vector<UnitType> squad{UnitType::Rifleman};
    std::array<int, UNIT_COUNT> unit_levels{};
    std::array<float, UNIT_COUNT> fire_accum_by_unit{};
    std::array<int, UNIT_COUNT> fire_cursor_by_unit{};
    std::array<int, UNIT_COUNT> unit_shot_counter{};
    int soldiers{5};
    float soldier_pop{};
    Formation formation{Formation::Line};
    float squad_x{VIRTUAL_W * 0.5f};
    float squad_target_x{VIRTUAL_W * 0.5f};
    float fire_accum{};
    int fire_cursor{};
    int volley_counter{};
    std::array<float, 64> soldier_recoil{};
    std::array<float, 64> soldier_join{};
    std::array<Vec2, 64> soldier_off_cur{};
    int shown_soldiers{0};

    float wall_hp{1000};
    float wall_low{1.0f}; // lowest share of wall HP seen this run; stars are scored on it
    float wall_shield{0};
    float wall_shield_max{0};
    float wall_flash{};
    int kills_since_repair{};
    int coins{};
    int level{1};
    int xp{};
    float xp_accum{};
    int pending_levels{};
    bool picking{false};
    float pick_anim{};
    std::array<CardId, 3> offer{};
    int offer_count{3};
    PickKind pick_kind{PickKind::Card};
    std::vector<RelicId> relic_offer;
    bool relic_pending{false};
    std::array<bool, RELIC_COUNT> relics{};
    std::vector<RelicId> relic_order;
    bool phoenix_used{false};
    OathMask oaths{0};
    bool daily{false};
    int rank{1};
    int coin_rerolls{};
    int overdrives{};
    int rerolls{};
    float airstrike_cd{8.0f};
    float rage{};
    float frenzy_t{};
    float ali_charge{0.5f};
    float ali_t{-1.0f};
    float salama_charge{0.45f};
    float salama_t{-1.0f};
    float chain_timer{};
    std::array<Turret, TURRET_SLOTS> turrets{};
    int build_slot{-1};
    int build_focus{0};
    int repairs{0};
    int pick_focus{1};

    std::vector<Prism> prisms;
    float prism_timer{14.0f};
    int next_uid{1};
    float blast_heat{}; // how many explosions are still glowing
    float gate_timer{5.0f};
    int gate_rows{};
    int combo{};
    float combo_timer{};

    float hazard_timer{6.0f};
    float wind_force{0.0f};
    float wind_timer{0.0f};
    std::vector<StageZone> zones;
    std::vector<BossWave> boss_waves;
    std::vector<BossBeam> boss_beams;
    std::vector<BossMeteor> boss_meteors;
    std::vector<EmpBolt> emp_bolts;
    std::vector<DeckStrike> strikes;
    float strike_loss{0.3f};
    Color strike_color{255, 80, 60, 255};
    float web_t{};
    float dodge_cd{};
    float squad_hit_t{};
    bool director{true};     // off in the probe, whose arms must fight the exact same stream
    bool turret_links{true}; // off only where the probe measures what links are worth
    Pace pace{Pace::Build};
    float pace_t{};
    float intensity{};
    float calm_t{};
    int strike_teams{};
    float boss_intro_t{};
    bool boss_intro_mini{false};
    std::string boss_casting;
    float boss_casting_t{0.0f};

    float plane_t{-1.0f};
    float plane_y{};
    float plane_bomb_timer{};
    int plane_bombs_left{};
    float shot_sound_cd{};
    int gems_found{};
    std::string hint;
    float hint_timer{};
    bool gate_hint_shown{false};
    bool build_hint_shown{false};
    float boss_banner_hp{};
    float card_delay{};

    float shake{};
    float hitstop{};
    float slowmo{};
    float flash{};
    float time{};

    Banner banner;
    Banner pending_boss_banner;
    RunStatsTally tally;

    std::vector<Enemy> enemies;
    std::vector<Enemy> new_enemies;
    std::vector<Bullet> bullets;
    std::vector<Bullet> new_bullets;
    std::vector<Gate> gates;
    std::vector<BossDeath> boss_deaths;
    std::vector<Corpse> corpses;
    float collapse_t{-1.0f};
    float wall_jolt{};
    float zoom_kick{};
    std::vector<Loot> loot;
    float loot_timer{16.0f};
    std::vector<Shell> shells;
    std::vector<SalamaHead> salama_heads;
    std::vector<HostileShot> hostiles;
    float graze_t{};    // one shot of a volley can hurt, not all of them at once
    float dodge_bias{}; // -1..1, the side the player keeps escaping to; late bosses aim there
    std::vector<Bolt> bolts;
    std::vector<Particle> particles;
    std::vector<FloatText> texts;
    std::vector<CoinFly> coin_flies;
    std::vector<Decal> pending_decals;

    Rng rng{0xC0FFEEull};

    int pick_count() const { return pick_kind == PickKind::Relic ? static_cast<int>(relic_offer.size()) : offer_count; }

    bool has_relic(RelicId id) const { return relics[static_cast<size_t>(id)]; }

    bool boss_alive() const {
        for (const auto& e : enemies)
            if (!e.dead && e.type == EnemyType::Boss && !e.is_clone) return true;
        return false;
    }
};

} // namespace ls
