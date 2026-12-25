#include "core/game.hpp"
#include "core/sprite_cache.hpp"
#include "core/ui_kit.hpp"
#include "game/ability_art.hpp"
#include "game/boss_patterns.hpp"
#include "game/card_art.hpp"
#include "game/hostile_art.hpp"
#include "game/kids.hpp"
#include "game/relic_art.hpp"
#include "game/render.hpp"
#include "game/render_parts.hpp"
#include "game/sim.hpp"
#include "game/soldier_art.hpp"
#include <format>
#include <functional>
#include <string_view>

// LS_CLOSEUP=<group> with LS_GALLERY=<dir> renders every asset of a group alone, enlarged, one
// file each. Sheets hide small faults; these do not.
namespace ls {

namespace {

constexpr int TILE = 640;

struct Closeup {
    std::string name;
    float half; // world units from the centre to the edge of the picture
    std::function<void(Vec2)> draw;
};

std::vector<Closeup> closeups(Game& game, std::string_view group) {
    const auto& g = game.gfx;
    std::vector<Closeup> out;
    float t = 1.3f;
    auto add = [&](std::string name, float half, std::function<void(Vec2)> draw) {
        out.push_back({std::move(name), half, std::move(draw)});
    };
    if (group == "icon") {
        for (int k = 1; k <= static_cast<int>(Icon::Close); ++k)
            add(std::format("{:02}", k), 40,
                [&g, k, t](Vec2 c) { ui::icon(g, static_cast<Icon>(k), c, 30, ui::PARCH, t); });
    } else if (group == "relic") {
        for (int k = 0; k < RELIC_COUNT; ++k)
            add(std::format("{:02}", k), 46, [&g, k, t](Vec2 c) { draw_relic(g, static_cast<RelicId>(k), c, 36, t); });
    } else if (group == "card") {
        for (int k = 0; k < static_cast<int>(CardId::Count); ++k)
            add(std::format("{:02}", k), 48,
                [&game, k](Vec2 c) { draw_card_icon(game, static_cast<CardId>(k), c, 40); });
    } else if (group == "enemy") {
        for (int k = 0; k < static_cast<int>(EnemyType::Count); ++k) {
            auto e = static_cast<EnemyType>(k);
            if (e == EnemyType::Boss) continue;
            float r = base_stats(e).radius, shield = e == EnemyType::Shielder ? 1.0f : 0.0f;
            add(std::format("{:02}a", k), r * 1.9f,
                [&g, e, r, t, shield](Vec2 c) { draw_monster(g, e, c, r, 0.3f, 0, false, false, t, shield); });
            add(std::format("{:02}b", k), r * 1.9f, [&g, e, r, t, shield](Vec2 c) {
                draw_monster(g, e, c, r, 0.8f, 0, true, true, t, shield * 0.4f, 0, true, WHITE, 0, 2, 0.6f, false,
                             false, false, false, 0.8f, 1);
            });
        }
    } else if (group == "enemyfx") {
        for (int k = 0; k < static_cast<int>(EnemyType::Count); ++k) {
            auto e = static_cast<EnemyType>(k);
            if (e == EnemyType::Boss) continue;
            float r = base_stats(e).radius;
            add(std::format("{:02}", k), r * 1.9f, [&g, e, r, t](Vec2 c) {
                draw_monster(g, e, c, r, 0.3f, 0, true, false, t, 0, 0, false, WHITE, 0, -1, 0, true,
                             e == EnemyType::Burrower);
            });
        }
    } else if (group == "boss" || group == "miniboss" || group == "bossrage") {
        for (int s = 1; s <= MAX_STAGE; ++s) {
            BossGenome b = make_boss(s, group == "miniboss");
            int biome = make_theme(s).biome;
            bool rage = group == "bossrage";
            add(std::format("{:02}", s), 150,
                [&g, b, biome, rage, t](Vec2 c) { draw_boss(g, b, biome, c, 80, 0.3f, 0, rage, t, 0, rage); });
        }
    } else if (group == "soldier") {
        for (int u = 0; u < UNIT_COUNT; ++u)
            for (int lv : {1, 5, 10})
                add(std::format("{}_{:02}", u, lv), 30, [&g, u, lv, t](Vec2 c) {
                    draw_soldier(g, c + Vec2{0, 4}, 0, static_cast<UnitType>(u), 1.6f, t, -1, lv);
                });
    } else if (group == "shot") {
        for (int u = 0; u < UNIT_COUNT; ++u)
            for (int k = 0; k < 2; ++k)
                add(std::format("{}_{}", u, k), 34, [&g, u, k, t](Vec2 c) {
                    Bullet b;
                    b.unit = static_cast<UnitType>(u);
                    b.pos = c;
                    b.vel = {0, -1000};
                    b.crit = k == 1;
                    b.flame = unit_def(b.unit).shot == Shot::Flame;
                    b.cryo = unit_def(b.unit).shot == Shot::Cryo;
                    b.life = unit_def(b.unit).life * 0.6f;
                    b.volt = unit_def(b.unit).shot == Shot::Volt;
                    BeginBlendMode(BLEND_ADDITIVE);
                    draw_round(g, b, t);
                    draw_muzzle(g, c + Vec2{0, 26}, b.unit, 1.0f, 1.3f, t);
                    EndBlendMode();
                });
    } else if (group == "hostile") {
        for (int k = 0; k < static_cast<int>(HostileKind::Count); ++k)
            add(std::format("{:02}", k), hostile_def(static_cast<HostileKind>(k)).size * 3.0f, [&g, k, t](Vec2 c) {
                HostileShot h;
                h.kind = static_cast<HostileKind>(k);
                h.from = {c.x, c.y - 300};
                h.land_x = c.x;
                h.t = 0.8f;
                h.pos = c;
                h.max_hp = hostile_def(h.kind).tough;
                h.hp = h.max_hp * 0.7f;
                draw_hostile(g, h, t);
            });
    } else if (group == "turret") {
        for (int k = 1; k <= TURRET_KINDS; ++k)
            for (auto [lv, spec] :
                 {std::pair{1, 0}, std::pair{2, 0}, std::pair{3, 1}, std::pair{3, 2}, std::pair{5, 1}, std::pair{5, 2}})
                add(std::format("{}_{}{}", k, lv, spec), 62, [&g, k, lv, spec, t](Vec2 c) {
                    draw_turret(g, static_cast<TurretType>(k), lv, c, -PI / 2, 0, t, 0.8f, spec);
                });
    } else if (group == "gate") {
        for (int k = 0; k < 6; ++k)
            for (int v = 0; v < 3; ++v)
                add(std::format("{}_{}", k, v), 125, [&game, k, v](Vec2 c) {
                    Gate gate;
                    gate.state = make_gate(static_cast<GateKind>(k), v > 0, 40);
                    gate.state.level = v == 0 ? 1 : v == 1 ? 0 : 3;
                    gate.state.charge = 0.5f;
                    gate.x = c.x;
                    gate.y = c.y;
                    gate.w = 214;
                    draw_gate(game, gate);
                });
        for (int k = 0; k < static_cast<int>(PrismKind::Count); ++k)
            add(std::format("p{}", k), 125, [&game, k](Vec2 c) {
                Prism p;
                p.kind = static_cast<PrismKind>(k);
                p.pos = c;
                p.t = 2;
                draw_prism(game, p);
            });
    } else if (group == "loot") {
        for (int lock = 0; lock < 5; ++lock)
            for (int k = 0; k < 5; ++k)
                add(std::format("{}_{}", lock, k), 72, [&game, lock, k](Vec2 c) {
                    Loot f;
                    f.lock = static_cast<LockKind>(lock);
                    f.kind = static_cast<LootKind>(k);
                    f.turret = TurretType::Tesla;
                    f.amount = 12;
                    f.hp = 100.0f - 20.0f * static_cast<float>(k);
                    f.max_hp = 100;
                    f.pos = c;
                    f.ground_y = c.y;
                    draw_loot(game, f);
                });
        for (int k = 0; k < 5; ++k)
            add(std::format("goblin{}", k), 72, [&game, k](Vec2 c) {
                Loot f;
                f.kind = static_cast<LootKind>(k);
                f.turret = TurretType::Cannon;
                f.hp = 60;
                f.max_hp = 100;
                f.goblin = true;
                f.run_dir = k % 2 ? 1.0f : -1.0f;
                f.pos = c;
                draw_loot(game, f);
            });
        add("parachute", 100, [&game](Vec2 c) {
            Loot f;
            f.kind = LootKind::Coins;
            f.hp = f.max_hp = 10;
            f.pos = c + Vec2{0, 40};
            f.ground_y = 900;
            draw_loot(game, f);
        });
    } else if (group == "kid") {
        for (int k = 0; k < 3; ++k) {
            for (int p = 0; p < 6; ++p)
                add(std::format("{}_{}", k, p), 72, [&g, k, p, t](Vec2 c) {
                    draw_kid(g, static_cast<Kid>(k), c + Vec2{0, 50}, 1.0f, static_cast<KidPose>(p), t);
                });
            add(std::format("{}_face", k), 46,
                [&g, k, t](Vec2 c) { draw_kid_portrait(g, static_cast<Kid>(k), c, 36, t, true); });
        }
        add("head", 60, [&g, t](Vec2 c) { draw_salama_head(g, c, 40, 0, t); });
    } else if (group == "zone") {
        for (int k = 0; k <= static_cast<int>(ZoneKind::RiftPortal); ++k)
            add(std::format("{:02}", k), 110, [&game, k](Vec2 c) {
                game.run->zones.clear();
                StageZone z;
                z.kind = static_cast<ZoneKind>(k);
                z.pos = c;
                z.radius = 68;
                z.timer = 3;
                z.charge = 0.6f;
                z.hp = z.max_hp = 100;
                game.run->zones.push_back(z);
                draw_stage_zones(game, *game.run);
            });
    } else if (group == "ui") {
        auto w = [&](const char* n, std::function<void(Vec2)> f) { add(n, 125, std::move(f)); };
        using namespace ui;
        w("nameplate", [&g](Vec2 c) { ribbon(g, c, 170, 56, Color{58, 66, 112, 255}, "TITLE", 36); });
        w("band", [&g](Vec2 c) { ribbon(g, c, 200, 44, Color{162, 40, 48, 255}, "CARD BAND", 26, false); });
        w("plate", [&g](Vec2 c) { plate(g, {c.x - 100, c.y - 70, 200, 140}); });
        w("plate_gold", [&g](Vec2 c) { plate(g, {c.x - 100, c.y - 70, 200, 140}, Color{58, 40, 30, 255}, GILT, 24); });
        for (int k = 0; k < 4; ++k)
            add(std::format("gauge{}", k), 125, [&g, k](Vec2 c) {
                float v[] = {0.03f, 0.5f, 0.97f, 1.0f};
                gauge(g, {c.x - 105, c.y - 40, 210, 32}, v[k], Color{86, 200, 96, 255}, v[k] + 0.2f);
                gauge(g, {c.x - 105, c.y + 30, 210, 14}, v[k], GILT);
            });
        w("medal", [&g, t](Vec2 c) { medal(g, c, 80, Color{70, 52, 128, 255}, BRASS, false, t); });
        w("medal_on",
          [&game](Vec2 c) { medal_button(game, c, 70, Icon::Play, Color{52, 160, 80, 255}, true, 0, true); });
        w("medal_off", [&game](Vec2 c) { medal_button(game, c, 70, Icon::Hammer, Color{52, 160, 80, 255}, false); });
        w("slab", [&game](Vec2 c) {
            slab_button(game, {c.x - 100, c.y - 38, 200, 76}, Icon::Coin, "1250", Color{56, 158, 78, 255});
        });
        w("slab_off", [&game](Vec2 c) {
            slab_button(game, {c.x - 100, c.y - 38, 200, 76}, Icon::Gem, "80", Color{56, 158, 78, 255}, false);
        });
        w("chip", [&g](Vec2 c) {
            chip(g, {c.x - 70, c.y - 40}, Icon::Coin, "1250", GILT, 36);
            chip(g, {c.x - 50, c.y + 30}, Icon::Gem, "9", GEM, 24);
        });
        w("pips", [&g, t](Vec2 c) {
            pips(g, c + Vec2{0, -60}, 3, 5, 12, GILT);
            stars(g, c, 2, 28, 66);
            alert(g, c + Vec2{-40, 70}, 3, t);
            alert(g, c + Vec2{40, 70}, 14, t);
        });
        for (CardId id : {CardId::Multishot, CardId::Skyfall, CardId::Armageddon, CardId::CallIn})
            add(std::format("face{}", static_cast<int>(id)), 205,
                [&game, id](Vec2 c) { draw_card_face(game, id, {c.x - 106, c.y - 191, 212, 382}, 2); });
    }
    return out;
}

} // namespace

void render_closeups(Game& game, const char* dir, const char* group) {
    game.request = {4, false, DifficultyMode::Veteran};
    start_run(game);
    game.time = 1.3f;
    RenderTexture2D target = load_target(TILE, TILE);
    for (const auto& c : closeups(game, group)) {
        game.input = {};
        game.input.pos = {-1000, -1000};
        if (sprites().enabled) {
            // Ask for the sprites, then let every one of them be painted before the real picture.
            begin_canvas(target, 1.0f);
            c.draw({c.half, c.half});
            end_canvas();
            for (int k = 0; k < 8; ++k) sprites().begin_frame(game.gfx, game.canvas_scale);
        }
        // The zoom goes in as the canvas scale, so scissors and cameras inside the art follow it.
        begin_canvas(target, static_cast<float>(TILE) * 0.5f / c.half);
        ClearBackground(Color{104, 112, 130, 255});
        c.draw({c.half, c.half});
        end_canvas();
        Image img = LoadImageFromTexture(target.texture);
        ImageFlipVertical(&img);
        ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_R8G8B8);
        ExportImage(img, TextFormat("%s/%s_%s.png", dir, group, c.name.c_str()));
        UnloadImage(img);
    }
    UnloadRenderTexture(target);
}

} // namespace ls
