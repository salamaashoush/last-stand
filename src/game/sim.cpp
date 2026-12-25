#include "game/sim.hpp"
#include "core/game.hpp"
#include "game/autopilot.hpp"
#include "game/formation.hpp"
#include "game/ranks.hpp"
#include "game/turrets.hpp"
#include <algorithm>
#include <cmath>
#include <ctime>
#include <format>
#include <utility>

namespace ls {

namespace {

constexpr float DEG = PI / 180.0f;
constexpr Vec2 COIN_HUD{64.0f, 52.0f};
#ifdef __EMSCRIPTEN__
constexpr size_t MAX_PARTICLES = 900;
constexpr size_t MAX_TEXTS = 40;
constexpr size_t BULLET_SOFT_CAP = 700;
#else
constexpr size_t MAX_PARTICLES = 2400;
constexpr size_t MAX_TEXTS = 75;
constexpr size_t BULLET_SOFT_CAP = 1600;
#endif

// Uniform grid rebuilt every frame; enemies are the only thing queried spatially.
struct Grid {
    static constexpr int CELL = 72;
    static constexpr float BIG_R = 40.0f;
    static constexpr int GW = VIRTUAL_W / CELL + 1;
    static constexpr int GH = VIRTUAL_H / CELL + 2;
    std::vector<int> head = std::vector<int>(GW * GH, -1);
    std::vector<int> next;
    std::vector<int> big;
    float max_small_r{0.0f};

    static int cell_of(float v, int max) { return std::clamp(static_cast<int>(v) / CELL, 0, max - 1); }
    static int row_of(float y) { return cell_of(y + CELL, GH); }

    void build(const std::vector<Enemy>& es) {
        std::ranges::fill(head, -1);
        next.assign(es.size(), -1);
        big.clear();
        max_small_r = 0.0f;
        for (int i = 0; i < static_cast<int>(es.size()); ++i) {
            const auto& e = es[static_cast<size_t>(i)];
            if (e.dead) continue;
            if (e.radius > BIG_R) {
                big.push_back(i);
                continue;
            }
            max_small_r = std::max(max_small_r, e.radius);
            int c = row_of(e.pos.y) * GW + cell_of(e.pos.x, GW);
            next[static_cast<size_t>(i)] = head[static_cast<size_t>(c)];
            head[static_cast<size_t>(c)] = i;
        }
    }

    template <typename F>
    bool find(Vec2 p, float r, F&& fn) const {
        float reach = r + max_small_r;
        int x0 = cell_of(p.x - reach, GW), x1 = cell_of(p.x + reach, GW);
        int y0 = row_of(p.y - reach), y1 = row_of(p.y + reach);
        for (int cy = y0; cy <= y1; ++cy) {
            for (int cx = x0; cx <= x1; ++cx) {
                for (int i = head[static_cast<size_t>(cy * GW + cx)]; i != -1; i = next[static_cast<size_t>(i)]) {
                    if (fn(i)) return true;
                }
            }
        }
        for (int i : big) {
            if (fn(i)) return true;
        }
        return false;
    }

    template <typename F>
    void query(Vec2 p, float r, F&& fn) const {
        find(p, r, [&](int i) {
            fn(i);
            return false;
        });
    }

    template <typename F>
    void pairs(const std::vector<Enemy>& es, F&& fn) const {
        static constexpr int dx[4] = {1, -1, 0, 1};
        static constexpr int dy[4] = {0, 1, 1, 1};
        for (int cy = 0; cy < GH; ++cy) {
            for (int cx = 0; cx < GW; ++cx) {
                for (int i = head[static_cast<size_t>(cy * GW + cx)]; i != -1; i = next[static_cast<size_t>(i)]) {
                    for (int j = next[static_cast<size_t>(i)]; j != -1; j = next[static_cast<size_t>(j)]) fn(i, j);
                    for (int k = 0; k < 4; ++k) {
                        int nx = cx + dx[k];
                        int ny = cy + dy[k];
                        if (nx < 0 || nx >= GW || ny >= GH) continue;
                        for (int j = head[static_cast<size_t>(ny * GW + nx)]; j != -1;
                             j = next[static_cast<size_t>(j)]) {
                            fn(i, j);
                        }
                    }
                }
            }
        }
        for (size_t bi = 0; bi < big.size(); ++bi) {
            int b = big[bi];
            const auto& e = es[static_cast<size_t>(b)];
            float reach = e.radius + max_small_r;
            int x0 = cell_of(e.pos.x - reach, GW), x1 = cell_of(e.pos.x + reach, GW);
            int y0 = row_of(e.pos.y - reach), y1 = row_of(e.pos.y + reach);
            for (int cy = y0; cy <= y1; ++cy) {
                for (int cx = x0; cx <= x1; ++cx) {
                    for (int j = head[static_cast<size_t>(cy * GW + cx)]; j != -1; j = next[static_cast<size_t>(j)]) {
                        fn(b, j);
                    }
                }
            }
            for (size_t bj = bi + 1; bj < big.size(); ++bj) fn(b, big[bj]);
        }
    }
};

// Per thread, like every other scratch buffer here: the probe runs many fights side by side.
thread_local Grid g_grid;

struct Ctx {
    Game& game;
    Run& run;
};

float wall_damage_mult(const Run& run) {
    auto d = difficulty_for(run);
    const auto& ds = difficulty_spec(run.difficulty);
    return std::pow(1.12f, static_cast<float>(d.stage - 1)) * (1.0f + 0.055f * static_cast<float>(d.wave - 1)) *
           ds.wall_dps_mult;
}

void add_shake(Run& run, float amount) {
    run.shake = std::min(28.0f, std::max(run.shake, amount));
}

void particle(Run& run, Vec2 pos, Vec2 vel, float life, float size, float size_end, Color c, int tex, float drag = 2.0f,
              float gravity = 0.0f) {
    if (run.particles.size() >= MAX_PARTICLES) return;
    Particle p;
    p.pos = pos;
    p.vel = vel;
    p.life = p.max_life = life;
    p.size = size;
    p.size_end = size_end;
    p.color = c;
    p.tex = tex;
    p.drag = drag;
    p.gravity = gravity;
    p.rot = run.rng.uniform(0, 360);
    p.spin = run.rng.uniform(-200, 200);
    run.particles.push_back(p);
}

void burst(Run& run, Vec2 pos, int count, Color c, float speed, float size, int tex = PDisc, float life = 0.5f) {
    for (int i = 0; i < count; ++i) {
        float a = run.rng.uniform(0, 2 * PI);
        float s = run.rng.uniform(0.3f, 1.0f) * speed;
        particle(run, pos, {std::cos(a) * s, std::sin(a) * s}, life * run.rng.uniform(0.6f, 1.2f), size, 0.0f, c, tex,
                 4.0f);
    }
}

void float_text(Run& run, std::string t, Vec2 pos, Color c, float size, float life = 0.8f) {
    if (run.texts.size() >= MAX_TEXTS) return;
    run.texts.push_back({std::move(t), pos, c, life, life, size, -70.0f});
}

std::string short_num(double v) {
    if (v >= 1e9) return std::format("{:.1f}B", v / 1e9);
    if (v >= 1e6) return std::format("{:.1f}M", v / 1e6);
    if (v >= 1e4) return std::format("{:.1f}K", v / 1e3);
    return std::format("{}", static_cast<long long>(std::round(v)));
}

void additive_particle(Run& run, Vec2 pos, Vec2 vel, float life, float size, float size_end, Color c, int tex,
                       float drag = 2.0f) {
    particle(run, pos, vel, life, size, size_end, c, tex, drag);
    if (!run.particles.empty()) run.particles.back().additive = true;
}

void spark_streak(Run& run, Vec2 pos, Vec2 vel, float life, float width, Color c, float drag = 3.2f) {
    if (run.particles.size() >= MAX_PARTICLES) return;
    Particle p;
    p.pos = pos;
    p.vel = vel;
    p.life = p.max_life = life;
    p.size = width;
    p.size_end = width * 0.25f;
    p.color = c;
    p.tex = PGlow;
    p.drag = drag;
    p.additive = true;
    p.streak = true;
    run.particles.push_back(p);
}

void gib(Run& run, Vec2 pos, Color c, float size, float speed, float up, float life = 1.1f) {
    if (run.particles.size() >= MAX_PARTICLES) return;
    float a = run.rng.uniform(0, 2 * PI);
    float s = run.rng.uniform(0.35f, 1.0f) * speed;
    Particle p;
    p.pos = pos;
    p.vel = {std::cos(a) * s, std::sin(a) * s * 0.6f};
    p.life = p.max_life = life * run.rng.uniform(0.8f, 1.2f);
    p.size = p.size_end = size * run.rng.uniform(0.7f, 1.3f);
    p.color = c;
    p.tex = PDisc;
    p.drag = 1.0f;
    p.z = 2.0f;
    p.vz = up * run.rng.uniform(0.6f, 1.2f);
    p.zgrav = 1100.0f;
    p.rot = run.rng.uniform(0, 360);
    p.spin = run.rng.uniform(-400, 400);
    run.particles.push_back(p);
}

void shockwave(Run& run, Vec2 pos, float from, float to, float life, Color c) {
    additive_particle(run, pos, {}, life, from, to, c, PRing, 0.0f);
}

void explosion_fx(Run& run, Vec2 pos, float radius, Color tint) {
    float k = std::clamp(radius / 60.0f, 0.55f, 2.8f);
    // Light adds up. The more blasts are already burning, the dimmer each new one glows, so a
    // carpet of them stays a carpet of fire instead of one white sheet.
    float dim = 1.0f / (1.0f + run.blast_heat * 0.45f);
    run.blast_heat = std::min(14.0f, run.blast_heat + radius / 80.0f);
    // 1. Instant white-hot core flash + double shockwave rings (fast white pressure ring + colored outer blast wave).
    additive_particle(run, pos, {}, 0.14f, radius * 0.45f, radius * 1.35f,
                      with_alpha(Color{255, 236, 190, 255}, 0.88f * dim), PGlow, 0.0f);
    shockwave(run, pos, radius * 0.18f, radius * 1.15f, 0.19f, with_alpha(Color{255, 250, 225, 255}, 0.88f * dim));
    shockwave(run, pos, radius * 0.30f, radius * 1.65f, 0.32f, with_alpha(brighten(tint, 0.35f), 0.80f * dim));
    // 2. Contrast dark billowing smoke plume behind the fire so explosions pop on bright biomes too.
    int smoke_n = radius >= 95.0f ? 8 : 5;
    for (int i = 0; i < smoke_n; ++i) {
        float a = run.rng.uniform(0, 2 * PI);
        float s = run.rng.uniform(18, 68) * std::min(1.6f, k);
        particle(run, pos + Vec2{std::cos(a), std::sin(a)} * radius * 0.25f, {std::cos(a) * s, std::sin(a) * s - 46.0f},
                 run.rng.uniform(0.55f, 1.05f), radius * 0.30f, radius * 0.85f, Color{42, 36, 36, 170}, PSmoke, 1.4f);
    }
    // 3. Layered fireball clouds: bright core yellow -> vivid tint -> deep fiery crimson outer tongues.
    int fire_n = std::max(3, static_cast<int>((radius >= 95.0f ? 12.0f : 8.0f) * dim));
    for (int i = 0; i < fire_n; ++i) {
        float a = run.rng.uniform(0, 2 * PI);
        float s = run.rng.uniform(35, 135) * k;
        Color fire = i % 3 == 0   ? Color{255, 242, 165, 255}
                     : i % 3 == 1 ? mix(tint, Color{255, 215, 100, 255}, 0.35f)
                                  : darken(tint, 0.18f);
        additive_particle(run, pos + Vec2{std::cos(a), std::sin(a)} * radius * 0.12f,
                          {std::cos(a) * s, std::sin(a) * s}, run.rng.uniform(0.20f, 0.44f), radius * 0.30f,
                          radius * 0.68f, fire, PFire, 2.8f);
    }
    // 4. High-velocity incandescent directional spark streaks shooting radially outward!
    int streak_n = std::max(4, static_cast<int>((radius >= 95.0f ? 18.0f : 12.0f) * dim));
    for (int i = 0; i < streak_n; ++i) {
        float a = run.rng.uniform(0, 2 * PI);
        float s = run.rng.uniform(220, 560) * std::min(1.6f, k);
        Color sc = i % 2 == 0 ? brighten(tint, 0.5f) : Color{255, 245, 195, 255};
        spark_streak(run, pos + Vec2{std::cos(a), std::sin(a)} * radius * 0.1f, {std::cos(a) * s, std::sin(a) * s},
                     run.rng.uniform(0.22f, 0.48f), radius >= 95.0f ? 4.2f : 3.2f, sc, 3.0f);
    }
    // 5. Bouncing charred shrapnel debris + blast crater decal.
    for (int i = 0; i < (radius >= 95.0f ? 8 : 5); ++i) {
        gib(run, pos, i % 2 ? Color{72, 60, 52, 255} : Color{42, 34, 30, 255}, 3.2f, 280.0f * k, 280.0f, 0.85f);
    }
    if (radius >= 90.0f || run.rng.chance(0.3f)) {
        run.pending_decals.push_back({pos, radius * 0.7f, Color{26, 20, 18, 105}, run.rng.uniform(0, 360), 1});
    }
}

void death_fx(Run& run, Vec2 pos, float radius, Color body, Color blood, bool big) {
    additive_particle(run, pos, {}, 0.12f, radius * 0.8f, radius * 1.8f, brighten(body, 0.6f), PGlow, 0.0f);
    int chunks = big ? 16 : 6;
    for (int i = 0; i < chunks; ++i) {
        Color c = run.rng.chance(0.5f) ? body : darken(body, 0.3f);
        gib(run, pos + Vec2{run.rng.uniform(-radius, radius) * 0.4f, run.rng.uniform(-radius, radius) * 0.4f}, c,
            radius * 0.2f, 110.0f + radius * 2.5f, 200.0f + radius * 4.0f);
    }
    for (int i = 0; i < (big ? 18 : 8); ++i) gib(run, pos, blood, radius * 0.09f + 1.5f, 200.0f, 150.0f, 0.6f);
}

void kill_enemy(Ctx& c, int idx);
void damage_loot(Ctx& c, Loot& f, float dmg);
void shoot_down(Ctx& c, HostileShot& h);
void throw_at_squad(Ctx& c, Enemy& e, float dt);
void break_loot(Ctx& c, Loot& f);
float squad_power(const Run& run);
Enemy& spawn_enemy(Run& run, const SpawnEvent& ev);
void damage_wall(Ctx& c, float amount, Vec2 at);
void charge_gate(Ctx& c, Gate& g, float levels);
void chain_lightning(Ctx& c, int first, int count, float dmg, Vec2 origin, Color color, bool can_crit);
void spawn_coins(Run& run, Vec2 pos, int value);
int nearest_enemy(const Run& run, Vec2 p, float max_dist, int exclude);
Color b_muzzle_color(UnitType u);
void spawn_corpses(Run& run, int count);
float smart_exposed_lane_x(const Run& run, float margin, float prefer_away_from_x = -1.0f);

// Conditional relic damage stays out of squad_power, so enemies do not scale up to cancel it.
float relic_damage_mult(const Run& run) {
    float m = 1.0f;
    if (run.has_relic(RelicId::GlassCannon)) m *= 1.6f;
    if (run.has_relic(RelicId::LoneWolves) && run.soldiers <= 25) m *= 1.8f;
    if (run.has_relic(RelicId::ComboEngine)) m *= 1.0f + std::min(0.5f, static_cast<float>(run.combo) * 0.002f);
    if (has_skill(run.skills, Skill::LastBastion) && run.wall_hp < run.stats.wall_max * 0.35f) m *= 1.4f;
    if (run.has_relic(RelicId::GoldenRounds)) m *= 1.0f + std::min(0.5f, static_cast<float>(run.coins) / 4000.0f);
    return m;
}

// Soldiers standing inside [x - half, x + half] fall. Returns how many were lost.
int hurt_squad(Ctx& c, float x, float half, float share) {
    auto& run = c.run;
    int visible = visible_soldiers(run.soldiers);
    if (visible <= 0 || run.soldiers <= 1 || run.collapse_t >= 0.0f) return 0;
    int caught = 0;
    for (int i = 0; i < visible; ++i) {
        if (std::abs(run.squad_x + run.soldier_off_cur[static_cast<size_t>(i)].x - x) < half) caught++;
    }
    if (caught == 0) return 0;
    if (run.formation == Formation::Guard) share *= 0.5f;
    float ratio = static_cast<float>(caught) / static_cast<float>(visible);
    int lost = static_cast<int>(std::lround(static_cast<float>(run.soldiers) * ratio * share));
    lost = std::clamp(lost, 1, run.soldiers - 1);
    run.tally.squad_lost += lost;
    spawn_corpses(run, std::min(lost, 8));
    run.soldiers -= lost;
    run.squad_hit_t = 0.35f;
    add_shake(run, 10.0f);
    float_text(run, std::format("-{}", lost), {std::clamp(x, 60.0f, VIRTUAL_W - 60.0f), SQUAD_Y - 50},
               Color{255, 90, 90, 255}, 42.0f, 1.1f);
    c.game.sound.play(Sfx::GateBad, 0.8f, 0.85f);
    if (run.has_relic(RelicId::BloodPact)) {
        float heal = run.stats.wall_max * std::min(0.12f, 0.015f * static_cast<float>(lost));
        run.wall_hp = std::min(run.stats.wall_max, run.wall_hp + heal);
    }
    return lost;
}

// Slipping a strike that was close enough to threaten the squad earns a little hero charge.
void reward_dodge(Ctx& c) {
    auto& run = c.run;
    if (run.dodge_cd > 0.0f) return;
    run.dodge_cd = 0.6f;
    run.tally.dodges++;
    float charge = run.has_relic(RelicId::MirrorShield) ? 0.22f : 0.04f;
    run.rage = std::min(1.0f, run.rage + charge);
    run.salama_charge = std::min(1.0f, run.salama_charge + charge);
    run.ali_charge = std::min(1.0f, run.ali_charge + charge);
    float_text(run, "DODGED!", {run.squad_x, SQUAD_Y - 52}, Color{130, 240, 255, 255}, 32.0f, 0.9f);
    c.game.sound.play(Sfx::GateGood, 0.6f, 1.6f);
}

void break_boss(Ctx& c, Enemy& e) {
    auto& run = c.run;
    e.poise = 0.0f;
    e.poise_max *= 1.25f;
    e.broken_t = e.mini_boss ? 3.2f : 4.2f;
    e.telegraph_t = 0.0f;
    e.telegraph_kind = 0;
    e.dash = 0.0f;
    e.assault = 0;
    e.exposed_t = 0.0f;
    std::erase_if(run.hostiles, [](const HostileShot& h) { return !h.minor; });
    e.combo_next = -1;
    e.plate_timer = 0.0f;
    e.shield_hp = 0.0f;
    e.power_timer = 1.2f;
    run.strikes.clear();
    run.boss_waves.clear();
    run.boss_beams.clear();
    run.boss_meteors.clear();
    run.boss_casting.clear();
    run.boss_casting_t = 0.0f;
    run.tally.breaks++;
    run.hitstop = std::max(run.hitstop, 0.10f);
    run.slowmo = std::max(run.slowmo, 0.45f);
    run.zoom_kick = 1.0f;
    run.flash = std::max(run.flash, 0.3f);
    add_shake(run, 20.0f);
    run.banner = {"BREAK!", "IT IS HELPLESS - POUR IT ON", Color{255, 225, 90, 255}, 1.3f, 1.3f};
    c.game.sound.play(Sfx::IceBreak, 1.0f, 0.6f);
    c.game.sound.play(Sfx::BigExplosion, 0.8f, 1.25f);
    for (int r = 0; r < 3; ++r) {
        shockwave(run, e.pos, e.radius * 0.5f, e.radius * (2.6f + 1.3f * static_cast<float>(r)),
                  0.35f + 0.12f * static_cast<float>(r), Color{255, 230, 120, 230});
    }
    for (int i = 0; i < 26; ++i) {
        float a = run.rng.uniform(0, 2 * PI);
        float sp = run.rng.uniform(260, 620);
        spark_streak(run, e.pos, {std::cos(a) * sp, std::sin(a) * sp}, 0.5f, 4.5f, Color{255, 235, 150, 255});
    }
    spawn_coins(run, e.pos, 20 + 8 * difficulty_for(run).stage);
    if (run.has_relic(RelicId::TimeCrystal)) {
        for (auto& o : run.enemies) {
            if (!o.dead && o.type != EnemyType::Boss) o.freeze_timer = std::max(o.freeze_timer, 3.0f);
        }
    }
}

void apply_frost(Run& run, Enemy& e, float slow_val, float stacks) {
    if (e.entering || e.phase_invuln > 0.0f) return;
    e.slow_timer = std::max(e.slow_timer, e.type == EnemyType::Boss ? 2.0f : 3.0f);
    float max_slow = e.type == EnemyType::Boss ? 0.35f : 0.7f;
    e.slow_factor = std::min(e.slow_factor, 1.0f - std::clamp(slow_val, 0.1f, max_slow));
    if (e.type == EnemyType::Boss && e.freeze_immune > 0.0f) return;
    e.frost_stacks += stacks;
    float threshold = e.type == EnemyType::Boss ? 10.0f : 4.0f;
    if (e.frost_stacks >= threshold && e.freeze_timer <= 0.0f) {
        e.frost_stacks = 0.0f;
        e.freeze_timer = e.type == EnemyType::Boss ? 0.55f : 1.7f;
        if (e.type == EnemyType::Boss) e.freeze_immune = 4.5f;
        e.burrowed = false;
        shockwave(run, e.pos, e.radius * 0.4f, e.radius * 1.9f, 0.28f, Color{150, 235, 255, 200});
        burst(run, e.pos, 8, Color{180, 240, 255, 255}, 180.0f, 4.5f, PStar, 0.45f);
    }
}

void trigger_boss_phase(Ctx& c, Enemy& e, bool is_phase3) {
    auto& run = c.run;
    const BossGenome& g = e.mini_boss ? run.mini_boss : run.boss;
    e.phase_invuln = 1.05f;
    e.broken_t = 0.0f;
    e.poise = 0.0f;
    run.strikes.clear();
    e.freeze_timer = 0.0f;
    e.charm = 0.0f;
    // A charge carries on through the change; anything else it was winding up starts over.
    bool charging = e.assault == 1 || (e.telegraph_kind == 1 && e.telegraph_t > 0.0f);
    if (!charging) {
        e.telegraph_t = 0.0f;
        e.telegraph_kind = 0;
    }
    e.power_timer = 0.55f;
    if (e.assault == 2) {
        e.assault = 3;
        e.assault_t = 0.0f;
    }
    e.exposed_t = 0.0f;
    c.game.sound.play(Sfx::BossRoar, 1.0f, is_phase3 ? 0.72f : 0.85f);
    add_shake(run, is_phase3 ? 22.0f : 18.0f);
    run.zoom_kick = is_phase3 ? 0.9f : 0.7f;
    shockwave(run, e.pos, e.radius * 0.5f, e.radius * 4.8f, 0.6f, with_alpha(g.accent, 0.92f));
    if (is_phase3) {
        e.phase3 = true;
        e.enraged = true;
        shockwave(run, e.pos, e.radius * 0.3f, e.radius * 6.0f, 0.75f, Color{255, 80, 50, 230});
        run.banner = {"FINAL STAND!", std::format("{} GOES BERSERK!", g.name), Color{255, 75, 55, 255}, 2.1f, 2.1f};
        spawn_coins(run, e.pos, 45 + 15 * difficulty_for(run).stage);
    } else {
        e.phase2 = true;
        run.banner = {"PHASE 2!", std::format("{} UNLEASHES FULL POWER", g.name), g.accent, 2.0f, 2.0f};
        spawn_coins(run, e.pos, 35 + 12 * difficulty_for(run).stage);
    }
    if (g.has(BossPower::Shielded)) {
        e.shield_hp = e.shield_max = e.max_hp * (is_phase3 ? 0.24f : 0.22f);
        float_text(run, "SHIELD RECHARGED!", e.pos + Vec2{0, -e.radius - 26}, Color{135, 225, 255, 255}, 26.0f, 1.1f);
    }
}

// Every damage source funnels through here so status effects, numbers and kills stay consistent.
void damage_enemy(Ctx& c, int idx, float dmg, bool crit, bool status, float knock = 18.0f, bool show = true,
                  bool armor_pierce = false, Color num_color = WHITE) {
    auto& e = c.run.enemies[static_cast<size_t>(idx)];
    if (e.dead || e.phase_ghost_t > 0.0f) return;
    if (e.entering || e.phase_invuln > 0.0f) {
        if (c.run.rng.chance(0.18f)) {
            additive_particle(c.run, e.pos + Vec2{c.run.rng.uniform(-e.radius * 0.5f, e.radius * 0.5f), 0},
                              {c.run.rng.uniform(-60, 60), 40}, 0.14f, 6.0f, 16.0f, Color{255, 230, 140, 210}, PGlow,
                              2.0f);
        }
        return;
    }
    float eff_armor = armor_pierce ? 0.0f : std::clamp(e.armor + (e.warlord_buff > 0.0f ? 0.18f : 0.0f), 0.0f, 0.72f);
    if (e.corrode_timer > 0.0f) eff_armor *= 0.25f;
    if (e.broken_t > 0.0f) {
        eff_armor = 0.0f;
        dmg *= 1.5f;
    }
    if (status && eff_armor > 0.0f) dmg *= 1.0f - eff_armor;
    if (e.plate_timer > 0.0f) dmg *= armor_pierce ? 0.72f : 0.38f;
    if (e.soul_shield_t > 0.0f) dmg *= 0.45f;
    // Napalm coat & corrosion amplify incoming damage.
    if (e.burn_timer > 0.0f) dmg *= 1.2f;
    if (e.corrode_timer > 0.0f) dmg *= 1.25f;
    if (e.freeze_timer > 0.0f) dmg *= 1.2f;
    // Executioner card bonuses.
    const auto& s = c.run.stats;
    if (s.execute_bonus > 0.0f && e.hp < e.max_hp * 0.35f) dmg *= 1.0f + s.execute_bonus;
    if (s.boss_bonus > 0.0f && (e.type == EnemyType::Boss || e.elite)) dmg *= 1.0f + s.boss_bonus;

    // Protect real bosses from accidental 1-shot nukes (barrels, clustered shells, Salama spikes).
    if (e.type == EnemyType::Boss && !e.is_clone) {
        float cap = e.max_hp * (e.mini_boss ? 0.12f : 0.075f);
        if (dmg > cap) dmg = cap;
    }

    // Hard phase-transition gates so full bosses always play their Phase 2 & Phase 3 transformations!
    if (e.type == EnemyType::Boss && !e.mini_boss && !e.is_clone) {
        float p2_hp = e.max_hp * 0.50f;
        float p3_hp = e.max_hp * 0.25f;
        bool has_p3 = boss_has_final_phase(c.run);
        if (!e.phase2 && e.hp - dmg <= p2_hp) {
            float applied = std::max(0.0f, e.hp - p2_hp);
            e.hp = p2_hp;
            e.flash = 0.09f;
            c.run.tally.damage_dealt += applied;
            trigger_boss_phase(c, e, false);
            return;
        }
        if (has_p3 && e.phase2 && !e.phase3 && e.hp - dmg <= p3_hp) {
            float applied = std::max(0.0f, e.hp - p3_hp);
            e.hp = p3_hp;
            e.flash = 0.09f;
            c.run.tally.damage_dealt += applied;
            trigger_boss_phase(c, e, true);
            return;
        }
    }

    if (e.type == EnemyType::Boss && !e.is_clone) {
        float guard = boss_guard_mult(e.heat);
        if (e.broken_t > 0.0f) guard = std::max(guard, 0.42f);
        if (e.exposed_t > 0.0f) guard = std::max(guard, 0.36f);
        dmg *= guard;
        e.heat += dmg / std::max(1.0f, e.max_hp) * (e.broken_t > 0.0f || e.exposed_t > 0.0f ? 0.55f : 1.0f);
    }
    e.hp -= dmg;
    e.recent_dmg += dmg;
    if (e.type == EnemyType::Boss && !e.is_clone && e.broken_t <= 0.0f && e.hp > 0.0f) {
        // Punishing a wind-up fills the break bar five times faster than plain damage.
        float gain = dmg / std::max(1.0f, e.max_hp) * (e.telegraph_t > 0.0f ? 6.0f : e.exposed_t > 0.0f ? 4.5f : 1.2f);
        if (c.run.has_relic(RelicId::TimeCrystal)) gain *= 1.4f;
        if (has_oath(c.run.oaths, Oath::Fury)) gain *= 0.7f;
        // Nothing stops a charge once it starts; the opening comes after it lands.
        if (e.assault == 1 || (e.telegraph_kind == 1 && e.telegraph_t > 0.0f)) gain = 0.0f;
        e.poise += gain;
        if (e.poise >= e.poise_max) break_boss(c, e);
    }
    e.flash = 0.09f;
    e.hurt = std::min(1.0f, e.hurt + 0.35f);
    float eff_knock = knock * formation_knock_mult(c.run.formation) * c.run.synergies.knock_mult();
    float shove = eff_knock * (1.0f - e.knock_resist) * std::max(0.0f, 1.0f - e.shoved / SHOVE_LIMIT);
    e.knock += shove;
    e.shoved += shove;
    c.run.tally.damage_dealt += dmg;
    if (status) {
        if (s.burn_ratio > 0.0f) {
            e.burn_timer = 2.5f;
            e.burn_dps = std::max(e.burn_dps, s.burn_dps() * c.run.synergies.elemental_mult());
        }
        if (s.slow > 0.0f) {
            apply_frost(c.run, e, s.slow, 0.35f + s.slow * 1.2f);
        }
    }
    if (show && (crit || c.run.rng.chance(0.28f))) {
        Vec2 p = e.pos + Vec2{c.run.rng.uniform(-10, 10), -e.radius};
        if (crit) {
            float_text(c.run, short_num(dmg) + "!", p, Color{255, 220, 60, 255}, 30.0f);
        } else {
            float_text(c.run, short_num(dmg), p, num_color, 20.0f, 0.55f);
        }
    }
    if (e.hp <= 0.0f) {
        float excess = -e.hp;
        Vec2 at = e.pos;
        kill_enemy(c, idx);
        thread_local int depth = 0;
        if (c.run.has_relic(RelicId::Overkill) && depth < 6 && excess > 1.0f) {
            int next = nearest_enemy(c.run, at, 140.0f, idx);
            if (next >= 0) {
                depth++;
                Bolt b;
                b.points = {at, c.run.enemies[static_cast<size_t>(next)].pos};
                b.color = Color{255, 110, 70, 255};
                b.width = 3.0f;
                b.life = b.max_life = 0.14f;
                c.run.bolts.push_back(std::move(b));
                damage_enemy(c, next, excess, false, false, 6.0f, false);
                depth--;
            }
        }
    }
}

void explode(Ctx& c, Vec2 pos, float radius, float dmg, bool status, Color tint, bool big_sound = false,
             bool strip_armor = false, bool frost = false) {
    explosion_fx(c.run, pos, radius, tint);
    add_shake(c.run, std::min(18.0f, radius * (big_sound ? 0.16f : 0.12f)));
    if (big_sound && radius >= 80.0f) {
        c.run.zoom_kick = std::max(c.run.zoom_kick, 0.28f);
        c.run.flash = std::max(c.run.flash, 0.14f);
    }
    c.game.sound.play(big_sound ? Sfx::BigExplosion : Sfx::Explosion, big_sound ? 1.0f : 0.55f,
                      c.run.rng.uniform(0.9f, 1.1f));
    int hits[256];
    int hit_n = 0;
    g_grid.query(pos, radius, [&](int i) {
        if (hit_n >= 256) return;
        const auto& e = c.run.enemies[static_cast<size_t>(i)];
        if (e.dead || e.burrowed) return;
        float rr = radius + e.radius;
        if ((e.pos - pos).length_sq() < rr * rr) hits[hit_n++] = i;
    });
    for (auto& f : c.run.loot) {
        if (f.alive && f.pos.distance_to(pos) < radius + LOOT_SIZE * 0.5f) damage_loot(c, f, dmg * 0.6f);
    }
    for (int k = 0; k < hit_n; ++k) {
        int i = hits[k];
        auto& e = c.run.enemies[static_cast<size_t>(i)];
        if (strip_armor) e.armor = std::max(0.0f, e.armor - 0.15f);
        if (frost) apply_frost(c.run, e, 0.45f, 2.0f);
        damage_enemy(c, i, dmg, false, status, 40.0f, false);
    }
}

void spawn_coins(Run& run, Vec2 pos, int value) {
    if (value <= 0) return;
    if (run.coin_flies.size() > 80) {
        run.coins += value;
        run.tally.coins_earned += value;
        return;
    }
    int pieces = std::min(value, 5);
    for (int i = 0; i < pieces; ++i) {
        int v = value / pieces + (i < value % pieces ? 1 : 0);
        float a = run.rng.uniform(-PI, 0);
        float s = run.rng.uniform(80, 220);
        run.coin_flies.push_back({pos, {std::cos(a) * s, std::sin(a) * s}, 0.0f, v});
    }
}

void kill_enemy(Ctx& c, int idx) {
    auto& run = c.run;
    auto& e = run.enemies[static_cast<size_t>(idx)];
    if (e.dead) return;
    e.dead = true;
    Vec2 pos = e.pos;
    EnemyType type = e.type;
    float radius = e.radius;
    bool was_burning = e.burn_timer > 0.0f;
    bool was_slowed = e.slow_timer > 0.0f || e.freeze_timer > 0.0f;
    bool elite = e.elite;
    auto d = difficulty_for(run);

    run.tally.kills++;
    float twist_charge = run.theme.stage_twist == 1 ? 1.35f : 1.0f;
    if (run.frenzy_t <= 0.0f) {
        float gain = (type == EnemyType::Boss ? 0.25f : 0.0042f) * run.stats.ability_charge_mult * twist_charge;
        run.rage = std::min(1.0f, run.rage + gain);
    }
    if (run.salama_t < 0.0f) {
        float sgain = (type == EnemyType::Boss ? 0.30f : 0.0052f) * run.stats.ability_charge_mult * twist_charge;
        run.salama_charge = std::min(1.0f, run.salama_charge + sgain);
    }
    // Field Engineers card repairs the wall periodically on kills.
    if (run.stats.field_repair_level > 0 && run.wall_hp < run.stats.wall_max) {
        run.kills_since_repair++;
        if (run.kills_since_repair >= 35) {
            run.kills_since_repair = 0;
            float heal = run.stats.wall_max * (0.025f * static_cast<float>(run.stats.field_repair_level));
            run.wall_hp = std::min(run.stats.wall_max, run.wall_hp + heal);
            float_text(run, std::format("+{:.0f} WALL", heal), {VIRTUAL_W * 0.5f, WALL_TOP - 22},
                       Color{120, 255, 160, 255}, 24.0f, 1.0f);
        }
    }

    if (run.has_relic(RelicId::ToothedWall) && pos.y > WALL_TOP - 130.0f) {
        run.wall_hp = std::min(run.stats.wall_max, run.wall_hp + run.stats.wall_max * 0.002f);
    }
    if (run.has_relic(RelicId::StormFlask) && run.tally.kills % 25 == 0) {
        int first = nearest_enemy(run, pos, 420.0f, idx);
        if (first >= 0) {
            Vec2 sky{run.enemies[static_cast<size_t>(first)].pos.x, HUD_TOP};
            chain_lightning(c, first, 10, squad_power(run) * 0.6f, sky, Color{190, 175, 255, 255}, true);
            c.game.sound.play(Sfx::Zap, 0.7f, 0.8f);
        }
    }

    run.combo++;
    run.combo_timer = 2.4f;
    run.tally.max_combo = std::max(run.tally.max_combo, run.combo);
    if (run.combo == 50 || run.combo == 100 || run.combo == 250 || run.combo == 500 || run.combo == 1000) {
        const char* words = run.combo >= 500   ? "UNSTOPPABLE!"
                            : run.combo >= 250 ? "MASSACRE!"
                            : run.combo >= 100 ? "RAMPAGE!"
                                               : "KILLING SPREE!";
        int bonus = run.combo / 2;
        float_text(run, std::format("{} +{}", words, bonus), {VIRTUAL_W * 0.5f, 560}, Color{255, 200, 60, 255}, 44.0f,
                   1.4f);
        run.coins += bonus;
        run.tally.coins_earned += bonus;
        c.game.sound.play(Sfx::LevelUp, 0.6f, 1.3f);
    }

    float combo_xp = 1.0f + std::min(0.4f, static_cast<float>(run.combo) * 0.0015f);
    run.xp_accum += static_cast<float>(e.xp) * xp_mult(d.wave) * run.xp_gain_mult * combo_xp;
    int gained_xp = static_cast<int>(run.xp_accum);
    if (gained_xp > 0) {
        run.xp += gained_xp;
        run.xp_accum -= static_cast<float>(gained_xp);
    }
    float biome_coin = (run.theme.hazard == StageHazard::Bountiful || run.theme.stage_twist == 2) ? 1.25f : 1.0f;
    int coins = static_cast<int>(std::round(static_cast<float>(e.coins) * run.stats.coin_mult * biome_coin));
    spawn_coins(run, pos, coins);

    Color blood = enemy_blood_color(type);
    Color body = enemy_body_color(type);
    if (run.rng.chance(type == EnemyType::Walker || type == EnemyType::Runner ? 0.2f : 0.6f)) {
        run.pending_decals.push_back(
            {pos, radius * run.rng.uniform(0.9f, 1.3f), with_alpha(blood, 0.26f), run.rng.uniform(0, 360), 0});
    }
    death_fx(run, pos, radius, body, blood,
             type == EnemyType::Boss || type == EnemyType::Brute || type == EnemyType::Warlord || elite);
    c.game.sound.play(Sfx::Splat, 0.35f, run.rng.uniform(0.8f, 1.3f));
    // What spills out depends on what was inside.
    switch (type) {
    case EnemyType::Necromancer:
    case EnemyType::Healer:
        for (int k = 0; k < 7; ++k) gib(run, pos, Color{236, 228, 204, 255}, 4.0f, 220.0f, 300.0f, 1.2f);
        for (int k = 0; k < 5; ++k) {
            additive_particle(run, pos, {run.rng.uniform(-50, 50), run.rng.uniform(-190, -90)}, 0.9f, 15.0f, 4.0f,
                              blood, PGlow, 0.8f);
        }
        break;
    case EnemyType::Phantom:
        for (int k = 0; k < 10; ++k) {
            float a = run.rng.uniform(0, 2 * PI);
            additive_particle(run, pos, {std::cos(a) * 90.0f, std::sin(a) * 60.0f - 120.0f}, 0.7f, 20.0f, 3.0f,
                              Color{170, 100, 255, 255}, PSmoke, 1.2f);
        }
        shockwave(run, pos, radius * 1.6f, 4.0f, 0.3f, Color{205, 150, 255, 220});
        break;
    case EnemyType::Juggernaut:
    case EnemyType::Disruptor:
    case EnemyType::Shielder:
        for (int k = 0; k < 9; ++k) {
            gib(run, pos, k % 2 ? Color{150, 158, 178, 255} : Color{214, 166, 84, 255}, 5.0f, 260.0f, 320.0f, 1.1f);
            spark_streak(run, pos, {run.rng.uniform(-380, 380), run.rng.uniform(-420, 160)}, 0.34f, 3.0f,
                         Color{255, 224, 140, 255});
        }
        if (type == EnemyType::Disruptor) shockwave(run, pos, 6.0f, 96.0f, 0.26f, Color{95, 236, 255, 235});
        break;
    case EnemyType::Burrower:
        for (int k = 0; k < 8; ++k)
            gib(run, pos, k % 2 ? Color{116, 86, 56, 255} : Color{150, 116, 78, 255}, 4.4f, 170.0f, 260.0f, 0.9f);
        break;
    case EnemyType::Berserker:
        for (int k = 0; k < 8; ++k) {
            additive_particle(run, pos, {run.rng.uniform(-110, 110), run.rng.uniform(-240, -40)}, 0.5f, 17.0f, 4.0f,
                              Color{255, 90, 40, 255}, PFire, 1.6f);
        }
        break;
    case EnemyType::Spitter:
        run.pending_decals.push_back({pos, radius * 1.5f, Color{140, 220, 60, 120}, run.rng.uniform(0, 360), 0});
        for (int k = 0; k < 9; ++k) gib(run, pos, Color{186, 255, 100, 255}, 3.4f, 230.0f, 240.0f, 0.8f);
        break;
    case EnemyType::Flyer:
        for (int k = 0; k < 5; ++k) {
            particle(run, pos, {run.rng.uniform(-70, 70), run.rng.uniform(10, 70)}, 0.9f, 4.0f, 2.0f,
                     Color{66, 40, 76, 230}, PDisc, 1.5f, 40.0f);
        }
        break;
    default:
        break;
    }

    if (elite) {
        run.tally.elites++;
        int gems = (1 + d.stage / 6) * (run.has_relic(RelicId::BountyBoard) ? 2 : 1);
        if (run.tally.elites <= 40 || run.rng.chance(0.35f)) {
            run.gems_found += gems;
            float_text(run, std::format("+{} GEM", gems), pos, Color{120, 230, 255, 255}, 30.0f, 1.2f);
            c.game.sound.play(Sfx::Gem, 0.8f);
        }
        shockwave(run, pos, radius * 0.5f, radius * 3.0f, 0.4f, Color{255, 215, 90, 170});
        for (int i = 0; i < 14; ++i) {
            float a = run.rng.uniform(0, 2 * PI);
            float s = run.rng.uniform(120, 320);
            additive_particle(run, pos, {std::cos(a) * s, std::sin(a) * s}, run.rng.uniform(0.5f, 0.9f), 9.0f, 2.0f,
                              i % 2 ? Color{120, 230, 255, 255} : Color{255, 220, 90, 255}, PStar, 3.0f);
        }
    }

    if (type == EnemyType::Splitter) {
        float child_hp = e.max_hp * 0.22f;
        for (int k = 0; k < 3; ++k) {
            Enemy child;
            child.type = EnemyType::Runner;
            child.pos = pos + Vec2{static_cast<float>(k - 1) * radius * 0.8f, run.rng.uniform(-6, 6)};
            child.hp = child.max_hp = child_hp;
            child.speed = base_stats(EnemyType::Runner).speed * 1.1f;
            child.radius = 13.0f;
            child.wall_dps = 2.0f * wall_damage_mult(run);
            child.xp = 0;
            child.coins = 0;
            child.knock = 80.0f;
            child.wobble_seed = run.rng.uniform(0, 100);
            run.new_enemies.push_back(child);
        }
        burst(run, pos, 10, Color{255, 170, 80, 255}, 220.0f, 5.0f);
    }
    if (type == EnemyType::Barrel) {
        if (run.theme.hazard == StageHazard::ToxicMire) {
            // Spore barrels burst into lingering armor-melting toxic clouds!
            run.zones.push_back({ZoneKind::SporeCloud, pos, 115.0f, 7.0f, 7.0f, 0.0f, run.rng.uniform(0, 100), true});
            explode(c, pos, 130.0f, std::max(run.stats.damage * 14.0f, e.max_hp * 6.0f), true, Color{150, 235, 80, 255},
                    true, true, false);
            float_text(run, "SPORE BURST!", pos + Vec2{0, -30}, Color{170, 255, 95, 255}, 38.0f, 1.0f);
        } else {
            explode(c, pos, run.has_relic(RelicId::PowderKeg) ? 185.0f : 135.0f,
                    std::max(run.stats.damage * 16.0f, e.max_hp * 6.5f), true, Color{255, 140, 40, 255}, true);
            float_text(run, "BOOM!", pos + Vec2{0, -30}, Color{255, 200, 80, 255}, 40.0f, 1.0f);
        }
    }
    if (type == EnemyType::Exploder) {
        explode(c, pos, 95.0f, run.stats.damage * 6.0f, false, Color{200, 230, 80, 255});
    }
    if (run.stats.inferno && was_burning) {
        explode(c, pos, 62.0f, run.stats.burn_dps() * 1.5f * run.synergies.elemental_mult(), true,
                Color{255, 130, 40, 255});
    }
    if (run.stats.shatter && was_slowed) {
        for (int i = 0; i < 6; ++i) {
            float a = static_cast<float>(i) / 6.0f * 2 * PI + run.rng.uniform(0, 0.5f);
            Bullet b;
            b.pos = b.prev = pos;
            b.vel = {std::cos(a) * 700.0f, std::sin(a) * 700.0f};
            b.damage = run.stats.damage * 0.85f * run.synergies.elemental_mult();
            b.life = 0.35f;
            b.last_hit = idx;
            b.shard = true;
            b.radius = 6.0f;
            run.new_bullets.push_back(b);
        }
        burst(run, pos, 8, Color{180, 230, 255, 255}, 240.0f, 4.0f, PStar, 0.4f);
    }
    if (type == EnemyType::Boss) {
        if (e.is_clone) {
            shockwave(run, pos, radius * 0.4f, radius * 2.4f, 0.35f, Color{220, 135, 255, 210});
            burst(run, pos, 16, Color{220, 135, 255, 255}, 280.0f, 6.0f, PStar, 0.55f);
            float_text(run, "MIRAGE SHATTERED!", pos + Vec2{0, -radius}, Color{230, 155, 255, 255}, 24.0f, 0.9f);
            c.game.sound.play(Sfx::IceBreak, 0.65f, 1.2f);
            return;
        }
        // Real boss dies: clear any active mirage clones too!
        for (auto& o : run.enemies) {
            if (!o.dead && o.is_clone) {
                o.dead = true;
                burst(run, o.pos, 12, Color{220, 135, 255, 255}, 220.0f, 5.0f, PStar, 0.45f);
            }
        }
        run.boss_casting.clear();
        run.boss_casting_t = 0.0f;
        run.tally.bosses++;
        int gems =
            static_cast<int>(std::round((e.mini_boss ? 3 : 8) * d.stage * difficulty_spec(run.difficulty).gem_mult));
        run.gems_found += gems;
        run.slowmo = 1.8f;
        run.hitstop = 0.12f;
        add_shake(run, 14.0f);
        c.game.sound.play(Sfx::BossRoar, 1.0f, 0.7f);
        run.boss_deaths.push_back({pos, radius, 0.0f, e.mini_boss, gems, 0.0f});
        const BossGenome& genome = e.mini_boss ? run.mini_boss : run.boss;
        if (genome.has(BossPower::Splitter)) {
            for (int k = 0; k < 2; ++k) {
                SpawnEvent ev{0, EnemyType::Brute, std::clamp(pos.x + (k ? 60.0f : -60.0f), 40.0f, VIRTUAL_W - 40.0f)};
                Enemy& child = spawn_enemy(run, ev);
                child.pos.y = pos.y;
                child.elite = true;
                child.hp = child.max_hp = e.max_hp * 0.12f;
                child.radius = radius * 0.56f;
            }
        }
        run.pending_boss_banner = {genome.name, std::format("DEFEATED!  +{} GEMS", gems), Color{255, 210, 70, 255},
                                   2.6f, 2.6f};
        if (run.wave != WAVES_PER_STAGE || run.endless) c.game.play_music(run.stage % 2 ? "battle" : "battle2");
    }
}

float squad_power(const Run& run);
float effective_total_dps(const Run& run);

Enemy& spawn_enemy(Run& run, const SpawnEvent& ev) {
    auto d = difficulty_for(run);
    const auto& ds = difficulty_spec(run.difficulty);
    auto st = base_stats(ev.type);
    Enemy e;
    e.type = ev.type;
    e.pos = {ev.x, SPAWN_Y + run.rng.uniform(-30, 0)};
    float threat = ev.type == EnemyType::Boss ? std::sqrt(run.threat) : run.threat;
    float curve_hp = enemy_hp(ev.type, d.stage, d.wave, ev.mini_boss) * threat_hp_mult(threat) *
                     power_hp_mult(squad_power(run), run.start_power, d.wave) *
                     (ev.type == EnemyType::Boss ? ds.boss_hp_mult : ds.hp_mult);
    e.hp = e.max_hp = curve_hp;
    float twist_speed = (run.theme.stage_twist == 1 || run.theme.stage_twist == 6) ? 1.16f : 1.0f;
    e.speed = st.speed * run.rng.uniform(0.88f, 1.12f) * twist_speed * ds.speed_mult;
    e.radius = st.radius;
    e.wall_dps = st.wall_dps * wall_damage_mult(run);
    e.knock_resist = st.knock_resist;
    e.xp = st.xp;
    e.coins = st.coins;
    e.mini_boss = ev.mini_boss;
    e.wobble_seed = run.rng.uniform(0, 100);
    e.anim = run.rng.uniform(0, 10);
    e.stop_y = ev.type == EnemyType::Necromancer ? run.rng.uniform(310, 460)
               : ev.type == EnemyType::Healer    ? run.rng.uniform(350, 520)
               : ev.type == EnemyType::Disruptor ? run.rng.uniform(380, 540)
                                                 : run.rng.uniform(420, 620);
    e.action_timer = run.rng.uniform(1.4f, 2.8f);
    e.burrow_timer = run.rng.uniform(2.0f, 3.8f);
    e.phase_blink_t = run.rng.uniform(2.2f, 3.6f);
    e.ai_target_x = e.pos.x;
    e.ai_rethink_t = run.rng.uniform(0.15f, 0.55f);
    e.throw_t = run.rng.uniform(2.0f, 6.0f);
    if (ev.type == EnemyType::Warlord) e.armor = 0.22f;
    if (ev.type == EnemyType::Juggernaut) e.armor = 0.55f;
    if ((run.theme.stage_twist == 2 || run.theme.stage_twist == 9) && ev.type != EnemyType::Barrel &&
        ev.type != EnemyType::Boss) {
        e.armor = std::max(e.armor, 0.16f);
    }
    if (ev.type == EnemyType::Boss) {
        e.pos.y = SPAWN_Y - 52.0f;
        e.entering = true;
        // Scale boss HP against BOTH the stage curve AND real player firepower (squad + turrets) so
        // bosses are ALWAYS a thrilling multi-phase clash rather than evaporating in 1 second!
        float dps = effective_total_dps(run);
        bool capstone = !ev.mini_boss && (run.stage == 10 || run.stage == 15 || run.stage == 20);
        float target_sec = (ev.mini_boss ? 15.0f : (capstone ? 31.0f : 25.0f)) * ds.boss_hp_mult;
        float adaptive_hp = dps * target_sec;
        e.hp = e.max_hp = std::max(curve_hp, adaptive_hp);
        if (ev.mini_boss) {
            e.radius = 66.0f;
            e.wall_dps *= 0.55f;
            e.xp = 30;
            e.coins = 36;
        } else if (capstone) {
            e.radius = run.stage == 20 ? 98.0f : 94.0f;
            e.hp = e.max_hp = e.max_hp * (run.stage == 20 ? 1.25f : 1.15f);
        }
        const BossGenome& g = ev.mini_boss ? run.mini_boss : run.boss;
        if (g.has(BossPower::Shielded)) {
            e.shield_hp = e.shield_max = e.max_hp * (ev.mini_boss ? 0.22f : 0.26f);
        }
        if (g.has(BossPower::ArmorPlating)) {
            e.armor = std::max(e.armor, 0.22f);
        }
        e.action_timer = 5.0f;
        e.power_timer = 1.6f;
    }
    if (has_oath(run.oaths, Oath::Swift)) e.speed *= 1.2f;
    if (has_oath(run.oaths, Oath::Iron) && ev.type != EnemyType::Barrel) e.armor = std::min(0.65f, e.armor + 0.2f);
    switch (run.mod) {
    case WaveMod::Fast:
        e.speed *= 1.35f;
        break;
    case WaveMod::Armored:
        e.armor = std::max(e.armor, 0.35f);
        break;
    case WaveMod::Swarm:
        e.hp = e.max_hp = e.hp * 0.5f;
        break;
    case WaveMod::Giants:
        if (ev.type != EnemyType::Boss) {
            e.radius *= 1.3f;
            e.hp = e.max_hp = e.hp * 2.0f;
            e.wall_dps *= 1.5f;
            e.xp *= 2;
            e.coins *= 2;
        }
        break;
    case WaveMod::Siege:
        if (ev.type != EnemyType::Boss && ev.type != EnemyType::Barrel) {
            e.armor = std::max(e.armor, 0.22f);
            e.hp = e.max_hp = e.hp * 1.2f;
        }
        break;
    case WaveMod::Ambush:
        if (ev.type != EnemyType::Boss && ev.type != EnemyType::Barrel) {
            e.speed *= 1.22f;
        }
        break;
    default:
        break;
    }
    if (ev.type == EnemyType::Shielder) e.shield_hp = e.shield_max = e.max_hp * 3.0f;
    if (ev.type == EnemyType::Barrel) {
        e.hp = e.max_hp = std::max(10.0f, squad_power(run) * 0.5f);
        e.radius = base_stats(EnemyType::Barrel).radius;
        e.speed = base_stats(EnemyType::Barrel).speed;
        run.new_enemies.push_back(e);
        return run.new_enemies.back();
    }
    float elite_chance =
        ev.type == EnemyType::Boss ? 0.0f : std::min(0.08f, 0.0045f * static_cast<float>(d.wave + 2 * (d.stage - 1)));
    elite_chance *= ds.elite_mult;
    if (run.has_relic(RelicId::BountyBoard)) elite_chance *= 2.0f;
    if (has_oath(run.oaths, Oath::EliteBlood)) elite_chance *= 2.5f;
    if (run.mod == WaveMod::Elite) elite_chance = std::max(0.14f, elite_chance * 4.5f);
    if (ev.type != EnemyType::Walker && ev.type != EnemyType::Runner) elite_chance *= 2.8f;
    if (run.rng.chance(std::min(0.45f, elite_chance))) {
        e.elite = true;
        e.hp = e.max_hp = e.hp * 3.6f;
        e.radius *= 1.26f;
        e.coins *= 5;
        e.xp *= 4;
        e.knock_resist = std::min(1.0f, e.knock_resist + 0.4f);
        e.shield_hp *= 1.8f;
        e.shield_max = e.shield_hp;
    }
    run.new_enemies.push_back(e);
    return run.new_enemies.back();
}

int unit_soldiers(const Run& run, size_t slot) {
    int visible = visible_soldiers(run.soldiers);
    int n = static_cast<int>(run.squad.size());
    int s = static_cast<int>(slot);
    return visible / n + (s < visible % n ? 1 : 0);
}

float unit_shot_rate(const Run& run, UnitType u) {
    return run.stats.fire_rate * unit_def(u).rate_mult * unit_rate_mult(run.unit_levels[static_cast<size_t>(u)]) *
           formation_rate_mult(run.formation) * run.synergies.rate_mult();
}

float squad_power(const Run& run) {
    float total = 0.0f;
    float over = overflow_mult(run.soldiers);
    float dmg_bonus = formation_damage_mult(run.formation) * run.synergies.damage_mult();
    float crit_c = std::min(0.95f, run.stats.crit_chance + formation_crit_bonus(run.formation));
    for (size_t i = 0; i < run.squad.size(); ++i) {
        UnitType u = run.squad[i];
        const auto& def = unit_def(u);
        float per_shot = run.stats.damage * def.damage_mult * dmg_bonus *
                         unit_damage_mult(run.unit_levels[static_cast<size_t>(u)]) *
                         static_cast<float>(def.pellets + run.stats.multishot - 1);
        total += static_cast<float>(unit_soldiers(run, i)) * unit_shot_rate(run, u) * per_shot;
    }
    return total * over * (1.0f + crit_c * (run.stats.crit_mult - 1.0f));
}

// Measures real sustained single-target DPS (squad + built turrets + boss-slaying cards) for adaptive boss HP!
float effective_total_dps(const Run& run) {
    float dps = squad_power(run);
    if (run.stats.boss_bonus > 0.0f) dps *= 1.0f + run.stats.boss_bonus * 0.90f;
    if (run.stats.execute_bonus > 0.0f) dps *= 1.0f + run.stats.execute_bonus * 0.35f;
    if (run.stats.phantom_barrage) dps *= 1.45f;
    if (run.stats.explosive_radius > 0.0f) dps *= 1.22f;
    if (run.stats.inferno) dps *= 1.20f;
    if (run.stats.shatter) dps *= 1.15f;
    if (run.stats.chain_level > 0) dps *= 1.0f + 0.08f * static_cast<float>(run.stats.chain_level);
    auto d = difficulty_for(run);
    for (const auto& t : run.turrets) {
        if (t.type == TurretType::None || t.level <= 0) continue;
        float td = turret_damage(t.type, t.level, d.stage) * run.stats.turret_damage_mult;
        float iv = std::max(0.05f, turret_interval(t.type, t.level) / run.stats.turret_rate_mult);
        float mult = 1.0f;
        if (t.spec > 0) {
            const auto& sp = turret_spec(t.type, t.spec);
            mult = sp.damage_mult / sp.interval_mult;
        }
        if (t.type == TurretType::Cannon && t.level >= 5) mult *= 1.8f;
        if (t.type == TurretType::Missile)
            mult *= t.spec == 2 ? 0.8f : t.spec == 1 ? 4.4f : t.level >= 5 ? 3.5f : t.level >= 3 ? 2.6f : 1.5f;
        if (t.type == TurretType::Laser && t.level >= 5) mult *= 1.7f;
        if (t.type == TurretType::Frost && t.level >= 5) mult *= 1.8f;
        if (t.type == TurretType::Tesla && t.level >= 5) mult *= 1.8f;
        dps += (td / iv) * mult;
    }
    int ability_levels = 0;
    for (const auto& d : CARD_DEFS) {
        if (d.id >= CardId::Skyfall)
            ability_levels += run.stats.level_of(d.id) * (d.rarity == Rarity::Evolution ? 4 : 1);
    }
    dps *= 1.0f + 0.025f * static_cast<float>(ability_levels);
    return std::max(40.0f, dps);
}

float shots_per_second(const Run& run) {
    float total = 0.0f;
    for (size_t i = 0; i < run.squad.size(); ++i) {
        total += static_cast<float>(unit_soldiers(run, i)) * unit_shot_rate(run, run.squad[i]);
    }
    return total;
}

void init_stage_zones(Run& run) {
    run.zones.clear();
    run.boss_waves.clear();
    run.boss_beams.clear();
    run.boss_meteors.clear();
    run.emp_bolts.clear();
    run.boss_casting.clear();
    run.boss_casting_t = 0.0f;
    run.wind_force = 0.0f;
    run.wind_timer = 0.0f;
    run.hazard_timer = 7.0f;
    Rng zrng{static_cast<uint64_t>(run.theme.key) * 6151ull + 31337ull};
    switch (run.theme.hazard) {
    case StageHazard::Permafrost: {
        int cnt = run.theme.stage_twist == 5 ? 4 : 3;
        for (int i = 0; i < cnt; ++i) {
            float x = 120.0f + static_cast<float>(i) * (480.0f / static_cast<float>(std::max(1, cnt - 1))) +
                      zrng.uniform(-30, 30);
            float y = 330.0f + static_cast<float>(i % 2) * 235.0f + zrng.uniform(-45, 45);
            run.zones.push_back(
                {ZoneKind::IceSlick, {x, y}, zrng.uniform(76, 98), 0.0f, -1.0f, 0.0f, zrng.uniform(0, 100), true});
        }
        break;
    }
    case StageHazard::Magma: {
        int cnt = run.theme.stage_twist == 3 ? 4 : 3;
        for (int i = 0; i < cnt; ++i) {
            float x = 110.0f + static_cast<float>(i) * (500.0f / static_cast<float>(std::max(1, cnt - 1))) +
                      zrng.uniform(-35, 35);
            float y = 330.0f + static_cast<float>((i + 1) % 2) * 240.0f + zrng.uniform(-40, 40);
            run.zones.push_back({ZoneKind::LavaFissure,
                                 {x, y},
                                 zrng.uniform(62, 78),
                                 zrng.uniform(1.8f, 5.0f),
                                 -1.0f,
                                 0.0f,
                                 zrng.uniform(0, 100),
                                 true});
        }
        break;
    }
    case StageHazard::ToxicMire: {
        int cnt = run.theme.stage_twist == 8 ? 3 : 2;
        for (int i = 0; i < cnt; ++i) {
            float x = 140.0f + static_cast<float>(i) * (440.0f / static_cast<float>(std::max(1, cnt - 1))) +
                      zrng.uniform(-35, 35);
            float y = 390.0f + static_cast<float>(i % 2) * 210.0f + zrng.uniform(-40, 40);
            run.zones.push_back({ZoneKind::SporeCloud, {x, y}, 86.0f, 0.0f, -1.0f, 0.0f, zrng.uniform(0, 100), true});
        }
        break;
    }
    case StageHazard::Leylines: {
        int cnt = run.theme.stage_twist == 4 ? 4 : 3;
        for (int i = 0; i < cnt; ++i) {
            float x = 115.0f + static_cast<float>(i) * (490.0f / static_cast<float>(std::max(1, cnt - 1))) +
                      zrng.uniform(-25, 25);
            float y = 605.0f + static_cast<float>(i % 2) * 145.0f + zrng.uniform(-30, 30);
            run.zones.push_back({ZoneKind::Leyline, {x, y}, 74.0f, 0.0f, -1.0f, 0.0f, zrng.uniform(0, 100), true});
        }
        break;
    }
    case StageHazard::TidalSurge: {
        // Electric coral tide-pools + periodic riptide currents!
        int cnt = run.theme.stage_twist == 7 ? 3 : 2;
        for (int i = 0; i < cnt; ++i) {
            float x = 145.0f + static_cast<float>(i) * (430.0f / static_cast<float>(std::max(1, cnt - 1))) +
                      zrng.uniform(-30, 30);
            float y = 360.0f + static_cast<float>(i % 2) * 230.0f + zrng.uniform(-35, 35);
            run.zones.push_back(
                {ZoneKind::TidePool, {x, y}, 82.0f, zrng.uniform(1.5f, 3.5f), -1.0f, 0.0f, zrng.uniform(0, 100), true});
        }
        break;
    }
    case StageHazard::ConveyorGrid: {
        // High-speed iron conveyor lanes that rush enemies downward + glowing smelter pads that ignite shots!
        int belts = run.theme.stage_twist == 6 ? 3 : 2;
        for (int i = 0; i < belts; ++i) {
            float x = belts == 2 ? (i == 0 ? 185.0f : 535.0f) : (140.0f + static_cast<float>(i) * 220.0f);
            run.zones.push_back(
                {ZoneKind::ConveyorLane, {x, 470.0f}, 62.0f, 0.0f, -1.0f, 0.0f, zrng.uniform(0, 100), true});
        }
        for (int i = 0; i < 2; ++i) {
            float x = 230.0f + static_cast<float>(i) * 260.0f;
            run.zones.push_back(
                {ZoneKind::ForgePad, {x, 700.0f}, 68.0f, 0.0f, -1.0f, 0.0f, zrng.uniform(0, 100), true});
        }
        break;
    }
    case StageHazard::CursedGround: {
        // Shootable Soul Altars that shield nearby undead until shattered in a soul-fire burst!
        int cnt = run.theme.stage_twist == 9 ? 3 : 2;
        float altar_hp = std::max(120.0f, squad_power(run) * 2.4f);
        for (int i = 0; i < cnt; ++i) {
            float x = cnt == 2 ? (i == 0 ? 195.0f : 525.0f) : (140.0f + static_cast<float>(i) * 220.0f);
            float y = 370.0f + static_cast<float>(i % 2) * 165.0f;
            StageZone sz;
            sz.kind = ZoneKind::SoulAltar;
            sz.pos = {x, y};
            sz.radius = 128.0f;
            sz.max_life = -1.0f;
            sz.seed = zrng.uniform(0, 100);
            sz.hp = sz.max_hp = altar_hp;
            run.zones.push_back(sz);
        }
        break;
    }
    case StageHazard::GravityRift: {
        // Chrono-Wells slow foes & supercharge shots; paired Rift Portals warp enemies across lanes!
        run.zones.push_back({ZoneKind::ChronoWell, {205.0f, 650.0f}, 82.0f, 0.0f, -1.0f, 0.0f, 1.0f, true});
        run.zones.push_back({ZoneKind::ChronoWell, {515.0f, 650.0f}, 82.0f, 0.0f, -1.0f, 0.0f, 2.0f, true});
        run.zones.push_back({ZoneKind::RiftPortal, {150.0f, 360.0f}, 56.0f, 0.0f, -1.0f, 0.0f, 10.0f, true});
        run.zones.push_back({ZoneKind::RiftPortal, {570.0f, 430.0f}, 56.0f, 0.0f, -1.0f, 0.0f, 20.0f, true});
        break;
    }
    case StageHazard::Bountiful:
    case StageHazard::Sandstorm:
        break;
    }
}

void update_stage_hazards(Ctx& c, float dt) {
    auto& run = c.run;
    // Periodic lateral gusts/riptides in Desert (Sandstorm), Sunken Abyss (TidalSurge), & Shattered Glacier (Blizzard)!
    bool has_gust = (run.theme.hazard == StageHazard::Sandstorm || run.theme.hazard == StageHazard::TidalSurge ||
                     run.theme.stage_twist == 5);
    if (has_gust && run.phase == WavePhase::Fighting) {
        if (run.wind_timer > 0.0f) {
            run.wind_timer -= dt;
            if (run.wind_timer <= 0.0f) run.wind_force = 0.0f;
        } else {
            run.hazard_timer -= dt;
            if (run.hazard_timer <= 0.0f) {
                bool tidal = run.theme.hazard == StageHazard::TidalSurge;
                bool blizzard = run.theme.stage_twist == 5;
                run.hazard_timer = run.rng.uniform(tidal ? 9.5f : 11.0f, tidal ? 14.0f : 16.0f);
                run.wind_timer = tidal ? 4.8f : 4.5f;
                float strength = tidal ? (run.theme.stage_twist == 7 ? 135.0f : 105.0f) : (blizzard ? 95.0f : 85.0f);
                run.wind_force = run.rng.chance(0.5f) ? strength : -strength;
                if (tidal) {
                    float_text(run, "TIDAL RIPTIDE!", {VIRTUAL_W * 0.5f, 240}, Color{75, 235, 230, 255}, 30.0f, 1.4f);
                } else if (blizzard) {
                    float_text(run, "BLIZZARD SQUALL!", {VIRTUAL_W * 0.5f, 240}, Color{140, 235, 255, 255}, 30.0f,
                               1.4f);
                } else {
                    float_text(run, "SANDSTORM GUST!", {VIRTUAL_W * 0.5f, 240}, Color{245, 200, 115, 255}, 30.0f, 1.4f);
                }
            }
        }
    }

    // Collect active Rift Portals for cross-lane teleporting.
    Vec2 portals[4];
    int portal_n = 0;
    for (const auto& z : run.zones) {
        if (z.active && z.kind == ZoneKind::RiftPortal && portal_n < 4) portals[portal_n++] = z.pos;
    }

    for (auto& z : run.zones) {
        if (!z.active) continue;
        z.hit_flash = std::max(0.0f, z.hit_flash - dt);
        if (z.max_life > 0.0f) {
            z.timer -= dt;
            if (z.timer <= 0.0f) {
                z.active = false;
                continue;
            }
        }
        switch (z.kind) {
        case ZoneKind::IceSlick:
            g_grid.query(z.pos, z.radius, [&](int i) {
                auto& e = run.enemies[static_cast<size_t>(i)];
                if (e.dead || e.type == EnemyType::Flyer || e.type == EnemyType::Barrel) return;
                if (e.pos.distance_to(z.pos) < z.radius + e.radius * 0.5f) {
                    e.slow_timer = std::max(e.slow_timer, 0.45f);
                    e.slow_factor = std::min(e.slow_factor, 0.65f);
                }
            });
            break;
        case ZoneKind::LavaFissure:
            z.timer -= dt * (run.theme.stage_twist == 3 ? 1.35f : 1.0f);
            if (z.timer <= 1.8f && z.timer > 0.0f) {
                z.charge = 1.0f - z.timer / 1.8f;
            } else if (z.timer <= 0.0f) {
                z.timer = run.rng.uniform(7.5f, 11.0f);
                z.charge = 0.0f;
                float dmg = std::max(30.0f, run.stats.damage * 5.0f);
                explode(c, z.pos, z.radius * 1.45f, dmg, false, Color{255, 110, 35, 255}, false, false, false);
                g_grid.query(z.pos, z.radius * 1.45f, [&](int i) {
                    auto& e = run.enemies[static_cast<size_t>(i)];
                    if (!e.dead && e.pos.distance_to(z.pos) < z.radius * 1.45f + e.radius) {
                        e.burn_timer = std::max(e.burn_timer, 3.0f);
                        e.burn_dps = std::max(e.burn_dps, dmg * 0.35f);
                    }
                });
            }
            break;
        case ZoneKind::SporeCloud:
            g_grid.query(z.pos, z.radius, [&](int i) {
                auto& e = run.enemies[static_cast<size_t>(i)];
                if (e.dead || e.type == EnemyType::Barrel || e.entering || e.phase_invuln > 0.0f) return;
                if (e.pos.distance_to(z.pos) < z.radius + e.radius * 0.5f) {
                    e.corrode_timer = std::max(e.corrode_timer, 1.5f);
                    float dot = std::max(4.0f, run.stats.damage * 0.35f) * dt;
                    if (e.type == EnemyType::Boss) dot = std::min(dot, e.max_hp * 0.008f * dt);
                    e.hp -= dot;
                    run.tally.damage_dealt += dot;
                    if (e.hp <= 0.0f) kill_enemy(c, i);
                }
            });
            break;
        case ZoneKind::NapalmPool:
            g_grid.query(z.pos, z.radius, [&](int i) {
                auto& e = run.enemies[static_cast<size_t>(i)];
                if (e.dead || e.type == EnemyType::Barrel) return;
                if (e.pos.distance_to(z.pos) < z.radius + e.radius * 0.6f) {
                    e.burn_timer = std::max(e.burn_timer, 2.0f);
                    e.burn_dps = std::max(e.burn_dps, run.stats.damage * 2.2f);
                }
            });
            if (run.rng.chance(dt * 12.0f)) {
                float a = run.rng.uniform(0, 2 * PI);
                float r = run.rng.uniform(0, z.radius * 0.7f);
                additive_particle(run, z.pos + Vec2{std::cos(a) * r, std::sin(a) * r}, {0, -50}, 0.45f, 12.0f, 3.0f,
                                  Color{255, 130, 40, 220}, PFire, 1.5f);
            }
            break;
        case ZoneKind::TidePool:
            // Electrified coral tide-pool: pulses cyan chain-lightning through enemies stepping inside!
            z.timer -= dt;
            if (z.timer <= 0.0f) {
                z.timer = 2.6f;
                int first = nearest_enemy(run, z.pos, z.radius * 1.15f, -1);
                if (first >= 0) {
                    float zdmg = std::max(24.0f, run.stats.damage * 2.8f);
                    chain_lightning(c, first, 4, zdmg, z.pos, Color{85, 240, 235, 255}, false);
                    shockwave(run, z.pos, 16.0f, z.radius * 1.1f, 0.3f, Color{85, 240, 235, 190});
                    c.game.sound.play(Sfx::Zap, 0.35f, 1.3f);
                }
            }
            break;
        case ZoneKind::ConveyorLane:
            // Vertical steel conveyor belt speeds advancing ground enemies down that lane!
            for (auto& e : run.enemies) {
                if (e.dead || e.at_wall || e.type == EnemyType::Flyer || e.type == EnemyType::Boss ||
                    e.type == EnemyType::Barrel || e.freeze_timer > 0.0f) {
                    continue;
                }
                float half_h = std::min(155.0f, z.radius * 2.4f);
                if (std::abs(e.pos.x - z.pos.x) < z.radius && std::abs(e.pos.y - z.pos.y) < half_h) {
                    float boost = run.theme.stage_twist == 6 ? 56.0f : 42.0f;
                    e.pos.y += boost * dt;
                }
            }
            break;
        case ZoneKind::SoulAltar:
            // Active Soul Altar shields nearby undead until destroyed; respawns after 16s!
            if (z.respawn_t > 0.0f) {
                z.respawn_t -= dt;
                if (z.respawn_t <= 0.0f) {
                    z.hp = z.max_hp = std::max(120.0f, squad_power(run) * 2.4f);
                    shockwave(run, z.pos, 14.0f, 95.0f, 0.4f, Color{125, 250, 200, 190});
                }
            } else {
                g_grid.query(z.pos, z.radius, [&](int i) {
                    auto& e = run.enemies[static_cast<size_t>(i)];
                    if (e.dead || e.type == EnemyType::Barrel || e.type == EnemyType::Boss) return;
                    if (e.pos.distance_to(z.pos) < z.radius) {
                        e.soul_shield_t = 0.35f;
                    }
                });
            }
            break;
        case ZoneKind::ChronoWell:
            // Cosmic Chrono-Well slows non-boss enemies inside by 55%!
            g_grid.query(z.pos, z.radius, [&](int i) {
                auto& e = run.enemies[static_cast<size_t>(i)];
                if (e.dead || e.type == EnemyType::Barrel) return;
                if (e.pos.distance_to(z.pos) < z.radius + e.radius * 0.4f) {
                    e.slow_timer = std::max(e.slow_timer, 0.5f);
                    e.slow_factor = std::min(e.slow_factor, e.type == EnemyType::Boss ? 0.78f : 0.48f);
                }
            });
            break;
        case ZoneKind::RiftPortal:
            // Warps enemies stepping into a Rift Portal to the sister portal across the battlefield!
            if (portal_n >= 2) {
                Vec2 dest = (portals[0].distance_to(z.pos) < 5.0f) ? portals[1] : portals[0];
                g_grid.query(z.pos, z.radius * 0.72f, [&](int i) {
                    auto& e = run.enemies[static_cast<size_t>(i)];
                    if (e.dead || e.type == EnemyType::Boss || e.type == EnemyType::Barrel || e.rift_cd > 0.0f) return;
                    if (e.pos.distance_to(z.pos) < z.radius * 0.65f) {
                        e.rift_cd = 4.5f;
                        burst(run, e.pos, 6, Color{230, 120, 255, 255}, 150.0f, 4.0f, PStar, 0.35f);
                        e.pos = dest + Vec2{run.rng.uniform(-22, 22), run.rng.uniform(12, 32)};
                        burst(run, e.pos, 6, Color{230, 120, 255, 255}, 150.0f, 4.0f, PStar, 0.35f);
                    }
                });
            }
            break;
        case ZoneKind::Leyline:
        case ZoneKind::ForgePad:
        case ZoneKind::Vortex:
            break;
        }
    }
    std::erase_if(run.zones, [](const StageZone& z) { return !z.active; });
}

void fire_squad(Ctx& c, float dt) {
    auto& run = c.run;
    int visible = visible_soldiers(run.soldiers);
    if (visible <= 0 || run.squad.empty()) return;
    float over = overflow_mult(run.soldiers);
    float aim_cone = formation_aim_cone_deg(run.formation) * DEG;
    float dmg_mult = formation_damage_mult(run.formation) * run.synergies.damage_mult() * relic_damage_mult(run);
    float crit_chance = std::min(0.95f, run.stats.crit_chance + formation_crit_bonus(run.formation) +
                                            (run.frenzy_t > 0.0f ? 0.20f : 0.0f));

    thread_local std::vector<int> front;
    front.clear();
    for (int i = 0; i < static_cast<int>(run.enemies.size()); ++i) {
        const auto& e = run.enemies[static_cast<size_t>(i)];
        if (!e.dead && !e.burrowed && !e.entering && e.phase_ghost_t <= 0.0f && e.pos.y > HUD_TOP &&
            e.pos.y < WALL_TOP + 10.0f) {
            front.push_back(i);
        }
    }
    size_t keep = std::min<size_t>(front.size(), 80);
    std::partial_sort(front.begin(), front.begin() + static_cast<long>(keep), front.end(), [&](int a, int b) {
        return run.enemies[static_cast<size_t>(a)].pos.y > run.enemies[static_cast<size_t>(b)].pos.y;
    });
    front.resize(keep);

    auto aim_for = [&](Vec2 origin, float max_range, bool elite_hunt) -> std::pair<float, int> {
        int best_idx = -1;
        float best_ang = -PI / 2;
        float best_score = -1e9f;
        for (int idx : front) {
            const auto& e = run.enemies[static_cast<size_t>(idx)];
            Vec2 d = e.pos - origin;
            if (d.y >= -1.0f || d.length() > max_range) continue;
            float off = std::atan2(d.x, -d.y);
            if (std::abs(off) > aim_cone) continue;
            if (!elite_hunt) return {-PI / 2 + off, idx};
            float prio = e.pos.y;
            if (e.type == EnemyType::Boss && !e.is_clone) prio += 900.0f;
            if (e.elite) prio += 600.0f;
            if (e.type == EnemyType::Healer || e.type == EnemyType::Warlord || e.type == EnemyType::Spitter ||
                e.type == EnemyType::Disruptor || e.type == EnemyType::Necromancer) {
                prio += 520.0f;
            }
            if (e.type == EnemyType::Juggernaut) prio += 360.0f;
            if (prio > best_score) {
                best_score = prio;
                best_idx = idx;
                best_ang = -PI / 2 + off;
            }
        }
        return {best_ang, best_idx};
    };

    int n = static_cast<int>(run.squad.size());
    bool played = false;
    for (size_t slot = 0; slot < run.squad.size(); ++slot) {
        UnitType u = run.squad[slot];
        const auto& def = unit_def(u);
        int count = unit_soldiers(run, slot);
        if (count <= 0) continue;
        auto& accum = run.fire_accum_by_unit[static_cast<size_t>(u)];
        float tempo = (run.frenzy_t > 0.0f ? 2.0f : 1.0f) *
                      (has_skill(run.skills, Skill::Onslaught) && run.combo >= 100 ? 1.3f : 1.0f);
        accum += static_cast<float>(count) * unit_shot_rate(run, u) * dt * tempo;
        float level_dmg = unit_damage_mult(run.unit_levels[static_cast<size_t>(u)]);
        while (accum >= 1.0f) {
            accum -= 1.0f;
            int k = run.fire_cursor_by_unit[static_cast<size_t>(u)]++ % count;
            int shot_num = ++run.unit_shot_counter[static_cast<size_t>(u)];
            run.volley_counter++;
            int si = static_cast<int>(slot) + k * n;
            if (si >= visible) si = static_cast<int>(slot);
            Vec2 off_cur = run.soldier_off_cur[static_cast<size_t>(si)];
            Vec2 origin = Vec2{run.squad_x, SQUAD_Y} + off_cur + muzzle_offset(static_cast<int>(u));
            run.soldier_recoil[static_cast<size_t>(si)] = 1.0f;
            float base_dmg =
                run.stats.damage * def.damage_mult * level_dmg * over * dmg_mult * (run.frenzy_t > 0.0f ? 1.30f : 1.0f);
            if (def.shot == Shot::Flame || def.shot == Shot::Cryo || def.shot == Shot::Volt) {
                base_dmg *= run.synergies.elemental_mult();
            }

            // Pulse Rounds (ShockwaveRounds card): every 20th shot blasts a kinetic shockwave!
            if (run.stats.shockwave_level > 0 && run.volley_counter % 20 == 0) {
                Vec2 pulse_at{run.squad_x, WALL_TOP - 30.0f};
                float rad = 125.0f + 25.0f * static_cast<float>(run.stats.shockwave_level);
                shockwave(run, pulse_at, 20.0f, rad, 0.35f, Color{130, 225, 255, 200});
                float pdmg = run.stats.damage * (1.2f + 0.55f * static_cast<float>(run.stats.shockwave_level)) * over;
                g_grid.query(pulse_at, rad, [&](int idx) {
                    auto& e = run.enemies[static_cast<size_t>(idx)];
                    if (!e.dead && !e.burrowed && e.pos.distance_to(pulse_at) < rad + e.radius) {
                        damage_enemy(c, idx, pdmg, false, false, 65.0f, false);
                    }
                });
            }

            if (def.shot == Shot::Grenade) {
                auto [ang, target] = aim_for(origin, 900.0f, false);
                Vec2 to = target >= 0 ? run.enemies[static_cast<size_t>(target)].pos
                                      : origin + Vec2{std::cos(ang), std::sin(ang)} * 520.0f;
                to += Vec2{run.rng.uniform(-def.spread_deg, def.spread_deg) * 3.0f, run.rng.uniform(-20, 20)};
                bool crit = run.rng.chance(crit_chance);
                float dmg = base_dmg * (crit ? run.stats.crit_mult : 1.0f);
                float flight = std::clamp(origin.distance_to(to) / 900.0f, 0.35f, 0.9f);
                Shell sh{origin,
                         to,
                         0.0f,
                         flight,
                         dmg * static_cast<float>(run.stats.multishot),
                         def.splash + run.stats.explosive_radius,
                         false,
                         true,
                         false,
                         false};
                for (auto& g : run.gates) {
                    if (g.alive && std::abs(g.x - origin.x) < g.w * 0.5f) {
                        charge_gate(
                            c, g,
                            run.stats.gate_growth * static_cast<float>(run.stats.multishot) /
                                shots_per_level(shots_per_second(run) * static_cast<float>(run.stats.multishot)));
                    }
                }
                run.shells.push_back(sh);
                continue;
            }

            int pellets = def.pellets + run.stats.multishot - 1;
            float fan = (def.pellets > 1 ? def.spread_deg : 6.0f) * DEG;
            size_t cap = c.game.touch_ui ? 700u : BULLET_SOFT_CAP;
            float budget = run.bullets.size() > cap ? 0.25f : 1.0f;
            int spawned = std::max(1, static_cast<int>(std::round(static_cast<float>(pellets) * budget)));
            float dmg_scale = static_cast<float>(pellets) / static_cast<float>(spawned);
            float speed_bonus = run.wind_timer > 0.0f ? 1.18f : 1.0f;
            float range = def.speed * speed_bonus * def.life;
            float base_ang = aim_for(origin, range, u == UnitType::Sniper).first;
            bool rifle_ap = (u == UnitType::Rifleman && shot_num % 5 == 0);
            float u_crit = crit_chance + (u == UnitType::Sniper ? 0.25f : 0.0f);
            for (int p = 0; p < spawned; ++p) {
                float t = spawned > 1 ? static_cast<float>(p) / static_cast<float>(spawned - 1) - 0.5f : 0.0f;
                float ang = base_ang + t * fan * static_cast<float>(std::min(spawned, 5)) / 2.0f +
                            run.rng.uniform(-def.spread_deg, def.spread_deg) * DEG * (def.pellets > 1 ? 0.5f : 1.0f);
                Bullet b;
                b.pos = b.prev = origin;
                b.vel = {std::cos(ang) * def.speed * speed_bonus, std::sin(ang) * def.speed * speed_bonus};
                b.damage = base_dmg * dmg_scale * (rifle_ap ? 1.25f : 1.0f);
                b.crit = run.rng.chance(std::min(0.98f, u_crit));
                if (b.crit) b.damage *= run.stats.crit_mult;
                b.pierce = run.stats.pierce + def.bonus_pierce + (rifle_ap ? 1 : 0);
                b.ricochet = def.shot == Shot::Flame ? 0 : run.stats.ricochet;
                b.life = def.life * (run.wind_timer > 0.0f ? 1.15f : 1.0f);
                b.splash = def.shot == Shot::Flame ? 0.0f : def.splash + run.stats.explosive_radius;
                b.knock = def.knock;
                b.unit = u;
                b.flame = def.shot == Shot::Flame;
                b.cryo = def.shot == Shot::Cryo;
                b.volt = def.shot == Shot::Volt;
                b.armor_pierce = rifle_ap || u == UnitType::Sniper;
                b.radius = b.flame ? 16.0f : (u == UnitType::Sniper || b.cryo || b.volt) ? 6.5f : BULLET_RADIUS;
                run.bullets.push_back(b);
            }
            if (def.shot != Shot::Flame && k % 2 == 0) {
                Color mcol = b_muzzle_color(u);
                float msize = u == UnitType::Shotgunner ? 22.0f : u == UnitType::Sniper ? 18.0f : 13.0f;
                additive_particle(run, origin + Vec2{0, -4}, {0, -35}, 0.07f, msize, 4.0f, mcol, PGlow, 0.0f);
                // Crisp directional muzzle sparks + subtle gunsmoke for punchy weapon feel!
                if (u == UnitType::Shotgunner || u == UnitType::Sniper || run.rng.chance(0.45f)) {
                    float sa = base_ang + run.rng.uniform(-0.35f, 0.35f);
                    float ss = run.rng.uniform(220.0f, 390.0f);
                    spark_streak(run, origin + Vec2{0, -4}, {std::cos(sa) * ss, std::sin(sa) * ss}, 0.11f, 2.4f, mcol,
                                 5.0f);
                }
                if ((u == UnitType::Shotgunner || u == UnitType::Sniper) && run.rng.chance(0.55f)) {
                    particle(run, origin + Vec2{0, -6}, {run.rng.uniform(-25, 25), -55.0f}, 0.28f, 5.0f, 15.0f,
                             Color{215, 215, 220, 95}, PSmoke, 2.5f);
                }
                // Brass shell casing ejection for bullet weapons.
                if (def.shot == Shot::Bullet && run.rng.chance(0.45f)) {
                    gib(run, origin + Vec2{6, 8}, Color{235, 195, 75, 255}, 2.2f, 95.0f, 150.0f, 0.55f);
                }
            }
            if (!played && run.shot_sound_cd <= 0.0f) {
                played = true;
                bool heavy = u == UnitType::Sniper || u == UnitType::Shotgunner;
                Sfx sfx = def.shot == Shot::Flame  ? Sfx::Flame
                          : def.shot == Shot::Volt ? Sfx::Zap
                          : def.shot == Shot::Cryo ? Sfx::IceHit
                          : heavy                  ? Sfx::ShotHeavy
                                                   : Sfx::Shot;
                c.game.sound.play(sfx, heavy ? 0.35f : 0.18f, run.rng.uniform(0.9f, 1.15f));
                run.shot_sound_cd = heavy ? 0.09f : 0.055f;
            }
        }
    }
}

Color b_muzzle_color(UnitType u) {
    switch (u) {
    case UnitType::Cryo:
        return {150, 235, 255, 255};
    case UnitType::Volt:
        return {195, 145, 255, 255};
    case UnitType::Sniper:
        return {255, 250, 205, 255};
    default:
        return {255, 225, 140, 255};
    }
}

int nearest_enemy(const Run& run, Vec2 p, float max_dist, int exclude) {
    int best = -1;
    float bd = max_dist * max_dist;
    g_grid.query(p, max_dist, [&](int i) {
        if (i == exclude) return;
        const auto& e = run.enemies[static_cast<size_t>(i)];
        if (e.dead || e.burrowed) return;
        float d = (e.pos - p).length_sq();
        if (d < bd) {
            bd = d;
            best = i;
        }
    });
    return best;
}

void open_cards(Ctx& c);

void break_loot(Ctx& c, Loot& f) {
    auto& run = c.run;
    if (!f.alive) return;
    f.alive = false;
    Color debris = lock_color(f.lock);
    bool glassy = f.lock == LockKind::Ice || f.lock == LockKind::Crystal;
    if (glassy) {
        c.game.sound.play(Sfx::IceBreak, 0.9f, f.lock == LockKind::Crystal ? 0.8f : 1.0f);
    } else {
        c.game.sound.play(Sfx::Explosion, 0.6f, f.lock == LockKind::Cage ? 1.5f : 1.2f);
        c.game.sound.play(Sfx::GateGood, 0.6f, 1.2f);
    }
    additive_particle(run, f.pos, {}, 0.18f, LOOT_SIZE * 0.6f, LOOT_SIZE * 1.8f, brighten(debris, 0.6f), PGlow, 0.0f);
    shockwave(run, f.pos, LOOT_SIZE * 0.4f, LOOT_SIZE * 2.2f, 0.35f, with_alpha(brighten(debris, 0.4f), 0.8f));
    for (int i = 0; i < 18; ++i) {
        gib(run, f.pos + Vec2{run.rng.uniform(-30, 30), run.rng.uniform(-30, 30)},
            i % 3 ? debris : brighten(debris, 0.35f), run.rng.uniform(3.0f, 7.0f), 260.0f, 260.0f, 0.9f);
    }
    add_shake(run, 6.0f);
    float_text(run, loot_label(f), f.pos + Vec2{0, -20}, Color{170, 235, 255, 255}, 38.0f, 1.5f);
    switch (f.kind) {
    case LootKind::Soldiers: {
        if (std::ranges::find(run.squad, f.unit) == run.squad.end()) {
            run.squad.push_back(f.unit);
            run.synergies = compute_synergies(run.squad);
        }
        run.soldiers = std::min(MAX_SOLDIERS, run.soldiers + f.amount);
        run.soldier_pop = 1.0f;
        run.tally.max_soldiers = std::max(run.tally.max_soldiers, run.soldiers);
        break;
    }
    case LootKind::Turret: {
        int slot = -1;
        for (int s = 0; s < TURRET_SLOTS; ++s) {
            if (run.turrets[static_cast<size_t>(s)].type == TurretType::None) {
                slot = s;
                break;
            }
        }
        if (slot >= 0) {
            run.turrets[static_cast<size_t>(slot)] = Turret{f.turret, 1};
        } else {
            for (auto& t : run.turrets) {
                if (t.level < TURRET_MAX_LEVEL) {
                    t.level++;
                    if (t.level >= TURRET_SPEC_LEVEL && t.spec == 0) t.spec = run.rng.range(1, 2);
                    break;
                }
            }
        }
        c.game.sound.play(Sfx::Build, 0.8f);
        break;
    }
    case LootKind::Card:
        run.pending_levels++;
        run.card_delay = 0.4f;
        break;
    case LootKind::Coins:
        spawn_coins(run, f.pos, f.amount);
        break;
    case LootKind::Gems:
        run.gems_found += f.amount;
        c.game.sound.play(Sfx::Gem, 0.9f);
        break;
    }
}

// Every third of its strength lost spills coins; the last third pays out and goes off like a bomb.
void damage_loot(Ctx& c, Loot& f, float dmg) {
    auto& run = c.run;
    if (!f.alive || dmg <= 0.0f) return;
    f.hp -= dmg;
    f.hit_flash = 0.06f;
    if (run.shot_sound_cd <= 0.02f) {
        bool glassy = f.lock == LockKind::Ice || f.lock == LockKind::Crystal;
        c.game.sound.play(glassy ? Sfx::IceHit : Sfx::Hit, 0.25f,
                          run.rng.uniform(0.9f, 1.2f) * (f.lock == LockKind::Cage ? 1.6f : 1.0f));
    }
    int due = static_cast<int>((1.0f - std::max(0.0f, f.hp / f.max_hp)) * 3.0f);
    while (f.leaks < std::min(due, 2)) {
        f.leaks++;
        spawn_coins(run, f.pos, 6 + 3 * difficulty_for(run).stage);
        for (int i = 0; i < 8; ++i) gib(run, f.pos, lock_color(f.lock), 4.0f, 190.0f, 220.0f, 0.7f);
        add_shake(run, 3.0f);
    }
    if (f.hp > 0.0f) return;
    Vec2 at = f.pos;
    break_loot(c, f);
    if (!f.goblin) explode(c, at, 125.0f, squad_power(run) * 0.7f, true, brighten(lock_color(f.lock), 0.2f), true);
}

void spawn_loot(Ctx& c) {
    auto& run = c.run;
    auto d = difficulty_for(run);
    Loot f;
    f.uid = run.next_uid++;
    f.goblin = run.rng.chance(0.3f);
    f.pos = {run.rng.uniform(90.0f, VIRTUAL_W - 90.0f), HUD_TOP - LOOT_SIZE};
    f.ground_y = run.rng.uniform(410.0f, 690.0f);
    if (f.goblin) {
        f.run_dir = run.rng.chance(0.5f) ? 1.0f : -1.0f;
        f.pos = {f.run_dir > 0 ? -40.0f : VIRTUAL_W + 40.0f, run.rng.uniform(400.0f, 660.0f)};
        f.ground_y = f.pos.y;
    }
    f.seed = run.rng.uniform(0, 100);
    f.lock = run.theme.lock;
    int roll = run.rng.range(0, 99);
    if (roll < 35) {
        f.kind = LootKind::Soldiers;
        f.unit = static_cast<UnitType>(run.rng.range(0, UNIT_COUNT - 1));
        f.amount = 4 + run.soldiers / 10;
    } else if (roll < 55) {
        f.kind = LootKind::Turret;
        std::vector<TurretType> pool;
        for (int k = 1; k <= TURRET_KINDS; ++k) {
            auto tt = static_cast<TurretType>(k);
            if (turret_unlocked(tt, run.unlocked_stage)) pool.push_back(tt);
        }
        f.turret = pool.empty() ? TurretType::Cannon
                                : pool[static_cast<size_t>(run.rng.range(0, static_cast<int>(pool.size()) - 1))];
    } else if (roll < 80) {
        f.kind = LootKind::Card;
    } else if (roll < 95) {
        f.kind = LootKind::Coins;
        f.amount = 40 + 20 * d.wave + 30 * (d.stage - 1);
    } else {
        f.kind = LootKind::Gems;
        f.amount = 2 + d.stage;
    }
    f.hp = f.max_hp = std::max(50.0f, squad_power(run) * (f.goblin ? 1.3f : 2.6f));
    run.loot.push_back(f);
}

void update_loot(Ctx& c, float dt) {
    auto& run = c.run;
    auto d = difficulty_for(run);
    if (run.phase == WavePhase::Fighting && (d.wave >= 2 || run.endless)) {
        run.loot_timer -= dt * (run.theme.hazard == StageHazard::Bountiful ? 1.25f : 1.0f);
        if (run.loot_timer <= 0.0f) {
            run.loot_timer = run.rng.uniform(15.0f, 22.0f);
            spawn_loot(c);
        }
    }
    for (auto& f : run.loot) {
        if (!f.alive) continue;
        f.hit_flash = std::max(0.0f, f.hit_flash - dt);
        if (f.goblin) {
            // Sprints across in dashes, laughing. Whatever is in the sack leaves with it.
            float dash = 0.55f + 0.75f * std::max(0.0f, std::sin(run.time * 2.6f + f.seed));
            f.pos.x += f.run_dir * 150.0f * dash * dt;
            f.pos.y = f.ground_y + std::sin(run.time * 1.7f + f.seed) * 46.0f;
            if ((f.run_dir > 0 && f.pos.x > VIRTUAL_W + 60.0f) || (f.run_dir < 0 && f.pos.x < -60.0f)) f.alive = false;
            continue;
        }
        if (f.pos.y < f.ground_y) {
            f.pos.y = std::min(f.ground_y, f.pos.y + LOOT_SPEED * dt);
            f.pos.x += std::sin(run.time * 2.0f + f.seed) * 16.0f * dt;
            if (f.pos.y >= f.ground_y) {
                add_shake(run, 4.0f);
                for (int i = 0; i < 9; ++i)
                    particle(run, f.pos + Vec2{run.rng.uniform(-34, 34), 34},
                             {run.rng.uniform(-90, 90), run.rng.uniform(-60, -10)}, 0.5f, 8.0f, 22.0f,
                             Color{200, 184, 156, 150}, PSmoke, 2.0f);
            }
            continue;
        }
        f.life -= dt;
        if (f.life <= 0.0f) {
            f.alive = false;
            for (int i = 0; i < 10; ++i) gib(run, f.pos, darken(lock_color(f.lock), 0.2f), 4.0f, 120.0f, 120.0f, 0.5f);
        }
    }
    std::erase_if(run.loot, [](const Loot& f) { return !f.alive; });
}

void refract(Run& run, Bullet& b, Prism& p) {
    b.prism = static_cast<uint8_t>(p.kind) + 1;
    p.pulse = 1.0f;
    switch (p.kind) {
    case PrismKind::Split:
        if (run.bullets.size() + run.new_bullets.size() < BULLET_SOFT_CAP) {
            for (float side : {-0.15f, 0.15f}) {
                Bullet twin = b;
                float cs = std::cos(side), sn = std::sin(side);
                twin.vel = {b.vel.x * cs - b.vel.y * sn, b.vel.x * sn + b.vel.y * cs};
                twin.damage *= 0.6f;
                run.new_bullets.push_back(twin);
            }
        }
        break;
    case PrismKind::Blast:
        b.splash = std::max(b.splash, 0.0f) + 46.0f;
        break;
    case PrismKind::Frost:
        b.damage *= 1.2f;
        break;
    case PrismKind::Rail:
        b.pierce += 4;
        b.damage *= 1.25f;
        b.vel = b.vel * 1.4f;
        break;
    case PrismKind::Seek:
        b.ricochet += 2;
        b.damage *= 1.15f;
        break;
    case PrismKind::Count:
        break;
    }
}

void charge_gate(Ctx& c, Gate& g, float levels) {
    auto& run = c.run;
    g.hit_flash = 0.06f;
    bool was_good = g.state.good();
    if (gate_charge(g.state, levels) == 0) return;
    g.pulse = 1.0f;
    bool purified = !was_good && g.state.good();
    Color col = purified         ? Color{255, 220, 110, 255}
                : g.state.cursed ? Color{255, 170, 70, 255}
                                 : Color{130, 220, 255, 255};
    c.game.sound.play(purified || g.state.maxed() ? Sfx::GateGood : Sfx::GateTick, purified ? 0.8f : 0.45f,
                      0.9f + 0.12f * static_cast<float>(g.state.level));
    burst(run, {g.x, g.y}, purified ? 26 : 9, col, purified ? 340.0f : 180.0f, 5.0f, PStar, 0.5f);
    if (purified) {
        shockwave(run, {g.x, g.y}, 20.0f, 170.0f, 0.4f, col);
        add_shake(run, 5.0f);
    }
}

void update_prisms(Ctx& c, float dt) {
    auto& run = c.run;
    auto d = difficulty_for(run);
    if (run.phase == WavePhase::Fighting && (d.wave >= 2 || run.stage > 1)) {
        run.prism_timer -= dt;
        if (run.prism_timer <= 0.0f && run.prisms.empty()) {
            run.prism_timer = run.rng.uniform(17.0f, 24.0f);
            Prism p;
            p.kind = static_cast<PrismKind>(run.rng.range(0, static_cast<int>(PrismKind::Count) - 1));
            p.pos = {run.rng.uniform(150.0f, VIRTUAL_W - 150.0f), run.rng.uniform(700.0f, 800.0f)};
            p.seed = run.rng.uniform(0, 6);
            run.prisms.push_back(p);
            c.game.sound.play(Sfx::Gem, 0.5f, 1.3f);
        }
    }
    for (auto& p : run.prisms) {
        p.t += dt;
        p.pulse = std::max(0.0f, p.pulse - dt * 5.0f);
        p.pos.x = std::clamp(p.pos.x + std::cos(p.t * 0.55f + p.seed) * 62.0f * dt, p.w * 0.5f + 8.0f,
                             VIRTUAL_W - p.w * 0.5f - 8.0f);
    }
    std::erase_if(run.prisms, [](const Prism& p) { return p.t > p.life; });
}

void update_bullets(Ctx& c, float dt) {
    auto& run = c.run;
    float per_shot = run.stats.gate_growth * (has_oath(run.oaths, Oath::CruelGates) ? 0.5f : 1.0f) /
                     shots_per_level(shots_per_second(run) * static_cast<float>(run.stats.multishot));
    for (auto& b : run.bullets) {
        if (!b.alive) continue;
        b.prev = b.pos;
        b.pos += b.vel * dt;
        b.life -= dt;
        if (b.life <= 0.0f || b.pos.y < HUD_TOP - 40 || b.pos.x < -20 || b.pos.x > VIRTUAL_W + 20 ||
            (b.vel.y > 0.0f && b.pos.y > WALL_BOTTOM)) {
            b.alive = false;
            continue;
        }
        // Check Arcane Leylines, Forge Pads, Chrono-Wells, Soul Altars, and Boss Vortexes.
        if (!run.zones.empty()) {
            for (auto& z : run.zones) {
                if (!z.active) continue;
                if (z.kind == ZoneKind::Leyline && !b.supercharged) {
                    if ((b.pos - z.pos).length_sq() < z.radius * z.radius) {
                        b.supercharged = true;
                        b.damage *= 1.35f;
                        additive_particle(run, b.pos, {}, 0.14f, 6.0f, 18.0f, Color{185, 130, 255, 220}, PGlow, 0.0f);
                    }
                } else if (z.kind == ZoneKind::ForgePad && !b.supercharged) {
                    if ((b.pos - z.pos).length_sq() < z.radius * z.radius) {
                        b.supercharged = true;
                        b.damage *= 1.30f;
                        additive_particle(run, b.pos, {}, 0.14f, 6.0f, 18.0f, Color{255, 155, 55, 220}, PFire, 0.0f);
                    }
                } else if (z.kind == ZoneKind::ChronoWell && !b.supercharged) {
                    if ((b.pos - z.pos).length_sq() < z.radius * z.radius) {
                        b.supercharged = true;
                        b.damage *= 1.25f;
                        additive_particle(run, b.pos, {}, 0.14f, 6.0f, 18.0f, Color{125, 225, 255, 220}, PGlow, 0.0f);
                    }
                } else if (z.kind == ZoneKind::SoulAltar && z.respawn_t <= 0.0f && !b.shard && !b.phantom) {
                    constexpr float ALTAR_HIT_R = 26.0f;
                    if ((b.pos - z.pos).length_sq() < (ALTAR_HIT_R + b.radius) * (ALTAR_HIT_R + b.radius)) {
                        b.alive = false;
                        z.hp -= b.damage;
                        z.hit_flash = 0.08f;
                        if (z.hp <= 0.0f) {
                            z.hp = 0.0f;
                            z.respawn_t = 16.0f;
                            float blast = std::max(run.stats.damage * 14.0f, z.max_hp * 2.4f);
                            explode(c, z.pos, 155.0f, blast, true, Color{120, 255, 200, 255}, true, true, false);
                            float_text(run, "ALTAR SHATTERED!", z.pos + Vec2{0, -34}, Color{135, 255, 210, 255}, 30.0f,
                                       1.2f);
                        }
                        break;
                    }
                } else if (z.kind == ZoneKind::Vortex && !b.flame && !b.shard && !b.armor_pierce) {
                    float vr = z.radius * 0.72f;
                    if ((b.pos - z.pos).length_sq() < vr * vr) {
                        b.alive = false;
                        additive_particle(run, b.pos, {}, 0.16f, 5.0f, 14.0f, Color{170, 90, 255, 210}, PGlow, 0.0f);
                        break;
                    }
                }
            }
            if (!b.alive) continue;
        }

        if (!b.shard && !b.phantom) {
            // Prisms rewrite a shot once, as it crosses the frame.
            for (auto& p : run.prisms) {
                if (b.prism != 0 || b.prev.y < p.pos.y || b.pos.y > p.pos.y || std::abs(b.pos.x - p.pos.x) > p.w * 0.5f)
                    continue;
                refract(run, b, p);
            }
            // Gates take a charge from every shot and let it fly on into the horde.
            for (auto& g : run.gates) {
                if (!g.alive || b.gate_uid == g.uid) continue;
                if (std::abs(b.pos.x - g.x) > g.w * 0.5f || std::abs(b.pos.y - g.y) > GATE_H * 0.5f) continue;
                b.gate_uid = g.uid;
                charge_gate(c, g, per_shot);
            }
            // Crates throw shots back at whatever stands closest, so cracking one is never wasted fire.
            for (auto& f : run.loot) {
                if (!f.alive || b.crate_uid == f.uid) continue;
                if (std::abs(b.pos.x - f.pos.x) > LOOT_SIZE * 0.5f || std::abs(b.pos.y - f.pos.y) > LOOT_SIZE * 0.5f)
                    continue;
                b.crate_uid = f.uid;
                damage_loot(c, f, b.damage);
                if (b.flame) break;
                int near = nearest_enemy(run, b.pos, 250.0f, -1);
                if (near < 0) {
                    b.alive = false;
                } else {
                    b.vel = (run.enemies[static_cast<size_t>(near)].pos - b.pos).normalized() * b.vel.length();
                    b.damage *= 0.75f;
                    b.life = std::max(b.life, 0.35f);
                    spark_streak(run, b.pos, b.vel * 0.3f, 0.12f, 2.6f, Color{255, 236, 170, 255});
                }
                break;
            }
            if (!b.alive) continue;
        }
        if (!run.hostiles.empty() && b.vel.y < 0.0f) {
            for (auto& h : run.hostiles) {
                if (!h.alive || h.max_hp <= 0.0f || h.delay > 0.0f) continue;
                float rr = hostile_def(h.kind).size + b.radius + 5.0f;
                if ((h.pos - b.pos).length_sq() > rr * rr) continue;
                h.hp -= b.damage;
                h.hit_flash = 0.05f;
                if (!b.flame) b.alive = false;
                if (h.hp <= 0.0f) shoot_down(c, h);
                break;
            }
            if (!b.alive) continue;
        }
        int target = -1;
        g_grid.find(b.pos, b.radius, [&](int i) {
            if (i == b.last_hit) return false;
            const auto& e = run.enemies[static_cast<size_t>(i)];
            if (e.dead || e.burrowed || e.entering || e.phase_ghost_t > 0.0f) return false;
            float rr = e.radius + b.radius;
            if ((e.pos - b.pos).length_sq() >= rr * rr) return false;
            target = i;
            return true;
        });
        if (target == -1) continue;
        Vec2 hit_pos = b.pos;
        auto& te = run.enemies[static_cast<size_t>(target)];
        if (te.shield_hp > 0.0f && b.vel.y < 0.0f && !b.shard && !b.flame) {
            float sh_mult = b.volt ? 2.0f : (b.unit == UnitType::Shotgunner ? 1.6f : 1.0f);
            te.shield_hp -= b.damage * sh_mult;
            te.shield_flash = 0.08f;
            b.alive = false;
            additive_particle(run, hit_pos, {run.rng.uniform(-80, 80), 60}, 0.14f, 8.0f, 18.0f,
                              b.volt ? Color{195, 145, 255, 255} : Color{180, 225, 255, 255}, PGlow, 3.0f);
            for (int sp = 0; sp < 3; ++sp) {
                float sa = PI * 0.5f + run.rng.uniform(-1.05f, 1.05f);
                float ss = run.rng.uniform(180.0f, 340.0f);
                spark_streak(run, hit_pos, {std::cos(sa) * ss, std::sin(sa) * ss}, 0.16f, 2.4f,
                             b.volt ? Color{205, 155, 255, 255} : Color{165, 225, 255, 255}, 4.0f);
            }
            if (te.shield_hp <= 0.0f) {
                burst(run, te.pos + Vec2{0, te.radius}, 14, Color{170, 180, 190, 255}, 260.0f, 6.0f);
                c.game.sound.play(Sfx::WallHit, 0.5f, 1.6f);
                float_text(run, "SHIELD BROKEN", te.pos + Vec2{0, -te.radius - 10}, Color{200, 220, 255, 255}, 20.0f);
            } else {
                c.game.sound.play(Sfx::Hit, 0.15f, 1.8f);
            }
            continue;
        }

        // Unit passive damage bonuses & impact effects.
        float final_dmg = b.damage;
        if (b.unit == UnitType::Shotgunner && te.pos.y > WALL_TOP - 280.0f) final_dmg *= 1.6f;
        Color num_col = b.cryo           ? Color{150, 235, 255, 255}
                        : b.volt         ? Color{200, 155, 255, 255}
                        : b.supercharged ? Color{215, 175, 255, 255}
                                         : WHITE;
        damage_enemy(c, target, final_dmg, b.crit, true, b.knock, !b.flame, b.armor_pierce, num_col);

        if (!te.dead) {
            if (b.unit == UnitType::Gunner) {
                te.slow_timer = std::max(te.slow_timer, 0.7f);
                te.slow_factor = std::min(te.slow_factor, 0.85f);
            }
            if (b.flame) {
                te.burn_timer = 2.4f;
                te.burn_dps = std::max(te.burn_dps, final_dmg * 4.2f);
            }
            if (b.prism == static_cast<uint8_t>(PrismKind::Frost) + 1) apply_frost(run, te, 0.4f, 1.3f);
            if (b.cryo) {
                apply_frost(run, te, 0.35f, 1.0f);
                burst(run, hit_pos, 3, Color{160, 235, 255, 255}, 110.0f, 3.0f, PStar, 0.25f);
            }
        }
        // Each weapon leaves its own mark where it lands.
        switch (b.shard || b.phantom ? UnitType::Count : b.unit) {
        case UnitType::Gunner:
            if (run.rng.chance(0.4f))
                spark_streak(run, hit_pos, {run.rng.uniform(-260, 260), run.rng.uniform(60, 240)}, 0.12f, 2.0f,
                             Color{255, 170, 70, 255}, 4.0f);
            break;
        case UnitType::Shotgunner:
            gib(run, hit_pos, darken(enemy_body_color(te.type), 0.2f), 3.2f, 190.0f, 210.0f, 0.5f);
            if (run.rng.chance(0.4f))
                particle(run, hit_pos, {0, -40}, 0.24f, 6.0f, 18.0f, Color{230, 200, 170, 120}, PSmoke, 2.0f);
            break;
        case UnitType::Sniper:
            shockwave(run, hit_pos, 5.0f, 52.0f, 0.2f, Color{150, 234, 255, 235});
            for (int sp = 0; sp < 5; ++sp) {
                spark_streak(run, hit_pos, {run.rng.uniform(-130, 130), run.rng.uniform(-620, -300)}, 0.18f, 3.0f,
                             Color{180, 242, 255, 255}, 3.0f);
            }
            break;
        case UnitType::Flamer:
            if (run.rng.chance(0.10f))
                particle(run, hit_pos, {run.rng.uniform(-24, 24), -90}, 0.55f, 8.0f, 26.0f, Color{52, 40, 38, 130},
                         PSmoke, 1.4f);
            break;
        case UnitType::Cryo:
            for (int sp = 0; sp < 3; ++sp)
                gib(run, hit_pos, sp ? Color{170, 234, 255, 255} : WHITE, 2.4f, 170.0f, 190.0f, 0.5f);
            break;
        default:
            break;
        }
        if (b.volt) {
            int arcs = b.crit ? 3 : 2;
            chain_lightning(c, target, arcs + 1, final_dmg * 0.45f, hit_pos, Color{180, 130, 255, 255}, false);
        } else if (!b.flame) {
            Color pop_col = b.cryo           ? Color{150, 235, 255, 240}
                            : b.supercharged ? Color{210, 155, 255, 240}
                            : b.crit         ? Color{255, 190, 70, 255}
                                             : Color{255, 235, 175, 230};
            additive_particle(run, hit_pos, {0, 0}, 0.09f, b.crit ? 14.0f : 9.0f, b.crit ? 26.0f : 16.0f, pop_col,
                              PGlow, 0.0f);
            // Directional impact spark streaks (extra dramatic on crits & Sniper rail hits)!
            int sparks = b.crit ? 4 : (b.unit == UnitType::Sniper ? 3 : 1);
            if (b.crit || b.unit == UnitType::Sniper || run.rng.chance(0.55f)) {
                float base_a = std::atan2(-b.vel.y, -b.vel.x);
                for (int sp = 0; sp < sparks; ++sp) {
                    float sa = base_a + run.rng.uniform(-1.2f, 1.2f);
                    float ss = run.rng.uniform(160.0f, b.crit ? 380.0f : 270.0f);
                    spark_streak(run, hit_pos, {std::cos(sa) * ss, std::sin(sa) * ss}, b.crit ? 0.20f : 0.13f,
                                 b.crit ? 3.0f : 2.1f, pop_col, 4.2f);
                }
            }
            if (b.crit && run.rng.chance(0.5f)) {
                shockwave(run, hit_pos, 6.0f, 34.0f, 0.16f, Color{255, 215, 95, 195});
            }
        }

        if (b.splash > 0.0f) {
            explode(c, hit_pos, b.splash, final_dmg * 0.6f, true, Color{255, 160, 60, 255});
        }
        // Phantom Split Evolution: non-phantom bullet splits on first impact into 2 seeking phantom rounds!
        if (run.stats.phantom_barrage && !b.phantom && !b.shard && !b.flame && b.last_hit == -1) {
            for (int k = 0; k < 2; ++k) {
                float a = -PI * 0.5f + (k == 0 ? -0.45f : 0.45f);
                int near = nearest_enemy(run, hit_pos, 260.0f, target);
                Vec2 dir = near >= 0 ? (run.enemies[static_cast<size_t>(near)].pos - hit_pos).normalized()
                                     : Vec2{std::cos(a), std::sin(a)};
                if (k == 1 && near >= 0) {
                    dir = Vec2{dir.x * std::cos(0.25f) - dir.y * std::sin(0.25f),
                               dir.x * std::sin(0.25f) + dir.y * std::cos(0.25f)};
                }
                Bullet ph;
                ph.pos = ph.prev = hit_pos;
                ph.vel = dir * 980.0f;
                ph.damage = final_dmg * 0.65f;
                ph.life = 0.45f;
                ph.last_hit = target;
                ph.phantom = true;
                ph.supercharged = true;
                ph.radius = 5.0f;
                run.new_bullets.push_back(ph);
            }
        }
        b.last_hit = target;
        if (b.pierce > 0) {
            b.pierce--;
            b.damage *= 0.85f;
        } else if (b.ricochet > 0) {
            b.ricochet--;
            int next = nearest_enemy(run, hit_pos, 240.0f, target);
            if (next == -1) {
                b.alive = false;
            } else {
                float spd = b.vel.length();
                b.vel = (run.enemies[static_cast<size_t>(next)].pos - hit_pos).normalized() * spd;
                b.life = std::max(b.life, 0.4f);
            }
        } else {
            b.alive = false;
        }
    }
    for (size_t i = 0; i < run.bullets.size();) {
        if (!run.bullets[i].alive) {
            run.bullets[i] = run.bullets.back();
            run.bullets.pop_back();
        } else {
            ++i;
        }
    }
    run.bullets.insert(run.bullets.end(), run.new_bullets.begin(), run.new_bullets.end());
    run.new_bullets.clear();
}

void damage_wall(Ctx& c, float amount, Vec2 at) {
    auto& run = c.run;
    amount *= 1.0f - formation_wall_resist(run.formation);
    if (run.wall_shield > 0.0f) {
        float absorbed = std::min(run.wall_shield, amount);
        run.wall_shield -= absorbed;
        amount -= absorbed;
        if (absorbed > 4.0f) {
            additive_particle(run, at, {0, -20}, 0.18f, 16.0f, 34.0f, Color{100, 210, 255, 190}, PGlow, 1.0f);
        }
        if (amount <= 0.0f) return;
    }
    run.wall_hp -= amount;
    run.wall_low = std::min(run.wall_low, std::max(0.0f, run.wall_hp / run.stats.wall_max));
    run.tally.wall_damage_taken += amount;
    run.wall_damage_rate += amount;
    if (amount > 8.0f) {
        run.wall_flash = 0.12f;
        run.wall_jolt = std::min(1.0f, run.wall_jolt + amount / 60.0f);
        int chunks = std::min(10, static_cast<int>(amount / 6.0f));
        for (int i = 0; i < chunks; ++i) {
            gib(run, {at.x + run.rng.uniform(-24, 24), WALL_TOP + run.rng.uniform(-4, 20)},
                mix(run.theme.stone, Color{90, 84, 78, 255}, run.rng.unit()), run.rng.uniform(2.5f, 5.5f), 160.0f,
                300.0f, 0.9f);
        }
    }
    if (run.rng.chance(std::min(1.0f, amount * 0.05f))) {
        particle(run, at, {run.rng.uniform(-40, 40), run.rng.uniform(-90, -30)}, 0.6f, 6.0f, 16.0f,
                 Color{150, 130, 110, 160}, PSmoke, 2.0f);
    }
}

HostileShot& launch_hostile(Run& run, HostileShot h) {
    h.hp = h.max_hp = hostile_def(h.kind).tough * std::max(20.0f, squad_power(run));
    h.pos = h.from;
    run.hostiles.push_back(h);
    return run.hostiles.back();
}

HostileShot aimed_shot(HostileKind kind, Vec2 from, float x, float flight) {
    HostileShot h;
    h.kind = kind;
    h.from = from;
    h.land_x = std::clamp(x, 30.0f, VIRTUAL_W - 30.0f);
    h.flight = flight;
    return h;
}

// Where to aim at a squad that moves: ahead of it, and from the second phase on, toward the side
// this player keeps dodging to.
float read_squad(const Run& run, int phase) {
    float lead = std::clamp((run.squad_target_x - run.squad_x) * 0.8f, -90.0f, 90.0f);
    float habit = run.dodge_bias * 48.0f * static_cast<float>(phase - 1);
    return std::clamp(run.squad_x + lead + habit, 40.0f, VIRTUAL_W - 40.0f);
}

void learn_dodge(Run& run, float danger_x) {
    run.dodge_bias = std::clamp(run.dodge_bias * 0.7f + (run.squad_x >= danger_x ? 0.3f : -0.3f), -1.0f, 1.0f);
}

// Evaluates the battlefield (squad position + active unjammed turrets) to find the least-defended flank lane.
float smart_exposed_lane_x(const Run& run, float margin, float prefer_away_from_x) {
    float best_x = VIRTUAL_W * 0.5f;
    float best_score = -1e9f;
    constexpr int LANES = 7;
    for (int i = 0; i < LANES; ++i) {
        float lx = margin + (VIRTUAL_W - margin * 2.0f) * static_cast<float>(i) / static_cast<float>(LANES - 1);
        float score = std::abs(lx - run.squad_x) * 1.15f;
        if (prefer_away_from_x >= 0.0f) score += std::abs(lx - prefer_away_from_x) * 0.45f;
        for (int s = 0; s < TURRET_SLOTS; ++s) {
            const auto& t = run.turrets[static_cast<size_t>(s)];
            if (t.type == TurretType::None || t.jam_timer > 0.5f) continue;
            float d = std::abs(lx - TURRET_SLOT_X[s]);
            if (d < 170.0f) score -= (170.0f - d) * (0.25f + 0.08f * static_cast<float>(t.level));
        }
        if (score > best_score) {
            best_score = score;
            best_x = lx;
        }
    }
    return best_x;
}

// Threat-prioritized EMP targeting: always prefers UNJAMMED, highest-level, highest-DPS turrets!
void fire_emp_at_turret(Ctx& c, Vec2 origin, float jam_dur, Color col, int max_bolts = 1) {
    auto& run = c.run;
    struct Candidate {
        int slot;
        float score;
    };
    std::vector<Candidate> cands;
    for (int s = 0; s < TURRET_SLOTS; ++s) {
        const auto& t = run.turrets[static_cast<size_t>(s)];
        if (t.type == TurretType::None) continue;
        float sc = static_cast<float>(t.level) * 18.0f;
        if (t.jam_timer <= 0.35f)
            sc += 110.0f; // strongly prioritize active unjammed turrets
        else
            sc -= t.jam_timer * 20.0f;
        if (t.type == TurretType::Laser)
            sc += 14.0f;
        else if (t.type == TurretType::Missile)
            sc += 11.0f;
        else if (t.type == TurretType::Tesla)
            sc += 9.0f;
        else if (t.type == TurretType::Frost)
            sc += 7.0f;
        sc -= std::abs(TURRET_SLOT_X[s] - origin.x) * 0.03f;
        cands.push_back({s, sc});
    }
    if (cands.empty()) {
        // No turrets yet: hurl an electric plasma bolt at the wall near the squad's lane!
        launch_hostile(run, aimed_shot(HostileKind::Orb, origin, run.squad_x + run.rng.uniform(-75, 75), 2.2f));
        return;
    }
    std::ranges::sort(cands, [](const Candidate& a, const Candidate& b) { return a.score > b.score; });
    for (int k = 0; k < max_bolts && k < static_cast<int>(cands.size()); ++k) {
        int slot = cands[static_cast<size_t>(k)].slot;
        run.emp_bolts.push_back({origin, {TURRET_SLOT_X[slot], TURRET_Y}, slot, 390.0f, jam_dur, col, true});
    }
    c.game.sound.play(Sfx::Zap, 0.55f, 0.85f);
}

void update_boss(Ctx& c, int idx, float dt) {
    auto& run = c.run;
    auto& e = run.enemies[static_cast<size_t>(idx)];
    const BossGenome& g = e.mini_boss ? run.mini_boss : run.boss;

    // Dramatic fast entrance descent with invulnerability so bosses NEVER die off-screen!
    if (e.entering) {
        e.pos.y += 115.0f * dt;
        if (run.rng.chance(dt * 24.0f)) {
            additive_particle(run, e.pos + Vec2{run.rng.uniform(-e.radius, e.radius), run.rng.uniform(-18, 18)},
                              {0, -35}, 0.3f, 12.0f, 3.0f, g.accent, PGlow, 1.5f);
        }
        if (e.pos.y >= HUD_TOP + 42.0f) {
            e.pos.y = HUD_TOP + 42.0f;
            e.entering = false;
            c.game.sound.play(Sfx::BossRoar, 0.95f, e.mini_boss ? 1.15f : 0.9f);
            run.boss_intro_t = 2.0f;
            run.boss_intro_mini = e.mini_boss;
            add_shake(run, e.mini_boss ? 10.0f : 16.0f);
            run.zoom_kick = std::max(run.zoom_kick, e.mini_boss ? 0.45f : 0.7f);
            shockwave(run, e.pos, e.radius * 0.5f, e.radius * 3.8f, 0.5f, with_alpha(g.accent, 0.9f));
        }
        return;
    }

    // Mirage clones drift toward the player's squad lane to bait gunfire & distract turrets, firing light bolts.
    if (e.is_clone) {
        e.decoy_life -= dt;
        e.power_timer -= dt;
        float dx = run.squad_x - e.pos.x;
        if (std::abs(dx) > 18.0f) {
            e.pos.x = std::clamp(e.pos.x + (dx > 0.0f ? 1.0f : -1.0f) * 58.0f * dt, e.radius + 18.0f,
                                 VIRTUAL_W - e.radius - 18.0f);
        }
        if (e.power_timer <= 0.0f) {
            e.power_timer = 2.5f;
            launch_hostile(run, aimed_shot(HostileKind::Blade, e.pos, run.squad_x + run.rng.uniform(-90, 90), 2.0f));
        }
        if (e.decoy_life <= 0.0f) {
            e.dead = true;
            burst(run, e.pos, 12, Color{220, 140, 255, 255}, 200.0f, 5.0f, PStar, 0.4f);
        }
        return;
    }

    if (e.phase_invuln > 0.0f) return;
    if (e.broken_t > 0.0f) {
        e.broken_t -= dt;
        if (run.rng.chance(dt * 14.0f)) {
            additive_particle(run, e.pos + Vec2{run.rng.uniform(-e.radius, e.radius) * 0.8f, -e.radius * 0.6f},
                              {run.rng.uniform(-40, 40), -90}, 0.6f, 9.0f, 2.0f, Color{255, 230, 120, 255}, PStar,
                              1.0f);
        }
        if (e.broken_t <= 0.0f) c.game.sound.play(Sfx::BossRoar, 0.8f, 1.2f);
        return;
    }

    e.dash = std::max(0.0f, e.dash - dt);
    e.fight_t += dt;
    e.cast_t = std::max(0.0f, e.cast_t - dt);
    if (e.assault != 0) return; // drive_boss has the wheel until it is back at range
    int phase = e.phase3 ? 3 : e.phase2 ? 2 : 1;
    for (float& cd : e.power_cds) cd = std::max(0.0f, cd - dt);
    Vec2 boss_pos = e.pos;
    float boss_r = e.radius;
    const auto& ds = difficulty_spec(run.difficulty);

    // Tactical Boss Positioning: strafe intelligently based on role & player focus fire!
    if (!e.at_wall && e.dash <= 0.0f && e.telegraph_t <= 0.0f && e.cast_t <= 0.0f) {
        e.ai_rethink_t -= dt;
        if (e.ai_rethink_t <= 0.0f) {
            e.ai_rethink_t = 0.85f;
            bool caster = g.has(BossPower::LaserSweep) || g.has(BossPower::Meteor) || g.has(BossPower::EMP) ||
                          g.has(BossPower::Vortex) || g.has(BossPower::Necromancer) || g.has(BossPower::Healer) ||
                          g.has(BossPower::Clone);
            bool heavy_focus = e.recent_dmg > e.max_hp * 0.032f;
            if (caster || heavy_focus) {
                // Evade direct squad fire lane and flank toward exposed wall/turret zones!
                e.ai_target_x = smart_exposed_lane_x(run, boss_r + 36.0f, boss_pos.x);
            } else {
                // Bruiser bosses advance toward an aggressive central/off-center siege lane
                float offset = (boss_pos.x < VIRTUAL_W * 0.5f) ? 120.0f : -120.0f;
                e.ai_target_x = std::clamp(run.squad_x + offset, boss_r + 36.0f, VIRTUAL_W - boss_r - 36.0f);
            }
        }
        float dx = e.ai_target_x - e.pos.x;
        float strafe_spd = (e.phase3 ? 72.0f : e.phase2 ? 60.0f : 48.0f) * (e.slow_timer > 0.0f ? e.slow_factor : 1.0f);
        if (std::abs(dx) > 10.0f) {
            float step_x = std::clamp(dx, -strafe_spd * dt, strafe_spd * dt);
            e.pos.x = std::clamp(e.pos.x + step_x, boss_r + 22.0f, VIRTUAL_W - boss_r - 22.0f);
            boss_pos = e.pos;
        }
    }

    // Resolve active windup telegraph.
    if (e.telegraph_t > 0.0f) {
        // The charge lane follows the squad, then locks with time left to leave it.
        if (e.telegraph_kind == 1 && e.telegraph_t > 0.75f) {
            e.telegraph_x += (std::clamp(run.squad_x, boss_r + 20.0f, VIRTUAL_W - boss_r - 20.0f) - e.telegraph_x) *
                             std::min(1.0f, dt * 5.0f);
        }
        e.telegraph_t -= dt;
        if (e.telegraph_t <= 0.0f) {
            int kind = e.telegraph_kind;
            e.telegraph_kind = 0;
            if (kind == 1 && !e.at_wall) {
                e.assault = 1;
                e.assault_t = 0.0f;
                c.game.sound.play(Sfx::BossRoar, 0.8f, 1.45f);
            } else if (kind == 2) {
                // Seismic Shockwave Slam (triple-lane waves in Phase 2/3!)
                c.game.sound.play(Sfx::BigExplosion, 0.78f, 0.85f);
                add_shake(run, 14.0f);
                shockwave(run, boss_pos, boss_r * 0.6f, boss_r * 3.2f, 0.45f, Color{255, 195, 70, 220});
                float wdmg = 48.0f * wall_damage_mult(run);
                run.boss_waves.push_back({boss_pos + Vec2{0, boss_r * 0.6f}, 175.0f, 350.0f, wdmg, g.accent, true});
                if (e.phase2 || e.phase3) {
                    for (float side : {-1.0f, 1.0f}) {
                        float wx = std::clamp(boss_pos.x + side * 195.0f, 90.0f, VIRTUAL_W - 90.0f);
                        run.boss_waves.push_back(
                            {{wx, boss_pos.y + boss_r * 0.2f}, 145.0f, 320.0f, wdmg * 0.72f, g.accent, true});
                    }
                }
            } else if (kind == 3) {
                // Sweeping Eye Beam (twin scissor beams in Phase 2/3!)
                c.game.sound.play(Sfx::Laser, 0.85f, 0.65f);
                float bdps = 36.0f * wall_damage_mult(run);
                if (e.phase2 || e.phase3) {
                    run.boss_beams.push_back(
                        {boss_pos, PI * 0.5f - 0.50f, 1.0f, 0.0f, 1.45f, bdps * 0.75f, g.accent, true});
                    run.boss_beams.push_back(
                        {boss_pos, PI * 0.5f + 0.50f, -1.0f, 0.0f, 1.45f, bdps * 0.75f, g.accent, true});
                } else {
                    float start_ang = PI * 0.5f + (run.rng.chance(0.5f) ? -0.46f : 0.46f);
                    float sweep_dir = start_ang < PI * 0.5f ? 1.0f : -1.0f;
                    run.boss_beams.push_back({boss_pos, start_ang, sweep_dir, 0.0f, 1.40f, bdps, g.accent, true});
                }
            } else if (kind == 4) {
                // Tactical Meteor Rain Skyfall: locks lead strike onto squad lane + spreads across flanks!
                int count = e.phase3 ? 6 : e.phase2 ? 5 : 3;
                float mdmg = 46.0f * wall_damage_mult(run);
                for (int k = 0; k < count; ++k) {
                    float mx = (k == 0) ? run.squad_x + run.rng.uniform(-35.0f, 35.0f)
                                        : 70.0f +
                                              (VIRTUAL_W - 140.0f) * (static_cast<float>(k) + 0.35f) /
                                                  static_cast<float>(count) +
                                              run.rng.uniform(-42.0f, 42.0f);
                    float my = (k % 2 == 0) ? WALL_TOP - 12.0f : run.rng.uniform(WALL_TOP - 140.0f, WALL_TOP - 16.0f);
                    if (k == 0 && run.strikes.empty()) my = SQUAD_Y + 6.0f;
                    run.boss_meteors.push_back({{std::clamp(mx, 55.0f, VIRTUAL_W - 55.0f), my},
                                                -0.14f * static_cast<float>(k),
                                                1.35f,
                                                76.0f,
                                                mdmg,
                                                g.accent,
                                                false,
                                                true});
                }
                c.game.sound.play(Sfx::BossRoar, 0.7f, 1.25f);
            } else if (kind == 5) {
                // EMP Disruptor Pulse!
                int bolts = (e.phase2 || e.phase3) ? 2 : 1;
                fire_emp_at_turret(c, boss_pos, e.phase2 ? 4.4f : 3.6f, Color{95, 235, 255, 255}, bolts);
                shockwave(run, boss_pos, boss_r * 0.5f, boss_r * 3.0f, 0.38f, Color{95, 235, 255, 220});
            } else if (kind == 6) {
                // Cryo Frost Nova: jams 1 turret with frost + drops 3 glacial ice lances!
                fire_emp_at_turret(c, boss_pos, 2.8f, Color{145, 240, 255, 255}, 1);
                int lances = e.phase2 ? 4 : 3;
                float ldmg = 38.0f * wall_damage_mult(run);
                for (int k = 0; k < lances; ++k) {
                    float mx =
                        85.0f + (VIRTUAL_W - 170.0f) * (static_cast<float>(k) + 0.5f) / static_cast<float>(lances);
                    run.boss_meteors.push_back({{mx, WALL_TOP - 10.0f},
                                                -0.12f * static_cast<float>(k),
                                                1.05f,
                                                70.0f,
                                                ldmg,
                                                Color{135, 238, 255, 255},
                                                true,
                                                true});
                }
                shockwave(run, boss_pos, boss_r * 0.5f, boss_r * 3.5f, 0.42f, Color{150, 240, 255, 220});
                c.game.sound.play(Sfx::IceBreak, 0.85f, 0.75f);
            } else if (kind == 8) {
                auto pattern = signature_pattern(g.shape, read_squad(run, phase), phase, run.rng);
                run.strikes.insert(run.strikes.end(), pattern.begin(), pattern.end());
                run.strike_loss = boss_signature(g.shape).loss * (e.mini_boss ? 0.7f : 1.0f);
                run.strike_color = g.accent;
                c.game.sound.play(Sfx::BossRoar, 0.6f, 1.5f);
            } else if (kind == 7) {
                // Phase Blink Teleport to a new lane + plasma scatter!
                shockwave(run, boss_pos, boss_r * 0.4f, boss_r * 2.2f, 0.3f, Color{215, 120, 255, 220});
                burst(run, boss_pos, 16, Color{215, 120, 255, 255}, 240.0f, 6.0f, PStar, 0.45f);
                float nx = e.telegraph_x;
                e.pos.x = std::clamp(nx, boss_r + 24.0f, VIRTUAL_W - boss_r - 24.0f);
                if (!e.at_wall) e.pos.y = std::min(WALL_TOP - boss_r - 80.0f, e.pos.y + 32.0f);
                boss_pos = e.pos;
                shockwave(run, boss_pos, boss_r * 0.4f, boss_r * 2.6f, 0.35f, Color{215, 120, 255, 220});
                for (int k = -1; k <= 1; ++k) {
                    launch_hostile(run, aimed_shot(HostileKind::Blade, boss_pos,
                                                   boss_pos.x + static_cast<float>(k) * 190.0f, 1.9f));
                }
                c.game.sound.play(Sfx::Zap, 0.65f, 1.35f);
            }
        }
    }

    float phase_cd = (e.phase3   ? 0.66f
                      : e.phase2 ? 0.78f
                                 : 1.0f) *
                     ds.boss_cd_mult * (has_oath(run.oaths, Oath::Fury) ? 0.72f : 1.0f);

    // Periodic thematic reinforcement wave for full bosses so the arena stays exciting.
    e.action_timer -= dt;
    if (e.action_timer <= 0.0f) {
        e.action_timer = (e.mini_boss ? 8.5f : 6.8f) * phase_cd;
        if (!e.mini_boss) {
            int n = 4 + (e.phase2 ? 2 : 0);
            for (int k = 0; k < n; ++k) {
                EnemyType st = (k == 0 && run.stage >= 6) ? EnemyType::Phantom
                               : (k % 2 == 0)             ? EnemyType::Runner
                                                          : EnemyType::Walker;
                SpawnEvent ev{0, st, std::clamp(boss_pos.x + run.rng.uniform(-175, 175), 35.0f, VIRTUAL_W - 35.0f)};
                Enemy& spawned = spawn_enemy(run, ev);
                spawned.pos.y = std::max(HUD_TOP + 24.0f, boss_pos.y + run.rng.uniform(-25, 25));
            }
        }
    }

    // Smart Tactical Utility-Scored Boss Brain + Phase 2/3 Combos!
    // Evaluates live battlefield telemetry so bosses react to focus fire, turrets, shield state, and squad lanes.
    e.power_timer -= dt;
    float windup_scale = has_oath(run.oaths, Oath::Fury) ? 1.1f : 1.4f;
    bool ready = e.power_timer <= 0.0f && e.telegraph_t <= 0.0f;
    // A fight has a shape: shots at range, a charge at the wall that leaves an opening, the
    // signature, then whichever power suits how the battle stands.
    int beat = e.power_cycle % 4;
    if (ready && beat == 1 && e.at_wall) beat = 2;
    if (ready && beat == 0) {
        e.power_cycle++;
        auto volley = boss_volley(g.shape, boss_pos + Vec2{0, boss_r * 0.35f}, read_squad(run, phase), phase, run.rng);
        float last = 0.0f;
        for (auto& h : volley) {
            h.delay += 0.5f; // the wind-up
            last = std::max(last, h.delay);
            launch_hostile(run, h);
        }
        e.cast_t = last;
        e.power_timer = last + (e.mini_boss ? 2.4f : 1.9f) * phase_cd;
        shockwave(run, boss_pos, boss_r * 1.6f, boss_r * 0.5f, 0.5f, with_alpha(g.accent, 0.8f));
        c.game.sound.play(Sfx::BossRoar, 0.45f, 1.7f);
    } else if (ready && beat == 1) {
        e.power_cycle++;
        e.telegraph_t = 1.05f * windup_scale;
        e.telegraph_kind = 1;
        e.telegraph_x = boss_pos.x;
        e.power_timer = 1.6f * phase_cd;
        run.boss_casting = "ASSAULT!";
        run.boss_casting_t = 1.6f;
        c.game.sound.play(Sfx::BossRoar, 0.8f, 1.1f);
    } else if (ready && beat == 2 && run.strikes.empty()) {
        e.power_cycle++;
        e.telegraph_t = 0.75f * windup_scale;
        e.telegraph_kind = 8;
        e.telegraph_x = boss_pos.x;
        e.power_timer = (e.mini_boss ? 5.0f : 4.4f) * phase_cd;
        run.boss_casting = boss_signature(g.shape).name;
        run.boss_casting_t = 1.6f;
        float_text(run, run.boss_casting, boss_pos + Vec2{0, -boss_r - 22}, g.accent, 32.0f, 1.1f);
        c.game.sound.play(Sfx::BossRoar, 0.7f, 0.8f);
    } else if (e.power_timer <= 0.0f && e.telegraph_t <= 0.0f && g.power_count > 0) {
        // Gather battlefield snapshot once per cast decision.
        float hp_ratio = e.hp / std::max(1.0f, e.max_hp);
        float focus_ratio = e.recent_dmg / std::max(1.0f, e.max_hp);
        float squad_dx = std::abs(boss_pos.x - run.squad_x);
        int unjammed_turrets = 0;
        int high_lvl_turrets = 0;
        for (int s = 0; s < TURRET_SLOTS; ++s) {
            const auto& t = run.turrets[static_cast<size_t>(s)];
            if (t.type != TurretType::None && t.jam_timer <= 0.4f) {
                unjammed_turrets++;
                if (t.level >= 3) high_lvl_turrets++;
            }
        }
        int active_clones = 0;
        int nearby_allies = 0;
        int wounded_allies = 0;
        for (const auto& o : run.enemies) {
            if (o.dead || o.type == EnemyType::Barrel) continue;
            if (o.is_clone)
                active_clones++;
            else if (o.type != EnemyType::Boss) {
                nearby_allies++;
                if (o.hp < o.max_hp * 0.75f && o.pos.distance_to(boss_pos) < 250.0f) wounded_allies++;
            }
        }

        int chosen_slot = -1;
        bool is_combo_followup = false;
        if (e.combo_next >= 0 && e.combo_next < g.power_count && e.power_cds[e.combo_next] <= 0.0f) {
            chosen_slot = e.combo_next;
            is_combo_followup = true;
        }
        e.combo_next = -1;

        if (chosen_slot < 0) {
            float best_score = -1e9f;
            for (int k = 0; k < g.power_count; ++k) {
                BossPower cand = g.powers[static_cast<size_t>(k)];
                float sc = 50.0f + run.rng.uniform(0.0f, 9.0f);
                if (e.power_cds[k] > 0.0f) sc -= 85.0f + e.power_cds[k] * 12.0f;
                switch (cand) {
                case BossPower::Shielded:
                    sc = e.shield_hp > e.max_hp * 0.14f ? -120.0f : (76.0f + focus_ratio * 260.0f);
                    break;
                case BossPower::ArmorPlating:
                    sc = e.plate_timer > 0.2f ? -120.0f : (62.0f + focus_ratio * 340.0f + (e.phase2 ? 12.0f : 0.0f));
                    break;
                case BossPower::Healer: {
                    bool anti_heal = e.burn_timer > 0.0f || e.corrode_timer > 0.0f;
                    if (hp_ratio > 0.90f && wounded_allies < 2)
                        sc = -40.0f;
                    else
                        sc = (1.0f - hp_ratio) * 95.0f + static_cast<float>(wounded_allies) * 14.0f -
                             (anti_heal ? 28.0f : 0.0f);
                    break;
                }
                case BossPower::EMP:
                    sc = unjammed_turrets == 0 ? 18.0f
                                               : 58.0f + static_cast<float>(unjammed_turrets) * 14.0f +
                                                     static_cast<float>(high_lvl_turrets) * 12.0f;
                    break;
                case BossPower::FrostNova:
                    sc = 64.0f + static_cast<float>(unjammed_turrets) * 10.0f + (e.phase2 ? 10.0f : 0.0f);
                    break;
                case BossPower::Teleport:
                    sc = (squad_dx < 145.0f ? 68.0f : 34.0f) + focus_ratio * 240.0f;
                    break;
                case BossPower::Clone:
                    sc = active_clones >= ((e.phase2 || e.phase3) ? 2 : 1) ? -120.0f : (66.0f + focus_ratio * 210.0f);
                    break;
                case BossPower::Summoner:
                case BossPower::Necromancer:
                case BossPower::Splitter:
                    sc = nearby_allies < 5 ? 82.0f : nearby_allies < 12 ? 56.0f : 26.0f;
                    break;
                case BossPower::Vortex:
                    sc = 66.0f + (squad_dx < 190.0f ? 14.0f : 4.0f);
                    break;
                case BossPower::Charger:
                    sc = e.at_wall ? 54.0f : (62.0f + (boss_pos.y < WALL_TOP - 240.0f ? 18.0f : 0.0f));
                    break;
                case BossPower::Shockwave:
                    sc = 66.0f + (boss_pos.y > WALL_TOP - 320.0f ? 18.0f : 4.0f);
                    break;
                case BossPower::LaserSweep:
                    sc = 68.0f + (std::abs(boss_pos.x - VIRTUAL_W * 0.5f) < 160.0f ? 14.0f : 0.0f);
                    break;
                case BossPower::Meteor:
                case BossPower::Barrage:
                    sc = 70.0f + (e.phase2 ? 10.0f : 0.0f);
                    break;
                case BossPower::Enrage:
                    sc = !e.enraged ? (hp_ratio < 0.65f ? 95.0f : 28.0f) : 64.0f;
                    break;
                case BossPower::Count:
                    sc = -200.0f;
                    break;
                }
                if (e.power_cds[k] > 0.0f) sc -= 80.0f;
                if (sc > best_score) {
                    best_score = sc;
                    chosen_slot = k;
                }
            }
        }
        if (chosen_slot < 0) chosen_slot = e.power_cycle % g.power_count;
        e.power_cycle++;
        BossPower p = g.powers[static_cast<size_t>(chosen_slot)];
        // Per-power cooldown prevents spamming the same skill back-to-back while allowing smart reactive pacing.
        e.power_cds[chosen_slot] = (g.power_count <= 2 ? 4.2f : 6.8f) * phase_cd;
        e.power_timer = (e.mini_boss ? 4.2f : 3.4f) * phase_cd;

        // Phase 2 & Phase 3 Signature Combos: pair setup powers with a fast follow-up strike!
        if (!is_combo_followup && (e.phase2 || e.phase3) && g.power_count >= 2) {
            auto find_power = [&](BossPower target) {
                for (int k = 0; k < g.power_count; ++k) {
                    if (g.powers[static_cast<size_t>(k)] == target && e.power_cds[k] <= 0.5f) return k;
                }
                return -1;
            };
            int follow = -1;
            if (p == BossPower::Teleport) {
                follow = find_power(BossPower::Shockwave);
                if (follow < 0) follow = find_power(BossPower::LaserSweep);
                if (follow < 0) follow = find_power(BossPower::Meteor);
            } else if (p == BossPower::Clone || p == BossPower::Vortex) {
                follow = find_power(BossPower::Meteor);
                if (follow < 0) follow = find_power(BossPower::LaserSweep);
                if (follow < 0) follow = find_power(BossPower::Barrage);
            } else if (p == BossPower::EMP || p == BossPower::FrostNova) {
                follow = find_power(BossPower::Charger);
                if (follow < 0) follow = find_power(BossPower::Shockwave);
            }
            if (follow >= 0) {
                e.combo_next = follow;
                e.power_timer *= 0.58f;
            }
        }
        auto announce = [&](const char* label, Color col) {
            run.boss_casting = label;
            run.boss_casting_t = 1.5f;
            float_text(run, label, boss_pos + Vec2{0, -boss_r - 22}, col, 26.0f, 1.0f);
        };
        switch (p) {
        case BossPower::Charger:
            if (!e.at_wall) {
                e.telegraph_t = 1.0f;
                e.telegraph_kind = 1;
                e.telegraph_x = boss_pos.x;
                announce("BULL CHARGE!", Color{255, 115, 70, 255});
            } else {
                // Already at wall: slam shockwave instead!
                e.telegraph_t = 0.72f;
                e.telegraph_kind = 2;
                e.telegraph_x = boss_pos.x;
                announce("WALL CRUSH!", Color{255, 185, 70, 255});
            }
            break;
        case BossPower::Shockwave:
            e.telegraph_t = 0.75f;
            e.telegraph_kind = 2;
            e.telegraph_x = boss_pos.x;
            announce(e.phase2 ? "TRIPLE SEISMIC SLAM!" : "SEISMIC SLAM!", Color{255, 205, 80, 255});
            break;
        case BossPower::LaserSweep:
            e.telegraph_t = 0.82f;
            e.telegraph_kind = 3;
            e.telegraph_x = boss_pos.x;
            announce(e.phase2 ? "TWIN EYE BEAMS!" : "EYE BEAM!", Color{255, 90, 175, 255});
            break;
        case BossPower::Meteor:
            e.telegraph_t = 0.62f;
            e.telegraph_kind = 4;
            e.telegraph_x = boss_pos.x;
            announce("METEOR RAIN!", Color{255, 115, 55, 255});
            break;
        case BossPower::EMP:
            e.telegraph_t = 0.72f;
            e.telegraph_kind = 5;
            e.telegraph_x = boss_pos.x;
            announce("EMP OVERLOAD!", Color{95, 235, 255, 255});
            break;
        case BossPower::FrostNova:
            e.telegraph_t = 0.72f;
            e.telegraph_kind = 6;
            e.telegraph_x = boss_pos.x;
            announce("CRYO NOVA!", Color{140, 238, 255, 255});
            break;
        case BossPower::Teleport: {
            e.telegraph_t = 0.55f;
            e.telegraph_kind = 7;
            // Smartly blink to the least-defended flank away from squad & unjammed turrets!
            e.telegraph_x = smart_exposed_lane_x(run, boss_r + 36.0f, boss_pos.x);
            announce("PHASE BLINK!", Color{215, 120, 255, 255});
            break;
        }
        case BossPower::ArmorPlating:
            e.plate_timer = e.phase2 ? 4.4f : 3.6f;
            shockwave(run, boss_pos, boss_r * 0.5f, boss_r * 2.8f, 0.4f, Color{235, 200, 105, 220});
            c.game.sound.play(Sfx::WallHit, 0.7f, 1.35f);
            announce("IRONCLAD PLATES!", Color{235, 205, 120, 255});
            break;
        case BossPower::Clone: {
            int active_clones = 0;
            for (const auto& o : run.enemies)
                if (!o.dead && o.is_clone) active_clones++;
            int want = (e.phase2 || e.phase3) ? 2 : 1;
            int spawn_n = std::max(0, want - active_clones);
            if (spawn_n > 0) {
                for (int k = 0; k < spawn_n; ++k) {
                    Enemy cl = e;
                    cl.is_clone = true;
                    cl.entering = false;
                    cl.phase_invuln = 0.0f;
                    cl.telegraph_t = 0.0f;
                    cl.telegraph_kind = 0;
                    cl.shield_hp = cl.shield_max = 0.0f;
                    cl.hp = cl.max_hp = e.max_hp * 0.14f;
                    cl.decoy_life = 8.5f;
                    cl.power_timer = 1.6f;
                    float lane_x =
                        k == 0 ? (boss_pos.x < VIRTUAL_W * 0.5f ? VIRTUAL_W - 150.0f : 150.0f) : VIRTUAL_W * 0.5f;
                    cl.pos = {std::clamp(lane_x, boss_r + 16.0f, VIRTUAL_W - boss_r - 16.0f), boss_pos.y};
                    run.new_enemies.push_back(cl);
                    shockwave(run, cl.pos, boss_r * 0.3f, boss_r * 2.0f, 0.35f, Color{225, 130, 255, 210});
                }
                c.game.sound.play(Sfx::Zap, 0.7f, 0.9f);
                announce("MIRAGE CLONES!", Color{230, 145, 255, 255});
            }
            break;
        }
        case BossPower::Barrage: {
            // A salvo that walks across the deck, one gap wide enough to stand in.
            int count = e.phase3 ? 8 : e.phase2 ? 7 : 6;
            int gap = run.rng.range(1, count - 2);
            for (int k = 0; k < count; ++k) {
                if (k == gap || k == gap + 1) continue;
                HostileShot h = aimed_shot(
                    HostileKind::Venom, boss_pos,
                    50.0f + static_cast<float>(k) * (VIRTUAL_W - 100.0f) / static_cast<float>(count - 1), 2.0f);
                h.delay = 0.12f * static_cast<float>(k);
                launch_hostile(run, h);
            }
            c.game.sound.play(Sfx::Cannon, 0.55f, 0.7f);
            announce("VENOM BARRAGE!", Color{185, 245, 90, 255});
            break;
        }
        case BossPower::Vortex: {
            int vn = (e.phase2 || e.phase3) ? 2 : 1;
            for (int k = 0; k < vn; ++k) {
                float off = vn == 1 ? run.rng.uniform(-70, 70) : (k == 0 ? -135.0f : 135.0f);
                Vec2 vp{std::clamp(run.squad_x + off, 110.0f, VIRTUAL_W - 110.0f),
                        std::min(WALL_TOP - 165.0f, boss_pos.y + 160.0f)};
                run.zones.push_back({ZoneKind::Vortex, vp, 68.0f, 3.6f, 3.6f, 0.0f, run.rng.uniform(0, 100), true});
            }
            c.game.sound.play(Sfx::Zap, 0.55f, 0.65f);
            announce("VOID VORTEX!", Color{190, 110, 255, 255});
            break;
        }
        case BossPower::Shielded:
            if (e.shield_hp < e.max_hp * 0.14f) {
                e.shield_hp = e.shield_max = e.max_hp * (e.phase2 ? 0.24f : 0.20f);
                shockwave(run, boss_pos, boss_r * 0.5f, boss_r * 2.5f, 0.38f, Color{120, 210, 255, 220});
                c.game.sound.play(Sfx::Build, 0.65f, 1.3f);
                announce("AEGIS BARRIER!", Color{135, 220, 255, 255});
            }
            break;
        case BossPower::Summoner: {
            c.game.sound.play(Sfx::BossRoar, 0.7f, 1.15f);
            shockwave(run, boss_pos, boss_r, boss_r * 3.8f, 0.45f, Color{190, 120, 255, 210});
            int n = (e.mini_boss ? 4 : 6) + (e.phase2 ? 2 : 0);
            for (int k = 0; k < n; ++k) {
                EnemyType st = k % 3 == 0 ? EnemyType::Flyer : k % 3 == 1 ? EnemyType::Runner : EnemyType::Berserker;
                SpawnEvent ev{0, st, std::clamp(boss_pos.x + run.rng.uniform(-170, 170), 35.0f, VIRTUAL_W - 35.0f)};
                Enemy& spawned = spawn_enemy(run, ev);
                spawned.pos.y = boss_pos.y + run.rng.uniform(-20, 35);
            }
            announce("SUMMON HORDE!", Color{190, 120, 255, 255});
            break;
        }
        case BossPower::Necromancer: {
            c.game.sound.play(Sfx::BossRoar, 0.7f, 0.9f);
            shockwave(run, boss_pos, boss_r, boss_r * 4.0f, 0.5f, Color{110, 240, 195, 210});
            int n = (e.mini_boss ? 4 : 6) + (e.phase2 ? 2 : 0);
            for (int k = 0; k < n; ++k) {
                EnemyType st = k == 0 ? EnemyType::Healer : k % 2 == 0 ? EnemyType::Shielder : EnemyType::Runner;
                SpawnEvent ev{0, st, std::clamp(boss_pos.x + run.rng.uniform(-180, 180), 35.0f, VIRTUAL_W - 35.0f)};
                Enemy& spawned = spawn_enemy(run, ev);
                spawned.pos.y = boss_pos.y + run.rng.uniform(-25, 30);
                spawned.armor = std::max(spawned.armor, 0.25f);
            }
            announce("RISE OF THE DEAD!", Color{115, 245, 200, 255});
            break;
        }
        case BossPower::Healer: {
            // Channels healing wave to allies + self-mend (heavily reduced if burning or corroded!).
            float heal_scale = (e.burn_timer > 0.0f || e.corrode_timer > 0.0f) ? 0.25f : 1.0f;
            float self_heal = e.max_hp * (e.phase2 ? 0.055f : 0.04f) * heal_scale;
            e.hp = std::min(e.max_hp, e.hp + self_heal);
            shockwave(run, boss_pos, boss_r * 0.5f, 240.0f, 0.45f, Color{100, 245, 145, 210});
            g_grid.query(boss_pos, 240.0f, [&](int j) {
                auto& o = run.enemies[static_cast<size_t>(j)];
                if (!o.dead && j != idx && o.pos.distance_to(boss_pos) < 240.0f) {
                    o.hp = std::min(o.max_hp, o.hp + o.max_hp * 0.22f);
                }
            });
            announce(heal_scale < 0.5f ? "MEND (SEARED!)" : "REGENERATION PULSE!", Color{105, 245, 150, 255});
            break;
        }
        case BossPower::Splitter: {
            int n = e.phase2 ? 3 : 2;
            for (int k = 0; k < n; ++k) {
                SpawnEvent ev{0, EnemyType::Splitter,
                              std::clamp(boss_pos.x + static_cast<float>(k - 1) * 95.0f, 45.0f, VIRTUAL_W - 45.0f)};
                Enemy& spawned = spawn_enemy(run, ev);
                spawned.pos.y = boss_pos.y + 30.0f;
            }
            shockwave(run, boss_pos, boss_r * 0.5f, boss_r * 2.5f, 0.35f, Color{245, 165, 70, 210});
            announce("BROOD SPLIT!", Color{245, 165, 70, 255});
            break;
        }
        case BossPower::Enrage:
            if (!e.enraged) {
                e.enraged = true;
                c.game.sound.play(Sfx::BossRoar, 1.0f, 0.8f);
                add_shake(run, 16.0f);
                run.banner = {"ENRAGED!", g.name, Color{255, 60, 40, 255}, 1.6f, 1.6f};
            } else {
                // Already enraged: unleash a furious seismic stomp!
                e.telegraph_t = 0.65f;
                e.telegraph_kind = 2;
                e.telegraph_x = boss_pos.x;
                announce("FURY STOMP!", Color{255, 75, 50, 255});
            }
            break;
        case BossPower::Count:
            break;
        }
        e.telegraph_t *= windup_scale;
    }

    if (e.dash > 0.0f && run.rng.chance(dt * 30.0f)) {
        particle(run, boss_pos + Vec2{run.rng.uniform(-boss_r, boss_r), boss_r * 0.8f}, {0, -40}, 0.6f, 14.0f, 34.0f,
                 Color{150, 130, 110, 150}, PSmoke, 1.5f);
        add_shake(run, 3.0f);
    }
    if (g.has(BossPower::Healer)) {
        g_grid.query(boss_pos, 220.0f, [&](int j) {
            auto& o = run.enemies[static_cast<size_t>(j)];
            if (o.dead || j == idx) return;
            if (o.pos.distance_to(boss_pos) < 220.0f) o.hp = std::min(o.max_hp, o.hp + o.max_hp * 0.04f * dt);
        });
        if (run.rng.chance(dt * 8.0f)) {
            float a = run.rng.uniform(0, 2 * PI);
            additive_particle(run, boss_pos + Vec2{std::cos(a), std::sin(a)} * 200.0f, {0, -30}, 0.6f, 6.0f, 2.0f,
                              Color{120, 255, 140, 255}, PGlow, 1.0f);
        }
    }
    if (g.has(BossPower::Enrage) && !e.enraged && e.hp < e.max_hp * 0.45f) {
        e.enraged = true;
        c.game.sound.play(Sfx::BossRoar, 1.0f, 0.8f);
        add_shake(run, 18.0f);
        run.banner = {"ENRAGED!", g.name, Color{255, 60, 40, 255}, 1.6f, 1.6f};
    }
}

void update_boss_hazards(Ctx& c, float dt) {
    auto& run = c.run;
    for (auto& w : run.boss_waves) {
        if (!w.alive) continue;
        w.pos.y += w.speed * dt;
        if (run.rng.chance(dt * 28.0f)) {
            particle(run, w.pos + Vec2{run.rng.uniform(-w.width * 0.5f, w.width * 0.5f), 0}, {0, -40}, 0.35f, 8.0f,
                     2.0f, w.color, PGlow, 2.0f);
        }
        if (w.pos.y >= WALL_TOP) {
            w.alive = false;
            damage_wall(c, w.damage, {w.pos.x, WALL_TOP});
            if (hurt_squad(c, w.pos.x, w.width * 0.5f, 0.18f) == 0 &&
                std::abs(w.pos.x - run.squad_x) < w.width * 0.5f + 230.0f) {
                reward_dodge(c);
            }
            add_shake(run, 10.0f);
            shockwave(run, {w.pos.x, WALL_TOP}, 20.0f, 120.0f, 0.3f, w.color);
            c.game.sound.play(Sfx::WallHit, 0.7f, 0.7f);
        }
    }
    std::erase_if(run.boss_waves, [](const BossWave& w) { return !w.alive; });

    for (auto& b : run.boss_beams) {
        if (!b.alive) continue;
        b.t += dt;
        b.angle += b.sweep_dir * 0.65f * dt;
        float dy = WALL_TOP - b.origin.y;
        if (dy > 10.0f && std::sin(b.angle) > 0.1f) {
            float hit_x = b.origin.x + dy / std::tan(b.angle);
            if (hit_x >= 0.0f && hit_x <= VIRTUAL_W) {
                damage_wall(c, b.dps * dt, {hit_x, WALL_TOP});
                b.squad_tick -= dt;
                if (b.squad_tick <= 0.0f) {
                    b.squad_tick = 0.22f;
                    hurt_squad(c, hit_x, 30.0f, 0.12f);
                }
                if (run.rng.chance(dt * 24.0f)) {
                    additive_particle(run, {hit_x, WALL_TOP}, {run.rng.uniform(-70, 70), run.rng.uniform(-90, -20)},
                                      0.25f, 7.0f, 1.5f, b.color, PGlow, 2.0f);
                }
            }
        }
        if (b.t >= b.duration) b.alive = false;
    }
    std::erase_if(run.boss_beams, [](const BossBeam& b) { return !b.alive; });

    // Boss Meteor / Ice Lance skyfall strikes!
    for (auto& m : run.boss_meteors) {
        if (!m.alive) continue;
        m.t += dt;
        if (m.t >= m.duration) {
            m.alive = false;
            explosion_fx(run, m.target, m.radius, m.color);
            add_shake(run, 11.0f);
            c.game.sound.play(m.frost ? Sfx::IceBreak : Sfx::Explosion, 0.75f, 0.85f);
            if (m.target.y > WALL_BOTTOM) {
                damage_wall(c, m.damage * 0.5f, {m.target.x, WALL_TOP});
                if (hurt_squad(c, m.target.x, m.radius, 0.3f) == 0 &&
                    std::abs(m.target.x - run.squad_x) < m.radius + 230.0f) {
                    reward_dodge(c);
                }
            } else if (m.target.y >= WALL_TOP - m.radius * 1.15f) {
                damage_wall(c, m.damage, {m.target.x, WALL_TOP});
            }
        }
    }
    std::erase_if(run.boss_meteors, [](const BossMeteor& m) { return !m.alive; });

    // Traveling EMP Disruptor Bolts aimed at wall turrets!
    for (auto& eb : run.emp_bolts) {
        if (!eb.alive) continue;
        Vec2 d = eb.target - eb.pos;
        float dist = d.length();
        if (dist <= eb.speed * dt + 10.0f) {
            eb.alive = false;
            if (eb.slot >= 0 && eb.slot < TURRET_SLOTS) {
                auto& t = run.turrets[static_cast<size_t>(eb.slot)];
                if (t.type != TurretType::None) {
                    t.jam_timer = std::max(t.jam_timer, eb.jam_duration);
                    float_text(run, "JAMMED!", eb.target + Vec2{0, -40}, eb.color, 22.0f, 0.9f);
                } else {
                    damage_wall(c, 16.0f * wall_damage_mult(run), eb.target);
                }
            }
            shockwave(run, eb.target, 12.0f, 65.0f, 0.28f, eb.color);
            burst(run, eb.target, 10, eb.color, 180.0f, 4.0f, PStar, 0.35f);
            c.game.sound.play(Sfx::Zap, 0.55f, 1.3f);
        } else {
            eb.pos += d * (eb.speed * dt / dist);
            if (run.rng.chance(dt * 26.0f)) {
                additive_particle(run, eb.pos, {run.rng.uniform(-30, 30), run.rng.uniform(-30, 30)}, 0.18f, 6.0f, 1.5f,
                                  eb.color, PGlow, 2.0f);
            }
        }
    }
    std::erase_if(run.emp_bolts, [](const EmpBolt& eb) { return !eb.alive; });
}

// Moves a boss: it holds at range, creeping closer as it weakens, except when it assaults the
// wall. A fight that drags on ends with it walking in for good.
void drive_boss(Ctx& c, Enemy& e, float dt) {
    auto& run = c.run;
    float stop = WALL_TOP - e.radius * 0.55f;
    float slow = e.slow_timer > 0.0f ? 0.5f + 0.5f * e.slow_factor : 1.0f;
    const BossGenome& g = e.mini_boss ? run.mini_boss : run.boss;
    e.exposed_t = std::max(0.0f, e.exposed_t - dt);
    if (run.collapse_t >= 0.0f) {
        e.pos.y += 220.0f * dt;
        return;
    }
    float hold = e.phase3 ? 560.0f : e.phase2 ? 470.0f : e.mini_boss && e.hp < e.max_hp * 0.5f ? 470.0f : 370.0f;
    float patience = e.mini_boss ? 32.0f : 50.0f;
    if (e.fight_t > patience) hold += (e.fight_t - patience) * 26.0f;
    e.assault_t += dt;
    if (e.assault == 1) {
        float run_up = std::min(1.0f, e.assault_t / 0.25f);
        e.pos.y += 720.0f * run_up * slow * dt;
        e.pos.x += std::clamp(e.telegraph_x - e.pos.x, -420.0f * dt, 420.0f * dt);
        for (int k = 0; k < 2; ++k)
            particle(run, e.pos + Vec2{run.rng.uniform(-e.radius, e.radius) * 0.8f, -e.radius * 0.4f}, {0, -60}, 0.5f,
                     14.0f, 38.0f, Color{170, 150, 128, 170}, PSmoke, 1.5f);
        if (e.pos.y < stop) return;
        e.pos.y = stop;
        e.assault = 2;
        e.assault_t = 0.0f;
        e.exposed_t = e.phase3 ? 1.7f : 2.3f;
        run.tally.assaults++;
        damage_wall(c, std::min(75.0f * wall_damage_mult(run), run.stats.wall_max * (e.mini_boss ? 0.06f : 0.09f)),
                    {e.pos.x, WALL_TOP});
        if (hurt_squad(c, e.pos.x, e.radius * 1.15f, e.mini_boss ? 0.12f : 0.18f) == 0) {
            learn_dodge(run, e.pos.x);
            reward_dodge(c);
        }
        add_shake(run, 20.0f);
        run.zoom_kick = std::max(run.zoom_kick, 0.6f);
        run.hitstop = std::max(run.hitstop, 0.05f);
        shockwave(run, {e.pos.x, WALL_TOP}, 24.0f, 230.0f, 0.45f, with_alpha(g.accent, 0.9f));
        for (int k = 0; k < 14; ++k)
            gib(run, {e.pos.x + run.rng.uniform(-70, 70), WALL_TOP}, run.theme.stone, 5.0f, 260.0f, 380.0f, 0.9f);
        c.game.sound.play(Sfx::BigExplosion, 0.9f, 0.8f);
        float_text(run, "EXPOSED!", e.pos + Vec2{0, -e.radius - 24}, Color{255, 236, 130, 255}, 34.0f, 1.3f);
        return;
    }
    if (e.assault == 2) {
        if (e.exposed_t <= 0.0f) {
            e.assault = 3;
            e.assault_t = 0.0f;
            c.game.sound.play(Sfx::BossRoar, 0.5f, 1.5f);
        }
        return;
    }
    if (hold >= stop) {
        e.assault = 0;
        e.pos.y += 90.0f * slow * dt;
        if (e.pos.y >= stop) {
            e.pos.y = stop;
            e.at_wall = true;
        }
        return;
    }
    float pace = e.assault == 3 ? 560.0f : 85.0f * slow;
    float dy = hold - e.pos.y;
    e.pos.y += std::clamp(dy, -pace * dt, pace * dt);
    if (e.assault == 3 && std::abs(dy) < 14.0f) e.assault = 0;
}

void update_strikes(Ctx& c, float dt) {
    auto& run = c.run;
    run.dodge_cd = std::max(0.0f, run.dodge_cd - dt);
    run.web_t = std::max(0.0f, run.web_t - dt);
    run.squad_hit_t = std::max(0.0f, run.squad_hit_t - dt);
    for (auto& s : run.strikes) {
        s.delay -= dt;
        if (s.delay > 0.0f) continue;
        s.t += dt;
        if (s.tracks && s.t < s.warn * 0.6f) s.x += (run.squad_x - s.x) * std::min(1.0f, dt * 7.0f);
        if (s.t < s.warn) continue;
        s.alive = false;
        float wall_dmg = 18.0f * wall_damage_mult(run);
        damage_wall(c, wall_dmg, {s.x, WALL_TOP});
        int lost = hurt_squad(c, s.x, s.half, s.web ? 0.05f : run.strike_loss);
        if (lost > 0 && s.web) {
            run.web_t = 1.7f;
            float_text(run, "WEBBED!", {run.squad_x, SQUAD_Y - 84}, Color{235, 240, 255, 255}, 30.0f, 1.0f);
        }
        if (lost == 0 && std::abs(s.x - run.squad_x) < s.half + 230.0f) {
            learn_dodge(run, s.x);
            reward_dodge(c);
        }
        add_shake(run, 9.0f);
        c.game.sound.play(Sfx::Explosion, 0.7f, run.rng.uniform(0.75f, 0.9f));
        int columns = std::max(2, static_cast<int>(s.half / 26.0f));
        for (int k = 0; k < columns; ++k) {
            float px = s.x - s.half + (static_cast<float>(k) + 0.5f) * s.half * 2.0f / static_cast<float>(columns);
            additive_particle(run, {px, SQUAD_Y + 20}, {0, -240}, 0.42f, 34.0f, 10.0f, run.strike_color, PFire, 1.5f);
            spark_streak(run, {px, SQUAD_Y + 20}, {run.rng.uniform(-120, 120), run.rng.uniform(-620, -320)}, 0.4f, 4.0f,
                         brighten(run.strike_color, 0.4f));
            gib(run, {px, SQUAD_Y + 24}, Color{84, 76, 70, 255}, 3.6f, 160.0f, 320.0f, 0.8f);
        }
    }
    std::erase_if(run.strikes, [](const DeckStrike& s) { return !s.alive; });
}

// Ranged enemies take turns: they wind up in plain sight, and only so many may have a shot out.
void throw_at_squad(Ctx& c, Enemy& e, float dt) {
    auto& run = c.run;
    Thrower th = thrower_for(e.type);
    if (th.kind == HostileKind::Count || e.at_wall || e.burrowed || e.phase_ghost_t > 0.0f) return;
    if (e.cast_t > 0.0f) {
        e.cast_t -= dt;
        additive_particle(run, e.pos + Vec2{run.rng.uniform(-e.radius, e.radius), -e.radius}, {0, 40}, 0.18f, 6.0f,
                          2.0f, hostile_def(th.kind).glow, PGlow, 2.0f);
        if (e.cast_t > 0.0f) return;
        HostileShot h = aimed_shot(th.kind, e.pos + Vec2{0, e.radius * 0.3f},
                                   read_squad(run, 1) + run.rng.uniform(-45, 45), th.flight);
        h.seek = th.seek;
        h.bow = th.kind == HostileKind::Axe || th.kind == HostileKind::Blade ? run.rng.uniform(-130, 130) : 0.0f;
        h.minor = true;
        launch_hostile(run, h);
        c.game.sound.play(Sfx::Hit, 0.4f, 0.7f);
        return;
    }
    e.throw_t -= dt;
    if (e.throw_t > 0.0f || e.pos.y < HUD_TOP + 60.0f || e.pos.y > WALL_TOP - 260.0f) return;
    auto d = difficulty_for(run);
    int out = 0;
    for (const auto& h : run.hostiles) out += h.minor ? 1 : 0;
    for (const auto& o : run.enemies) out += !o.dead && o.type != EnemyType::Boss && o.cast_t > 0.0f ? 1 : 0;
    if (out >= throw_allowance(d.stage, d.wave, static_cast<int>(run.difficulty))) {
        e.throw_t = run.rng.uniform(0.6f, 1.6f);
        return;
    }
    e.throw_t = th.cooldown * run.rng.uniform(0.85f, 1.3f);
    e.cast_t = 0.6f;
}

void update_enemies(Ctx& c, float dt) {
    auto& run = c.run;
    float wall_sound = 0.0f;

    // First clear per-frame warlord buff and apply active Warlord aura rings.
    for (auto& e : run.enemies) e.warlord_buff = std::max(0.0f, e.warlord_buff - dt * 2.5f);
    for (int i = 0; i < static_cast<int>(run.enemies.size()); ++i) {
        const auto& w = run.enemies[static_cast<size_t>(i)];
        if (w.dead || w.type != EnemyType::Warlord || w.freeze_timer > 0.0f) continue;
        g_grid.query(w.pos, 195.0f, [&](int j) {
            auto& o = run.enemies[static_cast<size_t>(j)];
            if (!o.dead && j != i && o.type != EnemyType::Barrel && o.pos.distance_to(w.pos) < 195.0f) {
                o.warlord_buff = 0.5f;
            }
        });
    }

    for (int i = 0; i < static_cast<int>(run.enemies.size()); ++i) {
        auto& e = run.enemies[static_cast<size_t>(i)];
        if (e.dead) continue;
        e.anim += dt;
        e.flash = std::max(0.0f, e.flash - dt);
        e.shield_flash = std::max(0.0f, e.shield_flash - dt);
        e.phase_invuln = std::max(0.0f, e.phase_invuln - dt);
        e.freeze_immune = std::max(0.0f, e.freeze_immune - dt);
        e.plate_timer = std::max(0.0f, e.plate_timer - dt);
        e.phase_ghost_t = std::max(0.0f, e.phase_ghost_t - dt);
        e.soul_shield_t = std::max(0.0f, e.soul_shield_t - dt);
        e.rift_cd = std::max(0.0f, e.rift_cd - dt);
        e.recent_dmg *= std::exp(-1.25f * dt);
        if (e.type == EnemyType::Boss && !e.is_clone) {
            bool capstone = !e.mini_boss && (run.stage == 10 || run.stage == 15 || run.stage == 20);
            // Bosses shrug off what holds the horde, and nothing holds one that is charging.
            bool charging = e.assault == 1 || (e.telegraph_kind == 1 && e.telegraph_t > 0.0f);
            float shrug = charging ? 99.0f : 1.5f * dt;
            e.freeze_timer = std::max(0.0f, e.freeze_timer - shrug);
            e.charm = std::max(0.0f, e.charm - shrug);
            e.heat = std::max(0.0f, e.heat - dt / boss_min_seconds(e.mini_boss, capstone, run.difficulty));
        }
        if (e.entering && e.type == EnemyType::Boss) {
            update_boss(c, i, dt);
            continue;
        }
        if (e.slow_timer > 0.0f) {
            e.slow_timer -= dt;
            if (e.slow_timer <= 0.0f) e.slow_factor = 1.0f;
        }
        if (e.corrode_timer > 0.0f) e.corrode_timer -= dt;
        if (e.burn_timer > 0.0f) {
            e.burn_timer -= dt;
            float b_dmg = e.burn_dps * dt;
            if (e.type == EnemyType::Boss && !e.is_clone) b_dmg = std::min(b_dmg, e.max_hp * 0.015f * dt);
            if (e.phase_invuln <= 0.0f) {
                if (e.type == EnemyType::Boss && !e.mini_boss && !e.is_clone) {
                    if (!e.phase2 && e.hp - b_dmg <= e.max_hp * 0.5f) {
                        e.hp = e.max_hp * 0.5f;
                        trigger_boss_phase(c, e, false);
                        continue;
                    }
                    bool has_p3 = boss_has_final_phase(run);
                    if (has_p3 && e.phase2 && !e.phase3 && e.hp - b_dmg <= e.max_hp * 0.25f) {
                        e.hp = e.max_hp * 0.25f;
                        trigger_boss_phase(c, e, true);
                        continue;
                    }
                }
                e.hp -= b_dmg;
                run.tally.damage_dealt += b_dmg;
            }
            if (run.rng.chance(dt * 10.0f)) {
                particle(run, e.pos + Vec2{run.rng.uniform(-e.radius, e.radius) * 0.6f, -e.radius * 0.3f}, {0, -60},
                         0.45f, e.radius * 0.5f, 2.0f, Color{255, 150, 50, 230}, PFire, 1.0f);
            }
            if (e.hp <= 0.0f) {
                kill_enemy(c, i);
                continue;
            }
        } else if (run.mod == WaveMod::Regenerating && e.type != EnemyType::Barrel && e.hp < e.max_hp) {
            e.hp = std::min(e.max_hp, e.hp + e.max_hp * 0.025f * dt);
        }
        if (e.freeze_timer > 0.0f) {
            e.freeze_timer -= dt;
            e.knock *= std::exp(-10.0f * dt);
            continue;
        }
        if (e.broken_t > 0.0f) {
            e.knock = 0.0f;
            update_boss(c, i, dt);
            continue;
        }
        if (e.charm > 0.0f) {
            e.charm -= dt;
            e.knock *= std::exp(-10.0f * dt);
            continue;
        }

        // Smart Burrower AI: reactively dives underground under burst fire & flanks away from squad!
        if (e.type == EnemyType::Burrower && !e.at_wall && e.pos.y > HUD_TOP + 60.0f && e.pos.y < WALL_TOP - 150.0f) {
            e.burrow_timer -= dt;
            bool reactive_dive = !e.burrowed && e.recent_dmg > e.max_hp * 0.16f && e.burrow_timer < 1.8f;
            if (e.burrow_timer <= 0.0f || reactive_dive) {
                e.burrowed = !e.burrowed;
                e.burrow_timer = e.burrowed ? 1.55f : 3.2f;
                if (e.burrowed) e.ai_target_x = smart_exposed_lane_x(run, 42.0f, e.pos.x);
                burst(run, e.pos, 8, Color{140, 110, 74, 255}, 150.0f, 5.0f, PDisc, 0.45f);
            }
            if (e.burrowed) {
                float dx = e.ai_target_x - e.pos.x;
                if (std::abs(dx) > 10.0f) {
                    e.pos.x = std::clamp(e.pos.x + std::clamp(dx, -72.0f * dt, 72.0f * dt), 32.0f, VIRTUAL_W - 32.0f);
                }
                if (run.rng.chance(dt * 18.0f)) {
                    particle(run, e.pos, {run.rng.uniform(-30, 30), -20}, 0.35f, 6.0f, 12.0f, Color{110, 88, 60, 160},
                             PSmoke, 2.0f);
                }
            }
        } else if (e.burrowed) {
            e.burrowed = false;
        }

        // Smart Phantom AI: reactively phase-blinks OUT of incoming focus fire onto the most exposed flank!
        if (e.type == EnemyType::Phantom && !e.at_wall && e.pos.y > HUD_TOP + 55.0f && e.pos.y < WALL_TOP - 115.0f) {
            e.phase_blink_t -= dt;
            bool danger_blink = e.recent_dmg > e.max_hp * 0.14f && e.phase_blink_t < 1.35f;
            if (e.phase_blink_t <= 0.0f || danger_blink) {
                e.phase_blink_t = run.rng.uniform(2.7f, 3.6f);
                e.phase_ghost_t = 0.44f;
                burst(run, e.pos, 7, Color{175, 115, 255, 255}, 160.0f, 4.5f, PStar, 0.35f);
                float exposed = smart_exposed_lane_x(run, 44.0f, e.pos.x);
                float step = std::clamp(exposed - e.pos.x, -135.0f, 135.0f);
                if (std::abs(step) < 42.0f) step = (e.pos.x < run.squad_x ? -1.0f : 1.0f) * 80.0f;
                e.pos.x = std::clamp(e.pos.x + step, 36.0f, VIRTUAL_W - 36.0f);
                e.pos.y = std::min(WALL_TOP - 90.0f, e.pos.y + 52.0f);
                shockwave(run, e.pos, 8.0f, 36.0f, 0.22f, Color{190, 130, 255, 200});
            }
        }

        throw_at_squad(c, e, dt);
        if (e.type != EnemyType::Boss) e.dash = std::max(0.0f, e.dash - dt);
        // A wounded berserker throws itself across the last stretch.
        if (e.type == EnemyType::Berserker && !e.leapt && !e.at_wall && e.hp < e.max_hp * 0.6f &&
            e.pos.y > WALL_TOP - 330.0f) {
            e.leapt = true;
            e.dash = 0.45f;
            float_text(run, "RAGE!", e.pos + Vec2{0, -e.radius - 14}, Color{255, 110, 80, 255}, 22.0f, 0.7f);
            shockwave(run, e.pos, 10.0f, 60.0f, 0.25f, Color{255, 90, 60, 210});
        }
        // Half the runners break off to find an open lane instead of queueing for the guns.
        if (e.type == EnemyType::Runner && !e.at_wall && e.wobble_seed < 50.0f && e.pos.y > HUD_TOP + 70.0f &&
            e.pos.y < WALL_TOP - 120.0f) {
            e.ai_rethink_t -= dt;
            if (e.ai_rethink_t <= 0.0f) {
                e.ai_rethink_t = 0.8f;
                e.ai_target_x = std::abs(e.pos.x - run.squad_x) < 130.0f
                                    ? smart_exposed_lane_x(run, 40.0f, e.pos.x) + (e.wobble_seed - 25.0f) * 2.4f
                                    : e.pos.x;
            }
            e.pos.x += std::clamp(e.ai_target_x - e.pos.x, -64.0f * dt, 64.0f * dt);
        }

        // Berserker grows faster and deadlier as its health drops.
        float berserk_k = e.type == EnemyType::Berserker ? std::clamp(1.0f - e.hp / e.max_hp, 0.0f, 1.0f) : 0.0f;
        float exploder_rush = (e.type == EnemyType::Exploder && e.pos.y > WALL_TOP - 230.0f) ? 1.18f : 1.0f;
        float speed = e.speed * (e.slow_timer > 0.0f ? e.slow_factor : 1.0f) * (e.dash > 0.0f ? 6.0f : 1.0f) *
                      (e.enraged ? 1.45f : 1.0f) * (e.warlord_buff > 0.0f ? 1.25f : 1.0f) *
                      (e.burrowed ? 1.65f : 1.0f) * (1.0f + berserk_k * 0.95f) * exploder_rush *
                      (e.rally_t > 0.0f ? 1.75f : 1.0f) * (e.cast_t > 0.0f ? 0.25f : 1.0f);
        e.rally_t = std::max(0.0f, e.rally_t - dt);
        e.pos.y -= e.knock * dt * 6.0f;
        // Footing comes back slower than a foe walks, so rapid fire can stagger but never pin it.
        e.shoved = std::max(0.0f, e.shoved - e.speed * 0.55f * dt);
        e.knock *= std::exp(-10.0f * dt);
        float stop_line = run.collapse_t > 0.5f ? VIRTUAL_H + 200.0f : WALL_TOP - e.radius * 0.55f;
        e.hurt = std::max(0.0f, e.hurt - dt * 5.0f);

        // Tactical lateral kiting helper for backline casters (Spitter, Disruptor, Necromancer).
        auto kite_caster = [&](float spd) {
            e.ai_rethink_t -= dt;
            if (e.ai_rethink_t <= 0.0f) {
                e.ai_rethink_t = 0.7f;
                if (e.recent_dmg > e.max_hp * 0.06f || std::abs(e.pos.x - run.squad_x) < 120.0f) {
                    e.ai_target_x = smart_exposed_lane_x(run, 48.0f, e.pos.x);
                }
            }
            float dx = e.ai_target_x - e.pos.x;
            float eff_spd = spd * (e.slow_timer > 0.0f ? e.slow_factor : 1.0f);
            if (std::abs(dx) > 8.0f) {
                e.pos.x = std::clamp(e.pos.x + std::clamp(dx, -eff_spd * dt, eff_spd * dt), 34.0f, VIRTUAL_W - 34.0f);
            }
        };

        if (e.type == EnemyType::Spitter && e.pos.y >= e.stop_y) {
            kite_caster(34.0f);
            e.action_timer -= dt;
            if (e.action_timer <= 0.0f) {
                e.action_timer = 2.6f;
                // Spitters lob over the wall at where the squad is heading, not where it stands.
                Vec2 from = e.pos + Vec2{0, e.radius * 0.5f};
                float lead = std::clamp((run.squad_target_x - run.squad_x) * 1.2f, -120.0f, 120.0f);
                Vec2 target{std::clamp(run.squad_x + lead + run.rng.uniform(-70, 70), 40.0f, VIRTUAL_W - 40.0f),
                            SQUAD_Y};
                HostileShot h = aimed_shot(HostileKind::Venom, from, target.x, 2.0f);
                h.bow = run.rng.uniform(-60, 60);
                h.minor = true;
                launch_hostile(run, h);
            }
        } else if (e.type == EnemyType::Disruptor && e.pos.y >= e.stop_y) {
            // EMP Saboteur kites out of direct squad fire and jams highest-priority active turrets!
            kite_caster(42.0f);
            e.action_timer -= dt;
            if (e.action_timer <= 0.0f) {
                e.action_timer = 4.4f;
                fire_emp_at_turret(c, e.pos + Vec2{0, e.radius * 0.4f}, 3.4f, Color{90, 235, 255, 255}, 1);
            }
        } else if (e.type == EnemyType::Necromancer && e.pos.y >= e.stop_y) {
            // Bone Acolyte kites away from squad focus fire and raises skeleton bodyguards between itself & squad!
            kite_caster(36.0f);
            e.action_timer -= dt;
            if (e.action_timer <= 0.0f) {
                e.action_timer = 4.6f;
                shockwave(run, e.pos, e.radius * 0.5f, 110.0f, 0.35f, Color{115, 245, 195, 190});
                float guard_bias = std::clamp((run.squad_x - e.pos.x) * 0.25f, -34.0f, 34.0f);
                for (int k = 0; k < 2; ++k) {
                    Enemy skel;
                    skel.type = EnemyType::Runner;
                    skel.pos = {std::clamp(e.pos.x + guard_bias + (k == 0 ? -28.0f : 28.0f), 32.0f, VIRTUAL_W - 32.0f),
                                e.pos.y + 30.0f};
                    skel.hp = skel.max_hp = e.max_hp * 0.24f;
                    skel.speed =
                        base_stats(EnemyType::Runner).speed * 0.92f * difficulty_spec(run.difficulty).speed_mult;
                    skel.radius = 14.0f;
                    skel.armor = 0.20f;
                    skel.wall_dps = 2.5f * wall_damage_mult(run);
                    skel.xp = 0;
                    skel.coins = 0;
                    skel.wobble_seed = run.rng.uniform(0, 100);
                    run.new_enemies.push_back(skel);
                    burst(run, skel.pos, 5, Color{115, 245, 195, 255}, 140.0f, 4.0f, PStar, 0.3f);
                }
            }
        } else if (e.type == EnemyType::Healer && e.pos.y >= e.stop_y) {
            // Smart Healer AI: actively shadows highest-priority wounded allies (Boss > Juggernaut > Brute > Warlord)!
            e.ai_rethink_t -= dt;
            if (e.ai_rethink_t <= 0.0f) {
                e.ai_rethink_t = 0.55f;
                float best_prio = -1.0f;
                float want_x = e.pos.x;
                g_grid.query(e.pos, 320.0f, [&](int j) {
                    const auto& o = run.enemies[static_cast<size_t>(j)];
                    if (o.dead || j == i || o.type == EnemyType::Barrel || o.is_clone) return;
                    float missing = 1.0f - (o.hp / std::max(1.0f, o.max_hp));
                    float role = o.type == EnemyType::Boss         ? 5.0f
                                 : o.type == EnemyType::Juggernaut ? 3.2f
                                 : o.type == EnemyType::Brute      ? 2.5f
                                 : o.type == EnemyType::Warlord    ? 2.4f
                                                                   : 1.0f;
                    float prio = role * (0.25f + missing * 2.5f);
                    if (prio > best_prio) {
                        best_prio = prio;
                        want_x = o.pos.x;
                    }
                });
                e.ai_target_x = want_x;
            }
            float hdx = e.ai_target_x - e.pos.x;
            if (std::abs(hdx) > 14.0f) {
                float hspd = 46.0f * (e.slow_timer > 0.0f ? e.slow_factor : 1.0f);
                e.pos.x = std::clamp(e.pos.x + std::clamp(hdx, -hspd * dt, hspd * dt), 34.0f, VIRTUAL_W - 34.0f);
            }
            e.action_timer -= dt;
            if (e.action_timer <= 0.0f) {
                e.action_timer = 2.8f;
                struct HealCand {
                    int idx;
                    float prio;
                };
                std::vector<HealCand> targets;
                g_grid.query(e.pos, 205.0f, [&](int j) {
                    const auto& o = run.enemies[static_cast<size_t>(j)];
                    if (o.dead || j == i || o.type == EnemyType::Barrel || o.hp >= o.max_hp) return;
                    if (o.pos.distance_to(e.pos) < 205.0f) {
                        float missing = 1.0f - (o.hp / std::max(1.0f, o.max_hp));
                        float role = o.type == EnemyType::Boss         ? 4.0f
                                     : o.type == EnemyType::Juggernaut ? 2.8f
                                     : o.type == EnemyType::Brute      ? 2.2f
                                                                       : 1.0f;
                        targets.push_back({j, role * (0.3f + missing * 2.0f)});
                    }
                });
                std::ranges::sort(targets, [](const HealCand& a, const HealCand& b) { return a.prio > b.prio; });
                int healed = 0;
                for (const auto& tc : targets) {
                    if (healed >= 5) break;
                    auto& o = run.enemies[static_cast<size_t>(tc.idx)];
                    float pct = o.type == EnemyType::Boss ? 0.035f : 0.14f;
                    o.hp = std::min(o.max_hp, o.hp + o.max_hp * pct);
                    healed++;
                    Bolt hb;
                    hb.points = {e.pos, o.pos};
                    hb.color = Color{90, 255, 155, 255};
                    hb.width = 4.0f;
                    hb.life = hb.max_life = 0.28f;
                    run.bolts.push_back(std::move(hb));
                }
                if (healed > 0) shockwave(run, e.pos, e.radius * 0.5f, 185.0f, 0.35f, Color{90, 255, 150, 140});
            }
        } else if (e.type == EnemyType::Boss && !e.is_clone && !e.at_wall) {
            drive_boss(c, e, dt);
        } else if (!e.at_wall) {
            e.pos.y += speed * dt;
            float sway = e.type == EnemyType::Flyer ? 75.0f : 14.0f;
            float freq = e.type == EnemyType::Flyer ? 3.1f : 1.7f;
            e.pos.x += std::sin(run.time * freq + e.wobble_seed) * sway * dt;

            // Tactical Role-Based Lateral Steering for advancing units!
            if (e.type == EnemyType::Shielder || e.type == EnemyType::Juggernaut) {
                // Vanguard Cover AI: align in front of nearby high-value casters OR intercept player's squad lane!
                e.ai_rethink_t -= dt;
                if (e.ai_rethink_t <= 0.0f) {
                    e.ai_rethink_t = 0.6f;
                    float guard_x = run.squad_x;
                    float best_d = 195.0f;
                    g_grid.query(e.pos, 195.0f, [&](int j) {
                        const auto& o = run.enemies[static_cast<size_t>(j)];
                        if (o.dead || j == i) return;
                        bool vip = o.type == EnemyType::Boss || o.type == EnemyType::Healer ||
                                   o.type == EnemyType::Necromancer || o.type == EnemyType::Disruptor ||
                                   o.type == EnemyType::Spitter || o.type == EnemyType::Warlord;
                        if (vip && o.pos.y < e.pos.y + 15.0f) {
                            float d = o.pos.distance_to(e.pos);
                            if (d < best_d) {
                                best_d = d;
                                guard_x = o.pos.x;
                            }
                        }
                    });
                    e.ai_target_x = guard_x;
                }
                float dx = e.ai_target_x - e.pos.x;
                float steer =
                    (e.type == EnemyType::Shielder ? 34.0f : 24.0f) * (e.slow_timer > 0.0f ? e.slow_factor : 1.0f);
                if (std::abs(dx) > 12.0f) e.pos.x += std::clamp(dx, -steer * dt, steer * dt);
            } else if (e.type == EnemyType::Exploder || e.type == EnemyType::Flyer) {
                // Flankers actively steer away from the squad's main firing lane toward exposed wall segments!
                e.ai_rethink_t -= dt;
                if (e.ai_rethink_t <= 0.0f) {
                    e.ai_rethink_t = 0.65f;
                    e.ai_target_x = smart_exposed_lane_x(run, 44.0f, e.pos.x);
                }
                float dx = e.ai_target_x - e.pos.x;
                float steer =
                    (e.type == EnemyType::Flyer ? 56.0f : 38.0f) * (e.slow_timer > 0.0f ? e.slow_factor : 1.0f);
                if (std::abs(dx) > 14.0f) e.pos.x += std::clamp(dx, -steer * dt, steer * dt);
            } else if (e.type == EnemyType::Warlord) {
                // Warlord rallies toward the densest cluster of nearby allies to maximize aura coverage!
                e.ai_rethink_t -= dt;
                if (e.ai_rethink_t <= 0.0f) {
                    e.ai_rethink_t = 0.65f;
                    float sum_x = 0.0f;
                    int cnt = 0;
                    g_grid.query(e.pos, 230.0f, [&](int j) {
                        const auto& o = run.enemies[static_cast<size_t>(j)];
                        if (!o.dead && j != i && o.type != EnemyType::Barrel) {
                            sum_x += o.pos.x;
                            cnt++;
                        }
                    });
                    if (cnt >= 2) e.ai_target_x = sum_x / static_cast<float>(cnt);
                    e.action_timer -= 0.65f;
                    if (cnt >= 5 && e.action_timer <= 0.0f && e.pos.y > HUD_TOP + 90.0f) {
                        // War cry: everyone in earshot sprints together, so the pack arrives as one hit.
                        e.action_timer = 7.0f;
                        g_grid.query(e.pos, 230.0f, [&](int j) {
                            auto& o = run.enemies[static_cast<size_t>(j)];
                            if (!o.dead && j != i && o.type != EnemyType::Boss && o.type != EnemyType::Barrel &&
                                o.pos.distance_to(e.pos) < 230.0f) {
                                o.rally_t = 2.2f;
                            }
                        });
                        shockwave(run, e.pos, 30.0f, 240.0f, 0.5f, Color{255, 170, 60, 220});
                        float_text(run, "CHARGE!", e.pos + Vec2{0, -e.radius - 20}, Color{255, 180, 80, 255}, 28.0f,
                                   1.0f);
                        c.game.sound.play(Sfx::BossRoar, 0.5f, 1.7f);
                    }
                }
                float dx = e.ai_target_x - e.pos.x;
                if (std::abs(dx) > 14.0f) e.pos.x += std::clamp(dx, -28.0f * dt, 28.0f * dt);
            }
            // Sandstorm wind pushes lightweight enemies laterally.
            if (run.wind_force != 0.0f && e.knock_resist < 0.5f && e.type != EnemyType::Barrel) {
                e.pos.x += run.wind_force * (1.0f - e.knock_resist) * dt;
            }
            if (e.type == EnemyType::Boss && e.pos.y > HUD_TOP + 20) {
                float step = std::sin(e.anim * 3.0f);
                if (step > 0.97f) add_shake(run, e.mini_boss ? 2.0f : 4.0f);
            }
            if (e.pos.y >= stop_line) {
                e.pos.y = stop_line;
                e.at_wall = true;
                e.burrowed = false;
                if (e.type == EnemyType::Barrel) {
                    kill_enemy(c, i);
                    continue;
                }
                if (e.type == EnemyType::Exploder) {
                    damage_wall(c, std::min(120.0f * wall_damage_mult(run), run.stats.wall_max * 0.12f), e.pos);
                    add_shake(run, 10.0f);
                    e.hp = 0;
                    kill_enemy(c, i);
                    continue;
                }
            }
        } else {
            if (e.pos.y < stop_line - 4.0f || run.collapse_t > 0.5f) e.at_wall = false;
            float dps = e.wall_dps * (e.enraged ? 1.5f : 1.0f) * (1.0f + berserk_k * 0.6f) *
                        (e.slow_timer > 0.0f ? e.slow_factor : 1.0f);
            damage_wall(c, dps * dt, {e.pos.x, WALL_TOP + 4});
            wall_sound += dps * dt;
            // Fortified wall spikes reflect thorns damage back at melee attackers!
            int wt = wall_tier(run) + (has_skill(run.skills, Skill::SharpenedWall) ? 2 : 0);
            if (wt > 0 && e.type != EnemyType::Barrel && e.phase_invuln <= 0.0f) {
                float thorns = std::max(6.0f, run.stats.damage * (0.95f * static_cast<float>(wt))) * dt;
                if (e.type == EnemyType::Boss && !e.is_clone) thorns = std::min(thorns, e.max_hp * 0.008f * dt);
                damage_enemy(c, i, thorns, false, false, 0.0f, false);
                if (run.rng.chance(dt * 4.0f)) {
                    particle(run, {e.pos.x, WALL_TOP - 8}, {run.rng.uniform(-45, 45), -60}, 0.22f, 4.0f, 1.0f,
                             wt >= 2 ? Color{140, 230, 255, 220} : Color{255, 210, 120, 220}, PGlow, 2.0f);
                }
                if (e.dead) continue;
            }
        }

        if (e.type == EnemyType::Boss) update_boss(c, i, dt);
    }
    if (wall_sound > 0.0f && run.rng.chance(std::min(0.25f, wall_sound * 0.04f))) {
        c.game.sound.play(Sfx::WallHit, 0.35f, run.rng.uniform(0.8f, 1.2f));
        add_shake(run, 2.5f);
    }

    g_grid.pairs(run.enemies, [&](int i, int j) {
        auto& a = run.enemies[static_cast<size_t>(i)];
        auto& b = run.enemies[static_cast<size_t>(j)];
        if (a.dead || b.dead || a.burrowed || b.burrowed) return;
        Vec2 d = b.pos - a.pos;
        float rr = (a.radius + b.radius) * 0.8f;
        float dsq = d.length_sq();
        if (dsq >= rr * rr || dsq < 0.0001f) return;
        float dist = std::sqrt(dsq);
        float push = (rr - dist) * 0.5f;
        Vec2 n = d * (1.0f / dist);
        float wa = b.radius / (a.radius + b.radius);
        float wb = 1.0f - wa;
        if (a.type == EnemyType::Boss) wa = 0.0f, wb = 1.0f;
        if (b.type == EnemyType::Boss) wa = 1.0f, wb = 0.0f;
        a.pos.x -= n.x * push * wa;
        b.pos.x += n.x * push * wb;
        if (!a.at_wall) a.pos.y -= n.y * push * wa * 0.6f;
        if (!b.at_wall) b.pos.y += n.y * push * wb * 0.6f;
    });
    for (auto& e : run.enemies) {
        if (!e.dead) e.pos.x = std::clamp(e.pos.x, e.radius * 0.6f, VIRTUAL_W - e.radius * 0.6f);
    }
}

// The squad's fire breaks the heavy ones; whoever they fly over shares the blast.
void shoot_down(Ctx& c, HostileShot& h) {
    auto& run = c.run;
    h.alive = false;
    run.tally.shot_down++;
    Color glow_c = hostile_def(h.kind).glow;
    run.rage = std::min(1.0f, run.rage + 0.015f);
    shockwave(run, h.pos, 10.0f, 80.0f, 0.3f, glow_c);
    burst(run, h.pos, 14, glow_c, 260.0f, 6.0f, PStar, 0.5f);
    if (h.kind == HostileKind::Boulder || h.kind == HostileKind::Rocket) {
        explode(c, h.pos, 80.0f, squad_power(run) * 0.3f, false, glow_c);
    } else {
        c.game.sound.play(Sfx::IceBreak, 0.4f, 1.4f);
    }
}

void update_hostiles(Ctx& c, float dt) {
    auto& run = c.run;
    run.graze_t = std::max(0.0f, run.graze_t - dt);
    for (auto& h : run.hostiles) {
        h.hit_flash = std::max(0.0f, h.hit_flash - dt);
        if (h.delay > 0.0f) {
            h.delay -= dt;
            if (h.delay <= 0.0f) c.game.sound.play(Sfx::ShotHeavy, 0.35f, run.rng.uniform(0.6f, 0.8f));
            continue;
        }
        h.t += dt;
        float u = h.progress();
        if (h.seek > 0.0f && u < SEEK_COMMIT) h.land_x += std::clamp(run.squad_x - h.land_x, -h.seek * dt, h.seek * dt);
        h.pos = h.at(u);
        const auto& def = hostile_def(h.kind);
        if (run.rng.chance(dt * 26.0f))
            additive_particle(run, h.pos, {run.rng.uniform(-18, 18), -20}, 0.32f, def.size * 0.42f, 1.5f, def.glow,
                              PGlow, 1.0f);
        if (u < 1.0f) continue;
        h.alive = false;
        bool near = std::abs(h.land_x - run.squad_x) < h.half() + 210.0f;
        int lost = run.graze_t > 0.0f ? -1 : hurt_squad(c, h.land_x, h.half(), def.share);
        if (lost > 0) {
            run.graze_t = 0.55f;
            if (h.kind == HostileKind::Web) {
                run.web_t = 1.5f;
                float_text(run, "WEBBED!", {run.squad_x, SQUAD_Y - 84}, Color{235, 240, 255, 255}, 30.0f, 1.0f);
            }
        } else if (lost == 0) {
            damage_wall(c, def.wall * wall_damage_mult(run), {h.land_x, WALL_BOTTOM});
            if (near && !h.minor) {
                learn_dodge(run, h.land_x);
                reward_dodge(c);
            }
        }
        shockwave(run, {h.land_x, SQUAD_Y + 8}, 8.0f, h.half() * 2.2f, 0.28f, def.glow);
        burst(run, {h.land_x, SQUAD_Y}, 9, def.glow, 220.0f, 5.0f, PStar, 0.4f);
        c.game.sound.play(Sfx::Hit, 0.5f, 0.6f);
    }
    std::erase_if(run.hostiles, [](const HostileShot& h) { return !h.alive; });
}

void spawn_corpses(Run& run, int count) {
    int visible = visible_soldiers(run.soldiers);
    for (int i = 0; i < count && visible > 0; ++i) {
        int si = run.rng.range(0, visible - 1);
        Corpse k;
        k.pos = Vec2{run.squad_x, SQUAD_Y} + run.soldier_off_cur[static_cast<size_t>(si)];
        k.vel = {run.rng.uniform(-160, 160), run.rng.uniform(40, 160)};
        k.spin = run.rng.uniform(-720, 720);
        k.vz = run.rng.uniform(220, 380);
        k.life = 1.6f;
        k.unit = run.squad[static_cast<size_t>(si) % run.squad.size()];
        run.corpses.push_back(k);
        burst(run, k.pos, 3, Color{150, 20, 24, 255}, 120.0f, 3.0f, PDisc, 0.4f);
    }
}

void update_corpses(Run& run, float dt) {
    for (auto& k : run.corpses) {
        k.life -= dt;
        k.pos += k.vel * dt;
        k.vel = k.vel * std::exp(-1.5f * dt);
        k.vz -= 1100.0f * dt;
        k.z += k.vz * dt;
        k.rot += k.spin * dt;
        if (k.z <= 0.0f) {
            k.z = 0.0f;
            k.vz = std::abs(k.vz) > 120.0f ? -k.vz * 0.3f : 0.0f;
            k.spin *= 0.3f;
            k.vel = k.vel * 0.4f;
        }
    }
    std::erase_if(run.corpses, [](const Corpse& k) { return k.life <= 0.0f; });
}

float boss_death_duration(const BossDeath& b) {
    return b.mini ? 1.3f : 2.1f;
}

void update_boss_deaths(Ctx& c, float dt) {
    auto& run = c.run;
    for (auto& b : run.boss_deaths) {
        b.t += dt;
        b.next_blast -= dt;
        float dur = boss_death_duration(b);
        if (b.t < dur && b.next_blast <= 0.0f) {
            float k = b.t / dur;
            b.next_blast = 0.16f - 0.1f * k;
            Vec2 p =
                b.pos + Vec2{run.rng.uniform(-b.radius, b.radius) * 0.8f, run.rng.uniform(-b.radius, b.radius) * 0.8f};
            explosion_fx(run, p, b.radius * (0.5f + 0.4f * k), Color{255, 140, 60, 255});
            add_shake(run, 6.0f + 10.0f * k);
            c.game.sound.play(Sfx::Explosion, 0.6f, run.rng.uniform(0.8f, 1.2f));
        }
        if (b.t >= dur) {
            const BossGenome& gen = b.mini ? run.mini_boss : run.boss;
            run.flash = 0.7f;
            run.zoom_kick = 1.0f;
            run.hitstop = 0.08f;
            add_shake(run, 30.0f);
            c.game.sound.play(Sfx::BigExplosion, 1.0f, 0.75f);
            explosion_fx(run, b.pos, b.radius * 2.2f, Color{255, 160, 70, 255});
            for (int r = 0; r < 3; ++r) {
                shockwave(run, b.pos, b.radius * 0.5f, b.radius * (3.0f + 1.5f * static_cast<float>(r)),
                          0.4f + 0.15f * static_cast<float>(r),
                          r == 1 ? with_alpha(gen.accent, 0.9f) : Color{255, 230, 180, 200});
            }
            for (int i = 0; i < 34; ++i) {
                Color col = i % 5 == 0 ? Color{232, 220, 192, 255} : (i % 2 ? gen.body : darken(gen.body, 0.35f));
                gib(run,
                    b.pos +
                        Vec2{run.rng.uniform(-b.radius, b.radius) * 0.5f, run.rng.uniform(-b.radius, b.radius) * 0.5f},
                    col, run.rng.uniform(5.0f, b.radius * 0.18f), 520.0f, 520.0f, 1.6f);
            }
            for (int i = 0; i < 26; ++i) {
                float a = run.rng.uniform(0, 2 * PI);
                float sp = run.rng.uniform(200, 520);
                additive_particle(run, b.pos, {std::cos(a) * sp, std::sin(a) * sp - 120.0f},
                                  run.rng.uniform(0.7f, 1.2f), 10.0f, 3.0f,
                                  i % 2 ? Color{120, 230, 255, 255} : Color{255, 220, 90, 255}, PStar, 2.0f);
            }
            run.pending_decals.push_back({b.pos, b.radius * 1.6f, Color{30, 24, 20, 120}, run.rng.uniform(0, 360), 1});
            run.pending_decals.push_back(
                {b.pos, b.radius * 1.2f, with_alpha(enemy_blood_color(EnemyType::Boss), 0.6f), 0, 0});
            run.banner = run.pending_boss_banner;
        }
    }
    std::erase_if(run.boss_deaths, [](const BossDeath& b) { return b.t >= boss_death_duration(b); });
}

void update_collapse(Ctx& c, float dt) {
    auto& run = c.run;
    if (run.collapse_t < 0.0f) return;
    float before = run.collapse_t;
    run.collapse_t += dt;
    if (run.collapse_t < 1.4f && run.rng.chance(dt * 40.0f)) {
        Vec2 p{run.rng.uniform(0, VIRTUAL_W), WALL_TOP + run.rng.uniform(10, 70)};
        particle(run, p, {run.rng.uniform(-60, 60), run.rng.uniform(-80, -20)}, run.rng.uniform(1.0f, 1.8f), 18.0f,
                 60.0f, Color{150, 136, 120, 170}, PSmoke, 1.2f);
    }
    for (float mark : {0.15f, 0.5f, 0.9f}) {
        if (before < mark && run.collapse_t >= mark) {
            c.game.sound.play(Sfx::WallHit, 1.0f, 0.6f);
            c.game.sound.play(Sfx::Explosion, 0.8f, 0.6f);
            add_shake(run, 18.0f);
        }
    }
}

void apply_gate_to_squad(Ctx& c, Gate& g) {
    auto& run = c.run;
    int v = g.state.value();
    if (gate_is_stat(g.state.kind)) {
        float k = 1.0f + static_cast<float>(v) / 100.0f;
        if (g.state.kind == GateKind::Rate)
            run.stats.fire_rate *= k;
        else if (g.state.kind == GateKind::Power)
            run.stats.damage *= k;
        else if (g.state.kind == GateKind::Crit)
            run.stats.crit_chance = std::clamp(run.stats.crit_chance + static_cast<float>(v) / 100.0f, 0.02f, 0.95f);
        else
            run.stats.turret_damage_mult = std::max(0.5f, run.stats.turret_damage_mult * k);
        run.tally.gates_taken++;
        Vec2 at{run.squad_x, SQUAD_Y - 40};
        bool up = v >= 0;
        float_text(run, std::format("{}{}%", up ? "+" : "", v), at,
                   up ? Color{120, 255, 140, 255} : Color{255, 90, 90, 255}, 44.0f, 1.2f);
        c.game.sound.play(up ? Sfx::GateGood : Sfx::GateBad, 0.9f);
        if (!up) add_shake(run, 8.0f);
        burst(run, at, 20, up ? Color{120, 255, 160, 255} : Color{255, 80, 80, 255}, 280.0f, 6.0f, PStar, 0.6f);
        return;
    }
    int before = run.soldiers;
    run.soldiers = apply_gate(run.soldiers, g.state);
    int delta = run.soldiers - before;
    if (delta < 0) {
        int lost_visible = visible_soldiers(before) - visible_soldiers(run.soldiers);
        int was = run.soldiers;
        run.soldiers = before;
        spawn_corpses(run, std::max(std::min(-delta, 6), lost_visible));
        run.soldiers = was;
    }
    run.tally.gates_taken++;
    run.ali_charge = std::min(1.0f, run.ali_charge + 0.12f * run.stats.ability_charge_mult);
    run.tally.max_soldiers = std::max(run.tally.max_soldiers, run.soldiers);
    run.soldier_pop = 1.0f;
    run.squad_x = clamp_squad_x(run.squad_x, visible_soldiers(run.soldiers), run.formation);
    Vec2 at{run.squad_x, SQUAD_Y - 40};
    if (delta >= 0) {
        float_text(run, std::format("+{}", delta), at, Color{120, 255, 140, 255}, 60.0f, 1.2f);
        c.game.sound.play(Sfx::GateGood, 0.9f);
        burst(run, at, 24, Color{120, 255, 160, 255}, 320.0f, 6.0f, PStar, 0.7f);
    } else {
        float_text(run, std::format("{}", delta), at, Color{255, 90, 90, 255}, 60.0f, 1.2f);
        c.game.sound.play(Sfx::GateBad, 0.9f);
        burst(run, at, 18, Color{255, 80, 80, 255}, 260.0f, 6.0f, PDisc, 0.6f);
        add_shake(run, 8.0f);
    }
}

void update_gates(Ctx& c, float dt) {
    auto& run = c.run;
    if (run.phase == WavePhase::Fighting) {
        run.gate_timer -= dt;
        if (run.gate_timer <= 0.0f) {
            auto d = difficulty_for(run);
            run.gate_timer = run.rng.uniform(10.0f, 13.0f);
            int lanes = (d.wave >= 4 && run.rng.chance(0.4f)) ? 3 : 2;
            auto row = roll_gate_row(run.rng, d.wave, run.soldiers, lanes);
            run.gate_rows++;
            for (int i = 0; i < lanes; ++i) {
                Gate g;
                g.state = row[static_cast<size_t>(i)];
                g.x = lanes == 2 ? (i == 0 ? 164.0f : 556.0f) : 124.0f + static_cast<float>(i) * 236.0f;
                g.y = HUD_TOP - GATE_H;
                g.w = lanes == 2 ? 214.0f : 176.0f;
                g.row = run.gate_rows;
                g.uid = run.next_uid++;
                run.gates.push_back(g);
            }
            if (!run.gate_hint_shown && run.stage == 1 && !c.game.meta.tutorial_done) {
                run.gate_hint_shown = true;
                run.hint = "SHOOT A GATE TO CHARGE IT\nTHEN STAND UNDER IT";
                run.hint_timer = 5.0f;
            }
        }
    }
    for (auto& g : run.gates) {
        if (!g.alive) continue;
        g.y += GATE_SPEED * dt;
        g.pulse = std::max(0.0f, g.pulse - dt * 3.0f);
        g.hit_flash = std::max(0.0f, g.hit_flash - dt);
    }
    for (auto& g : run.gates) {
        if (!g.alive || g.y + GATE_H * 0.5f < WALL_TOP - 6.0f) continue;
        Gate* chosen = nullptr;
        // Standing in the open between two gates takes neither.
        for (auto& o : run.gates) {
            if (!o.alive || o.row != g.row || std::abs(o.x - run.squad_x) > o.w * 0.5f + 26.0f) continue;
            if (!chosen || std::abs(o.x - run.squad_x) < std::abs(chosen->x - run.squad_x)) chosen = &o;
        }
        if (chosen && run.phase != WavePhase::Lost && run.collapse_t < 0.0f && run.soldiers > 0) {
            apply_gate_to_squad(c, *chosen);
        }
        for (auto& o : run.gates) {
            if (!o.alive || o.row != g.row) continue;
            o.alive = false;
            bool picked = &o == chosen;
            Color col = o.state.good() ? Color{90, 200, 255, 255} : Color{255, 90, 90, 255};
            for (int k = 0; k < (picked ? 24 : 8); ++k) {
                particle(run, {o.x + run.rng.uniform(-o.w / 2, o.w / 2), o.y},
                         {run.rng.uniform(-80, 80), run.rng.uniform(-160, -40)}, 0.6f, 7.0f, 0.0f, col, PDisc, 2.0f,
                         300.0f);
            }
        }
    }
    std::erase_if(run.gates, [](const Gate& g) { return !g.alive; });
}

Vec2 turret_pos(int slot) {
    return {TURRET_SLOT_X[slot], TURRET_Y};
}

int pick_front_enemy(const Run& run, Vec2 from, float range) {
    int best = -1;
    float best_y = -1e9f;
    float r2 = range * range;
    for (int i = 0; i < static_cast<int>(run.enemies.size()); ++i) {
        const auto& e = run.enemies[static_cast<size_t>(i)];
        if (e.dead || e.burrowed || e.entering || e.phase_ghost_t > 0.0f || e.pos.y < HUD_TOP) continue;
        if ((e.pos - from).length_sq() > r2) continue;
        float score = e.pos.y + (e.type == EnemyType::Boss && !e.is_clone ? 220.0f : 0.0f) + (e.elite ? 90.0f : 0.0f) +
                      (e.type == EnemyType::Healer || e.type == EnemyType::Warlord || e.type == EnemyType::Disruptor ||
                               e.type == EnemyType::Necromancer
                           ? 85.0f
                           : 0.0f);
        if (score > best_y) {
            best_y = score;
            best = i;
        }
    }
    return best;
}

void chain_lightning(Ctx& c, int first, int count, float dmg, Vec2 origin, Color color, bool can_crit) {
    auto& run = c.run;
    int visited[32];
    int vis_n = 0;
    int max_hits = std::min(count, 32);
    Bolt bolt;
    bolt.color = color;
    bolt.points.reserve(static_cast<size_t>(max_hits) * 4 + 1);
    bolt.points.push_back(origin);
    int cur = first;
    while (cur != -1 && vis_n < max_hits) {
        visited[vis_n++] = cur;
        Vec2 p = run.enemies[static_cast<size_t>(cur)].pos;
        Vec2 last = bolt.points.back();
        for (int s = 1; s <= 3; ++s) {
            float t = static_cast<float>(s) / 4.0f;
            Vec2 mid = last + (p - last) * t;
            bolt.points.push_back(mid + Vec2{run.rng.uniform(-14, 14), run.rng.uniform(-14, 14)});
        }
        bolt.points.push_back(p);
        bool crit = can_crit && run.rng.chance(run.stats.crit_chance);
        damage_enemy(c, cur, crit ? dmg * run.stats.crit_mult : dmg, crit, false, 10.0f, true, false,
                     Color{185, 225, 255, 255});
        particle(run, p, {}, 0.15f, 10.0f, 34.0f, color, PGlow, 0.0f);
        int next = -1;
        float bd = 175.0f * 175.0f;
        g_grid.query(p, 175.0f, [&](int i) {
            const auto& e = run.enemies[static_cast<size_t>(i)];
            if (e.dead || e.burrowed) return;
            for (int v = 0; v < vis_n; ++v) {
                if (visited[v] == i) return;
            }
            float d = (e.pos - p).length_sq();
            if (d < bd) {
                bd = d;
                next = i;
            }
        });
        cur = next;
    }
    run.bolts.push_back(std::move(bolt));
}

// Everything that shapes one turret's shot: level, mastery, neighbours, run-wide bonuses.
struct TurretTune {
    float dmg, interval, range;
    bool incendiary{}, chill{}, superconductor{}, ion{}, painted{}, firebomb{};
};

TurretTune tune_turret(const Run& run, int slot) {
    const auto& t = run.turrets[static_cast<size_t>(slot)];
    const auto& def = turret_def(t.type);
    TurretTune k{turret_damage(t.type, t.level, difficulty_for(run).stage) * run.stats.turret_damage_mult,
                 turret_interval(t.type, t.level) / run.stats.turret_rate_mult, def.range};
    if (t.spec > 0) {
        const auto& sp = turret_spec(t.type, t.spec);
        k.dmg *= sp.damage_mult;
        k.interval *= sp.interval_mult;
    }
    if (t.type == TurretType::Flamer && t.spec == 1) k.range *= 1.45f;
    if (t.overdrive_t > 0.0f) k.interval /= 2.5f;
    for (int side : {slot - 1, slot}) {
        switch (slot_link(run, side)) {
        case Link::Battery:
            k.interval /= 1.2f;
            break;
        case Link::Incendiary:
            k.incendiary = t.type == TurretType::Cannon;
            if (t.type == TurretType::Cannon) k.dmg *= 1.3f;
            break;
        case Link::Brittle:
            k.chill = t.type == TurretType::Cannon;
            if (t.type == TurretType::Cannon) k.dmg *= 1.3f;
            break;
        case Link::Superconductor:
            k.superconductor = t.type == TurretType::Tesla;
            if (t.type == TurretType::Tesla) k.dmg *= 1.3f;
            break;
        case Link::IonBeam:
            k.ion = t.type == TurretType::Laser;
            break;
        case Link::PaintedTarget:
            k.painted = t.type == TurretType::Missile;
            break;
        case Link::Firebomb:
            k.firebomb = t.type == TurretType::Missile;
            if (t.type == TurretType::Missile) k.dmg *= 1.3f;
            break;
        case Link::None:
            break;
        }
    }
    return k;
}

void lob(Run& run, Vec2 from, Vec2 to, float flight, float dmg, float radius, const TurretTune& k, bool shred,
         bool frost = false, bool shards = false) {
    Shell s;
    s.from = from;
    s.to = to;
    s.duration = flight;
    s.damage = dmg;
    s.radius = radius;
    s.shred = shred;
    s.frost = frost || k.chill;
    s.shards = shards;
    s.napalm = k.incendiary && run.rng.chance(0.5f);
    run.shells.push_back(s);
}

void launch_rocket(Run& run, Vec2 from, float angle, int target, Vec2 to, float dmg, float radius, bool shred,
                   bool cluster, bool fire) {
    Shell m;
    m.from = m.pos = from;
    m.to = to;
    m.vel = Vec2{std::cos(angle), std::sin(angle)} * 310.0f;
    m.duration = 2.4f;
    m.damage = dmg;
    m.radius = radius;
    m.shred = shred;
    m.missile = true;
    m.target = target;
    m.cluster = cluster;
    m.napalm = fire;
    run.shells.push_back(m);
}

void beam(Ctx& c, Vec2 from, float angle, float width, float dmg, bool crit, bool shred, bool ion, Color col) {
    auto& run = c.run;
    Vec2 dir{std::cos(angle), std::sin(angle)};
    int struck = -1;
    for (int i = 0; i < static_cast<int>(run.enemies.size()); ++i) {
        auto& e = run.enemies[static_cast<size_t>(i)];
        if (e.dead || e.burrowed) continue;
        float along = (e.pos - from).dot(dir);
        float reach = e.radius + width;
        if (along < 0.0f || (from + dir * along - e.pos).length_sq() >= reach * reach) continue;
        if (shred) e.armor = std::max(0.0f, e.armor - 0.15f);
        damage_enemy(c, i, dmg, crit, false, 30.0f, true, true);
        if (struck < 0 && !e.dead) struck = i;
    }
    if (ion && struck >= 0)
        chain_lightning(c, struck, 6, dmg * 0.8f, run.enemies[static_cast<size_t>(struck)].pos,
                        Color{214, 140, 255, 255}, false);
    Bolt b;
    b.points = {from, from + dir * 1400.0f};
    b.color = col;
    b.width = width;
    b.life = b.max_life = 0.32f;
    run.bolts.push_back(std::move(b));
}

void fire_turret(Ctx& c, Turret& t, const TurretTune& k, Vec2 pos, Vec2 muzzle) {
    auto& run = c.run;
    const auto& target = run.enemies[static_cast<size_t>(t.target)];
    Vec2 tp = target.pos;
    float speed = target.at_wall ? 0.0f : target.speed;
    float lv = static_cast<float>(t.level);
    bool aegis = run.stats.aegis_wall;
    bool apex = t.level >= 5;
    Vec2 dir{std::cos(t.aim), std::sin(t.aim)};
    t.recoil = 1.0f;
    switch (t.type) {
    case TurretType::Cannon: {
        bool mortar = t.spec == 1, gatling = t.spec == 2;
        float flight = mortar ? 0.8f : gatling ? 0.2f : 0.55f;
        float rad = (64.0f + 8.0f * lv + (aegis ? 18.0f : 0.0f)) * (mortar ? 1.55f : gatling ? 0.5f : 1.0f);
        Vec2 to = tp + Vec2{0, speed * flight};
        if (gatling) to += Vec2{run.rng.uniform(-16, 16), run.rng.uniform(-16, 16)};
        int shells = 1 + (apex ? 1 : 0) + (aegis ? 1 : 0);
        for (int q = 0; q < shells; ++q) {
            Vec2 off = q == 0 ? Vec2{} : Vec2{run.rng.uniform(-60, 60), run.rng.uniform(-44, 44)};
            lob(run, muzzle, to + off, flight + 0.08f * static_cast<float>(q), k.dmg * (q == 0 ? 1.0f : 0.7f), rad, k,
                t.level >= 3);
        }
        c.game.sound.play(gatling ? Sfx::ShotHeavy : Sfx::Cannon,
                          gatling  ? 0.25f
                          : mortar ? 0.6f
                                   : 0.45f,
                          run.rng.uniform(0.9f, 1.1f) * (mortar ? 0.75f : 1.0f));
        if (!gatling || run.rng.chance(0.4f))
            particle(run, muzzle, dir * 60.0f, 0.5f, 10.0f, mortar ? 44.0f : 26.0f, Color{200, 200, 200, 150}, PSmoke,
                     3.0f);
        break;
    }
    case TurretType::Tesla: {
        bool storm = t.spec == 1, over = t.spec == 2;
        int arcs = over ? 2 : tesla_chains(t.level) + (storm ? 6 : 0) + (aegis ? 2 : 0) + (k.superconductor ? 4 : 0);
        if (over) {
            auto& e = run.enemies[static_cast<size_t>(t.target)];
            if (e.type == EnemyType::Boss && !e.is_clone && e.broken_t <= 0.0f)
                e.poise = std::min(e.poise_max * 0.98f, e.poise + e.poise_max * 0.07f);
            if (e.type != EnemyType::Boss) e.freeze_timer = std::max(e.freeze_timer, 0.9f);
            shockwave(run, tp, 10.0f, 130.0f, 0.3f, Color{170, 220, 255, 230});
            add_shake(run, 4.0f);
        }
        chain_lightning(c, t.target, arcs, k.dmg, pos + TESLA_ORB,
                        over ? Color{220, 240, 255, 255} : Color{140, 210, 255, 255}, apex);
        if (k.superconductor) {
            g_grid.query(tp, 130.0f, [&](int i) {
                auto& e = run.enemies[static_cast<size_t>(i)];
                if (!e.dead && e.pos.distance_to(tp) < 130.0f) apply_frost(run, e, 0.4f, 0.8f);
            });
        }
        if (apex) explode(c, tp, 105.0f, k.dmg * 0.7f, false, Color{130, 215, 255, 255});
        c.game.sound.play(Sfx::Zap, over ? 0.7f : 0.4f, run.rng.uniform(0.9f, 1.2f) * (over ? 0.6f : 1.0f));
        break;
    }
    case TurretType::Flamer: {
        bool dragon = t.spec == 1, furnace = t.spec == 2;
        float cone = std::cos((dragon ? 30.0f : furnace ? 180.0f : 22.0f) * DEG + (aegis ? 0.1f : 0.0f));
        float reach = furnace ? 270.0f + 14.0f * lv : k.range;
        float burn = t.level >= 5 ? 6.5f : t.level >= 3 ? 5.2f : 4.0f;
        bool cooked = false;
        g_grid.query(pos, reach, [&](int i) {
            auto& e = run.enemies[static_cast<size_t>(i)];
            if (e.dead || e.burrowed) return;
            Vec2 to = e.pos - pos;
            float dist = to.length();
            if (dist > reach + e.radius || dist < 1.0f || (to * (1.0f / dist)).dot(dir) < cone) return;
            e.burn_timer = t.level >= 3 ? 2.8f : 2.0f;
            e.burn_dps = std::max(e.burn_dps, k.dmg * burn);
            cooked = true;
            damage_enemy(c, i, k.dmg, false, false, 2.0f, false);
        });
        if (furnace) {
            if (cooked) run.wall_hp = std::min(run.stats.wall_max, run.wall_hp + run.stats.wall_max * 0.0004f);
            for (int q = 0; q < 3; ++q) {
                float a = run.rng.uniform(-PI, 0.0f);
                additive_particle(run, pos + Vec2{std::cos(a), std::sin(a)} * 40.0f,
                                  Vec2{std::cos(a), std::sin(a)} * reach * 1.9f, 0.5f, 14.0f, 40.0f,
                                  Color{255, static_cast<unsigned char>(run.rng.range(90, 170)), 40, 190}, PFire, 0.8f);
            }
        } else {
            for (int q = 0; q < 4; ++q) {
                float a = t.aim + run.rng.uniform(-1.0f, 1.0f) * (dragon ? 0.4f : 0.25f),
                      spd = run.rng.uniform(400, 560);
                particle(run, muzzle, {std::cos(a) * spd, std::sin(a) * spd}, reach / spd, 9.0f, dragon ? 46.0f : 34.0f,
                         Color{255, static_cast<unsigned char>(run.rng.range(110, 200)), 40, 220}, PFire, 0.5f);
            }
        }
        t.flame_timer -= k.interval;
        if (t.flame_timer <= 0.0f) {
            t.flame_timer = 0.22f;
            c.game.sound.play(Sfx::Flame, 0.25f, run.rng.uniform(0.8f, 1.2f));
            if ((dragon || apex) && run.rng.chance(0.24f) && run.zones.size() < 10) {
                Vec2 at = furnace ? pos + Vec2{run.rng.uniform(-150, 150), run.rng.uniform(-200, -90)}
                                  : muzzle + dir * run.rng.uniform(120.0f, reach * 0.8f);
                run.zones.push_back(
                    {ZoneKind::NapalmPool,
                     {std::clamp(at.x, 40.0f, VIRTUAL_W - 40.0f), std::clamp(at.y, HUD_TOP + 60.0f, WALL_TOP - 40.0f)},
                     68.0f,
                     3.6f,
                     3.6f,
                     0.0f,
                     run.rng.uniform(0, 100),
                     true});
            }
        }
        break;
    }
    case TurretType::Laser: {
        bool prism = t.spec == 1, lance = t.spec == 2;
        Color col = lance ? Color{255, 200, 230, 255} : turret_def(t.type).color;
        float w = (14.0f + (t.level >= 3 ? 6.0f : 0.0f) + (aegis ? 8.0f : 0.0f)) * (lance ? 1.7f : 1.0f);
        for (int q = prism ? -1 : 0; q <= (prism ? 1 : 0); ++q)
            beam(c, muzzle, t.aim + 0.24f * static_cast<float>(q), w, k.dmg * (apex ? 1.4f : 1.0f), apex, t.level >= 3,
                 k.ion, col);
        add_shake(run, lance ? 8.0f : 4.0f);
        shockwave(run, muzzle, 10.0f, lance ? 110.0f : 60.0f, 0.22f, with_alpha(col, 0.8f));
        c.game.sound.play(Sfx::Laser, lance ? 0.75f : 0.5f, lance ? 0.7f : 1.0f);
        break;
    }
    case TurretType::Frost: {
        bool blizzard = t.spec == 1, shatter = t.spec == 2;
        float rad = (74.0f + 10.0f * lv + (aegis ? 20.0f : 0.0f)) * (blizzard ? 1.6f : 1.0f);
        Vec2 to = tp + Vec2{0, speed * 0.35f};
        for (int q = 0; q < (apex ? 2 : 1); ++q) {
            Vec2 off = q == 0 ? Vec2{} : Vec2{run.rng.uniform(-60, 60), run.rng.uniform(-40, 40)};
            lob(run, muzzle, to + off, 0.5f + 0.08f * static_cast<float>(q), k.dmg * (q == 0 ? 1.0f : 0.75f), rad, k,
                true, true, shatter || apex);
        }
        if (shatter) {
            g_grid.query(tp, rad, [&](int i) {
                auto& e = run.enemies[static_cast<size_t>(i)];
                if (!e.dead && e.pos.distance_to(tp) < rad + e.radius)
                    e.corrode_timer = std::max(e.corrode_timer, 3.0f);
            });
        }
        c.game.sound.play(Sfx::IceBreak, 0.4f, blizzard ? 0.9f : 1.3f);
        burst(run, muzzle, 6, Color{140, 235, 255, 255}, 120.0f, 4.0f, PStar, 0.3f);
        break;
    }
    case TurretType::Missile: {
        bool swarm = t.spec == 1, nuke = t.spec == 2;
        int n = nuke ? 1 : (swarm ? 8 : apex ? 6 : t.level >= 3 ? 4 : 2) + (aegis ? 1 : 0);
        float rad = (52.0f + 6.0f * lv) * (nuke ? 2.5f : 1.0f);
        float dmg = k.dmg * (nuke ? 1.0f : apex ? 0.56f : 0.7f) * (k.painted ? 1.5f : 1.0f);
        for (int q = 0; q < n; ++q) {
            float f = n == 1 ? 0.0f : static_cast<float>(q) / static_cast<float>(n - 1) - 0.5f;
            launch_rocket(run, muzzle + Vec2{-dir.y, dir.x} * (f * 20.0f), t.aim + f * (swarm ? 1.5f : 0.85f), t.target,
                          tp, dmg, rad, t.level >= 3, apex, k.firebomb && run.rng.chance(nuke ? 1.0f : 0.2f));
        }
        c.game.sound.play(Sfx::Cannon, nuke ? 0.7f : 0.42f, nuke ? 0.6f : run.rng.uniform(1.25f, 1.45f));
        particle(run, muzzle, dir * 40.0f, 0.45f, 12.0f, 28.0f, Color{225, 210, 195, 170}, PSmoke, 2.5f);
        break;
    }
    case TurretType::None:
    case TurretType::Count:
        break;
    }
}

void update_turrets(Ctx& c, float dt) {
    auto& run = c.run;
    for (int s = 0; s < TURRET_SLOTS; ++s) {
        auto& t = run.turrets[static_cast<size_t>(s)];
        if (t.type == TurretType::None) continue;
        Vec2 pos = turret_pos(s);
        t.recoil = std::max(0.0f, t.recoil - dt * 5.0f);
        t.ult_flash = std::max(0.0f, t.ult_flash - dt);
        t.overdrive_t = std::max(0.0f, t.overdrive_t - dt);
        if (t.jam_timer > 0.0f) {
            t.jam_timer = std::max(0.0f, t.jam_timer - dt);
            if (run.rng.chance(dt * 12.0f)) {
                additive_particle(run, pos + Vec2{run.rng.uniform(-18, 18), run.rng.uniform(-18, 18)},
                                  {run.rng.uniform(-50, 50), run.rng.uniform(-60, -10)}, 0.22f, 5.0f, 1.5f,
                                  Color{95, 235, 255, 230}, PStar, 3.0f);
            }
            continue;
        }
        t.cooldown -= dt;
        TurretTune k = tune_turret(run, s);
        t.target = pick_front_enemy(run, pos, k.range);
        if (t.target == -1) continue;
        if (t.charge < 1.0f) {
            // Fighting is what charges the ultimate; standing idle is not.
            t.charge = std::min(1.0f, t.charge + dt / (30.0f - 2.0f * static_cast<float>(t.level)));
            if (t.charge >= 1.0f) {
                c.game.sound.play(Sfx::LevelUp, 0.4f, 1.5f);
                shockwave(run, pos, 16.0f, 110.0f, 0.35f, turret_def(t.type).color);
            }
        }
        Vec2 dir = run.enemies[static_cast<size_t>(t.target)].pos - pos;
        float diff = std::remainder(std::atan2(dir.y, dir.x) - t.aim, 2 * PI);
        t.aim += diff * std::min(1.0f, dt * 12.0f);
        if (t.cooldown > 0.0f) continue;
        t.cooldown = k.interval;
        fire_turret(c, t, k, pos, pos + Vec2{std::cos(t.aim), std::sin(t.aim)} * TURRET_BARREL);
    }
}

void update_shells(Ctx& c, float dt) {
    auto& run = c.run;
    std::vector<Shell> spawn_extra;
    for (auto& s : run.shells) {
        s.t += dt;
        if (s.missile) {
            if (s.target < 0 || s.target >= static_cast<int>(run.enemies.size()) ||
                run.enemies[static_cast<size_t>(s.target)].dead ||
                run.enemies[static_cast<size_t>(s.target)].burrowed) {
                s.target = nearest_enemy(run, s.pos, 760.0f, -1);
            }
            Vec2 aim_pt = s.to;
            float hit_r = 22.0f;
            if (s.target >= 0) {
                const auto& te = run.enemies[static_cast<size_t>(s.target)];
                aim_pt = te.pos;
                hit_r = te.radius + 18.0f;
            }
            Vec2 to_t = aim_pt - s.pos;
            float dist = to_t.length();
            float speed = std::min(620.0f, 320.0f + s.t * 480.0f);
            if (dist > 1.0f) {
                Vec2 desired = to_t * (1.0f / dist) * speed;
                Vec2 dir = s.vel + desired * std::min(1.0f, dt * 8.0f);
                float dl = dir.length();
                s.vel = dl > 0.001f ? dir * (speed / dl) : desired;
            }
            s.pos += s.vel * dt;
            s.to = s.pos;
            if (run.rng.chance(dt * 42.0f)) {
                particle(run, s.pos - s.vel.normalized() * 10.0f, {run.rng.uniform(-20, 20), run.rng.uniform(-20, 20)},
                         0.32f, 6.0f, 15.0f, Color{210, 205, 200, 145}, PSmoke, 2.0f);
                additive_particle(run, s.pos - s.vel.normalized() * 12.0f, {0, 0}, 0.14f, 6.0f, 1.5f,
                                  Color{255, 165, 65, 220}, PGlow, 1.0f);
            }
            bool hit = (s.target >= 0 && dist <= hit_r) || s.t >= s.duration || s.pos.y < HUD_TOP - 40.0f;
            if (hit) {
                s.t = s.duration;
                explode(c, s.pos, s.radius, s.damage, false, Color{255, 120, 65, 255}, s.radius > 110.0f, s.shred,
                        false);
                if (s.napalm)
                    run.zones.push_back({ZoneKind::NapalmPool, s.pos, std::min(110.0f, s.radius * 0.9f), 3.2f, 3.2f,
                                         0.0f, run.rng.uniform(0, 100), true});
                if (s.cluster) {
                    for (int k = 0; k < 2; ++k) {
                        Vec2 cp = s.pos + Vec2{run.rng.uniform(-42, 42), run.rng.uniform(-38, 38)};
                        Shell sub;
                        sub.from = s.pos;
                        sub.to = cp;
                        sub.duration = 0.22f + 0.06f * static_cast<float>(k);
                        sub.damage = s.damage * 0.45f;
                        sub.radius = s.radius * 0.72f;
                        sub.grenade = true;
                        sub.shred = true;
                        spawn_extra.push_back(sub);
                    }
                }
            }
            continue;
        }
        if (s.t >= s.duration) {
            if (s.frost) {
                explode(c, s.to, s.radius, s.damage, false, Color{120, 230, 255, 255}, false, true, true);
                if (s.shards) {
                    for (int k = 0; k < 6; ++k) {
                        float a = static_cast<float>(k) / 6.0f * 2.0f * PI + run.rng.uniform(0, 0.3f);
                        Bullet sh;
                        sh.pos = sh.prev = s.to;
                        sh.vel = {std::cos(a) * 760.0f, std::sin(a) * 760.0f};
                        sh.damage = s.damage * 0.55f;
                        sh.life = 0.35f;
                        sh.shard = true;
                        sh.radius = 6.0f;
                        run.new_bullets.push_back(sh);
                    }
                }
                if (s.napalm)
                    run.zones.push_back(
                        {ZoneKind::NapalmPool, s.to, s.radius * 0.8f, 3.0f, 3.0f, 0.0f, run.rng.uniform(0, 100), true});
            } else {
                explode(c, s.to, s.radius, s.damage, s.grenade,
                        s.napalm ? Color{255, 95, 190, 255} : Color{255, 150, 60, 255}, s.bomb, s.grenade || s.shred,
                        false);
                if (s.napalm) {
                    run.zones.push_back({ZoneKind::NapalmPool, s.to, s.radius * 0.85f, 4.0f, 4.0f, 0.0f,
                                         run.rng.uniform(0, 100), true});
                }
            }
        } else if (run.rng.chance(dt * 30.0f)) {
            float k = s.t / s.duration;
            Vec2 p = s.from + (s.to - s.from) * k;
            p.y -= std::sin(k * PI) * (s.bomb ? 0.0f : 120.0f);
            Color tr = s.frost ? Color{150, 230, 255, 170} : Color{180, 180, 180, 120};
            particle(run, p, {0, 0}, 0.4f, 5.0f, 14.0f, tr, s.frost ? PStar : PSmoke, 1.0f);
        }
    }
    std::erase_if(run.shells, [](const Shell& s) { return s.t >= s.duration; });
    for (auto& sub : spawn_extra) run.shells.push_back(sub);
}

void update_salama_heads(Ctx& c, float dt) {
    auto& run = c.run;
    static constexpr const char* BOOMS[] = {"BABA BOOM!", "SALAMA SMASH!", "HAHAHA!", "YALLA BABA!"};
    for (auto& h : run.salama_heads) {
        h.t += dt;
        h.rot += h.spin * dt;
        float k = std::clamp(h.t / h.duration, 0.0f, 1.0f);
        Vec2 p = h.from + (h.to - h.from) * k;
        float arc = std::sin(k * PI) * (h.bounces > 0 ? 155.0f : 95.0f);
        if (run.rng.chance(dt * 34.0f)) {
            Color sp = run.rng.chance(0.5f) ? Color{255, 220, 70, 230} : Color{110, 225, 255, 230};
            additive_particle(run, p + Vec2{0, -arc}, {run.rng.uniform(-45, 45), run.rng.uniform(-35, 35)}, 0.4f, 8.0f,
                              1.5f, sp, PStar, 2.0f);
        }
        if (h.t >= h.duration) {
            if (h.bounces > 0) {
                // First landing: hilarious BOING bounce with mini-shockwave & armor shred!
                h.bounces--;
                explode(c, h.to, h.radius * 0.72f, h.damage * 0.55f, true, Color{255, 200, 60, 255}, false, true,
                        false);
                shockwave(run, h.to, 24.0f, h.radius * 0.9f, 0.3f, Color{255, 225, 90, 220});
                float_text(run, "BOING!", h.to + Vec2{0, -34}, Color{255, 235, 95, 255}, 34.0f, 0.9f);
                c.game.sound.play(Sfx::GateGood, 0.8f, 1.35f);
                h.from = h.to;
                int next = nearest_enemy(run, h.to, 260.0f, -1);
                h.to = next >= 0
                           ? run.enemies[static_cast<size_t>(next)].pos
                           : Vec2{std::clamp(h.to.x + run.rng.uniform(-110, 110), 80.0f, VIRTUAL_W - 80.0f),
                                  std::clamp(h.to.y - run.rng.uniform(70, 150), HUD_TOP + 80.0f, WALL_TOP - 80.0f)};
                h.t = 0.0f;
                h.duration = 0.52f;
                h.spin = -h.spin * 1.25f;
            } else {
                // Final comedic MEGA EXPLOSION!
                explode(c, h.to, h.radius, h.damage, true, Color{255, 195, 50, 255}, true, true, false);
                run.zoom_kick = std::max(run.zoom_kick, 0.65f);
                add_shake(run, 18.0f);
                for (int r = 0; r < 2; ++r) {
                    shockwave(run, h.to, 30.0f, h.radius * (1.35f + 0.45f * static_cast<float>(r)),
                              0.35f + 0.12f * static_cast<float>(r),
                              r == 0 ? Color{255, 220, 70, 235} : Color{110, 220, 255, 210});
                }
                for (int k2 = 0; k2 < 18; ++k2) {
                    float a = run.rng.uniform(0, 2.0f * PI);
                    float sp = run.rng.uniform(160, 440);
                    Color col = k2 % 3 == 0   ? Color{255, 220, 65, 255}
                                : k2 % 3 == 1 ? Color{110, 225, 255, 255}
                                              : Color{255, 120, 170, 255};
                    additive_particle(run, h.to, {std::cos(a) * sp, std::sin(a) * sp}, run.rng.uniform(0.45f, 0.85f),
                                      10.0f, 2.0f, col, PStar, 2.2f);
                }
                spawn_coins(run, h.to, 12 + 4 * difficulty_for(run).stage);
                float_text(run, BOOMS[run.rng.range(0, 3)], h.to + Vec2{0, -40}, Color{255, 225, 75, 255}, 42.0f, 1.3f);
            }
        }
    }
    std::erase_if(run.salama_heads, [](const SalamaHead& h) { return h.bounces <= 0 && h.t >= h.duration; });
}

void update_airstrike(Ctx& c, float dt) {
    auto& run = c.run;
    run.airstrike_cd = std::max(0.0f, run.airstrike_cd - dt);
    if (run.plane_t < 0.0f) return;
    float prev = run.plane_t;
    run.plane_t += dt * 0.88f;
    float lead_x = -120.0f + run.plane_t * (VIRTUAL_W + 280.0f) / 1.35f;
    // Live wingtip contrails + hot afterburner sparks from all 3 V-formation strike jets!
    if (run.rng.chance(dt * 52.0f)) {
        const Vec2 offsets[3] = {{0.0f, -42.0f}, {-86.0f, -112.0f}, {-86.0f, 28.0f}};
        for (auto offset : offsets) {
            Vec2 jp{lead_x + offset.x, run.plane_y + offset.y};
            if (jp.x < -40.0f || jp.x > VIRTUAL_W + 40.0f) continue;
            // Afterburner jet sparks
            spark_streak(run, jp + Vec2{-38.0f, 0.0f}, {-run.rng.uniform(220.0f, 340.0f), run.rng.uniform(-16, 16)},
                         0.16f, 3.0f, run.stats.orbital_strike ? Color{255, 115, 215, 245} : Color{255, 185, 75, 245},
                         3.0f);
            // Crisp white wingtip vapor trails
            if (run.rng.chance(0.55f)) {
                particle(run, jp + Vec2{-14.0f, -44.0f}, {-40.0f, 0.0f}, 0.45f, 4.0f, 11.0f, Color{240, 246, 255, 115},
                         PSmoke, 1.5f);
                particle(run, jp + Vec2{-14.0f, 44.0f}, {-40.0f, 0.0f}, 0.45f, 4.0f, 11.0f, Color{240, 246, 255, 115},
                         PSmoke, 1.5f);
            }
        }
    }
    // Forward strafing autocannon sweep ahead of the bombing run!
    for (int s = 0; s < 5; ++s) {
        float strafe_at = 0.08f + 0.16f * static_cast<float>(s);
        if (prev < strafe_at && run.plane_t >= strafe_at) {
            Vec2 sp{std::clamp(lead_x + 95.0f, 60.0f, VIRTUAL_W - 60.0f), run.plane_y + run.rng.uniform(-42, 42)};
            float sdmg = run.stats.airstrike_damage() * 0.25f;
            explode(c, sp, 48.0f, sdmg, false, Color{255, 210, 95, 255}, false, false, false);
            c.game.sound.play(Sfx::ShotHeavy, 0.35f, 1.35f);
        }
    }
    int total = run.stats.airstrike_bombs();
    for (int i = 0; i < total; ++i) {
        float drop_at = 0.14f + 0.78f * static_cast<float>(i) / static_cast<float>(std::max(1, total - 1));
        if (prev < drop_at && run.plane_t >= drop_at) {
            float x = 55.0f + (VIRTUAL_W - 110.0f) * static_cast<float>(i) / static_cast<float>(std::max(1, total - 1));
            float wing_y = (i % 3 == 0 ? 0.0f : i % 3 == 1 ? -64.0f : 64.0f);
            Vec2 target{std::clamp(x + run.rng.uniform(-22, 22), 50.0f, VIRTUAL_W - 50.0f),
                        std::clamp(run.plane_y + wing_y + run.rng.uniform(-26, 26), HUD_TOP + 55.0f, WALL_TOP - 45.0f)};
            run.shells.push_back({Vec2{target.x - 45.0f, target.y - 210.0f}, target, 0.0f, 0.44f,
                                  run.stats.airstrike_damage(), run.stats.orbital_strike ? 124.0f : 92.0f, true, false,
                                  false, run.stats.orbital_strike, true, false});
        }
    }
    if (run.plane_t > 1.38f) run.plane_t = -1.0f;
}

// The centre of the thickest crowd; bosses count as a crowd of their own.
Vec2 densest_point(const Run& run, float radius) {
    Vec2 best{VIRTUAL_W * 0.5f, 420.0f};
    float best_n = 0.0f;
    size_t step = std::max<size_t>(1, run.enemies.size() / 24);
    for (size_t i = 0; i < run.enemies.size(); i += step) {
        const auto& e = run.enemies[i];
        if (e.dead || e.entering || e.burrowed || e.pos.y < HUD_TOP + 30.0f) continue;
        float n = 0.0f;
        g_grid.query(e.pos, radius, [&](int j) {
            const auto& o = run.enemies[static_cast<size_t>(j)];
            if (!o.dead && o.pos.distance_to(e.pos) < radius) n += o.type == EnemyType::Boss ? 9.0f : 1.0f;
        });
        if (n > best_n) {
            best_n = n;
            best = e.pos;
        }
    }
    return best;
}

void update_abilities(Ctx& c, float dt) {
    auto& run = c.run;
    auto& a = run.abil;
    const auto& st = run.stats;
    bool field = std::ranges::any_of(run.enemies, [](const Enemy& e) { return !e.dead && !e.entering; });
    float power = squad_power(run) * (has_skill(run.skills, Skill::Cataclysm) ? 1.35f : 1.0f);
    power = std::max(power, 60.0f);
    // Ready to fire: owned, off cooldown and with something to hit.
    auto ready = [&](CardId id, float every) {
        if (st.level_of(id) == 0) return false;
        float& cd = a.cd[static_cast<size_t>(id)];
        cd -= dt;
        if (cd > 0.0f || !field) return false;
        cd = every;
        return true;
    };
    auto lv = [&](CardId id) { return static_cast<float>(st.level_of(id)); };

    if (bool evo = st.level_of(CardId::Armageddon) > 0; ready(CardId::Skyfall, 5.4f - 0.5f * lv(CardId::Skyfall))) {
        int n = 1 + st.level_of(CardId::Skyfall) / 2 + (evo ? 4 : 0);
        Vec2 at = densest_point(run, 90.0f);
        for (int k = 0; k < n; ++k) {
            Vec2 off = k == 0 ? Vec2{} : Vec2{run.rng.uniform(-150, 150), run.rng.uniform(-120, 120)};
            Vec2 p{std::clamp(at.x + off.x, 40.0f, VIRTUAL_W - 40.0f),
                   std::clamp(at.y + off.y, HUD_TOP + 40.0f, WALL_TOP - 50.0f)};
            a.rocks.push_back({p, -0.16f * static_cast<float>(k), evo ? 105.0f : 78.0f,
                               power * (0.5f + 0.14f * lv(CardId::Skyfall)) * (evo ? 1.3f : 1.0f)});
        }
    }
    for (auto& r : a.rocks) {
        r.t += dt;
        if (r.t < 0.75f) continue;
        explode(c, r.target, r.radius, r.damage, true, Color{255, 120, 50, 255}, true);
        if (st.level_of(CardId::Armageddon) > 0) {
            run.zones.push_back(
                {ZoneKind::NapalmPool, r.target, 70.0f, 2.6f, 2.6f, 0.0f, run.rng.uniform(0, 100), true});
        }
        r.t = -100.0f;
    }
    std::erase_if(a.rocks, [](const SkyRock& r) { return r.t < -50.0f; });

    if (int saws = saw_count(run); saws > 0) {
        a.saw_tick -= dt;
        if (a.saw_tick <= 0.0f) {
            a.saw_tick = 0.16f;
            float rad = 46.0f + 5.0f * lv(CardId::SawDrone);
            float dmg = power * (0.05f + 0.022f * lv(CardId::SawDrone));
            for (int k = 0; k < saws; ++k) {
                Vec2 p = saw_position(run, k);
                bool cut = false;
                g_grid.query(p, rad, [&](int i) {
                    auto& e = run.enemies[static_cast<size_t>(i)];
                    if (e.dead || e.burrowed || e.pos.distance_to(p) > rad + e.radius) return;
                    cut = true;
                    damage_enemy(c, i, dmg, false, false, 5.0f, false);
                    spark_streak(run, e.pos, {run.rng.uniform(-300, 300), run.rng.uniform(-300, 80)}, 0.16f, 2.6f,
                                 Color{255, 226, 150, 255});
                    if (saws > 1 && e.dead) spawn_coins(run, e.pos, 1);
                });
                if (cut && run.rng.chance(0.3f)) c.game.sound.play(Sfx::Hit, 0.2f, 1.9f);
            }
        }
    }

    bool star = st.level_of(CardId::WinterStar) > 0;
    if (ready(CardId::FrostOrb, 6.6f - 0.5f * lv(CardId::FrostOrb))) {
        a.orbs.push_back({{run.squad_x, WALL_TOP - 40.0f}, 5.2f, 0.0f, run.rng.uniform(0, 6)});
        c.game.sound.play(Sfx::IceHit, 0.7f, 0.7f);
    }
    for (auto& o : a.orbs) {
        o.pos.y -= 118.0f * dt;
        o.pos.x += std::sin(o.life * 2.0f + o.spin) * 46.0f * dt;
        o.life -= dt;
        o.spin += dt * 5.0f;
        o.spit -= dt;
        if (o.spit <= 0.0f) {
            o.spit = star ? 0.09f : 0.15f;
            for (int k = 0; k < 2; ++k) {
                float ang = o.spin * 1.7f + static_cast<float>(k) * PI;
                Bullet b;
                b.pos = b.prev = o.pos;
                b.vel = Vec2{std::cos(ang), std::sin(ang)} * 560.0f;
                b.damage = power * (0.07f + 0.026f * lv(CardId::FrostOrb));
                b.life = 0.42f;
                b.shard = true;
                b.pierce = 1;
                b.radius = 7.0f;
                run.new_bullets.push_back(b);
            }
            g_grid.query(o.pos, 120.0f, [&](int i) {
                auto& e = run.enemies[static_cast<size_t>(i)];
                if (!e.dead && e.pos.distance_to(o.pos) < 120.0f) apply_frost(run, e, 0.4f, 0.22f);
            });
        }
        if (o.life <= 0.0f || o.pos.y < HUD_TOP + 60.0f) {
            o.life = -1.0f;
            if (star) explode(c, o.pos, 190.0f, power * 0.9f, true, Color{120, 226, 255, 255}, true, false, true);
        }
    }
    std::erase_if(a.orbs, [](const IceOrb& o) { return o.life <= 0.0f; });

    bool hole = st.level_of(CardId::BlackHole) > 0;
    if (ready(CardId::GravityWell, 9.5f - 0.7f * lv(CardId::GravityWell))) {
        Vec2 p = densest_point(run, 130.0f);
        a.wells.push_back(
            {{p.x, std::min(p.y, WALL_TOP - 190.0f)}, 0.0f, 0.0f, 150.0f + 12.0f * lv(CardId::GravityWell)});
        c.game.sound.play(Sfx::Zap, 0.6f, 0.5f);
    }
    for (auto& w : a.wells) {
        w.t += dt;
        w.tick -= dt;
        bool hurt = w.tick <= 0.0f;
        if (hurt) w.tick = 0.25f;
        g_grid.query(w.pos, w.radius, [&](int i) {
            auto& e = run.enemies[static_cast<size_t>(i)];
            Vec2 d = w.pos - e.pos;
            float dist = d.length();
            if (e.dead || e.burrowed || dist > w.radius) return;
            if (e.type != EnemyType::Boss && dist > 8.0f) {
                float pull = 260.0f * (1.0f - 0.6f * e.knock_resist) * dt;
                e.pos += d * (std::min(pull, dist) / dist);
                e.at_wall = false;
            }
            if (hurt) damage_enemy(c, i, power * (0.03f + 0.012f * lv(CardId::GravityWell)), false, false, 0.0f, false);
        });
        if (w.t >= 2.6f) {
            if (hole) explode(c, w.pos, w.radius, power * 1.5f, true, Color{190, 100, 255, 255}, true);
            w.t = 100.0f;
        }
    }
    std::erase_if(a.wells, [](const Well& w) { return w.t > 50.0f; });

    bool doom = st.level_of(CardId::Doomfield) > 0;
    if (size_t cap = 3 + 2 * static_cast<size_t>(st.level_of(CardId::Minefield)) + (doom ? 6 : 0);
        ready(CardId::Minefield, (doom ? 0.7f : 2.2f) - 0.2f * lv(CardId::Minefield) * (doom ? 0.3f : 1.0f)) &&
        a.mines.size() < cap) {
        a.mines.push_back({{run.rng.uniform(50, VIRTUAL_W - 50), run.rng.uniform(WALL_TOP - 290.0f, WALL_TOP - 90.0f)},
                           0.6f,
                           run.rng.uniform(0, 6)});
    }
    for (auto& mine : a.mines) {
        mine.arm -= dt;
        if (mine.arm > 0.0f) continue;
        int near = nearest_enemy(run, mine.pos, 38.0f, -1);
        if (near < 0) continue;
        explode(c, mine.pos, doom ? 122.0f : 88.0f, power * (0.32f + 0.1f * lv(CardId::Minefield)), true,
                Color{255, 170, 60, 255});
        mine.arm = 1000.0f;
        if (doom) {
            for (auto& o : a.mines) {
                if (o.arm < 900.0f && o.pos.distance_to(mine.pos) < 150.0f) o.arm = std::min(o.arm, 0.0f);
            }
        }
    }
    std::erase_if(a.mines, [](const Mine& mine) { return mine.arm > 900.0f; });

    bool alpha = st.level_of(CardId::AlphaPack) > 0;
    if (ready(CardId::WolfPack, 8.0f)) {
        int n = 1 + st.level_of(CardId::WolfPack) / 2 + (alpha ? 2 : 0);
        for (int k = 0; k < n; ++k) {
            float x = std::clamp(run.squad_x + (static_cast<float>(k) - static_cast<float>(n - 1) * 0.5f) * 62.0f,
                                 40.0f, VIRTUAL_W - 40.0f);
            a.wolves.push_back({{x, WALL_TOP - 24.0f}, {0, -300}, 6.5f, 0.0f, run.rng.uniform(0, 6), alpha});
        }
        c.game.sound.play(Sfx::BossRoar, 0.4f, 2.0f);
    }
    for (auto& w : a.wolves) {
        w.life -= dt;
        w.bite -= dt;
        w.gait += dt * 13.0f;
        int prey = nearest_enemy(run, w.pos, 520.0f, -1);
        Vec2 want{0, -220};
        if (prey >= 0) {
            auto& e = run.enemies[static_cast<size_t>(prey)];
            Vec2 d = e.pos - w.pos;
            want = d.normalized() * 430.0f;
            if (d.length() < e.radius + 26.0f && w.bite <= 0.0f) {
                w.bite = 0.3f;
                Vec2 at = e.pos;
                damage_enemy(c, prey, power * (0.34f + 0.10f * lv(CardId::WolfPack)) * (w.alpha ? 1.8f : 1.0f), false,
                             true, w.alpha ? 60.0f : 24.0f);
                shockwave(run, at, 4.0f, 38.0f, 0.16f, w.alpha ? Color{255, 214, 90, 230} : Color{150, 210, 255, 230});
            }
        }
        w.vel = w.vel + (want - w.vel) * std::min(1.0f, dt * 7.0f);
        w.pos += w.vel * dt;
        w.pos.x = std::clamp(w.pos.x, 20.0f, VIRTUAL_W - 20.0f);
        w.pos.y = std::clamp(w.pos.y, HUD_TOP + 20.0f, WALL_TOP - 16.0f);
    }
    std::erase_if(a.wolves, [](const Wolf& w) { return w.life <= 0.0f; });
}

void update_chain(Ctx& c, float dt) {
    auto& run = c.run;
    if (run.stats.chain_level <= 0) return;
    run.chain_timer -= dt;
    if (run.chain_timer > 0.0f) return;
    run.chain_timer = run.stats.chain_interval();
    int first = pick_front_enemy(run, {run.squad_x, SQUAD_Y}, 2000.0f);
    if (first == -1) return;
    float dmg = run.stats.damage * (2.0f + 0.5f * static_cast<float>(run.stats.chain_level)) *
                overflow_mult(run.soldiers) * run.synergies.elemental_mult();
    chain_lightning(c, first, run.stats.chain_targets(), dmg, {run.squad_x, SQUAD_Y - 30}, Color{190, 170, 255, 255},
                    run.stats.thunder_god);
    c.game.sound.play(Sfx::Zap, 0.35f, 0.8f);
}

void update_fx(Run& run, float dt) {
    for (auto& p : run.particles) {
        p.life -= dt;
        p.pos += p.vel * dt;
        p.vel = p.vel * std::exp(-p.drag * dt);
        p.vel.y += p.gravity * dt;
        p.rot += p.spin * dt;
        if (p.zgrav > 0.0f) {
            p.vz -= p.zgrav * dt;
            p.z += p.vz * dt;
            if (p.z <= 0.0f) {
                p.z = 0.0f;
                p.vz = std::abs(p.vz) > 90.0f ? -p.vz * 0.35f : 0.0f;
                p.vel = p.vel * 0.45f;
                p.spin *= 0.4f;
            }
        }
    }
    for (size_t i = 0; i < run.particles.size();) {
        if (run.particles[i].life <= 0.0f) {
            run.particles[i] = run.particles.back();
            run.particles.pop_back();
        } else {
            ++i;
        }
    }
    for (auto& t : run.texts) {
        t.life -= dt;
        t.pos.y += t.vy * dt;
        t.vy *= std::exp(-3.0f * dt);
    }
    std::erase_if(run.texts, [](const FloatText& t) { return t.life <= 0.0f; });
    for (auto& b : run.bolts) b.life -= dt;
    std::erase_if(run.bolts, [](const Bolt& b) { return b.life <= 0.0f; });
}

void update_coins(Ctx& c, float dt) {
    auto& run = c.run;
    for (auto& f : run.coin_flies) {
        f.t += dt;
        if (f.t < 0.3f) {
            f.pos += f.vel * dt;
            f.vel = f.vel * std::exp(-4.0f * dt);
        } else {
            Vec2 to = COIN_HUD - f.pos;
            float spd = 300.0f + 2400.0f * (f.t - 0.3f);
            float dist = to.length();
            if (dist < spd * dt + 8.0f) {
                f.t = -100.0f;
                run.coins += f.value;
                run.tally.coins_earned += f.value;
                c.game.sound.play(Sfx::Coin, 0.22f, run.rng.uniform(0.95f, 1.2f));
            } else {
                f.pos += to * (spd * dt / dist);
            }
        }
    }
    std::erase_if(run.coin_flies, [](const CoinFly& f) { return f.t < -50.0f; });
}

std::string boss_powers_text(const BossGenome& g) {
    std::string out;
    for (int i = 0; i < g.power_count; ++i) {
        if (i) out += " + ";
        out += boss_power_name(g.powers[static_cast<size_t>(i)]);
    }
    return out;
}

void adjust_threat_after_wave(Ctx& c) {
    auto& run = c.run;
    float lost = static_cast<float>(run.tally.wall_damage_taken - run.wave_damage_start) / run.stats.wall_max;
    if (lost < 0.02f)
        run.threat *= 1.55f;
    else if (lost < 0.08f)
        run.threat *= 1.25f;
    else if (lost > 0.4f)
        run.threat *= 0.7f;
    else if (lost > 0.2f)
        run.threat *= 0.85f;
    run.threat = std::clamp(run.threat, 0.6f, 30.0f);
    int tier = std::max(0, static_cast<int>(std::log(std::max(1.0f, run.threat)) / 0.42f));
    if (tier > run.threat_tier) {
        run.hint = std::format("THE HORDE ADAPTS - THREAT LEVEL {}", tier + 1);
        run.hint_timer = 2.5f;
        c.game.sound.play(Sfx::BossRoar, 0.5f, 1.4f);
    }
    run.threat_tier = tier;
}

void update_director(Run& run, float dt) {
    run.wall_damage_rate *= std::exp(-dt / 3.0f);
    if (run.stats.aegis_wall && run.wall_shield_max > 0.0f && run.wall_shield < run.wall_shield_max) {
        run.wall_shield = std::min(run.wall_shield_max, run.wall_shield + run.wall_shield_max * 0.03f * dt);
    }
}

struct StrikeTeam {
    const char* name;
    std::vector<EnemyType> members;
    bool flank;
};

// Reads how the player is winning and answers it: turrets draw saboteurs, a big squad draws
// artillery, an unguarded side draws runners.
StrikeTeam pick_strike_team(const Run& run) {
    using E = EnemyType;
    int stage = difficulty_for(run).stage;
    int turret_levels = 0;
    for (const auto& t : run.turrets) turret_levels += t.level;
    E guard = stage >= 3 ? E::Shielder : E::Brute;
    if (turret_levels >= 10 && stage >= 11 && run.strike_teams % 2 == 0) {
        return {"SABOTEURS!", {E::Disruptor, guard, guard, E::Disruptor}, false};
    }
    if (run.soldiers > 45 && stage >= 5 && run.strike_teams % 3 != 2) {
        return {"ARTILLERY TEAM!", {E::Spitter, guard, E::Spitter, guard, E::Spitter}, false};
    }
    if (stage >= 6)
        return {"SHADOW FLANK!", {E::Phantom, E::Runner, E::Phantom, E::Runner, E::Phantom, E::Berserker}, true};
    if (stage >= 2) return {"FLANKERS!", {E::Burrower, E::Runner, E::Runner, E::Burrower, E::Runner, E::Runner}, true};
    return {"FLANKERS!", {E::Brute, E::Runner, E::Runner, E::Runner, E::Runner, E::Runner}, true};
}

void send_strike_team(Ctx& c) {
    auto& run = c.run;
    StrikeTeam team = pick_strike_team(run);
    float x = team.flank ? smart_exposed_lane_x(run, 80.0f) : run.rng.uniform(170.0f, VIRTUAL_W - 170.0f);
    for (size_t i = 0; i < team.members.size(); ++i) {
        float off = (static_cast<float>(i) - static_cast<float>(team.members.size() - 1) * 0.5f) * 34.0f;
        Enemy& e = spawn_enemy(run, {0.0f, team.members[i], std::clamp(x + off, 34.0f, VIRTUAL_W - 34.0f)});
        e.rally_t = 1.6f;
        if (i == 0 && !e.elite) {
            e.elite = true;
            e.hp = e.max_hp = e.hp * 3.0f;
            e.radius *= 1.26f;
            e.coins *= 5;
            e.xp *= 4;
        }
    }
    run.strike_teams++;
    float_text(run, team.name, {std::clamp(x, 170.0f, VIRTUAL_W - 170.0f), HUD_TOP + 90}, Color{255, 120, 80, 255},
               40.0f, 1.8f);
    c.game.sound.play(Sfx::BossRoar, 0.6f, 1.5f);
}

// Returns how fast the wave clock should run. A field with nothing near the wall hurries the
// next surge along; a wall under real pressure earns a breather once the peak has passed.
float update_pacing(Ctx& c, float dt) {
    auto& run = c.run;
    if (!run.director) return 1.0f;
    float near = 0.0f;
    for (const auto& e : run.enemies) {
        if (e.dead || e.type == EnemyType::Barrel || e.pos.y < WALL_TOP - 330.0f) continue;
        near += e.type == EnemyType::Boss ? 6.0f : e.radius > 34.0f ? 2.5f : 1.0f;
    }
    float raw = std::min(1.5f, near / 24.0f + run.wall_damage_rate / std::max(1.0f, run.stats.wall_max) * 6.0f);
    run.intensity += (raw - run.intensity) * std::min(1.0f, dt * 1.5f);
    run.pace_t -= dt;
    switch (run.pace) {
    case Pace::Build:
        if (run.intensity > 0.8f) {
            run.pace = Pace::Peak;
            run.pace_t = 6.0f;
        }
        break;
    case Pace::Peak:
        if (run.pace_t <= 0.0f) {
            run.pace = Pace::Relax;
            run.pace_t = 4.0f;
        }
        return 1.0f;
    case Pace::Relax:
        if (run.pace_t <= 0.0f || run.intensity < 0.15f) run.pace = Pace::Build;
        return 0.4f;
    }
    auto d = difficulty_for(run);
    bool calm = run.intensity < 0.18f && !run.boss_alive() && run.spawn_cursor < run.spawns.size();
    run.calm_t = calm ? run.calm_t + dt : std::max(0.0f, run.calm_t - dt * 2.0f);
    if (run.calm_t > 6.0f && d.wave >= 2 && run.strike_teams < 1 + d.wave / 3) {
        run.calm_t = 0.0f;
        send_strike_team(c);
    }
    return calm ? 1.6f : 1.0f;
}

void begin_wave(Ctx& c) {
    auto& run = c.run;
    autopilot_log_wave(c.game);
    run.wave++;
    if (has_skill(run.skills, Skill::Reserves) && run.wave == 6) {
        run.soldiers = std::min(MAX_SOLDIERS, run.soldiers + 15);
        run.soldier_pop = 1.0f;
    }
    run.strike_teams = 0;
    run.calm_t = 0.0f;
    run.pace = Pace::Build;
    if (run.has_relic(RelicId::WarForge)) run.stats.turret_damage_mult *= 1.08f;
    if (run.has_relic(RelicId::WarHorn) && run.frenzy_t <= 0.0f) {
        float kept = run.rage;
        run.rage = 1.0f;
        trigger_frenzy(c.game);
        run.rage = kept;
    }
    run.ground_reset = true;
    auto d = difficulty_for(run);
    if (run.wave_theme_pending) {
        run.wave_theme_pending = false;
        apply_theme(run);
        init_stage_zones(run);
        run.banner = {run.theme.name, stage_hazard_def(run.theme.hazard).name, run.theme.accent, 2.4f, 2.4f};
    }
    if (run.stats.aegis_wall) {
        run.wall_shield_max = run.stats.wall_max * 0.2f;
        run.wall_shield = run.wall_shield_max;
    }
    run.spawns = build_wave(d.stage, d.wave, run.rng);
    run.mod = roll_wave_mod(d.stage, d.wave, run.rng);
    run.wave_damage_start = run.tally.wall_damage_taken;
    float count_mult = threat_count_mult(run.threat);
    if (run.mod == WaveMod::Swarm) count_mult *= 2.0f;
    if (run.mod == WaveMod::Giants) count_mult *= 0.65f;
    if (run.mod == WaveMod::Siege) {
        for (int k = 0; k < 3; ++k) {
            run.spawns.push_back({wave_duration(d.wave) * (0.2f + 0.25f * static_cast<float>(k)), EnemyType::Barrel,
                                  run.rng.uniform(90.0f, VIRTUAL_W - 90.0f)});
        }
        run.spawns.push_back(
            {wave_duration(d.wave) * 0.45f, d.stage >= 8 ? EnemyType::Juggernaut : EnemyType::Brute, VIRTUAL_W * 0.5f});
    } else if (run.mod == WaveMod::Ambush) {
        EnemyType amb = d.stage >= 6 ? EnemyType::Phantom : EnemyType::Runner;
        for (int k = 0; k < 6; ++k) {
            float ax =
                (k % 2 == 0) ? run.rng.uniform(42.0f, 120.0f) : run.rng.uniform(VIRTUAL_W - 120.0f, VIRTUAL_W - 42.0f);
            run.spawns.push_back({wave_duration(d.wave) * (0.15f + 0.12f * static_cast<float>(k)), amb, ax});
        }
    }
    if (run.has_relic(RelicId::PowderKeg)) {
        size_t n = run.spawns.size();
        for (size_t i = 0; i < n; ++i) {
            if (run.spawns[i].type != EnemyType::Barrel) continue;
            SpawnEvent twin = run.spawns[i];
            twin.x = run.rng.uniform(80.0f, VIRTUAL_W - 80.0f);
            run.spawns.push_back(twin);
        }
    }
    std::ranges::sort(run.spawns, {}, &SpawnEvent::time);
    if (run.endless) {
        // Endless Mode: shift biomes/hazards every 5 waves, escalate bosses (double boss at wave 20+!),
        // and rotate twists across realms so every 5-wave chapter feels fresh!
        if (d.wave == WAVES_PER_STAGE && run.wave >= 20) {
            run.spawns.push_back({wave_duration(d.wave) * 0.55f, EnemyType::Boss, VIRTUAL_W * 0.28f, true});
        }
    }
    if (count_mult != 1.0f) {
        std::vector<SpawnEvent> scaled;
        for (const auto& ev : run.spawns) {
            if (ev.type == EnemyType::Boss) {
                scaled.push_back(ev);
                continue;
            }
            float n = count_mult;
            while (n >= 1.0f || run.rng.chance(n)) {
                SpawnEvent copy = ev;
                if (!scaled.empty() && n < count_mult) {
                    copy.time += run.rng.uniform(0.0f, 1.5f);
                    copy.x = std::clamp(copy.x + run.rng.uniform(-60, 60), 30.0f, VIRTUAL_W - 30.0f);
                }
                scaled.push_back(copy);
                n -= 1.0f;
                if (n <= 0.0f) break;
            }
            if (scaled.size() > 1200) break;
        }
        std::ranges::sort(scaled, {}, &SpawnEvent::time);
        run.spawns = std::move(scaled);
    }
    run.spawn_cursor = 0;
    run.wave_time = 0.0f;
    run.phase = WavePhase::Fighting;
    run.gate_timer = std::min(run.gate_timer, 4.0f);
    bool boss = d.wave == WAVES_PER_STAGE || d.wave == MINI_BOSS_WAVE;
    std::string title =
        run.endless ? std::format("WAVE {}", run.wave) : std::format("WAVE {}/{}", run.wave, WAVES_PER_STAGE);
    if (boss) {
        const BossGenome& genome = d.wave == WAVES_PER_STAGE ? run.boss : run.mini_boss;
        run.banner = {genome.name, std::format("{}  -  {}", title, boss_powers_text(genome)), Color{255, 80, 70, 255},
                      3.0f, 3.0f};
        c.game.play_music("boss");
        c.game.sound.play(Sfx::BossRoar, 0.9f);
    } else {
        std::string sub = run.wave == 1 ? run.theme.tagline : "HERE THEY COME";
        run.banner = {title, sub, WHITE, 2.2f, 2.2f};
    }
    if (run.mod != WaveMod::None) {
        run.banner = {wave_mod_def(run.mod).name, wave_mod_def(run.mod).desc, Color{255, 150, 60, 255}, 2.6f, 2.6f};
    }
}

void finish_run(Game& game, bool won) {
    auto& run = *game.run;
    if (run.finished) return;
    run.finished = true;
    auto& meta = game.meta;
    RunResult r;
    r.won = won;
    r.endless = run.endless;
    r.stage = run.stage;
    r.difficulty = run.difficulty;
    r.waves_cleared = won ? run.wave : std::max(0, run.wave - 1);
    r.tally = run.tally;
    r.wall_low = run.wall_low;
    float diff_gem = difficulty_spec(run.difficulty).gem_mult;
    r.gems = static_cast<int>(std::round(
                 static_cast<float>(gems_for_run(difficulty_for(run).stage, r.waves_cleared, 0, won)) * diff_gem)) +
             run.gems_found;
    if (run.endless) {
        r.gems = static_cast<int>(std::round(static_cast<float>(r.waves_cleared * 5 + (r.waves_cleared / 5) * 18 +
                                                                (r.waves_cleared / 10) * 35) *
                                             diff_gem)) +
                 run.gems_found;
    }
    float reward = oath_reward_mult(run.oaths);
    r.gems = static_cast<int>(std::lround(static_cast<float>(r.gems) * reward));
    r.oaths = run.oaths;
    r.daily = run.daily;
    if (won && !run.endless) {
        r.stars = stars_for_wall(run.wall_low);
        int before = meta.stars[static_cast<size_t>(std::clamp(run.stage, 0, MAX_STAGE))];
        r.new_stars = std::max(0, r.stars - before);
        r.new_unlock = meta.unlocked_stage == run.stage && run.stage < MAX_STAGE;
        r.unlocks = meta.finish_stage(run.stage, r.stars);
        r.new_oath_record = meta.record_oaths(run.stage, oath_count(run.oaths));
        r.chest = meta.open_chest(run.stage, r.stars, oath_count(run.oaths), run.rng);
        if (run.daily) {
            int bonus = meta.claim_daily_challenge(today_index(), run.stage);
            if (bonus > 0) r.unlocks.push_back(std::format("DAILY CHALLENGE: +{} GEMS", bonus));
        }
    }
    for (size_t h = 0; h < HERO_COUNT; ++h) {
        int before_lv = meta.hero_lv(static_cast<int>(h));
        meta.hero_casts[h] += run.tally.hero_casts[h];
        r.hero_ups[h] = meta.hero_lv(static_cast<int>(h)) > before_lv ? meta.hero_lv(static_cast<int>(h)) : 0;
    }
    r.rank_before = meta.rank;
    r.rank_xp_before = meta.rank_xp;
    r.rank_xp = rank_xp_for_run(difficulty_for(run).stage, r.waves_cleared, run.tally.bosses, run.tally.breaks,
                                run.tally.dodges, won, reward * diff_gem);
    r.rank_ups = meta.add_rank_xp(r.rank_xp);
    int claimable_before = meta.claimable_missions();
    meta.gems += r.gems;
    meta.record(Lifetime::Kills, run.tally.kills);
    meta.record(Lifetime::BossKills, run.tally.bosses);
    meta.record(Lifetime::EliteKills, run.tally.elites);
    meta.record(Lifetime::GatesTaken, run.tally.gates_taken);
    meta.record(Lifetime::MostSoldiers, run.tally.max_soldiers);
    meta.record(Lifetime::CardsTaken, run.tally.cards_taken);
    meta.record(Lifetime::CoinsEarned, run.tally.coins_earned);
    if (run.endless) meta.record(Lifetime::BestEndlessWave, r.waves_cleared);
    meta.tutorial_done = true;
    if (meta.claimable_missions() > claimable_before) game.toast("NEW MISSION REWARD!", Color{255, 210, 70, 255});
    game.result = std::move(r);
    game.save();
    game.states.request(GameStateId::Results);
}

void open_relics(Ctx& c) {
    auto& run = c.run;
    run.relic_pending = false;
    run.relic_offer = roll_relics(run.relics, run.rank, run.rng);
    if (run.relic_offer.empty()) return;
    run.pick_kind = PickKind::Relic;
    run.picking = true;
    run.pick_anim = 0.0f;
    run.pick_focus = std::min(1, static_cast<int>(run.relic_offer.size()) - 1);
    c.game.sound.play(Sfx::Victory, 0.7f, 1.25f);
}

void take_relic(Game& game, int index) {
    auto& run = *game.run;
    if (index < 0 || index >= static_cast<int>(run.relic_offer.size())) return;
    RelicId id = run.relic_offer[static_cast<size_t>(index)];
    run.relics[static_cast<size_t>(id)] = true;
    run.relic_order.push_back(id);
    game.meta.relics_found |= 1u << static_cast<int>(id);
    if (id == RelicId::GlassCannon) {
        run.stats.wall_max *= 0.65f;
        run.wall_hp = std::min(run.wall_hp, run.stats.wall_max);
    }
    run.picking = false;
    run.pick_kind = PickKind::Card;
    run.flash = 0.35f;
    run.zoom_kick = 0.8f;
    run.banner = {relic_def(id).name, "RELIC CLAIMED", relic_def(id).color, 1.8f, 1.8f};
    game.sound.play(Sfx::Gem, 1.0f, 0.8f);
    for (int r = 0; r < 3; ++r) {
        shockwave(run, {run.squad_x, SQUAD_Y}, 30.0f, 240.0f + 130.0f * static_cast<float>(r),
                  0.5f + 0.12f * static_cast<float>(r), relic_def(id).color);
    }
}

void open_cards(Ctx& c) {
    auto& run = c.run;
    run.offer = roll_cards(run.stats, run.rng);
    run.pick_kind = PickKind::Card;
    run.pick_focus = std::min(1, run.offer_count - 1);
    run.picking = true;
    run.pick_anim = 0.0f;
    c.game.sound.play(Sfx::LevelUp, 0.8f);
    Vec2 at{run.squad_x, SQUAD_Y};
    shockwave(run, at, 20.0f, 220.0f, 0.5f, Color{255, 220, 90, 220});
    for (int i = 0; i < 24; ++i) {
        float a = run.rng.uniform(-PI, 0.0f);
        float sp = run.rng.uniform(160, 380);
        additive_particle(run, at, {std::cos(a) * sp, std::sin(a) * sp}, run.rng.uniform(0.5f, 0.9f), 7.0f, 2.0f,
                          Color{255, 220, 90, 255}, PStar, 2.5f);
    }
}

} // namespace

float squad_power_estimate(const Run& run) {
    return squad_power(run);
}

std::string loot_label(const Loot& f) {
    switch (f.kind) {
    case LootKind::Soldiers:
        return std::format("+{} {}S", f.amount, unit_def(f.unit).name);
    case LootKind::Turret:
        return std::format("FREE {}", turret_def(f.turret).name);
    case LootKind::Card:
        return "FREE UPGRADE";
    case LootKind::Coins:
        return std::format("+{} COINS", f.amount);
    case LootKind::Gems:
        return std::format("+{} GEMS", f.amount);
    }
    return "";
}

Difficulty difficulty_for(const Run& run) {
    if (!run.endless) return {run.stage, std::max(run.wave, 1)};
    int w = std::max(run.wave, 1);
    return {1 + (w - 1) / WAVES_PER_STAGE, (w - 1) % WAVES_PER_STAGE + 1};
}

int theme_key_for(const Run& run) {
    if (!run.endless) return run.stage;
    int realm = 1 + std::max(0, run.wave - 1) / 5;
    return 100 + realm;
}

void apply_theme(Run& run) {
    int key = theme_key_for(run);
    run.theme = make_theme(key);
    run.boss = make_boss(key, false);
    run.mini_boss = make_boss(key, true);
}

void start_run(Game& game) {
    game.run = std::make_unique<Run>();
    auto& run = *game.run;
    g_grid.build(run.enemies);
    auto& meta = game.meta;
    run.daily = game.request.daily;
    run.oaths = game.request.oaths;
    run.rank = meta.rank;
    run.rng = game.request.seed != 0 ? Rng{game.request.seed}
                                     : Rng{static_cast<uint64_t>(std::time(nullptr)) * 2654435761ull +
                                           static_cast<uint64_t>(GetRandomValue(0, 1 << 30))};
    run.stage = game.request.endless ? 1 : game.request.stage;
    run.difficulty = game.request.difficulty;
    run.unlocked_stage =
        game.request.endless ? std::max(meta.unlocked_stage, 5) : std::max(meta.unlocked_stage, run.stage);
    run.endless = game.request.endless;
    run.endless_record_announced = false;
    run.stats = meta.initial_stats();
    run.turret_cost_mult = meta.turret_cost_mult();
    run.xp_gain_mult = meta.xp_gain_mult();
    run.squad = meta.squad();
    run.synergies = compute_synergies(run.squad);
    for (int u = 0; u < UNIT_COUNT; ++u)
        run.unit_levels[static_cast<size_t>(u)] = std::max(1, meta.unit_levels[static_cast<size_t>(u)]);
    run.soldiers = meta.starting_soldiers();
    run.tally.max_soldiers = run.soldiers;
    run.coins = meta.starting_coins() + 40;
    if (has_oath(run.oaths, Oath::ThinWall)) run.stats.wall_max *= 0.6f;
    if (has_oath(run.oaths, Oath::CostlySteel)) run.turret_cost_mult *= 1.6f;
    run.offer_count = has_oath(run.oaths, Oath::Famine) ? 2 : 3;
    run.wall_hp = run.stats.wall_max;
    run.skills = meta.skills;
    for (int h = 0; h < HERO_COUNT; ++h) run.hero_lv[static_cast<size_t>(h)] = meta.hero_lv(h);
    if (has_skill(run.skills, Skill::FirstTurret)) run.turrets[1] = Turret{TurretType::Cannon, 1};
    if (has_skill(run.skills, Skill::HeroReady)) run.ali_charge = run.salama_charge = run.rage = 1.0f;
    if (has_skill(run.skills, Skill::HeadStart)) {
        run.pending_levels = 1;
        run.card_delay = 0.8f;
    }
    if (has_skill(run.skills, Skill::OpeningSalvo)) {
        static constexpr std::array<CardId, 6> openers{CardId::Skyfall,     CardId::SawDrone,  CardId::FrostOrb,
                                                       CardId::GravityWell, CardId::Minefield, CardId::WolfPack};
        apply_card(run.stats, openers[static_cast<size_t>(run.rng.range(0, 5))]);
    }
    run.rerolls = meta.rerolls();
    run.phase = WavePhase::Intro;
    run.phase_timer = 2.0f;
    run.airstrike_cd = 10.0f;
    int vis = visible_soldiers(run.soldiers);
    for (int i = 0; i < 64; ++i)
        run.soldier_off_cur[static_cast<size_t>(i)] = soldier_offset(i, std::max(1, vis), run.formation);
    apply_theme(run);
    init_stage_zones(run);
    run.start_power = squad_power(run);
    run.wave = autopilot_start_wave() - 1;
    run.banner = {run.endless ? "ENDLESS" : std::format("STAGE {}", run.stage),
                  run.endless ? "HOW LONG CAN YOU LAST?"
                              : std::format("{}  -  {}", run.theme.name, stage_hazard_def(run.theme.hazard).name),
                  run.theme.accent, 2.5f, 2.5f};
    if (!meta.tutorial_done) {
        run.hint = "DRAG OR A/D TO MOVE  |  PRESS F TO CHANGE FORMATION";
        run.hint_timer = 4.5f;
    }
    game.play_music(run.stage % 2 ? "battle" : "battle2");
}

void cycle_formation(Game& game) {
    if (!game.run) return;
    auto& run = *game.run;
    if (run.picking || run.phase == WavePhase::Lost) return;
    int next = (static_cast<int>(run.formation) + 1) % static_cast<int>(Formation::Count);
    run.formation = static_cast<Formation>(next);
    run.squad_target_x = clamp_squad_x(run.squad_target_x, visible_soldiers(run.soldiers), run.formation);
    game.sound.play(Sfx::Click, 0.8f, 1.15f);
    float_text(run, std::format("{} FORMATION", formation_name(run.formation)), {run.squad_x, SQUAD_Y - 46},
               Color{150, 230, 255, 255}, 26.0f, 1.0f);
    shockwave(run, {run.squad_x, SQUAD_Y + 12}, 25.0f, 115.0f, 0.25f, Color{130, 220, 255, 160});
}

void pick_card(Game& game, int index) {
    auto& run = *game.run;
    if (!run.picking) return;
    if (run.pick_kind == PickKind::Relic) {
        take_relic(game, index);
        return;
    }
    if (index < 0 || index >= run.offer_count) return;
    CardId id = run.offer[static_cast<size_t>(index)];
    float old_max = run.stats.wall_max;
    auto fx = apply_card(run.stats, id);
    run.wall_hp += run.stats.wall_max - old_max;
    if (fx.repair_fraction > 0.0f) {
        run.wall_hp = std::min(run.stats.wall_max, run.wall_hp + run.stats.wall_max * fx.repair_fraction);
    }
    if (fx.grant_shield) {
        run.wall_shield_max = run.stats.wall_max * 0.2f;
        run.wall_shield = run.wall_shield_max;
    }
    if (fx.call_in) {
        std::vector<UnitType> options;
        for (int u = 0; u < UNIT_COUNT; ++u) {
            auto ut = static_cast<UnitType>(u);
            if (std::ranges::find(run.squad, ut) == run.squad.end()) options.push_back(ut);
        }
        if (!options.empty()) {
            UnitType pick = options[static_cast<size_t>(run.rng.range(0, static_cast<int>(options.size()) - 1))];
            run.squad.push_back(pick);
            run.synergies = compute_synergies(run.squad);
            float_text(run, std::format("{} JOINED!", unit_def(pick).name), {VIRTUAL_W * 0.5f, 700},
                       Color{140, 220, 255, 255}, 34.0f, 1.6f);
        }
    }
    if (fx.soldiers > 0) {
        int add = fx.soldiers + run.soldiers / 12;
        run.soldiers = std::min(MAX_SOLDIERS, run.soldiers + add);
        run.soldier_pop = 1.0f;
        run.tally.max_soldiers = std::max(run.tally.max_soldiers, run.soldiers);
    }
    run.tally.cards_taken++;
    run.pending_levels--;
    run.picking = false;
    game.sound.play(Sfx::CardPick, 0.9f);
    Ctx c{game, run};
    float_text(run, card_def(id).name, {VIRTUAL_W * 0.5f, 760}, Color{255, 230, 120, 255}, 40.0f, 1.2f);
    if (card_def(id).rarity == Rarity::Evolution) {
        run.flash = 0.6f;
        run.zoom_kick = 1.0f;
        run.evolved = id;
        run.evolve_t = 1.9f;
        game.sound.play(Sfx::Victory, 0.8f, 1.3f);
        Vec2 at{run.squad_x, SQUAD_Y};
        for (int r = 0; r < 3; ++r)
            shockwave(run, at, 30.0f, 300.0f + 120.0f * static_cast<float>(r), 0.5f + 0.15f * static_cast<float>(r),
                      Color{255, 170, 40, 220});
    }
    if (run.pending_levels > 0) open_cards(c);
}

void reroll_cards(Game& game) {
    auto& run = *game.run;
    if (!run.picking || run.pick_kind != PickKind::Card) return;
    if (run.rerolls > 0) {
        run.rerolls--;
    } else {
        int cost = reroll_cost(run);
        if (run.coins < cost) return;
        run.coins -= cost;
        run.coin_rerolls++;
    }
    run.offer = roll_cards(run.stats, run.rng);
    run.pick_anim = 0.0f;
    game.sound.play(Sfx::CardPick, 0.6f, 1.3f);
}

Link slot_link(const Run& run, int left) {
    if (!run.turret_links || left < 0 || left + 1 >= TURRET_SLOTS) return Link::None;
    return turret_link(run.turrets[static_cast<size_t>(left)].type, run.turrets[static_cast<size_t>(left) + 1].type);
}

bool fire_ultimate(Game& game, int slot) {
    auto& run = *game.run;
    auto& t = run.turrets[static_cast<size_t>(slot)];
    if (t.type == TurretType::None || t.charge < 1.0f || t.jam_timer > 0.0f || run.phase == WavePhase::Lost)
        return false;
    bool any =
        std::ranges::any_of(run.enemies, [](const Enemy& e) { return !e.dead && !e.entering && e.pos.y > HUD_TOP; });
    if (!any) return false;
    Ctx c{game, run};
    TurretTune k = tune_turret(run, slot);
    // Masteries trade rate for damage; an ultimate is paid at the turret's full weight either way.
    float dmg = turret_damage(t.type, t.level, difficulty_for(run).stage) * run.stats.turret_damage_mult;
    Vec2 pos = turret_pos(slot);
    Color col = turret_def(t.type).color;
    t.charge = 0.0f;
    t.ult_flash = 0.6f;
    t.recoil = 1.0f;
    run.zoom_kick = std::max(run.zoom_kick, 0.6f);
    add_shake(run, 12.0f);
    shockwave(run, pos, 20.0f, 320.0f, 0.45f, col);
    Vec2 crowd = densest_point(run, 150.0f);
    switch (t.type) {
    case TurretType::Cannon:
        for (int i = 0; i < 12; ++i) {
            Vec2 to{44.0f + 57.0f * static_cast<float>(i),
                    std::clamp(crowd.y + run.rng.uniform(-70, 70), HUD_TOP + 40.0f, WALL_TOP - 50.0f)};
            lob(run, pos, to, 0.45f + 0.07f * static_cast<float>(i), dmg * 2.6f, 98.0f, k, true);
        }
        game.sound.play(Sfx::Cannon, 1.0f, 0.7f);
        break;
    case TurretType::Tesla: {
        int first = nearest_enemy(run, crowd, 400.0f, -1);
        for (int i = 0; i < 3 && first >= 0; ++i)
            chain_lightning(c, first, 28, dmg * 2.4f, {crowd.x + 90.0f * static_cast<float>(i - 1), HUD_TOP},
                            Color{190, 230, 255, 255}, true);
        run.flash = std::max(run.flash, 0.25f);
        game.sound.play(Sfx::Zap, 1.0f, 0.5f);
        break;
    }
    case TurretType::Flamer:
        for (int i = 0; i < 7; ++i)
            run.zones.push_back({ZoneKind::NapalmPool,
                                 {54.0f + 102.0f * static_cast<float>(i), WALL_TOP - 130.0f},
                                 78.0f,
                                 6.0f,
                                 6.0f,
                                 0.0f,
                                 run.rng.uniform(0, 100),
                                 true});
        for (int i = 0; i < static_cast<int>(run.enemies.size()); ++i) {
            auto& e = run.enemies[static_cast<size_t>(i)];
            if (e.dead || e.pos.y < WALL_TOP - 330.0f) continue;
            e.knock += 130.0f * (1.0f - e.knock_resist * 0.7f);
            e.at_wall = false;
            e.burn_timer = 4.0f;
            e.burn_dps = std::max(e.burn_dps, dmg * 14.0f);
            damage_enemy(c, i, dmg * 24.0f, false, false, 0.0f);
        }
        game.sound.play(Sfx::Flame, 1.0f, 0.6f);
        break;
    case TurretType::Laser:
        for (int i = -4; i <= 4; ++i)
            beam(c, pos, -PI * 0.5f + 0.17f * static_cast<float>(i), 20.0f, dmg * 2.2f, true, true, k.ion, col);
        game.sound.play(Sfx::Laser, 1.0f, 0.6f);
        break;
    case TurretType::Frost:
        for (int i = 0; i < static_cast<int>(run.enemies.size()); ++i) {
            auto& e = run.enemies[static_cast<size_t>(i)];
            if (e.dead || e.entering || e.phase_invuln > 0.0f) continue;
            if (e.type == EnemyType::Boss)
                apply_frost(run, e, 0.35f, 20.0f);
            else
                e.freeze_timer = std::max(e.freeze_timer, 3.2f);
            burst(run, e.pos, 2, Color{190, 244, 255, 255}, 120.0f, 4.0f, PStar, 0.5f);
            damage_enemy(c, i, dmg * 2.0f, false, false, 0.0f);
        }
        for (int r = 0; r < 3; ++r)
            shockwave(run, pos, 30.0f, 700.0f + 240.0f * static_cast<float>(r), 0.7f + 0.15f * static_cast<float>(r),
                      Color{170, 240, 255, 210});
        game.sound.play(Sfx::IceBreak, 1.0f, 0.5f);
        break;
    case TurretType::Missile:
        for (int i = 0; i < 18; ++i)
            launch_rocket(run, pos, -PI * 0.5f + (static_cast<float>(i) / 17.0f - 0.5f) * 2.4f, -1, crowd, dmg * 1.1f,
                          78.0f, true, false, k.firebomb && i % 4 == 0);
        game.sound.play(Sfx::Cannon, 1.0f, 1.3f);
        break;
    case TurretType::None:
    case TurretType::Count:
        break;
    }
    return true;
}

void build_or_upgrade(Game& game, int slot, TurretType type, int spec) {
    auto& run = *game.run;
    auto& t = run.turrets[static_cast<size_t>(slot)];
    if (!turret_unlocked(type, run.unlocked_stage)) return;
    if (t.type != TurretType::None && t.type != type) return;
    if (t.level >= TURRET_MAX_LEVEL) return;
    if (t.level + 1 == TURRET_SPEC_LEVEL && t.spec == 0 && spec != 1 && spec != 2) return;
    int cost = turret_upgrade_cost(type, t.level, run.turret_cost_mult);
    if (run.coins < cost) return;
    run.coins -= cost;
    t.type = type;
    t.level++;
    if (t.level == TURRET_SPEC_LEVEL && t.spec == 0) t.spec = spec;
    t.cooldown = 0.3f;
    game.meta.record(Lifetime::TurretsBuilt, t.level == 1 ? 1 : 0);
    game.sound.play(Sfx::Build, 0.9f);
    Vec2 p = turret_pos(slot);
    burst(run, p, 20, Color{255, 230, 120, 255}, 260.0f, 5.0f, PStar, 0.6f);
    particle(run, p, {}, 0.4f, 20.0f, 90.0f, Color{255, 255, 200, 200}, PRing, 0.0f);
    float_text(run,
               t.level == TURRET_SPEC_LEVEL ? std::string(turret_spec(t.type, t.spec).name)
                                            : std::format("LV {}", t.level),
               p + Vec2{0, -50}, Color{255, 230, 120, 255}, 30.0f);
}

void sell_turret(Game& game, int slot) {
    auto& run = *game.run;
    auto& t = run.turrets[static_cast<size_t>(slot)];
    if (t.type == TurretType::None) return;
    int refund = turret_refund(t.type, t.level, run.turret_cost_mult);
    run.coins += refund;
    float_text(run, std::format("+{}", refund), turret_pos(slot) + Vec2{0, -40}, Color{255, 220, 80, 255}, 30.0f);
    t = Turret{};
    game.sound.play(Sfx::Coin, 0.6f);
}

int saw_count(const Run& run) {
    if (run.stats.level_of(CardId::SawDrone) == 0) return 0;
    return run.stats.level_of(CardId::Buzzstorm) > 0 ? 3 : 1;
}

Vec2 saw_position(const Run& run, int index) {
    float t = run.time * 0.85f + static_cast<float>(index) * 2.1f;
    return {VIRTUAL_W * 0.5f + std::sin(t * 1.3f) * 300.0f,
            560.0f + std::sin(t * 0.83f + static_cast<float>(index)) * 270.0f};
}

bool boss_has_final_phase(const Run& run) {
    return run.stage == 10 || run.stage == 15 || run.stage == 20 || run.difficulty == DifficultyMode::Nightmare;
}

int reroll_cost(const Run& run) {
    return static_cast<int>(80.0f * std::pow(1.6f, static_cast<float>(run.coin_rerolls)));
}

int overdrive_cost(const Run& run) {
    float stage_k = 1.0f + 0.25f * static_cast<float>(difficulty_for(run).stage - 1);
    return static_cast<int>(200.0f * stage_k * std::pow(1.35f, static_cast<float>(run.overdrives)));
}

void overdrive_turret(Game& game, int slot) {
    auto& run = *game.run;
    auto& t = run.turrets[static_cast<size_t>(slot)];
    int cost = overdrive_cost(run);
    if (t.type == TurretType::None || t.level < TURRET_MAX_LEVEL || t.overdrive_t > 0.0f || run.coins < cost) return;
    run.coins -= cost;
    run.overdrives++;
    t.overdrive_t = 10.0f;
    t.jam_timer = 0.0f;
    Vec2 p = turret_pos(slot);
    shockwave(run, p, 20.0f, 170.0f, 0.4f, Color{255, 160, 60, 230});
    burst(run, p, 24, Color{255, 190, 80, 255}, 320.0f, 6.0f, PStar, 0.6f);
    float_text(run, "OVERDRIVE!", p + Vec2{0, -52}, Color{255, 180, 70, 255}, 32.0f, 1.2f);
    game.sound.play(Sfx::Build, 1.0f, 1.4f);
}

float safest_squad_x(const Run& run, float want_x) {
    int visible = visible_soldiers(run.soldiers);
    float hw = formation_half_width(visible, run.formation);
    struct Danger {
        float x, half, weight;
    };
    std::vector<Danger> dangers;
    for (const auto& s : run.strikes) {
        if (s.delay <= 0.0f && s.t > 0.2f) dangers.push_back({s.x, s.half, 1.0f});
    }
    for (const auto& m : run.boss_meteors) {
        if (m.target.y > WALL_BOTTOM && m.t > 0.2f) dangers.push_back({m.target.x, m.radius, 0.9f});
    }
    for (const auto& w : run.boss_waves) {
        if ((WALL_TOP - w.pos.y) / w.speed < 1.0f) dangers.push_back({w.pos.x, w.width * 0.5f, 0.6f});
    }
    for (const auto& h : run.hostiles) {
        if (h.eta() < 0.9f) dangers.push_back({h.land_x, h.half(), 0.45f});
    }
    for (const auto& e : run.enemies) {
        bool lane = e.telegraph_kind == 1 && e.telegraph_t > 0.0f && e.telegraph_t < 0.75f;
        if (!e.dead && e.type == EnemyType::Boss && (lane || e.assault == 1))
            dangers.push_back({e.telegraph_x, e.radius * 1.2f, 1.0f});
    }
    for (const auto& b : run.boss_beams) {
        float dy = WALL_TOP - b.origin.y;
        if (dy > 10.0f && std::sin(b.angle) > 0.1f) {
            float hit = b.origin.x + dy / std::tan(b.angle);
            dangers.push_back({hit - b.sweep_dir * 60.0f, 90.0f, 0.8f});
        }
    }
    if (dangers.empty()) return want_x;
    float best_x = want_x;
    float best = 1e9f;
    for (int i = 0; i <= 36; ++i) {
        float x = clamp_squad_x(static_cast<float>(i) * 20.0f, visible, run.formation);
        float cost = std::abs(x - want_x) * 0.0004f + std::abs(x - run.squad_x) * 0.0006f;
        for (const auto& d : dangers) {
            float overlap = std::min(x + hw, d.x + d.half) - std::max(x - hw, d.x - d.half);
            if (overlap > 0.0f) cost += d.weight * overlap / (2.0f * hw);
        }
        if (cost < best) {
            best = cost;
            best_x = x;
        }
    }
    return best_x;
}

int repair_cost(const Run& run) {
    return 80 + 60 * run.repairs;
}

int wall_tier(const Run& run) {
    if (run.stats.aegis_wall || run.stats.wall_max >= 1950.0f || run.stats.level_of(CardId::Fortify) >= 2) return 2;
    if (run.stats.wall_max >= 1300.0f || run.stats.level_of(CardId::Fortify) >= 1) return 1;
    return 0;
}

void repair_wall(Game& game) {
    auto& run = *game.run;
    int cost = repair_cost(run);
    if (run.coins < cost || run.wall_hp >= run.stats.wall_max) return;
    run.coins -= cost;
    run.repairs++;
    float pct = 0.2f + 0.06f * static_cast<float>(run.stats.field_repair_level);
    run.wall_hp = std::min(run.stats.wall_max, run.wall_hp + run.stats.wall_max * pct);
    game.sound.play(Sfx::Build, 0.9f, 0.8f);
    for (int i = 0; i < 24; ++i) {
        Vec2 p{run.rng.uniform(0, VIRTUAL_W), run.rng.uniform(WALL_TOP, WALL_BOTTOM)};
        additive_particle(run, p, {0, -60}, 0.7f, 6.0f, 1.0f, Color{120, 255, 150, 255}, PGlow, 1.0f);
    }
    float_text(run, std::format("+{:.0f}% WALL", pct * 100.0f), {VIRTUAL_W * 0.5f, WALL_TOP - 30},
               Color{120, 255, 150, 255}, 34.0f);
}

void trigger_frenzy(Game& game) {
    auto& run = *game.run;
    if (run.rage < 1.0f || run.frenzy_t > 0.0f || run.phase == WavePhase::Lost) return;
    if (run.has_relic(RelicId::EchoDrum)) {
        run.ali_charge = std::min(1.0f, run.ali_charge + 0.3f);
        run.salama_charge = std::min(1.0f, run.salama_charge + 0.3f);
    }
    run.rage = 0.0f;
    run.tally.hero_casts[2]++;
    int hl = run.hero_lv[2];
    run.frenzy_t = (6.0f + 1.5f * static_cast<float>(run.stats.level_of(CardId::Adrenaline))) * hero_power(hl);
    if (hl >= 3) {
        run.soldiers = std::min(MAX_SOLDIERS, run.soldiers + (hl >= 5 ? 14 : 6));
        run.soldier_pop = 1.0f;
        run.tally.max_soldiers = std::max(run.tally.max_soldiers, run.soldiers);
    }
    run.zoom_kick = 0.8f;
    run.flash = 0.35f;
    run.banner = {"OMAR'S RALLY!", "YALLA! x2 FIRE RATE + CRIT + PUSH", Color{255, 190, 50, 255}, 1.2f, 1.2f, true};
    game.sound.play(Sfx::BossRoar, 0.7f, 1.6f);
    game.sound.play(Sfx::LevelUp, 0.8f, 0.8f);
    // Rally wave pushes back monsters crowding the wall!
    for (auto& e : run.enemies) {
        if (!e.dead && e.pos.y > WALL_TOP - 180.0f) {
            e.knock += 110.0f * (1.0f - e.knock_resist * 0.6f);
            e.at_wall = false;
        }
    }
    Vec2 at{run.squad_x, SQUAD_Y};
    for (int r = 0; r < 2; ++r)
        shockwave(run, at, 30.0f, 260.0f + 140.0f * static_cast<float>(r), 0.45f, Color{255, 190, 50, 220});
}

void trigger_ali(Game& game) {
    auto& run = *game.run;
    if (run.ali_charge < 1.0f || run.ali_t >= 0.0f || run.phase == WavePhase::Lost) return;
    if (run.has_relic(RelicId::EchoDrum)) {
        run.rage = std::min(1.0f, run.rage + 0.3f);
        run.salama_charge = std::min(1.0f, run.salama_charge + 0.3f);
    }
    run.ali_charge = 0.0f;
    run.ali_t = 0.0f;
    run.tally.hero_casts[0]++;
    int hl = run.hero_lv[0];
    int adr = run.stats.level_of(CardId::Adrenaline);
    float heal = run.stats.wall_max * (0.10f + 0.03f * static_cast<float>(adr)) * hero_power(hl);
    if (run.wall_hp < run.stats.wall_max) run.wall_hp = std::min(run.stats.wall_max, run.wall_hp + heal);
    run.banner = {"ALI'S PEACE SIGN!", "HORDE CHARMED + WALL HEALED!", Color{255, 130, 170, 255}, 1.2f, 1.2f, true};
    game.sound.play(Sfx::GateGood, 1.0f, 1.3f);
    game.sound.play(Sfx::Gem, 0.9f, 0.8f);
    float bonus = 0.7f * static_cast<float>(adr);
    int charmed = 0;
    for (auto& e : run.enemies) {
        if (e.dead || e.entering || e.phase_invuln > 0.0f) continue;
        e.charm = (e.type == EnemyType::Boss ? 1.5f : 3.8f) + bonus * (e.type == EnemyType::Boss ? 0.35f : 1.0f);
        if (e.type == EnemyType::Boss && e.telegraph_t > 0.0f) {
            e.telegraph_t = 0.0f;
            e.telegraph_kind = 0;
            float_text(run, "INTERRUPTED!", e.pos + Vec2{0, -e.radius - 24}, Color{255, 160, 210, 255}, 26.0f, 1.0f);
        }
        // Evolved charm: hearts leave the horde brittle, then break it.
        if (hl >= 3) e.corrode_timer = std::max(e.corrode_timer, 5.0f);
        if (hl >= 5 && e.type != EnemyType::Boss) {
            e.burn_timer = 2.5f;
            e.burn_dps = std::max(e.burn_dps, squad_power(run) * 0.12f);
        }
        e.burrowed = false;
        e.phase_ghost_t = 0.0f;
        charmed++;
    }
    if (charmed > 0) spawn_coins(run, {VIRTUAL_W * 0.5f, WALL_TOP - 90}, std::min(40, 8 + charmed / 2));
    float_text(run, std::format("+{:.0f} WALL", heal), {VIRTUAL_W * 0.5f, WALL_TOP - 28}, Color{255, 150, 200, 255},
               28.0f, 1.2f);
    Vec2 at{VIRTUAL_W * 0.5f, WALL_TOP - 60};
    for (int r = 0; r < 3; ++r) {
        shockwave(run, at, 30.0f, 400.0f + 200.0f * static_cast<float>(r), 0.6f + 0.2f * static_cast<float>(r),
                  Color{255, 140, 190, 200});
    }
    for (int i = 0; i < 30; ++i) {
        float a = run.rng.uniform(-PI, 0.0f);
        float sp = run.rng.uniform(200, 520);
        additive_particle(run, at, {std::cos(a) * sp, std::sin(a) * sp}, run.rng.uniform(0.8f, 1.4f), 9.0f, 3.0f,
                          i % 2 ? Color{255, 140, 190, 255} : Color{255, 230, 120, 255}, PStar, 1.5f);
    }
}

void trigger_salama(Game& game) {
    auto& run = *game.run;
    if (run.salama_charge < 1.0f || run.salama_t >= 0.0f || run.phase == WavePhase::Lost) return;
    if (run.has_relic(RelicId::EchoDrum)) {
        run.rage = std::min(1.0f, run.rage + 0.3f);
        run.ali_charge = std::min(1.0f, run.ali_charge + 0.3f);
    }
    run.salama_charge = 0.0f;
    run.salama_t = 0.0f;
    run.tally.hero_casts[1]++;
    int hl = run.hero_lv[1];
    run.zoom_kick = 0.75f;
    int adr = run.stats.level_of(CardId::Adrenaline);
    int heads = 3 + (adr > 0 ? 1 : 0) + (hl >= 3 ? 1 : 0) + (hl >= 5 ? 2 : 0);
    float dmg = std::max(150.0f, squad_power(run) * (1.85f + 0.45f * static_cast<float>(adr)) * hero_power(hl));
    game.sound.play(Sfx::Cannon, 0.9f, 0.75f);
    game.sound.play(Sfx::LevelUp, 0.8f, 1.1f);
    Vec2 launch{VIRTUAL_W * 0.5f, WALL_TOP - 28.0f};
    shockwave(run, launch, 25.0f, 240.0f, 0.45f, Color{255, 215, 70, 220});
    for (int i = 0; i < heads; ++i) {
        // Aim at bosses or spread across dense enemy clusters on the field!
        Vec2 target{120.0f + static_cast<float>(i) * (VIRTUAL_W - 240.0f) / static_cast<float>(std::max(1, heads - 1)),
                    run.rng.uniform(340.0f, WALL_TOP - 190.0f)};
        float best_score = -1.0f;
        for (const auto& e : run.enemies) {
            if (e.dead || e.entering || e.phase_ghost_t > 0.0f || e.pos.y < HUD_TOP + 30.0f) continue;
            float lane_pen = std::abs(e.pos.x - target.x) * 0.45f;
            float score = e.pos.y + (e.type == EnemyType::Boss && !e.is_clone ? 600.0f : 0.0f) +
                          (e.elite ? 220.0f : 0.0f) - lane_pen;
            if (score > best_score) {
                best_score = score;
                target = e.pos;
            }
        }
        SalamaHead sh;
        sh.from = launch + Vec2{(static_cast<float>(i) - static_cast<float>(heads - 1) * 0.5f) * 32.0f, 0.0f};
        sh.to = target;
        sh.t = -static_cast<float>(i) * 0.14f;
        sh.duration = 0.76f;
        sh.damage = dmg;
        sh.radius = 148.0f + 16.0f * static_cast<float>(adr);
        sh.spin = (i % 2 == 0 ? 1.0f : -1.0f) * run.rng.uniform(460.0f, 640.0f);
        sh.bounces = 1;
        run.salama_heads.push_back(sh);
    }
}

void trigger_airstrike(Game& game) {
    auto& run = *game.run;
    if (run.airstrike_cd > 0.0f || run.plane_t >= 0.0f) return;
    std::array<int, 16> bands{};
    for (const auto& e : run.enemies) {
        if (e.dead || e.pos.y < HUD_TOP) continue;
        int b = std::clamp(static_cast<int>((e.pos.y - HUD_TOP) / 60.0f), 0, 15);
        bands[static_cast<size_t>(b)] += e.type == EnemyType::Boss ? 20 : 1;
    }
    int best = 13;
    int best_n = -1;
    for (int b = 0; b < 15; ++b) {
        int n = bands[static_cast<size_t>(b)] + bands[static_cast<size_t>(b) + 1];
        if (n > best_n) {
            best_n = n;
            best = b;
        }
    }
    run.plane_y = std::clamp(HUD_TOP + 60.0f * static_cast<float>(best) + 60.0f, HUD_TOP + 120.0f, WALL_TOP - 95.0f);
    run.plane_t = 0.0f;
    run.airstrike_cd = run.stats.airstrike_cooldown();
    run.banner = {run.stats.orbital_strike ? "ORBITAL FURY!" : "AIRSTRIKE INBOUND!",
                  run.stats.orbital_strike ? "NAPALM CARPET BOMBING!" : "V-SQUADRON CARPET BOMBING!",
                  run.stats.orbital_strike ? Color{255, 110, 200, 255} : Color{255, 165, 60, 255},
                  1.1f,
                  1.1f,
                  true};
    add_shake(run, 6.0f);
    game.sound.play(Sfx::Laser, 0.55f, 0.45f);
    game.sound.play(Sfx::Explosion, 0.4f, 0.65f);
}

void gallery_explosion(Run& run, Vec2 p, float radius) {
    explosion_fx(run, p, radius, Color{255, 150, 60, 255});
}

void gallery_kill(Game& game, int idx) {
    Ctx c{game, *game.run};
    g_grid.build(game.run->enemies);
    kill_enemy(c, idx);
    game.run->coin_flies.clear();
}

void gallery_chain(Game& game, int first, int count, Vec2 origin) {
    Ctx c{game, *game.run};
    g_grid.build(game.run->enemies);
    chain_lightning(c, first, count, 1.0f, origin, Color{190, 170, 255, 255}, false);
}

void gallery_gate_pass(Game& game, Gate& gate) {
    Ctx c{game, *game.run};
    apply_gate_to_squad(c, gate);
}

void gallery_step(Run& run, float dt) {
    update_fx(run, dt);
}

void gallery_step_full(Game& game, float dt) {
    Ctx c{game, *game.run};
    update_boss_deaths(c, dt);
    update_corpses(*game.run, dt);
    update_collapse(c, dt);
    update_fx(*game.run, dt);
}

void gallery_boss_death(Game& game, Vec2 p, float r) {
    game.run->boss_deaths.push_back({p, r, 0.0f, false, 10, 0.0f});
}

void gallery_corpses(Game& game, int n) {
    spawn_corpses(*game.run, n);
}

void update_run(Game& game, float real_dt) {
    auto& run = *game.run;
    if (run.finished) return;
    Ctx c{game, run};

    run.shake = std::max(0.0f, run.shake - real_dt * 40.0f);
    run.wall_jolt = std::max(0.0f, run.wall_jolt - real_dt * 6.0f);
    run.frenzy_t = std::max(0.0f, run.frenzy_t - real_dt);
    if (run.ali_t >= 0.0f) {
        run.ali_t += real_dt;
        if (run.ali_t > 2.2f) run.ali_t = -1.0f;
    } else if (run.phase == WavePhase::Fighting) {
        run.ali_charge = std::min(1.0f, run.ali_charge + (real_dt / 45.0f) * run.stats.ability_charge_mult);
    }
    if (run.salama_t >= 0.0f) {
        run.salama_t += real_dt;
        if (run.salama_t > 2.2f) run.salama_t = -1.0f;
    } else if (run.phase == WavePhase::Fighting) {
        run.salama_charge = std::min(1.0f, run.salama_charge + (real_dt / 36.0f) * run.stats.ability_charge_mult);
    }
    run.zoom_kick = std::max(0.0f, run.zoom_kick - real_dt * 2.5f);
    run.flash = std::max(0.0f, run.flash - real_dt * 2.0f);
    run.hint_timer = std::max(0.0f, run.hint_timer - real_dt);
    run.banner.timer = std::max(0.0f, run.banner.timer - real_dt);
    run.boss_casting_t = std::max(0.0f, run.boss_casting_t - real_dt);
    run.boss_intro_t = std::max(0.0f, run.boss_intro_t - real_dt);
    run.evolve_t = std::max(0.0f, run.evolve_t - real_dt);
    if (run.boss_casting_t <= 0.0f) run.boss_casting.clear();
    run.soldier_pop = std::max(0.0f, run.soldier_pop - real_dt * 3.0f);

    if (run.picking) {
        run.pick_anim += real_dt;
        return;
    }
    if (run.hitstop > 0.0f) {
        run.hitstop -= real_dt;
        return;
    }

    float scale = 1.0f;
    if (run.slowmo > 0.0f) {
        run.slowmo -= real_dt;
        scale = 0.3f;
    }
    if (run.evolve_t > 0.0f) scale = std::min(scale, 0.12f);
    if (run.boss_intro_t > 0.0f) scale = std::min(scale, 0.35f);
    if (run.build_slot >= 0) scale = std::min(scale, 0.3f);
    float dt = real_dt * scale;
    run.time += dt;
    run.tally.time += dt;
    run.shot_sound_cd -= real_dt;
    run.blast_heat = std::max(0.0f, run.blast_heat - real_dt * (4.0f + run.blast_heat * 1.5f));

    int visible = visible_soldiers(run.soldiers);
    run.squad_target_x = clamp_squad_x(run.squad_target_x, visible, run.formation);
    run.squad_x += (run.squad_target_x - run.squad_x) * std::min(1.0f, real_dt * (run.web_t > 0.0f ? 2.5f : 14.0f));
    run.squad_x = clamp_squad_x(run.squad_x, visible, run.formation);
    for (int i = 0; i < visible; ++i) {
        Vec2 want = soldier_offset(i, visible, run.formation);
        Vec2& cur = run.soldier_off_cur[static_cast<size_t>(i)];
        if (i >= run.shown_soldiers) {
            cur = want;
        } else {
            cur = cur + (want - cur) * std::min(1.0f, real_dt * 12.0f);
        }
    }
    for (auto& r : run.soldier_recoil) r = std::max(0.0f, r - real_dt * 8.0f);
    for (auto& j : run.soldier_join) j = std::max(0.0f, j - real_dt * 2.5f);
    if (visible > run.shown_soldiers) {
        for (int i = run.shown_soldiers; i < visible; ++i) {
            run.soldier_join[static_cast<size_t>(i)] = 1.0f + static_cast<float>(i - run.shown_soldiers) * 0.04f;
            Vec2 p = Vec2{run.squad_x, SQUAD_Y} + run.soldier_off_cur[static_cast<size_t>(i)];
            particle(run, p + Vec2{0, 8}, {0, 0}, 0.4f, 6.0f, 18.0f, Color{200, 190, 170, 150}, PSmoke, 0.0f);
        }
    }
    run.shown_soldiers = visible;
    run.wall_flash = std::max(0.0f, run.wall_flash - real_dt);

    if (run.combo_timer > 0.0f) {
        run.combo_timer -= dt;
        if (run.combo_timer <= 0.0f) run.combo = 0;
    }

    g_grid.build(run.enemies);

    bool alive_phase = run.phase != WavePhase::Lost && run.phase != WavePhase::Won;
    switch (run.phase) {
    case WavePhase::Intro:
    case WavePhase::Break:
        run.phase_timer -= dt;
        if (run.phase_timer <= 0.0f) begin_wave(c);
        break;
    case WavePhase::Fighting: {
        run.wave_time += dt * update_pacing(c, dt);
        while (run.spawn_cursor < run.spawns.size() && run.spawns[run.spawn_cursor].time <= run.wave_time) {
            spawn_enemy(run, run.spawns[run.spawn_cursor]);
            run.spawn_cursor++;
        }
        bool any_alive =
            !run.new_enemies.empty() || std::ranges::any_of(run.enemies, [](const Enemy& e) { return !e.dead; });
        if (run.spawn_cursor >= run.spawns.size() && !any_alive) {
            auto d = difficulty_for(run);
            if (!run.endless && run.wave >= WAVES_PER_STAGE) {
                run.phase = WavePhase::Won;
                run.phase_timer = 3.2f;
                run.banner = {"VICTORY!", std::format("STAGE {} CLEARED", run.stage), Color{255, 220, 80, 255}, 3.2f,
                              3.2f};
                game.sound.play(Sfx::Victory, 1.0f);
                for (int k = 0; k < 120; ++k) {
                    Color conf = Color{static_cast<unsigned char>(run.rng.range(120, 255)),
                                       static_cast<unsigned char>(run.rng.range(120, 255)),
                                       static_cast<unsigned char>(run.rng.range(120, 255)), 255};
                    particle(run, {run.rng.uniform(0, VIRTUAL_W), -10},
                             {run.rng.uniform(-60, 60), run.rng.uniform(100, 400)}, 3.0f, 7.0f, 7.0f, conf, PDisc, 0.3f,
                             120.0f);
                }
            } else {
                adjust_threat_after_wave(c);
                if (has_skill(run.skills, Skill::NightRepairs)) {
                    run.wall_hp = std::min(run.stats.wall_max, run.wall_hp + run.stats.wall_max * 0.08f);
                }
                int bonus = 15 + 6 * d.wave + 10 * (d.stage - 1);
                run.coins += bonus;
                run.tally.coins_earned += bonus;
                run.phase = WavePhase::Break;
                run.phase_timer = 3.0f;
                run.strikes.clear();
                run.hostiles.clear();
                run.prisms.clear();
                if (relic_wave(d.wave)) {
                    run.relic_pending = true;
                    run.card_delay = 0.9f;
                }
                run.banner = {"WAVE CLEARED", std::format("+{} COINS", bonus), Color{120, 255, 150, 255}, 2.2f, 2.2f};
                game.sound.play(Sfx::GateGood, 0.7f, 0.8f);
                if (!run.build_hint_shown && !game.meta.tutorial_done && run.coins >= 60) {
                    run.build_hint_shown = true;
                    run.hint = "TAP A SLOT ON THE WALL\nTO BUILD A TURRET";
                    run.hint_timer = 5.0f;
                }
                if (run.endless) {
                    // Celebrate beating your personal best Endless wave live!
                    long long prev_best = game.meta.stat(Lifetime::BestEndlessWave);
                    if (prev_best > 0 && run.wave > prev_best && !run.endless_record_announced) {
                        run.endless_record_announced = true;
                        game.toast(std::format("NEW ENDLESS RECORD: WAVE {}!", run.wave), Color{255, 215, 75, 255});
                        game.sound.play(Sfx::LevelUp, 0.9f, 1.2f);
                    }
                    // Every 5 waves in Endless: Realm Shift + Wall Repair + Gem Cache (+ Free Card Pick every 10
                    // waves)!
                    if (run.wave % 5 == 0) {
                        int realm = run.wave / 5;
                        bool major = (run.wave % 10 == 0);
                        float heal_pct = major ? 0.45f : 0.25f;
                        float heal = run.stats.wall_max * heal_pct;
                        if (run.wall_hp < run.stats.wall_max) {
                            run.wall_hp = std::min(run.stats.wall_max, run.wall_hp + heal);
                        }
                        int gem_bonus = (major ? 12 : 6) + realm * 2;
                        int coin_bonus = (major ? 120 : 60) + realm * 25;
                        run.gems_found += gem_bonus;
                        run.coins += coin_bonus;
                        run.tally.coins_earned += coin_bonus;
                        if (major) {
                            run.pending_levels++;
                            run.card_delay = 1.1f;
                        }
                        run.banner = {major ? std::format("ENDLESS MILESTONE {}!", run.wave)
                                            : std::format("REALM {} CLEARED!", realm),
                                      major ? std::format("+{} GEMS  +45% WALL  +FREE CARD!", gem_bonus)
                                            : std::format("+{} GEMS  +25% WALL  +{} COINS", gem_bonus, coin_bonus),
                                      Color{255, 215, 75, 255}, 2.8f, 2.8f};
                        game.sound.play(Sfx::Victory, 0.7f, 1.1f);
                        game.play_music(realm % 2 ? "battle2" : "battle");
                        run.wave_theme_pending = true;
                    }
                }
            }
        }
        break;
    }
    case WavePhase::Won:
    case WavePhase::Lost:
        run.phase_timer -= real_dt;
        if (run.phase_timer <= 0.0f) {
            finish_run(game, run.phase == WavePhase::Won);
            return;
        }
        break;
    }

    if (alive_phase) fire_squad(c, dt);
    update_stage_hazards(c, dt);
    update_bullets(c, dt);
    update_enemies(c, dt);
    update_boss_hazards(c, dt);
    update_strikes(c, dt);
    update_hostiles(c, dt);
    update_gates(c, dt);
    update_prisms(c, dt);
    update_loot(c, dt);
    update_turrets(c, dt);
    update_shells(c, dt);
    update_salama_heads(c, dt);
    update_airstrike(c, dt);
    if (alive_phase) update_chain(c, dt);
    if (alive_phase) update_abilities(c, dt);
    update_coins(c, dt);
    update_boss_deaths(c, dt);
    update_corpses(run, dt);
    update_collapse(c, dt);
    update_fx(run, dt);
    update_director(run, dt);
    std::erase_if(run.enemies, [](const Enemy& e) { return e.dead; });
    run.enemies.insert(run.enemies.end(), run.new_enemies.begin(), run.new_enemies.end());
    run.new_enemies.clear();
    // Taps and hero powers land before the next update, and look the horde up by index.
    g_grid.build(run.enemies);

    if (alive_phase && run.wall_hp <= 0.0f && run.has_relic(RelicId::PhoenixBanner) && !run.phoenix_used) {
        run.phoenix_used = true;
        run.wall_hp = run.stats.wall_max * 0.4f;
        run.flash = 0.6f;
        run.slowmo = 0.8f;
        run.banner = {"PHOENIX BANNER!", "THE WALL RISES AGAIN", Color{255, 150, 60, 255}, 2.2f, 2.2f};
        game.sound.play(Sfx::Victory, 0.9f, 0.9f);
        for (auto& e : run.enemies) {
            if (e.dead) continue;
            e.knock += 160.0f * (1.0f - e.knock_resist);
            e.at_wall = false;
            e.burn_timer = 2.5f;
            e.burn_dps = std::max(e.burn_dps, run.stats.damage * 2.0f);
        }
        for (int k = 0; k < 7; ++k) {
            explosion_fx(run, {60.0f + 100.0f * static_cast<float>(k), WALL_TOP}, 80.0f, Color{255, 150, 50, 255});
        }
    }
    if (alive_phase && run.wall_hp <= 0.0f) {
        run.wall_hp = 0.0f;
        run.phase = WavePhase::Lost;
        run.phase_timer = 3.8f;
        run.collapse_t = 0.0f;
        spawn_corpses(run, visible_soldiers(run.soldiers));
        run.soldiers = 0;
        run.slowmo = 2.0f;
        run.banner = {"THE WALL HAS FALLEN", std::format("SURVIVED {} WAVES", std::max(0, run.wave - 1)),
                      Color{255, 80, 70, 255}, 3.0f, 3.0f};
        game.sound.play(Sfx::Defeat, 1.0f);
        game.sound.play(Sfx::BigExplosion, 1.0f, 0.7f);
        add_shake(run, 26.0f);
        for (int k = 0; k < 5; ++k) {
            explosion_fx(run, {run.rng.uniform(40, VIRTUAL_W - 40), WALL_TOP + run.rng.uniform(0, 60)}, 70.0f,
                         Color{255, 120, 60, 255});
        }
    }

    if (alive_phase) {
        while (run.xp >= xp_for_level(run.level)) {
            run.xp -= xp_for_level(run.level);
            run.level++;
            run.pending_levels++;
            run.card_delay = 0.35f;
        }
        if (run.relic_pending || run.pending_levels > 0) {
            run.card_delay -= real_dt;
            if (run.card_delay <= 0.0f) {
                if (run.relic_pending)
                    open_relics(c);
                else
                    open_cards(c);
            }
        }
    }
}

} // namespace ls
