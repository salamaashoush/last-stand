#include "core/game.hpp"
#include "core/ui_kit.hpp"
#include "game/formation.hpp"
#include "game/kids.hpp"
#include "game/relic_art.hpp"
#include "game/render.hpp"
#include "game/render_parts.hpp"
#include "game/sim.hpp"
#include "game/turrets.hpp"
#include "states/states.hpp"
#include <format>

// LS_GALLERY renders every entity, state and effect in isolation, with collision radii and
// attachment points overlaid, so the art can be checked one asset at a time.

namespace ls {

namespace {

constexpr Color LABEL{230, 230, 240, 255};
constexpr Color GUIDE{255, 60, 90, 200};
constexpr Color MARK{80, 255, 120, 255};

void backdrop(const char* title) {
    ClearBackground(Color{62, 66, 74, 255});
    for (int y = 0; y < VIRTUAL_H; y += 40) {
        for (int x = (y / 40) % 2 * 40; x < VIRTUAL_W; x += 80) DrawRectangle(x, y, 40, 40, Color{70, 74, 82, 255});
    }
    DrawRectangle(0, 0, VIRTUAL_W, 56, Color{20, 20, 30, 255});
    DrawText(title, 16, 16, 24, WHITE);
}

void label(Game& game, const std::string& s, float x, float y, float size = 16) {
    text(game.gfx, s, {x, y}, size, LABEL, Align::Center, false);
}

void cross(Vec2 p, float r, Color c) {
    DrawLineEx({p.x - r, p.y}, {p.x + r, p.y}, 1.5f, c);
    DrawLineEx({p.x, p.y - r}, {p.x, p.y + r}, 1.5f, c);
}

Run& fresh_run(Game& game) {
    game.run = std::make_unique<Run>();
    game.run->squad = {UnitType::Rifleman};
    return *game.run;
}

void page_enemies(Game& game) {
    backdrop("ENEMIES  (red ring = collision radius, cross = position)");
    const char* cols[] = {"NORMAL", "FLASH / BURROW", "FROST / ARMOR", "ELITE / CORRODE"};
    for (int c = 0; c < 4; ++c) label(game, cols[c], 150.0f + static_cast<float>(c) * 160.0f, 76);
    for (int t = 0; t < static_cast<int>(EnemyType::Count); ++t) {
        auto type = static_cast<EnemyType>(t);
        float y = 104.0f + static_cast<float>(t) * 64.0f;
        float r = base_stats(type).radius * (type == EnemyType::Boss ? 0.30f : 0.72f);
        const char* names[] = {"WALKER",    "RUNNER",  "BRUTE",   "EXPLODER",   "SPITTER",   "SHIELDER",
                               "SPLITTER",  "FLYER",   "BARREL",  "BOSS",       "HEALER",    "BURROWER",
                               "BERSERKER", "WARLORD", "PHANTOM", "JUGGERNAUT", "DISRUPTOR", "NECROMANCER"};
        text(game.gfx, names[t], {8, y}, 13, LABEL, Align::Left, false);
        for (int c = 0; c < 4; ++c) {
            Vec2 p{150.0f + static_cast<float>(c) * 160.0f, y};
            float shield = type == EnemyType::Shielder ? (c == 2 ? 0.3f : 1.0f) : 0.0f;
            if (type == EnemyType::Boss) {
                draw_boss(game.gfx, make_boss(3 + c, false), c, p, r, 0.3f, c == 1 ? 0.09f : 0.0f, c == 3, game.time,
                          c == 2 ? 0.7f : 0.0f, c == 3);
            } else {
                bool burrowed = type == EnemyType::Burrower && c == 1;
                bool frozen = (type == EnemyType::Brute || type == EnemyType::Berserker) && c == 2;
                bool corroded = (type == EnemyType::Healer || type == EnemyType::Warlord) && c == 3;
                float rage_k = type == EnemyType::Berserker && c == 3 ? 0.85f : 0.0f;
                draw_monster(game.gfx, type, p, r, 0.3f, c == 1 && !burrowed ? 0.09f : 0.0f, c == 2, c == 3, game.time,
                             shield, 0.0f, c == 2 && !frozen, WHITE, 0.0f, -1, 0.0f, frozen, burrowed, corroded, false,
                             rage_k);
            }
            DrawCircleLinesV(p.to_raylib(), r, GUIDE);
            cross(p, 5, GUIDE);
        }
    }
}

void page_units(Game& game) {
    backdrop("UNITS  (green dot = muzzle_offset, bullets spawn here)");
    const char* cols[] = {"IDLE x1.3", "FIRING x1.3", "IDLE x2.6", "FIRING x2.6"};
    for (int c = 0; c < 4; ++c) label(game, cols[c], 140.0f + static_cast<float>(c) * 150.0f, 76);
    for (int u = 0; u < UNIT_COUNT; ++u) {
        float y = 148.0f + static_cast<float>(u) * 144.0f;
        text(game.gfx, unit_def(static_cast<UnitType>(u)).name, {8, y - 48}, 14, LABEL, Align::Left, false);
        for (int c = 0; c < 4; ++c) {
            float scale = c < 2 ? SOLDIER_SCALE : 2.6f;
            float recoil = (c % 2) ? 1.0f : 0.0f;
            Vec2 p{140.0f + static_cast<float>(c) * 150.0f, y};
            draw_soldier(game.gfx, p, recoil, static_cast<UnitType>(u), scale, game.time, -1, c >= 2 ? 6 : 1);
            cross(p, 4, GUIDE);
            disc(game.gfx, p + muzzle_offset(u, scale), 3.0f, MARK);
        }
    }
}

void page_turrets(Game& game) {
    backdrop("TURRETS  (green dot = barrel tip, shots spawn here)");
    const char* cols[] = {"LV1", "MASTERY A", "MASTERY B", "APEX A", "APEX B"};
    for (int c = 0; c < 5; ++c) label(game, cols[c], 90.0f + static_cast<float>(c) * 135.0f, 70);
    float aims[] = {-PI / 2, -PI / 2, -PI / 2, -PI / 4, -PI * 0.75f};
    int levels[] = {1, 3, 3, 5, 5};
    int specs[] = {0, 1, 2, 1, 2};
    for (int t = 1; t <= TURRET_KINDS; ++t) {
        float y = 148.0f + static_cast<float>(t - 1) * 188.0f;
        text(game.gfx, turret_def(static_cast<TurretType>(t)).name, {8, y - 54}, 15, LABEL, Align::Left, false);
        for (int c = 0; c < 5; ++c) {
            Vec2 p{90.0f + static_cast<float>(c) * 135.0f, y};
            draw_turret(game.gfx, static_cast<TurretType>(t), levels[c], p, aims[c], 0.0f, game.time, 0.8f, specs[c]);
            Vec2 tip = t == static_cast<int>(TurretType::Tesla)
                           ? p + TESLA_ORB
                           : p + Vec2{std::cos(aims[c]), std::sin(aims[c])} * TURRET_BARREL;
            disc(game.gfx, tip, 3.0f, MARK);
            cross(p, 5, GUIDE);
        }
    }
}

void page_gates_projectiles(Game& game) {
    backdrop("GATES + PROJECTILES");
    auto& run = fresh_run(game);
    auto gate = [&](GateKind k, bool cursed, int level, float charge, float x, float y) {
        Gate g;
        g.state = make_gate(k, cursed, 40);
        g.state.level = level;
        g.state.charge = charge;
        g.x = x;
        g.y = y;
        g.w = 214;
        draw_gate(game, g);
    };
    gate(GateKind::Add, false, 0, 0.4f, 124, 110);
    gate(GateKind::Add, true, 0, 0.6f, 360, 110);
    gate(GateKind::Add, true, 3, 0.2f, 596, 110);
    gate(GateKind::Mul, true, 1, 0.5f, 124, 226);
    gate(GateKind::Mul, true, 4, 0.0f, 360, 226);
    gate(GateKind::Rate, false, 2, 0.7f, 596, 226);
    gate(GateKind::Power, true, 1, 0.3f, 124, 342);
    gate(GateKind::Crit, false, 4, 0.0f, 360, 342);
    gate(GateKind::Turret, false, 1, 0.9f, 596, 342);
    for (int k = 0; k < static_cast<int>(PrismKind::Count); ++k) {
        Prism p;
        p.kind = static_cast<PrismKind>(k);
        p.pos = {74.0f + static_cast<float>(k) * 143.0f, 430};
        p.w = 130;
        p.t = 2.0f;
        draw_prism(game, p);
    }

    label(game, "BULLETS PER UNIT (flying up)", 360, 466);
    for (int u = 0; u < UNIT_COUNT; ++u) {
        Bullet b;
        b.pos = {56.0f + static_cast<float>(u) * 86.0f, 520};
        b.vel = {0, -1000};
        b.unit = static_cast<UnitType>(u);
        b.flame = unit_def(b.unit).shot == Shot::Flame;
        b.cryo = unit_def(b.unit).shot == Shot::Cryo;
        b.volt = unit_def(b.unit).shot == Shot::Volt;
        b.radius = b.flame ? 16.0f : b.unit == UnitType::Sniper ? 6.0f : BULLET_RADIUS;
        b.life = b.flame ? 0.2f : 1.0f;
        run.bullets.push_back(b);
        label(game, unit_def(b.unit).name, b.pos.x, 586, 10);
    }
    Bullet crit;
    crit.pos = {80, 740};
    crit.vel = {0, -1000};
    crit.crit = true;
    run.bullets.push_back(crit);
    label(game, "CRIT", 80, 790, 12);
    Bullet shard;
    shard.pos = {168, 740};
    shard.vel = {700, -300};
    shard.shard = true;
    shard.radius = 6;
    run.bullets.push_back(shard);
    label(game, "SHARD", 168, 790, 12);
    HostileShot venom;
    venom.from = venom.pos = {256, 740};
    venom.land_x = 256;
    venom.t = 0.4f;
    run.hostiles.push_back(venom);
    label(game, "VENOM", 256, 790, 12); // the rest are in LS_CLOSEUP=hostile
    Shell grenade{{344, 830}, {344, 730}, 0.25f, 0.5f, 1, 50, false};
    grenade.grenade = true;
    run.shells.push_back(grenade);
    label(game, "GRENADE", 344, 860, 12);
    run.shells.push_back({{444, 830}, {444, 730}, 0.3f, 0.6f, 1, 60, false});
    label(game, "CANNON", 444, 860, 12);
    Shell cryo{{544, 830}, {544, 730}, 0.25f, 0.5f, 1, 70, false, false, true, false};
    run.shells.push_back(cryo);
    label(game, "CRYO SHELL", 544, 860, 12);
    run.shells.push_back({{648, 690}, {648, 810}, 0.2f, 0.45f, 1, 80, true});
    label(game, "BOMB", 648, 860, 12);
    draw_shells(game, run);
    draw_projectiles(game, run);
    run.coin_flies.push_back({{130, 950}, {}, 1.0f, 1});
    disc(game.gfx, {130, 950}, 10, Color{150, 100, 10, 255});
    disc(game.gfx, {130, 950}, 8, Color{255, 205, 50, 255});
    label(game, "COIN", 130, 985, 12);

    label(game, "LOCKED LOOT: ice / crate / stone / cage / crystal", 360, 1050);
    LootKind kinds[] = {LootKind::Soldiers, LootKind::Turret, LootKind::Card, LootKind::Coins, LootKind::Gems};
    LockKind locks[] = {LockKind::Ice, LockKind::Crate, LockKind::Stone, LockKind::Cage, LockKind::Crystal};
    for (int k = 0; k < 5; ++k) {
        Loot f;
        f.kind = kinds[k];
        f.lock = locks[k];
        f.unit = UnitType::Gunner;
        f.turret = TurretType::Tesla;
        f.amount = 12;
        f.max_hp = 100;
        f.hp = k < 2 ? 100.0f : k < 4 ? 50.0f : 10.0f;
        f.seed = static_cast<float>(k) * 7.0f;
        f.pos = {75.0f + static_cast<float>(k) * 142.0f, 1160};
        draw_loot(game, f);
    }
}

void page_effects(Game& game) {
    backdrop("EFFECTS TIMELAPSE  (seconds after trigger)");
    float times[] = {0.03f, 0.1f, 0.2f, 0.35f, 0.6f, 0.9f};
    for (int c = 0; c < 6; ++c)
        label(game, std::format("{:.2f}s", times[c]), 70.0f + static_cast<float>(c) * 116.0f, 76);
    const char* rows[] = {"EXPLOSION", "WALKER DEATH", "ELITE DEATH", "EXPLODER DEATH", "SPLITTER DEATH", "GATE PASS"};
    for (int r = 0; r < 6; ++r) {
        float y = 170.0f + static_cast<float>(r) * 190.0f;
        text(game.gfx, rows[r], {8, y - 80}, 14, LABEL, Align::Left, false);
        for (int c = 0; c < 6; ++c) {
            Vec2 p{70.0f + static_cast<float>(c) * 116.0f, y};
            auto& run = fresh_run(game);
            run.soldiers = 20;
            run.squad_x = p.x;
            if (r == 0) {
                gallery_explosion(run, p, 60.0f);
            } else if (r == 5) {
                Gate g;
                g.state = make_gate(GateKind::Add, false, 60);
                g.x = p.x;
                gallery_gate_pass(game, g);
                for (auto& pt : run.particles) pt.pos = pt.pos - Vec2{0, SQUAD_Y - 40 - y};
                for (auto& t : run.texts) t.pos = t.pos - Vec2{0, SQUAD_Y - 40 - y};
            } else {
                Enemy e;
                e.type = r == 3 ? EnemyType::Exploder : r == 4 ? EnemyType::Splitter : EnemyType::Walker;
                e.pos = p;
                e.radius = base_stats(e.type).radius;
                e.hp = e.max_hp = 10;
                e.elite = r == 2;
                run.enemies.push_back(e);
                gallery_kill(game, 0);
                run.enemies.clear();
                run.texts.clear();
            }
            float t = 0.0f;
            while (t < times[c]) {
                gallery_step(run, 1.0f / 120.0f);
                t += 1.0f / 120.0f;
            }
            begin_scissor(p.x - 58, y - 90, 116, 180);
            for (const auto& n : run.new_enemies) {
                draw_monster(game.gfx, n.type, n.pos, n.radius, 0, 0, false, false, game.time);
            }
            draw_particles(game, run, false);
            BeginBlendMode(BLEND_ADDITIVE);
            draw_particles(game, run, true);
            EndBlendMode();
            for (const auto& tx : run.texts) text(game.gfx, tx.text, tx.pos, tx.size * 0.6f, tx.color);
            EndScissorMode();
            cross(p, 4, GUIDE);
        }
    }
}

void page_cards(Game& game) {
    backdrop("CARDS");
    float cw = 212.0f * 0.52f;
    float ch = 380.0f * 0.52f;
    for (int i = 0; i < CARD_COUNT; ++i) {
        int col = i % 6;
        int row = i / 6;
        Rectangle r{10.0f + static_cast<float>(col) * (cw + 8), 72.0f + static_cast<float>(row) * (ch + 16), cw, ch};
        draw_card_face(game, static_cast<CardId>(i), r, i % 3);
    }
}

constexpr int THEME_SAMPLES[3][4] = {{1, 2, 3, 4}, {5, 6, 7, 10}, {11, 12, 13, 19}};

void page_themes(Game& game, int set) {
    backdrop(set == 2 ? "NEW BIOMES  (STAGES 11-20)" : "STAGE THEMES  (name, weather, night, decor, lock, enemy tint)");
    for (int i = 0; i < 4; ++i) {
        Theme th = make_theme(THEME_SAMPLES[set][i]);
        auto& run = fresh_run(game);
        run.theme = th;
        run.wall_hp = run.stats.wall_max * (1.0f - 0.3f * static_cast<float>(i));
        float band_top = 60.0f + static_cast<float>(i) * 305.0f;
        Camera2D cam{};
        cam.zoom = 1.0f;
        cam.offset = {0, band_top - (WALL_TOP - 230.0f)};
        begin_scissor(0, band_top, VIRTUAL_W, 300);
        begin_camera(cam);
        draw_backdrop(game, th, game.time);
        EnemyType sample_enemies[4] = {
            set == 2 ? EnemyType::Phantom : EnemyType::Walker,
            set == 2 ? EnemyType::Juggernaut : EnemyType::Runner,
            set == 2 ? EnemyType::Disruptor : EnemyType::Brute,
            set == 2 ? EnemyType::Necromancer : EnemyType::Exploder,
        };
        for (int k = 0; k < 4; ++k) {
            draw_monster(game.gfx, sample_enemies[k], {180.0f + static_cast<float>(k) * 95.0f, WALL_TOP - 120},
                         base_stats(sample_enemies[k]).radius * 0.85f, 0.2f, 0, false, false, game.time, 0, 0, false,
                         th.enemy_tint, th.enemy_tint_amount, th.biome);
        }
        Loot l;
        l.kind = LootKind::Soldiers;
        l.lock = th.lock;
        l.unit = UnitType::Gunner;
        l.amount = 8;
        l.hp = 60;
        l.max_hp = 100;
        l.pos = {620, WALL_TOP - 130};
        draw_night(th);
        draw_night_lights(game, run);
        draw_wall(run);
        end_camera();
        EndScissorMode();
        begin_camera(cam);
        draw_loot(game, l);
        end_camera();
        const char* weather[] = {"CLEAR",  "SNOW",      "RAIN",    "LEAVES", "EMBERS", "DUST",   "FIREFLIES",
                                 "SPORES", "STARLIGHT", "BUBBLES", "SPARKS", "SOULS",  "METEORS"};
        const char* locks[] = {"ICE", "CRATE", "STONE", "CAGE", "CRYSTAL"};
        const char* decor[] = {"TREES",    "ROCKS", "BONES", "CRYSTALS", "RUINS",
                               "OBELISKS", "CORAL", "GEARS", "GRAVES",   "ASTEROIDS"};
        DrawRectangle(0, static_cast<int>(band_top), VIRTUAL_W, 30, Color{0, 0, 0, 165});
        text(game.gfx,
             std::format("STAGE {}: {}  |  {}{}  |  {}  |  LOCK {}", th.key, th.name,
                         weather[static_cast<int>(th.weather)], th.night > 0 ? " NIGHT" : "",
                         decor[static_cast<int>(th.decor)], locks[static_cast<int>(th.lock)]),
             {8, band_top + 15}, 15, WHITE, Align::Left, false);
    }
}

void page_bosses(Game& game, bool act_two = false) {
    backdrop(act_two ? "CAMPAIGN BOSSES ACT III-IV  (Stages 11-20)" : "CAMPAIGN BOSSES ACT I-II  (Stages 1-10)");
    for (int i = 0; i < 10; ++i) {
        int key = i + (act_two ? 11 : 1);
        Theme th = make_theme(key);
        BossGenome gen = make_boss(key, false);
        float x = 190.0f + static_cast<float>(i % 2) * 340.0f;
        float y = 158.0f + static_cast<float>(i / 2) * 236.0f;
        draw_boss(game.gfx, gen, th.biome, {x, y}, 62, 0.3f, 0, false, game.time, i == 2 ? 0.8f : 0.0f, i == 9);
        text_fit(game.gfx, std::format("S{}: {}", key, gen.name), {x, y + 92}, 19, 320, Color{255, 200, 120, 255});
        std::string powers;
        for (int k = 0; k < gen.power_count; ++k) {
            if (k) powers += " + ";
            powers += boss_power_name(gen.powers[static_cast<size_t>(k)]);
        }
        text_fit(game.gfx, powers, {x, y + 112}, 14, 320, LABEL, false);
    }
}

void page_new_walls_hazards(Game& game) {
    backdrop("NEW BIOME WALLS (6-9) + NEW STAGE HAZARDS");
    int stages[4] = {11, 12, 13, 19};
    for (int i = 0; i < 4; ++i) {
        auto& run = fresh_run(game);
        run.theme = make_theme(stages[i]);
        run.time = 1.6f;
        run.squad = {UnitType::Rifleman, UnitType::Gunner};
        run.stats.wall_max = 1600.0f;
        run.wall_hp = run.stats.wall_max * (i == 2 ? 0.55f : 1.0f);
        float band_top = 60.0f + static_cast<float>(i) * 185.0f;
        Camera2D cam{};
        cam.zoom = 1.0f;
        cam.offset = {0, band_top - (WALL_TOP - 45.0f)};
        begin_scissor(0, band_top, VIRTUAL_W, 180);
        begin_camera(cam);
        DrawRectangle(0, 0, VIRTUAL_W, VIRTUAL_H, run.theme.ground);
        draw_wall(run);
        end_camera();
        EndScissorMode();
        DrawRectangle(0, static_cast<int>(band_top), 260, 24, Color{0, 0, 0, 160});
        text(game.gfx, std::format("S{} BIOME {} WALL", stages[i], run.theme.biome), {8, band_top + 12}, 14, WHITE,
             Align::Left, false);
    }
    // Bottom band: showcase all 6 new ZoneKind hazards in isolation!
    auto& run = fresh_run(game);
    run.theme = make_theme(20);
    run.time = 1.8f;
    float hy = 985.0f;
    DrawRectangle(0, 810, VIRTUAL_W, 470, Color{26, 28, 40, 255});
    label(game, "NEW HAZARDS: TIDE / CONVEYOR / FORGE / SOUL ALTAR / CHRONO / RIFT", 360, 835, 14);
    ZoneKind zks[6] = {ZoneKind::TidePool,  ZoneKind::ConveyorLane, ZoneKind::ForgePad,
                       ZoneKind::SoulAltar, ZoneKind::ChronoWell,   ZoneKind::RiftPortal};
    const char* znames[6] = {"TIDE POOL", "CONVEYOR", "FORGE PAD", "SOUL ALTAR", "CHRONO WELL", "RIFT PORTAL"};
    for (int k = 0; k < 6; ++k) {
        float zx = 130.0f + static_cast<float>(k % 3) * 230.0f;
        float zy = hy + static_cast<float>(k / 3) * 180.0f;
        StageZone z;
        z.kind = zks[k];
        z.pos = {zx, zy};
        z.radius = zks[k] == ZoneKind::ConveyorLane ? 28.0f : 58.0f;
        z.timer = 8.0f;
        z.max_life = 10.0f;
        z.charge = 0.6f;
        z.seed = static_cast<float>(k) * 1.7f;
        z.hp = 180.0f;
        z.max_hp = 240.0f;
        run.zones.push_back(z);
        label(game, znames[k], zx, zy + 74.0f, 13);
    }
    draw_stage_zones(game, run);
}

void page_outfits(Game& game) {
    backdrop("THEME OUTFITS  (10 biomes)");
    const char* names[BIOME_COUNT] = {"GRASS",  "DESERT", "SNOW",  "ASH",   "MIRE",
                                      "ASTRAL", "ABYSS",  "FORGE", "CRYPT", "COSMIC"};
    for (int b = 0; b < BIOME_COUNT; ++b) {
        float y = 112.0f + static_cast<float>(b) * 116.0f;
        text(game.gfx, names[b], {8, y - 34}, 15, LABEL, Align::Left, false);
        for (int t = 0; t < 4; ++t) {
            auto type = static_cast<EnemyType>(t);
            draw_monster(game.gfx, type, {58.0f + static_cast<float>(t) * 62.0f, y}, base_stats(type).radius * 0.72f,
                         0.3f, 0, false, false, game.time, 0, 0, false, WHITE, 0, b);
        }
        for (int u = 0; u < UNIT_COUNT; ++u) {
            draw_soldier(game.gfx,
                         {350.0f + static_cast<float>(u % 4) * 92.0f, y - 18.0f + static_cast<float>(u / 4) * 44.0f}, 0,
                         static_cast<UnitType>(u), 1.35f, game.time, b);
        }
    }
}

void page_wall_states(Game& game) {
    backdrop("BIOME WALLS + TIER 1/2 SPIKES & COLLAPSE");
    int stages[] = {1, 2, 3, 4, 5, 6};
    for (int i = 0; i < 6; ++i) {
        auto& run = fresh_run(game);
        run.theme = make_theme(stages[i]);
        run.time = 1.3f;
        run.squad = {UnitType::Rifleman, UnitType::Gunner};
        if (i == 1 || i == 2) run.stats.wall_max = 1400.0f; // Tier 1 spikes
        if (i == 3 || i == 4) run.stats.wall_max = 2200.0f; // Tier 2 spikes
        if (i == 5) {
            run.stats.wall_max = 2200.0f;
            run.stats.aegis_wall = true;
            run.wall_shield = run.wall_shield_max = 440.0f;
        }
        run.wall_hp = run.stats.wall_max * (i == 3 ? 0.45f : 1.0f);
        float band_top = 60.0f + static_cast<float>(i) * 203.0f;
        Camera2D cam{};
        cam.zoom = 1.0f;
        cam.offset = {0, band_top - (WALL_TOP - 50.0f)};
        begin_scissor(0, band_top, VIRTUAL_W, 200);
        begin_camera(cam);
        ClearBackground(run.theme.ground);
        DrawRectangle(0, 0, VIRTUAL_W, VIRTUAL_H, run.theme.ground);
        draw_wall(run);
        end_camera();
        EndScissorMode();
    }
}

void page_deaths(Game& game) {
    backdrop("BOSS DEATH (0.2..2.25s) + SOLDIERS LOST");
    float times[] = {0.2f, 0.9f, 1.6f, 2.0f, 2.25f};
    for (int i = 0; i < 5; ++i) {
        auto& run = fresh_run(game);
        run.theme = make_theme(3);
        run.boss = make_boss(3, false);
        Vec2 at{i < 3 ? 130.0f + static_cast<float>(i) * 230.0f : 245.0f + static_cast<float>(i - 3) * 230.0f,
                i < 3 ? 260.0f : 640.0f};
        gallery_boss_death(game, at, 70.0f);
        float t = 0.0f;
        while (t < times[i]) {
            gallery_step_full(game, 1.0f / 120.0f);
            t += 1.0f / 120.0f;
        }
        begin_scissor(at.x - 115, at.y - 190, 230, 370);
        for (const auto& b : run.boss_deaths) draw_boss_death(game, run, b);
        draw_particles(game, run, false);
        BeginBlendMode(BLEND_ADDITIVE);
        draw_particles(game, run, true);
        EndBlendMode();
        EndScissorMode();
    }
    float ct[] = {0.08f, 0.3f, 0.7f};
    for (int i = 0; i < 3; ++i) {
        auto& run = fresh_run(game);
        run.theme = make_theme(1);
        run.squad = {UnitType::Rifleman, UnitType::Gunner, UnitType::Grenadier};
        run.soldiers = 20;
        run.squad_x = 130.0f + static_cast<float>(i) * 230.0f;
        gallery_corpses(game, 8);
        float t = 0.0f;
        while (t < ct[i]) {
            gallery_step_full(game, 1.0f / 120.0f);
            t += 1.0f / 120.0f;
        }
        Camera2D cam{};
        cam.zoom = 1.0f;
        cam.offset = {0, 1000.0f - SQUAD_Y};
        begin_camera(cam);
        draw_corpses(game, run);
        draw_particles(game, run, false);
        end_camera();
    }
}

void stage_battle(Game& game) {
    game.request = {3, false};
    start_run(game);
    auto& run = *game.run;
    run.phase = WavePhase::Fighting;
    run.wave = 4;
    run.soldiers = 26;
    run.squad = {UnitType::Rifleman, UnitType::Gunner, UnitType::Grenadier};
    run.coins = 140;
    run.turrets[0] = {TurretType::Cannon, 2};
    run.turrets[1] = {TurretType::Tesla, 1};
    run.turrets[3] = {TurretType::Laser, 3};
    Rng rng{99};
    for (int i = 0; i < 70; ++i) {
        SpawnEvent ev{0,
                      i % 9 == 0   ? EnemyType::Brute
                      : i % 7 == 0 ? EnemyType::Shielder
                      : i % 5 == 0 ? EnemyType::Runner
                                   : EnemyType::Walker,
                      rng.uniform(40, VIRTUAL_W - 40)};
        Enemy e;
        e.type = ev.type;
        e.pos = {ev.x, rng.uniform(250, WALL_TOP - 20)};
        e.radius = base_stats(e.type).radius;
        e.hp = e.max_hp = 100;
        e.anim = rng.uniform(0, 5);
        if (e.type == EnemyType::Shielder) e.shield_hp = e.shield_max = 100;
        run.enemies.push_back(e);
    }
    auto row = roll_gate_row(rng, 4, run.soldiers, 2);
    for (int i = 0; i < 2; ++i) {
        Gate g;
        g.state = row[static_cast<size_t>(i)];
        g.x = i == 0 ? 164.0f : 556.0f;
        g.y = 330;
        g.w = 214;
        g.uid = 100 + i;
        g.row = 1;
        run.gates.push_back(g);
    }
    for (int i = 0; i < 40; ++i) update_run(game, 1.0f / 60.0f);
}

MenuState g_menu;
ArmoryState g_armory;
ResultsState g_results;
MissionsState g_missions;

} // namespace

// One full battlefield per campaign stage: its ground, its wall, its own mix of enemies and boss.
void prepare_stage_sheet(Game& game, int stage) {
    game.request = {stage, false, DifficultyMode::Veteran};
    game.request.seed = static_cast<uint64_t>(stage) * 31u + 7u;
    start_run(game);
    auto& run = *game.run;
    run.phase = WavePhase::Fighting;
    run.wave = 9;
    run.hint_timer = 0.0f;
    run.banner.timer = 0.0f;
    run.soldiers = 24;
    run.squad = {UnitType::Rifleman,  UnitType::Gunner, UnitType::Shotgunner, UnitType::Sniper,
                 UnitType::Grenadier, UnitType::Flamer, UnitType::Cryo,       UnitType::Volt};
    run.shown_soldiers = visible_soldiers(run.soldiers);
    for (int i = 0; i < MAX_VISIBLE_SOLDIERS; ++i)
        run.soldier_off_cur[static_cast<size_t>(i)] = soldier_offset(i, run.shown_soldiers, run.formation);
    run.turrets = {Turret{TurretType::Cannon, 3}, Turret{TurretType::Tesla, 5}, Turret{TurretType::Frost, 3},
                   Turret{TurretType::Missile, 5}};
    build_ground(game, run.theme);
    Rng rng{static_cast<uint64_t>(stage) * 11u + 5u};
    auto spawns = build_wave(stage, 9, rng);
    for (size_t i = 0; i < spawns.size() && run.enemies.size() < 30; i += std::max<size_t>(1, spawns.size() / 30)) {
        Enemy e;
        e.type = spawns[i].type;
        auto st = base_stats(e.type);
        e.radius = st.radius;
        e.hp = e.max_hp = 100.0f;
        e.pos = {spawns[i].x, rng.uniform(330.0f, 930.0f)};
        e.anim = rng.uniform(0, 9);
        e.wobble_seed = rng.uniform(0, 100);
        run.enemies.push_back(e);
    }
    Enemy boss;
    boss.type = EnemyType::Boss;
    boss.radius = 82.0f;
    boss.pos = {VIRTUAL_W * 0.5f, 270.0f};
    boss.hp = 700.0f;
    boss.max_hp = 1000.0f;
    boss.poise = 0.6f;
    run.enemies.push_back(boss);
    game.time = 3.0f + static_cast<float>(stage) * 0.37f;
    run.time = game.time;
    for (int i = 0; i < 26; ++i) gallery_step_full(game, 1.0f / 60.0f);
}

// Every icon at the sizes the game uses, on a dark and a light ground.
void page_icons(Game& game) {
    backdrop("UI KIT: ICONS");
    int n = static_cast<int>(Icon::Close) + 1;
    for (int k = 1; k < n; ++k) {
        int i = k - 1;
        float x = 62.0f + static_cast<float>(i % 6) * 119.0f, y = 116.0f + static_cast<float>(i / 6) * 146.0f;
        DrawRectangleRec({x - 54, y - 50, 108, 96}, ui::STEEL);
        DrawRectangleRec({x - 54, y + 46, 108, 40}, ui::PARCH);
        DrawRectangleLinesEx({x - 34, y - 34, 68, 68}, 1, GUIDE);
        ui::icon(game.gfx, static_cast<Icon>(k), {x, y}, 34, WHITE, game.time);
        ui::icon(game.gfx, static_cast<Icon>(k), {x - 30, y + 66}, 16, ui::BRASS_LO, game.time);
        ui::icon(game.gfx, static_cast<Icon>(k), {x + 4, y + 66}, 11, ui::BRASS_LO, game.time);
        text(game.gfx, std::format("{}", k), {x + 40, y + 66}, 15, ui::BRASS_LO, Align::Center, false);
    }
}

// Every widget in every state it can be in.
void page_widgets(Game& game) {
    using namespace ui;
    const auto& g = game.gfx;
    backdrop("UI KIT: WIDGETS");
    ribbon(g, {180, 96}, 260, 60, Color{58, 66, 112, 255}, "NAMEPLATE", 38);
    ribbon(g, {540, 96}, 260, 44, Color{162, 40, 48, 255}, "CARD BAND", 26, false);
    plate(g, {20, 150, 210, 130});
    plate(g, {250, 150, 210, 130}, Color{58, 40, 30, 255}, GILT, 24);
    plate(g, {480, 150, 100, 130}, STEEL, BRASS, 16, false);
    plate(g, {600, 150, 100, 50}, STEEL, BRASS, 10, false);
    float ks[] = {0.0f, 0.02f, 0.5f, 0.97f, 1.0f};
    for (int k = 0; k < 5; ++k) {
        gauge(g, {30, 310.0f + static_cast<float>(k) * 48, 320, 28}, ks[k], Color{86, 200, 96, 255}, ks[k] + 0.15f);
        gauge(g, {390, 317.0f + static_cast<float>(k) * 48, 300, 14}, ks[k], GILT);
    }
    for (int k = 0; k < 4; ++k) {
        float x = 80.0f + static_cast<float>(k) * 180.0f;
        medal_button(game, {x, 610}, 50, Icon::Play, Color{52, 160, 80, 255}, k != 1, 0, k == 2);
        medal(g, {x + 84, 610}, 22, Color{70, 52, 128, 255}, BRASS, k == 3, game.time);
        text(g, "9", {x + 84, 611}, 22, WHITE);
    }
    slab_button(game, {20, 690, 210, 76}, Icon::Coin, "1250", Color{56, 158, 78, 255});
    slab_button(game, {250, 690, 210, 76}, Icon::Gem, "80", Color{56, 158, 78, 255}, false);
    slab_button(game, {480, 690, 100, 76}, Icon::Close, "", Color{168, 52, 52, 255});
    slab_button(game, {600, 690, 100, 76}, Icon::None, "OK", Color{54, 112, 190, 255});
    slab_button(game, {20, 796, 440, 76}, Icon::Sword, "A LABEL TOO LONG FOR IT", Color{176, 92, 28, 255});
    float x = 20;
    for (float size : {17.0f, 21.0f, 27.0f, 34.0f}) {
        chip(g, {x, 920}, Icon::Coin, "1250", GILT, size);
        x += chip_width(g, "1250", size) + 18;
    }
    x = 20;
    for (const char* v : {"0", "12.4K", "9"}) {
        chip(g, {x, 980}, Icon::Gem, v, GEM, 28);
        x += chip_width(g, v, 28) + 18;
    }
    for (int k = 0; k <= 5; ++k) pips(g, {80.0f + static_cast<float>(k) * 112.0f, 1040}, k, 5, 7, GILT);
    for (int k = 0; k <= 3; ++k) stars(g, {100.0f + static_cast<float>(k) * 170.0f, 1090}, k, 18, 42);
    for (int k = 0; k < 4; ++k) alert(g, {80.0f + static_cast<float>(k) * 60.0f, 1160}, k == 3 ? 14 : k + 1, game.time);
    for (int k = 0; k < 5; ++k)
        draw_relic(g, static_cast<RelicId>(k), {380.0f + static_cast<float>(k) * 72.0f, 1160}, 30, game.time);
}

int gallery_page_count() {
    return 27 + MAX_STAGE + 12;
}

// Everything that renders into an offscreen target (ground textures, decals) happens here,
// before the caller binds the canvas, because raylib texture modes cannot nest.
void gallery_prepare(Game& game, int page) {
    if (page >= 57) return;
    game.meta.last_daily_day = today_index();
    if (page == 47) {
        prepare_stage_sheet(game, 7);
        auto& run = *game.run;
        run.rank = MAX_RANK;
        run.relic_offer = {RelicId::GlassCannon, RelicId::TimeCrystal, RelicId::PhoenixBanner};
        run.pick_kind = PickKind::Relic;
        run.picking = true;
        run.pick_anim = 2.0f;
        return;
    }
    if (page == 48) {
        game.meta.record(Lifetime::StagesCleared, 6);
        game.meta.sworn = 0b01000101u;
        game.meta.rank = 9;
        game.meta.rank_xp = 300;
        g_menu.enter(game);
        g_menu.open_oaths();
        return;
    }
    if (page == 49) {
        game.meta.relics_found = 0x25FFu;
        g_missions.enter(game);
        g_missions.set_tab(1);
        return;
    }
    if (page == 50) {
        prepare_stage_sheet(game, 8);
        auto& run = *game.run;
        run.relic_order = {RelicId::GlassCannon, RelicId::StormFlask, RelicId::MirrorShield};
        run.strikes = signature_pattern(BossBody::Pharaoh, 220.0f, 1, run.rng);
        for (auto& s : run.strikes) s.t = 0.75f;
        run.strike_color = run.boss.accent;
        auto& boss = run.enemies.back();
        boss.telegraph_kind = 8;
        boss.telegraph_t = 0.6f;
        return;
    }
    if (page == 51) {
        game.meta.hero_casts = {44, 200, 6};
        g_armory.enter(game);
        g_armory.set_tab(2);
        return;
    }
    if (page == 52) {
        prepare_stage_sheet(game, 4);
        auto& run = *game.run;
        for (auto id : {CardId::Skyfall, CardId::Skyfall, CardId::Skyfall, CardId::SawDrone, CardId::FrostOrb,
                        CardId::WolfPack, CardId::GravityWell, CardId::Minefield, CardId::Piercing, CardId::RapidFire})
            apply_card(run.stats, id);
        for (int i = 0; i < 9; ++i)
            run.abil.mines.push_back(
                {{70.0f + static_cast<float>(i) * 72.0f, 800.0f + static_cast<float>(i % 3) * 40.0f},
                 0.0f,
                 static_cast<float>(i)});
        run.abil.orbs.push_back({{200, 560}, 3.0f, 0.0f, 1.0f});
        run.abil.wells.push_back({{520, 520}, 1.2f, 0.0f, 170.0f});
        for (int i = 0; i < 3; ++i)
            run.abil.wolves.push_back({{180.0f + static_cast<float>(i) * 90.0f, 700.0f - static_cast<float>(i) * 40.0f},
                                       {120, -300},
                                       4.0f,
                                       0.0f,
                                       static_cast<float>(i),
                                       i == 1});
        run.abil.rocks.push_back({{420, 640}, 0.45f, 90.0f, 0.0f});
        run.tally.breaks = 1;
        return;
    }
    if (page == 53) {
        prepare_stage_sheet(game, 11);
        auto& run = *game.run;
        for (auto id : {CardId::Skyfall, CardId::Skyfall, CardId::Skyfall, CardId::HeavyRounds, CardId::SawDrone,
                        CardId::Critical})
            apply_card(run.stats, id);
        run.offer = {CardId::Armageddon, CardId::WolfPack, CardId::Plunder};
        run.picking = true;
        run.level = 7;
        run.pick_anim = 2.0f;
        run.coins = 640;
        return;
    }
    if (page >= 27 && page < 54) {
        prepare_stage_sheet(game, page - 26);
        return;
    }
    if (page == 6 || page == 16 || page == 23) {
        int set = page == 6 ? 0 : page == 16 ? 1 : 2;
        for (int k : THEME_SAMPLES[set]) build_ground(game, make_theme(k));
    }
    switch (page) {
    case 26: {
        // Live Boss Battle showcase on Stage 20 (The Singularity) with Nightmare difficulty,
        // Phase 2 boss, mirage clone, meteor skyfalls, EMP bolt, new enemies, and Cosmic Rift hazards.
        game.request = {20, false, DifficultyMode::Nightmare};
        start_run(game);
        auto& run = *game.run;
        run.phase = WavePhase::Fighting;
        run.wave = 10;
        run.soldiers = 48;
        run.squad = {UnitType::Rifleman, UnitType::Gunner, UnitType::Cryo, UnitType::Volt};
        run.hint_timer = 0.0f;
        int vis = visible_soldiers(run.soldiers);
        for (int i = 0; i < MAX_VISIBLE_SOLDIERS; ++i)
            run.soldier_off_cur[static_cast<size_t>(i)] = soldier_offset(i, std::max(1, vis), run.formation);
        run.coins = 850;
        run.turrets[0] = {TurretType::Laser, 4};
        run.turrets[1] = {TurretType::Frost, 3};
        run.turrets[1].jam_timer = 2.8f;
        run.turrets[2] = {TurretType::Tesla, 4};
        run.turrets[3] = {TurretType::Missile, 3};
        build_ground(game, run.theme);
        // Spawn Stage 20 Boss (OMEGA SINGULARITY) in Phase 2 + Mirage Clone + new enemies!
        Enemy boss;
        boss.type = EnemyType::Boss;
        boss.pos = {VIRTUAL_W * 0.5f, 340.0f};
        boss.radius = base_stats(EnemyType::Boss).radius;
        boss.max_hp = 240000.0f;
        boss.hp = 105000.0f;
        boss.phase2 = true;
        boss.enraged = true;
        boss.shield_max = 40000.0f;
        boss.shield_hp = 22000.0f;
        boss.telegraph_kind = 5;
        boss.telegraph_t = 0.72f;
        boss.anim = 1.4f;
        run.enemies.push_back(boss);
        Enemy clone = boss;
        clone.is_clone = true;
        clone.pos = {185.0f, 390.0f};
        clone.hp = clone.max_hp = 30000.0f;
        clone.shield_hp = 0.0f;
        clone.telegraph_kind = 0;
        clone.decoy_life = 6.0f;
        run.enemies.push_back(clone);
        EnemyType adds[4] = {EnemyType::Phantom, EnemyType::Juggernaut, EnemyType::Disruptor, EnemyType::Necromancer};
        for (int i = 0; i < 4; ++i) {
            Enemy e;
            e.type = adds[i];
            e.pos = {135.0f + static_cast<float>(i) * 150.0f, 560.0f + static_cast<float>(i % 2) * 80.0f};
            e.radius = base_stats(e.type).radius;
            e.hp = e.max_hp = 5000.0f;
            if (e.type == EnemyType::Juggernaut) e.armor = 0.55f;
            run.enemies.push_back(e);
        }
        run.boss_meteors.push_back({{210.0f, WALL_TOP - 50.0f}, 0.65f, 1.15f, 82.0f, 75.0f, Color{255, 105, 45, 255}});
        run.boss_meteors.push_back({{515.0f, WALL_TOP - 25.0f}, 0.40f, 1.15f, 82.0f, 75.0f, Color{155, 110, 255, 255}});
        run.emp_bolts.push_back(
            {{435.0f, 560.0f}, {TURRET_SLOT_X[2], TURRET_Y}, 2, 360.0f, 3.5f, Color{90, 235, 255, 255}});
        StageZone cw;
        cw.kind = ZoneKind::ChronoWell;
        cw.pos = {160.0f, 720.0f};
        cw.radius = 68.0f;
        cw.timer = 7.0f;
        cw.max_life = 10.0f;
        run.zones.push_back(cw);
        StageZone rp;
        rp.kind = ZoneKind::RiftPortal;
        rp.pos = {565.0f, 690.0f};
        rp.radius = 48.0f;
        rp.timer = 7.0f;
        rp.max_life = 10.0f;
        run.zones.push_back(rp);
        run.boss_casting = "METEOR RAIN!";
        run.boss_casting_t = 1.4f;
        run.time = 4.2f;
        break;
    }
    case 7:
    case 8:
    case 9:
    case 54:
    case 55:
    case 56:
        stage_battle(game);
        build_ground(game, game.run->theme);
        for (int i = 0; i < 90; ++i) update_run(game, 1.0f / 60.0f);
        flush_decals(game);
        if (page == 8) {
            game.run->offer = {CardId::Multishot, CardId::BulletStorm, CardId::Fortify};
            game.run->picking = true;
            game.run->pick_anim = 2.0f;
        }
        if (page == 9) {
            game.run->unlocked_stage = 3;
            game.run->build_slot = 2;
        }
        if (page >= 54) {
            auto& t = game.run->turrets;
            t[0] = Turret{TurretType::Cannon, 4};
            t[0].spec = 2;
            t[1] = Turret{TurretType::Flamer, 2};
            t[2] = Turret{TurretType::Missile, 5};
            t[2].spec = 1;
            t[3] = Turret{TurretType::Laser, 3};
            t[3].spec = 2;
            for (auto& x : t) x.charge = 1.0f;
            game.run->coins = 900;
            game.run->build_slot = page == 54 ? 1 : page == 55 ? 2 : -1;
            for (int i = 0; i < 70; ++i) update_run(game, 1.0f / 60.0f);
            game.run->hint_timer = 0.0f;
            game.run->banner.timer = 0.0f;
            Loot l;
            l.kind = LootKind::Coins;
            l.amount = 40;
            l.hp = 60;
            l.max_hp = 90;
            l.pos = {300, 240};
            l.ground_y = 600;
            game.run->loot.push_back(l);
            l.goblin = true;
            l.pos = {470, 560};
            l.ground_y = 560;
            game.run->loot.push_back(l);
            Prism pr;
            pr.pos = {260, 760};
            pr.t = 2;
            game.run->prisms.push_back(pr);
        }
        if (page == 7) {
            game.run->rage = 1.0f;
            game.run->plane_t = 0.56f;
            game.run->plane_y = 490.0f;
            game.run->shells.push_back({{210, 300}, {250, 485}, 0.26f, 0.44f, 1, 92, true});
            game.run->shells.push_back({{440, 290}, {490, 510}, 0.16f, 0.44f, 1, 92, true});
            for (int i = 0; i < 8; ++i) game.run->soldier_join[static_cast<size_t>(i)] = 0.5f;
        }
        break;
    case 10:
        g_menu.enter(game);
        for (int i = 0; i < 180; ++i) g_menu.update(game, 1.0f / 60.0f);
        break;
    case 11:
    case 13:
        g_armory.enter(game);
        g_armory.set_tab(page == 13 ? 1 : 0);
        break;
    case 15:
        stage_battle(game);
        build_ground(game, game.run->theme);
        game.run->tally.kills = 482;
        game.run->tally.max_combo = 74;
        game.run->tally.cards_taken = 6;
        apply_card(game.run->stats, CardId::BulletStorm);
        apply_card(game.run->stats, CardId::FortressOverdrive);
        game.sim_speed = 1.5f;
        game.paused = true;
        break;
    case 14:
        g_missions.enter(game);
        break;
    case 12:
        game.result = {};
        game.result.won = true;
        game.result.waves_cleared = 10;
        game.result.stars = 3;
        game.result.gems = 180;
        game.result.new_stars = 3;
        game.result.new_unlock = true;
        game.result.unlocks = {"NEW TURRET: TESLA", "NEW WEAPON: GUNNER", "SQUAD SLOT 2 UNLOCKED!"};
        game.result.chest = {{"GUNNER LV 2", 0, UnitType::Gunner, false}, {"42 GEMS", 42, UnitType::Count, false}};
        game.result.rank_xp = 260;
        game.result.rank_ups = {2};
        game.result.tally.kills = 1423;
        game.result.tally.max_soldiers = 211;
        game.result.tally.max_combo = 64;
        game.result.tally.gates_taken = 14;
        game.result.tally.bosses = 2;
        game.result.tally.damage_dealt = 185400.0;
        g_results.enter(game);
        for (int i = 0; i < 240; ++i) g_results.update(game, 1.0f / 60.0f);
        break;
    default:
        break;
    }
}

void render_gallery(Game& game, int page) {
    if (page == 57) {
        page_icons(game);
        return;
    }
    if (page == 58) {
        page_widgets(game);
        return;
    }
    if (page == 48) {
        g_menu.render(game);
        return;
    }
    if (page == 49) {
        g_missions.render(game);
        return;
    }
    if (page == 51) {
        g_armory.render(game);
        return;
    }
    if (page >= 27 && page < 54) {
        render_world(game);
        game.bloom.apply(game.canvas, game.canvas_scale, false);
        render_hud(game);
        return;
    }
    switch (page) {
    case 0:
        page_enemies(game);
        break;
    case 1:
        page_units(game);
        break;
    case 2:
        page_turrets(game);
        break;
    case 3:
        page_gates_projectiles(game);
        break;
    case 4:
        page_effects(game);
        break;
    case 5:
        page_cards(game);
        break;
    case 6:
        page_themes(game, 0);
        break;
    case 16:
        page_themes(game, 1);
        break;
    case 23:
        page_themes(game, 2);
        break;
    case 17:
        page_bosses(game, false);
        break;
    case 24:
        page_bosses(game, true);
        break;
    case 25:
        page_new_walls_hazards(game);
        break;
    case 26:
        render_world(game);
        game.bloom.apply(game.canvas, game.canvas_scale, false);
        render_hud(game);
        break;
    case 18:
        page_outfits(game);
        break;
    case 19:
        page_wall_states(game);
        break;
    case 20:
        page_deaths(game);
        break;
    case 22: {
        backdrop("OMAR, ALI & DAD SALAMA (poses + portraits + BABA BOOM HEAD)");
        KidPose poses[] = {KidPose::Idle, KidPose::Wave, KidPose::Cheer, KidPose::Rally};
        for (int i = 0; i < 4; ++i) {
            float x = 115.0f + static_cast<float>(i) * 165.0f;
            draw_kid(game.gfx, Kid::Omar, {x, 235}, 1.75f, i == 3 ? KidPose::Rally : poses[i], 0.4f);
            draw_kid(game.gfx, Kid::Ali, {x, 475}, 1.75f, i == 3 ? KidPose::Peace : poses[i], 0.4f);
            draw_kid(game.gfx, Kid::Salama, {x, 715}, 1.75f, i == 3 ? KidPose::BabaThrow : poses[i], 0.4f);
        }
        label(game, "OMAR", 36, 252);
        label(game, "ALI", 36, 492);
        label(game, "SALAMA", 42, 732);
        // Portraits row
        draw_kid_portrait(game.gfx, Kid::Omar, {120, 875}, 46, 0.4f, true);
        draw_kid_portrait(game.gfx, Kid::Ali, {250, 875}, 46, 0.4f, true);
        draw_kid_portrait(game.gfx, Kid::Salama, {380, 875}, 46, 0.4f, true);
        // Giant spinning exploding Salama Heads!
        draw_salama_head(game.gfx, {530, 875}, 40, -18.0f, 0.4f, 0.0f);
        draw_salama_head(game.gfx, {640, 875}, 44, 24.0f, 0.8f, 0.85f);
        label(game, "BABA BOOM HEADS!", 585, 955, 15);
        // Family cheering together at the bottom!
        draw_kid(game.gfx, Kid::Omar, {210, 1185}, 1.45f, KidPose::Cheer, 0.4f);
        draw_kid(game.gfx, Kid::Salama, {355, 1185}, 1.55f, KidPose::BabaThrow, 0.4f);
        draw_kid(game.gfx, Kid::Ali, {515, 1185}, 1.45f, KidPose::Peace, 0.4f);
        break;
    }
    case 21: {
        // App icon source: a 512x512 square at the top-left of the canvas.
        ClearBackground(Color{20, 10, 14, 255});
        DrawRectangleGradientV(0, 0, 512, 512, Color{90, 30, 20, 255}, Color{20, 8, 12, 255});
        BeginBlendMode(BLEND_ADDITIVE);
        glow(game.gfx, {256, 270}, 330, Color{255, 120, 40, 140});
        EndBlendMode();
        BossGenome icon = make_boss(5, false);
        icon.crown = true;
        icon.horns = 2;
        icon.eyes = 2;
        draw_boss(game.gfx, icon, 3, {256, 290}, 150, 0.3f, 0.0f, true, game.time, 0.0f);
        break;
    }
    case 7:
    case 8:
    case 9:
    case 54:
    case 55:
    case 56:
        render_world(game);
        game.bloom.apply(game.canvas, game.canvas_scale, false);
        render_hud(game);
        break;
    case 10:
        g_menu.render(game);
        break;
    case 11:
        g_armory.render(game);
        break;
    case 12:
        g_results.render(game);
        break;
    case 13:
        g_armory.render(game);
        break;
    case 14:
        game.meta.lifetime[static_cast<size_t>(Lifetime::Kills)] = 3200;
        game.meta.lifetime[static_cast<size_t>(Lifetime::GatesTaken)] = 14;
        g_missions.render(game);
        break;
    case 15:
        render_world(game);
        game.bloom.apply(game.canvas, game.canvas_scale, false);
        render_hud(game);
        game.paused = false;
        break;
    default:
        break;
    }
}

} // namespace ls
