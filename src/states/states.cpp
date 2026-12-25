#include "states/states.hpp"
#include "core/game.hpp"
#include "core/ui_kit.hpp"
#include "game/autopilot.hpp"
#include "game/boss_patterns.hpp"
#include "game/kids.hpp"
#include "game/pen.hpp"
#include "game/relic_art.hpp"
#include "game/render.hpp"
#include "game/render_parts.hpp"
#include "game/sim.hpp"
#include "game/stage_art.hpp"
#include <algorithm>
#include <cmath>
#include <format>
#include <functional>
#include <unordered_map>

namespace ls {

namespace {

using namespace ui;

float fi(int i) {
    return static_cast<float>(i);
}

std::string compact(double v) {
    if (v >= 1e9) return std::format("{:.1f}B", v / 1e9);
    if (v >= 1e6) return std::format("{:.1f}M", v / 1e6);
    if (v >= 1e4) return std::format("{:.1f}K", v / 1e3);
    return std::format("{:.0f}", v);
}

const Theme& make_theme_cached(int stage) {
    static std::unordered_map<int, Theme> cache;
    auto it = cache.find(stage);
    if (it == cache.end()) it = cache.emplace(stage, make_theme(stage)).first;
    return it->second;
}

const BossGenome& make_boss_cached(int stage) {
    static std::unordered_map<int, BossGenome> cache;
    auto it = cache.find(stage);
    if (it == cache.end()) it = cache.emplace(stage, make_boss(stage, false)).first;
    return it->second;
}

const Theme& backdrop_theme(Game& game, int stage) {
    const Theme& t = make_theme_cached(stage);
    if (!ground_ready(stage)) build_ground(game, t);
    return t;
}

int affordable_upgrades(const MetaProgress& m) {
    int n = 0;
    for (const auto& d : META_DEFS) n += m.can_buy(d.id) ? 1 : 0;
    for (const auto& d : SKILL_DEFS) n += m.can_learn(d.id) ? 1 : 0;
    return n;
}

int affordable_units(const MetaProgress& m) {
    int n = 0;
    for (const auto& u : UNIT_DEFS) n += (!m.owns(u.id) && m.gems >= u.unlock_cost) || m.can_upgrade_unit(u.id) ? 1 : 0;
    return n;
}

void draw_hazard_icon(const Gfx& g, StageHazard h, int twist, Vec2 c, float r, float time) {
    float pulse = 0.5f + 0.5f * std::sin(time * 3.5f);
    if (twist == 1) {
        // Blood Moon crescent
        glow(g, c, r * 1.45f, Color{255, 65, 85, static_cast<unsigned char>(95 + 40 * pulse)});
        disc(g, c, r * 0.85f, Color{255, 78, 92, 255});
        disc(g, c + Vec2{r * 0.34f, -r * 0.14f}, r * 0.72f, Color{20, 23, 36, 255});
        return;
    }
    if (twist == 2) {
        // Pharaoh's golden pyramid & relic eye
        glow(g, c, r * 1.4f, Color{255, 195, 70, 95});
        DrawTriangle({c.x, c.y - r * 0.88f}, {c.x - r * 0.92f, c.y + r * 0.72f}, {c.x + r * 0.92f, c.y + r * 0.72f},
                     Color{245, 185, 65, 255});
        DrawTriangle({c.x, c.y - r * 0.88f}, {c.x, c.y + r * 0.72f}, {c.x + r * 0.92f, c.y + r * 0.72f},
                     Color{195, 138, 42, 255});
        disc(g, c + Vec2{0, r * 0.1f}, r * 0.24f, Color{90, 230, 255, 255});
        return;
    }
    if (twist == 3) {
        // Hellfire double blaze
        glow(g, c, r * 1.5f, Color{255, 80, 30, static_cast<unsigned char>(110 + 40 * pulse)});
        DrawTriangle({c.x - r * 0.32f, c.y - r * 0.86f}, {c.x - r * 0.82f, c.y + r * 0.6f},
                     {c.x + r * 0.2f, c.y + r * 0.6f}, Color{255, 72, 34, 255});
        DrawTriangle({c.x + r * 0.32f, c.y - r * 0.94f}, {c.x - r * 0.2f, c.y + r * 0.6f},
                     {c.x + r * 0.84f, c.y + r * 0.6f}, Color{255, 115, 42, 255});
        disc(g, c + Vec2{0, r * 0.28f}, r * 0.45f, Color{255, 215, 80, 255});
        return;
    }
    if (twist == 4 || twist == 10) {
        // Golden Eclipse / Singularity ring
        glow(g, c, r * 1.55f,
             twist == 10 ? Color{235, 110, 255, static_cast<unsigned char>(120 + 45 * pulse)}
                         : Color{255, 200, 70, static_cast<unsigned char>(115 + 45 * pulse)});
        disc(g, c, r * 0.86f, Color{255, 205, 75, 255});
        disc(g, c, r * 0.66f, Color{24, 18, 46, 255});
        ring(g, c, r * 0.92f, twist == 10 ? Color{235, 135, 255, 235} : Color{255, 235, 150, 220});
        return;
    }
    switch (h) {
    case StageHazard::Bountiful:
        // Golden coin + green sprout
        glow(g, c, r * 1.35f, Color{135, 230, 100, 90});
        disc(g, c + Vec2{-r * 0.12f, r * 0.14f}, r * 0.64f, Color{245, 195, 55, 255});
        disc(g, c + Vec2{-r * 0.12f, r * 0.14f}, r * 0.44f, Color{255, 228, 110, 255});
        ellipse(g, c + Vec2{r * 0.45f, -r * 0.38f}, r * 0.36f, r * 0.22f, Color{110, 225, 95, 255});
        line(c + Vec2{r * 0.12f, -r * 0.1f}, c + Vec2{r * 0.42f, -r * 0.36f}, 3.0f, Color{70, 175, 65, 255});
        break;
    case StageHazard::Sandstorm:
        // Swirling golden wind gusts
        glow(g, c, r * 1.35f, Color{245, 195, 100, 85});
        for (int k = -1; k <= 1; ++k) {
            float y = c.y + static_cast<float>(k) * r * 0.42f;
            float w = r * (k == 0 ? 0.9f : 0.68f);
            line({c.x - w, y}, {c.x + w * 0.7f, y - r * 0.12f}, 4.0f, Color{245, 200, 115, 255});
            disc(g, {c.x + w * 0.75f, y - r * 0.14f}, 3.5f, Color{255, 230, 160, 255});
        }
        break;
    case StageHazard::Permafrost:
        // Crisp 6-point snowflake
        glow(g, c, r * 1.4f, Color{120, 220, 255, 100});
        for (int i = 0; i < 3; ++i) {
            float a = static_cast<float>(i) * PI / 3.0f + time * 0.15f;
            Vec2 d{std::cos(a) * r * 0.85f, std::sin(a) * r * 0.85f};
            line(c - d, c + d, 3.2f, Color{150, 235, 255, 255});
            Vec2 n{-std::sin(a) * r * 0.22f, std::cos(a) * r * 0.22f};
            for (float s : {-0.55f, 0.55f}) {
                Vec2 b = c + d * s;
                line(b, b + d * (s > 0 ? 0.25f : -0.25f) + n, 2.2f, Color{215, 248, 255, 255});
                line(b, b + d * (s > 0 ? 0.25f : -0.25f) - n, 2.2f, Color{215, 248, 255, 255});
            }
        }
        disc(g, c, r * 0.22f, WHITE);
        break;
    case StageHazard::Magma:
        // Layered flickering flame
        glow(g, c, r * 1.45f, Color{255, 105, 42, static_cast<unsigned char>(105 + 40 * pulse)});
        DrawTriangle({c.x, c.y - r * 0.92f}, {c.x - r * 0.74f, c.y + r * 0.35f}, {c.x + r * 0.74f, c.y + r * 0.35f},
                     Color{255, 92, 36, 255});
        disc(g, c + Vec2{0, r * 0.25f}, r * 0.62f, Color{255, 105, 40, 255});
        DrawTriangle({c.x, c.y - r * 0.45f}, {c.x - r * 0.42f, c.y + r * 0.42f}, {c.x + r * 0.42f, c.y + r * 0.42f},
                     Color{255, 210, 70, 255});
        disc(g, c + Vec2{0, r * 0.36f}, r * 0.34f, Color{255, 242, 165, 255});
        break;
    case StageHazard::ToxicMire:
        // Glowing bio-droplet + bubbles
        glow(g, c, r * 1.4f, Color{155, 240, 85, 95});
        DrawTriangle({c.x, c.y - r * 0.82f}, {c.x - r * 0.58f, c.y + r * 0.22f}, {c.x + r * 0.58f, c.y + r * 0.22f},
                     Color{140, 230, 75, 255});
        disc(g, c + Vec2{0, r * 0.24f}, r * 0.56f, Color{155, 240, 85, 255});
        disc(g, c + Vec2{-r * 0.16f, r * 0.14f}, r * 0.18f, Color{225, 255, 180, 255});
        disc(g, c + Vec2{r * 0.58f, -r * 0.48f}, r * 0.16f, Color{175, 250, 110, 220});
        break;
    case StageHazard::Leylines:
        // Arcane 4-point star rune inside circle
        glow(g, c, r * 1.45f, Color{180, 120, 255, static_cast<unsigned char>(100 + 40 * pulse)});
        ring(g, c, r * 0.86f, Color{195, 140, 255, 235});
        DrawTriangle({c.x, c.y - r * 0.82f}, {c.x - r * 0.24f, c.y}, {c.x + r * 0.24f, c.y}, Color{225, 185, 255, 255});
        DrawTriangle({c.x, c.y + r * 0.82f}, {c.x + r * 0.24f, c.y}, {c.x - r * 0.24f, c.y}, Color{225, 185, 255, 255});
        DrawTriangle({c.x - r * 0.82f, c.y}, {c.x, c.y + r * 0.24f}, {c.x, c.y - r * 0.24f}, Color{190, 130, 255, 255});
        DrawTriangle({c.x + r * 0.82f, c.y}, {c.x, c.y - r * 0.24f}, {c.x, c.y + r * 0.24f}, Color{190, 130, 255, 255});
        disc(g, c, r * 0.2f, WHITE);
        break;
    case StageHazard::TidalSurge:
        // Ocean wave crest & coral lightning spark
        glow(g, c, r * 1.45f, Color{72, 232, 224, static_cast<unsigned char>(95 + 40 * pulse)});
        for (int k = -1; k <= 1; ++k) {
            float y = c.y + static_cast<float>(k) * r * 0.40f;
            line({c.x - r * 0.8f, y + r * 0.14f}, {c.x - r * 0.15f, y - r * 0.18f}, 3.6f, Color{75, 230, 230, 255});
            line({c.x - r * 0.15f, y - r * 0.18f}, {c.x + r * 0.8f, y + r * 0.12f}, 3.6f, Color{150, 250, 245, 255});
        }
        break;
    case StageHazard::ConveyorGrid:
        // Rotating brass industrial gear cog
        glow(g, c, r * 1.4f, Color{255, 165, 58, 95});
        DrawPoly(c.to_raylib(), 8, r * 0.86f, time * 30.0f, Color{235, 165, 58, 255});
        disc(g, c, r * 0.42f, Color{34, 32, 42, 255});
        ring(g, c, r * 0.56f, Color{255, 220, 125, 230});
        break;
    case StageHazard::CursedGround:
        // Spectral emerald skull / soul altar crystal
        glow(g, c, r * 1.45f, Color{115, 248, 198, static_cast<unsigned char>(105 + 40 * pulse)});
        DrawPoly(c.to_raylib(), 6, r * 0.82f, 0, Color{60, 82, 84, 255});
        DrawPoly(c.to_raylib(), 4, r * 0.52f, time * 25.0f, Color{125, 255, 205, 255});
        disc(g, c, r * 0.22f, WHITE);
        break;
    case StageHazard::GravityRift:
        // Cosmic swirling gravity singularity vortex
        glow(g, c, r * 1.5f, Color{235, 115, 255, static_cast<unsigned char>(105 + 40 * pulse)});
        ring(g, c, r * 0.88f, Color{235, 120, 255, 235});
        DrawPolyLinesEx(c.to_raylib(), 6, r * 0.62f, time * 42.0f, 2.5f, Color{125, 225, 255, 230});
        disc(g, c, r * 0.30f, Color{30, 16, 54, 255});
        disc(g, c, r * 0.14f, Color{255, 220, 115, 255});
        break;
    }
}

void draw_chest(const Gfx& g, Vec2 p, float s, float open, float time) {
    if (open > 0.0f) {
        for (int k = 0; k < 9; ++k) {
            float a =
                -PI * 0.5f + (static_cast<float>(k) - 4.0f) * 0.27f + std::sin(time + static_cast<float>(k)) * 0.05f;
            line(p + Vec2{0, -s * 0.2f}, p + Vec2{0, -s * 0.2f} + Vec2{std::cos(a), std::sin(a)} * (s * 1.7f * open),
                 s * 0.18f, with_alpha(Color{255, 220, 110, 255}, 0.16f));
        }
        glow(g, p + Vec2{0, -s * 0.25f}, s * 1.5f, with_alpha(Color{255, 210, 90, 255}, 0.7f * open));
    }
    float shake = open <= 0.0f ? std::sin(time * 38.0f) * s * 0.03f : 0.0f;
    p.x += shake;
    Color wood{150, 90, 48, 255}, gold{250, 198, 80, 255}, ink{46, 26, 18, 255};
    float lid = open * s * 0.42f;
    DrawRectangleRounded({p.x - s * 0.7f - 4, p.y - s * 0.62f - lid - 4, s * 1.4f + 8, s * 0.5f + 8}, 0.5f, 6, ink);
    DrawRectangleRounded({p.x - s * 0.7f, p.y - s * 0.62f - lid, s * 1.4f, s * 0.5f}, 0.5f, 6, brighten(wood, 0.12f));
    DrawRectangleRounded({p.x - s * 0.7f - 4, p.y - s * 0.16f - 4, s * 1.4f + 8, s * 0.7f + 8}, 0.14f, 6, ink);
    if (open > 0.0f)
        DrawRectangleRec({p.x - s * 0.62f, p.y - s * 0.22f, s * 1.24f, s * 0.14f}, Color{255, 236, 150, 255});
    DrawRectangleRounded({p.x - s * 0.7f, p.y - s * 0.12f, s * 1.4f, s * 0.66f}, 0.14f, 6, wood);
    for (float x : {-0.54f, 0.4f}) {
        DrawRectangleRec({p.x + x * s, p.y - s * 0.12f, s * 0.14f, s * 0.66f}, gold);
        DrawRectangleRec({p.x + x * s, p.y - s * 0.62f - lid, s * 0.14f, s * 0.5f}, gold);
    }
    DrawRectangleRounded({p.x - s * 0.13f, p.y - s * 0.16f, s * 0.26f, s * 0.3f}, 0.3f, 4, gold);
    disc(g, p + Vec2{0, 0}, s * 0.06f, ink);
}

// ---------------------------------------------------------------- shared furniture

constexpr int THUMB = 192;

struct Thumb {
    RenderTexture2D tex{};
    bool ready{false};
};
std::array<Thumb, MAX_STAGE + 1> g_thumbs{};

// Paints a small portrait of a stage's battlefield. One per frame, so opening the map never hitches.
bool paint_next_thumb(Game& game) {
    for (int s = 1; s <= MAX_STAGE; ++s) {
        auto& t = g_thumbs[static_cast<size_t>(s)];
        if (t.ready) continue;
        t.tex = load_target(THUMB, THUMB);
        SetTextureFilter(t.tex.texture, TEXTURE_FILTER_BILINEAR);
        Camera2D cam{};
        cam.zoom = static_cast<float>(THUMB) / VIRTUAL_W;
        cam.target = {0, 200};
        BeginTextureMode(t.tex);
        BeginMode2D(cam);
        paint_stage(game.gfx, make_theme_cached(s));
        EndMode2D();
        EndTextureMode();
        t.ready = true;
        return true;
    }
    return false;
}

// Dark war-room backing for the screens behind the dock.
void war_room(const Gfx& g, Color tint, float time, bool torches = true) {
    ClearBackground(Color{20, 17, 30, 255});
    for (int row = 0; row < 12; ++row)
        for (int k = 0; k < 5; ++k) {
            Rectangle r{fi(k) * 180 - (row % 2 ? 90.0f : 0.0f), fi(row) * 112, 176, 108};
            DrawRectangleRec(r, (row * 3 + k) % 4 == 0 ? Color{38, 33, 52, 255} : Color{32, 28, 46, 255});
            DrawRectangleRec({r.x, r.y, r.width, 4}, Color{52, 46, 70, 255});
        }
    glow(g, {360, 420}, 620, with_alpha(tint, 0.30f));
    for (float x : {34.0f, 686.0f}) {
        if (!torches) break;
        glow(g, {x, 300}, 150 + 10 * std::sin(time * 9 + x), Color{255, 150, 50, 70});
        icon(g, Icon::Flame, {x, 292}, 20, Color{255, 130, 40, 255}, time);
        fill_quad({x - 11, 312}, {x + 11, 312}, {x + 5, 350}, {x - 5, 350}, BRASS_LO);
    }
    DrawRectangleGradientV(0, 900, VIRTUAL_W, 380, Color{0, 0, 0, 0}, Color{0, 0, 0, 170});
}

void rank_crest(Game& game, Vec2 c, int rank, float k) {
    const auto& g = game.gfx;
    DrawRing(c.to_raylib(), 33, 41, 0, 360, 44, INK);
    DrawRing(c.to_raylib(), 34, 40, -90, -90 + 360 * std::clamp(k, 0.0f, 1.0f), 44, GILT);
    medal(g, c, 34, Color{70, 52, 128, 255});
    text(g, std::format("{}", rank), c + Vec2{0, 1}, rank > 9 ? 27.0f : 32.0f, WHITE);
}

void top_bar(Game& game) {
    const auto& g = game.gfx;
    const auto& m = game.meta;
    DrawRectangleGradientV(0, 0, VIRTUAL_W, 130, Color{8, 6, 16, 235}, Color{8, 6, 16, 0});
    rank_crest(game, {52, 54}, m.rank, static_cast<float>(m.rank_xp) / static_cast<float>(rank_xp_needed(m.rank)));
    if (pointer_in(game, {10, 12, 84, 84}))
        queue_tooltip({110, 90}, rank_title(m.rank), std::format("{} / {} XP", m.rank_xp, rank_xp_needed(m.rank)),
                      GILT);
    chip(g, {104, 54}, Icon::Star, std::format("{}", m.total_stars()), GILT, 28);
    std::string gems = compact(m.gems);
    chip(g, {VIRTUAL_W - 14 - chip_width(g, gems, 28), 54}, Icon::Gem, gems, GEM, 28);
}

struct DockEntry {
    Icon i;
    const char* name;
    GameStateId state;
    int tab;
    int key;
    Color face;
};
constexpr std::array<DockEntry, 5> DOCK{{
    {Icon::Tree, "WAR TREE", GameStateId::Armory, 0, KEY_T, {150, 74, 44, 255}},
    {Icon::Hero, "HEROES", GameStateId::Armory, 2, KEY_H, {176, 66, 108, 255}},
    {Icon::Map, "MAP", GameStateId::Menu, 0, KEY_M, {60, 136, 82, 255}},
    {Icon::Squad, "SQUAD", GameStateId::Armory, 1, KEY_A, {54, 104, 178, 255}},
    {Icon::Relic, "VAULT", GameStateId::Missions, 1, KEY_V, {116, 72, 186, 255}},
}};

void dock(Game& game, int active) {
    const auto& g = game.gfx;
    DrawRectangleRec({0, 1186, VIRTUAL_W, 94}, INK);
    DrawRectangleGradientV(0, 1194, VIRTUAL_W, 86, Color{62, 56, 78, 255}, Color{26, 22, 38, 255});
    line({0, 1191}, {VIRTUAL_W, 1191}, 6, BRASS);
    line({0, 1189}, {VIRTUAL_W, 1189}, 2, BRASS_HI);
    int alerts[5] = {affordable_upgrades(game.meta), 0, 0, affordable_units(game.meta), 0};
    for (int k = 0; k < 5; ++k) {
        const auto& d = DOCK[static_cast<size_t>(k)];
        bool on = k == active;
        Vec2 c{72 + fi(k) * 144, on ? 1217.0f : 1230.0f};
        if (on) glow(g, c, 80, with_alpha(d.face, 0.7f));
        if (medal_button(game, c, on ? 42.0f : 36.0f, d.i, on ? d.face : darken(d.face, 0.34f), true, on ? 0 : d.key) &&
            !on) {
            game.screen_tab = d.tab;
            game.states.request(d.state);
        }
        if (on) text(g, d.name, {c.x, 1269}, 16, BRASS_HI);
        alert(g, c + Vec2{on ? 31.0f : 27.0f, on ? -28.0f : -26.0f}, alerts[k], game.time);
    }
}

Color branch_color(Branch b) {
    return b == Branch::Assault   ? Color{226, 84, 58, 255}
           : b == Branch::Bastion ? Color{74, 146, 226, 255}
                                  : Color{240, 178, 58, 255};
}

Icon stat_icon(MetaId id) {
    switch (id) {
    case MetaId::Recruits:
        return Icon::Squad;
    case MetaId::Firepower:
        return Icon::Bullet;
    case MetaId::RateOfFire:
        return Icon::Fast;
    case MetaId::Fortress:
        return Icon::Shield;
    case MetaId::WarChest:
        return Icon::Coin;
    case MetaId::Lucky:
        return Icon::Dice;
    case MetaId::TurretTech:
        return Icon::Turret;
    case MetaId::Commander:
        return Icon::Star;
    case MetaId::Count:
        break;
    }
    return Icon::None;
}

Icon skill_icon(Skill s) {
    static constexpr std::array<Icon, SKILL_COUNT> icons{Icon::Sword,  Icon::Target, Icon::Flame, Icon::Fast,
                                                         Icon::Turret, Icon::Hammer, Icon::Skull, Icon::Shield,
                                                         Icon::Play,   Icon::Crown,  Icon::Flag,  Icon::Relic};
    return icons[static_cast<size_t>(s)];
}

// ---------------------------------------------------------------- campaign map

constexpr float MAP_TOP = 96, MAP_BOTTOM = 852;

Vec2 map_node(int stage, float scroll) {
    float i = fi(stage - 1);
    return {350 + std::sin(i * 1.18f + 0.5f) * 196, 560 - i * 178 + scroll};
}
float map_scroll_for(int stage) {
    return fi(stage - 1) * 178 - 108;
}

void parchment(Game& game, float scroll) {
    const auto& g = game.gfx;
    ClearBackground(Color{202, 172, 122, 255});
    Rng r{11};
    for (int k = 0; k < 90; ++k) {
        Vec2 p{r.uniform(0, 720), std::fmod(r.uniform(0, 1800) + scroll + 180000.0f, 1800.0f) - 300};
        glow(g, p, r.uniform(70, 190), r.chance(0.5f) ? Color{168, 134, 86, 90} : Color{232, 206, 156, 90});
    }
    // Every region stains the paper with its own land.
    for (int s = 1; s <= MAX_STAGE; ++s) {
        Vec2 p = map_node(s, scroll);
        if (p.y < -240 || p.y > 1100) continue;
        const Theme& th = make_theme_cached(s);
        glow(g, p, 250, with_alpha(th.ground, s <= game.meta.unlocked_stage ? 0.75f : 0.35f));
    }
    // Inked terrain, scrolled with the land.
    for (int k = 0; k < 74; ++k) {
        float wy = r.uniform(-3300, 900);
        Vec2 p{r.uniform(18, 702), wy + scroll};
        int kind = r.range(0, 3);
        if (p.y < 60 || p.y > 900) continue;
        bool blocked = false;
        for (int s = 1; s <= MAX_STAGE; ++s) blocked |= p.distance_to(map_node(s, scroll)) < 92;
        if (blocked) continue;
        Color ink{92, 62, 34, 170};
        if (kind == 0) {
            for (float q : {-15.0f, 13.0f, 0.0f}) {
                float h = q == 0.0f ? 33.0f : 21.0f;
                fill_tri(p + Vec2{q - h * 0.7f, 0}, p + Vec2{q + h * 0.7f, 0}, p + Vec2{q, -h},
                         Color{186, 152, 100, 255});
                line(p + Vec2{q - h * 0.7f, 0}, p + Vec2{q, -h}, 2.5f, ink);
                line(p + Vec2{q, -h}, p + Vec2{q + h * 0.7f, 0}, 2.5f, ink);
                line(p + Vec2{q, -h}, p + Vec2{q + h * 0.16f, -h * 0.4f}, 2, ink);
            }
        } else if (kind == 1) {
            for (float q : {-12.0f, 0.0f, 12.0f}) {
                fill_tri(p + Vec2{q - 8, 0}, p + Vec2{q + 8, 0}, p + Vec2{q, -23}, Color{120, 122, 74, 210});
                line(p + Vec2{q, 0}, p + Vec2{q, 6}, 2.5f, ink);
            }
        } else if (kind == 2) {
            for (int q = 0; q < 3; ++q)
                line(p + Vec2{fi(q) * 15 - 24, std::sin(fi(q)) * 3},
                     p + Vec2{fi(q) * 15 - 15, -4 + std::sin(fi(q)) * 3}, 2.5f, ink);
        } else {
            line(p + Vec2{-6, -6}, p + Vec2{6, 6}, 2.5f, ink);
            line(p + Vec2{6, -6}, p + Vec2{-6, 6}, 2.5f, ink);
        }
    }
}

} // namespace

// ---------------------------------------------------------------- Menu

void MenuState::enter(Game& game) {
    game.play_music("menu");
    selected_stage_ = std::clamp(game.meta.unlocked_stage, 1, MAX_STAGE);
    scroll_ = scroll_target_ = map_scroll_for(selected_stage_);
    settings_open_ = false;
    long long today = today_index();
    if (game.meta.daily_available(today)) {
        daily_open_ = true;
        int streak = game.meta.last_daily_day == today - 1 ? game.meta.daily_streak + 1 : 0;
        daily_amount_ = MetaProgress::daily_reward_for(streak);
    }
}

void MenuState::update(Game& game, float dt) {
    paint_next_thumb(game);
    if (autopilot_enabled()) {
        game.request = {autopilot_start_stage(), false, game.meta.difficulty};
        game.states.request(GameStateId::Playing);
    }
    scroll_ += (scroll_target_ - scroll_) * std::min(1.0f, dt * 9.0f);
}

void MenuState::render(Game& game) {
    const auto& g = game.gfx;
    auto& meta = game.meta;
    bool modal = oaths_open_ || daily_open_ || settings_open_;
    // A modal owns the pointer: everything under it draws without seeing the tap.
    Input real = game.input;
    if (modal) {
        game.input.pos = {-1000, -1000};
        game.input.pressed = game.input.released = game.input.down = false;
    }
    int keys = modal ? 0 : 1;

    // The map itself: drag to scroll, tap a portal to brief it.
    if (game.input.down && game.input.press_pos.y > MAP_TOP && game.input.press_pos.y < MAP_BOTTOM) {
        float dy = game.input.pos.y - last_drag_y_;
        if (dragging_) scroll_target_ = scroll_ = scroll_ + dy;
        dragging_ = true;
        drag_travel_ += std::abs(dragging_ ? dy : 0.0f);
    } else {
        dragging_ = false;
    }
    if (game.input.pressed) drag_travel_ = 0.0f;
    last_drag_y_ = game.input.pos.y;
    float wheel = modal ? 0.0f : GetMouseWheelMove();
    scroll_target_ = std::clamp(scroll_target_ + wheel * 70, map_scroll_for(1) - 40, map_scroll_for(MAX_STAGE) + 60);

    parchment(game, scroll_);
    for (int s = 1; s < MAX_STAGE; ++s) {
        Vec2 a = map_node(s, scroll_), b = map_node(s + 1, scroll_);
        if (a.y < -200 && b.y < -200) continue;
        bool walked = s < meta.unlocked_stage;
        Vec2 bend = (a + b) * 0.5f + Vec2{(b.y - a.y) * 0.22f * (s % 2 ? 1.0f : -1.0f), 0};
        for (int k = 1; k < 13; ++k) {
            float u = fi(k) / 13;
            Vec2 p = a * ((1 - u) * (1 - u)) + bend * (2 * u * (1 - u)) + b * (u * u);
            ellipse(g, p + Vec2{0, 2}, 7.5f, 5.5f, Color{70, 42, 20, 200});
            ellipse(g, p, 6, 4.4f, walked ? Color{255, 206, 82, 255} : Color{150, 116, 72, 255});
        }
    }
    for (int s = MAX_STAGE; s >= 1; --s) {
        Vec2 p = map_node(s, scroll_);
        if (p.y < 0 || p.y > 960) continue;
        bool open = s <= meta.unlocked_stage, chosen = s == selected_stage_, big = s % 5 == 0;
        float r = (big ? 72.0f : 58.0f) * (chosen ? 1.08f + 0.02f * std::sin(game.time * 4) : 1.0f);
        const Theme& th = make_theme_cached(s);
        if (chosen) {
            glow(g, p, r * 1.9f, with_alpha(th.accent, 0.8f));
            for (int k = 0; k < 8; ++k) {
                float a = game.time * 0.8f + fi(k) * PI / 4;
                Vec2 d{std::cos(a), std::sin(a)}, n{-d.y, d.x};
                if (d.y > 0.5f) continue; // the stars sit there
                fill_tri(p + d * (r + 9) + n * 8.0f, p + d * (r + 9) - n * 8.0f, p + d * (r + 24), GILT);
            }
        }
        ellipse(g, p + Vec2{0, r * 0.92f}, r * 0.95f, r * 0.24f, Color{40, 22, 10, 110});
        disc(g, p, r + 6, INK);
        disc(g, p, r + 3, open ? (big ? GILT : BRASS) : Color{120, 106, 92, 255});
        disc(g, p, r - 5, INK);
        const auto& th2 = g_thumbs[static_cast<size_t>(s)];
        if (th2.ready)
            textured_disc(th2.tex.texture, {0, 0, THUMB, -THUMB}, p, r - 8, open ? WHITE : Color{92, 86, 98, 255});
        else
            disc(g, p, r - 8, open ? th.ground : darken(th.ground, 0.6f));
        if (big && open) {
            const BossGenome& b = make_boss_cached(s);
            draw_boss(g, b, th.biome, p + Vec2{0, 4}, r * 0.42f, 0, 0, false, game.time, 0);
        }
        if (!open) {
            icon(g, Icon::Lock, p + Vec2{0, -4}, r * 0.36f, Color{232, 220, 196, 255});
        } else {
            stars(g, p + Vec2{0, r + 21}, meta.stars[static_cast<size_t>(s)], 13, 31);
            if (int o = meta.best_oaths[static_cast<size_t>(s)]; o > 0) {
                icon(g, Icon::Seal, p + Vec2{r * 0.76f, -r * 0.66f}, 17, Color{216, 54, 58, 255});
                text(g, std::format("{}", o), p + Vec2{r * 0.76f, -r * 0.66f}, 17, WHITE);
            }
        }
        medal(g, p + Vec2{-r * 0.74f, -r * 0.7f}, 18, open ? Color{54, 48, 84, 255} : Color{70, 66, 74, 255});
        text(g, std::format("{}", s), p + Vec2{-r * 0.74f, -r * 0.7f}, 18, WHITE);
        if (s == meta.unlocked_stage && !chosen)
            draw_kid(g, Kid::Omar, p + Vec2{r + 14, r * 0.6f}, 0.8f, KidPose::Wave, game.time);
        bool tapped = game.input.released && drag_travel_ < 14 && p.distance_to(game.input.pos) < r &&
                      game.input.pos.y < MAP_BOTTOM && game.input.pos.y > MAP_TOP;
        if (tapped && open) {
            selected_stage_ = s;
            scroll_target_ = map_scroll_for(s);
            game.sound.play(Sfx::Click, 0.8f, 1.1f);
        }
    }
    DrawRectangleGradientH(0, 0, 60, VIRTUAL_H, Color{60, 34, 14, 170}, Color{60, 34, 14, 0});
    DrawRectangleGradientH(VIRTUAL_W - 60, 0, 60, VIRTUAL_H, Color{60, 34, 14, 0}, Color{60, 34, 14, 170});
    top_bar(game);

    auto step = [&](int d) {
        selected_stage_ = std::clamp(selected_stage_ + d, 1, meta.unlocked_stage);
        scroll_target_ = map_scroll_for(selected_stage_);
    };
    if (keys && (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_RIGHT))) step(1);
    if (keys && (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_LEFT))) step(-1);

    // Side medals: standing invitations.
    float sy = 170;
    if (medal_button(game, {670, sy}, 35, Icon::Scroll, Color{170, 108, 46, 255}, true, keys * KEY_Q)) {
        game.screen_tab = 0;
        game.states.request(GameStateId::Missions);
    }
    alert(g, {696, sy - 24}, meta.claimable_missions(), game.time);
    if (meta.endless_unlocked()) {
        sy += 92;
        long long best = meta.stat(Lifetime::BestEndlessWave);
        if (medal_button(game, {670, sy}, 35, Icon::Infinity, Color{124, 62, 190, 255}, true, keys * KEY_E)) {
            game.request = {1, true, meta.difficulty, meta.oaths_unlocked() ? meta.sworn : 0u};
            game.states.request(GameStateId::Playing);
        }
        if (best > 0) text(g, std::format("{}", best), {670, sy + 42}, 20, Color{226, 190, 255, 255});
        sy += 104;
        auto dc = daily_challenge(today_index(), meta.unlocked_stage);
        bool fresh = meta.challenge_available(today_index());
        if (medal_button(game, {670, sy}, 35, fresh ? Icon::Calendar : Icon::Check,
                         fresh ? Color{206, 60, 66, 255} : Color{84, 88, 104, 255}, true, keys * KEY_D, fresh)) {
            game.request = {dc.stage, false, DifficultyMode::Veteran, dc.oaths, true, dc.seed};
            game.states.request(GameStateId::Playing);
        }
        if (fresh)
            chip(g, {670 - chip_width(g, std::format("{}", daily_challenge_reward(dc.stage)), 17) * 0.5f, sy + 48},
                 Icon::Gem, std::format("{}", daily_challenge_reward(dc.stage)), GEM, 17);
        if (pointer_in(game, {635, sy - 35, 70, 70})) {
            std::string body = std::format("Stage {}", dc.stage);
            for (const auto& o : OATH_DEFS)
                if (has_oath(dc.oaths, o.id)) body += std::format("\n{}", o.desc);
            queue_tooltip({560, sy + 40}, "DAILY BATTLE", body, Color{255, 120, 120, 255});
        }
    }
    if (medal_button(game, {50, 170}, 32, Icon::Gear, Color{76, 80, 104, 255})) settings_open_ = true;

    // Briefing plate.
    const Theme& th = make_theme_cached(selected_stage_);
    const BossGenome& boss = make_boss_cached(selected_stage_);
    const auto& hz = stage_hazard_def(th.hazard);
    plate(g, {12, 868, 696, 306}, Color{44, 38, 56, 255}, BRASS, 24);
    ribbon(g, {360, 870}, 470, 54, darken(th.accent, 0.52f), th.name, 32);

    Vec2 bp{114, 1002};
    medal(g, bp, 78, darken(boss.body, 0.42f), BRASS);
    begin_scissor(bp.x - 58, bp.y - 60, 116, 118);
    draw_boss(g, boss, th.biome, bp + Vec2{0, 8}, 38, game.time * 2, 0, false, game.time, 0);
    EndScissorMode();
    text_fit(g, boss.name, {bp.x, 1099}, 19, 184, Color{255, 190, 160, 255});
    for (int k = 0; k < boss.power_count; ++k)
        disc(g, {bp.x + (fi(k) - fi(boss.power_count - 1) * 0.5f) * 21, 1126}, 7,
             boss_power_color(boss.powers[static_cast<size_t>(k)]));
    if (pointer_in(game, {bp.x - 78, bp.y - 78, 156, 156})) {
        std::string body = "MOVE TO LEARN: " + std::string(boss_signature(boss.shape).name);
        for (int k = 0; k < boss.power_count; ++k)
            body += std::format("\n{}", boss_power_name(boss.powers[static_cast<size_t>(k)]));
        queue_tooltip({bp.x + 60, bp.y - 70}, boss.name, body, boss.accent);
    }

    // Three rows once oaths are open, two taller ones before; FIGHT always ends level with the last.
    bool three = meta.oaths_unlocked();
    float row1 = three ? 944.0f : 972.0f, tile_y = three ? 988.0f : 1030.0f, tile_h = three ? 60.0f : 84.0f;
    // What waits there and what it pays the first time.
    Vec2 hp{251, row1};
    disc(g, hp, 31, INK);
    disc(g, hp, 28, Color{28, 26, 42, 255});
    draw_hazard_icon(g, th.hazard, th.stage_twist, hp, 20, game.time);
    if (pointer_in(game, {hp.x - 32, hp.y - 32, 64, 64}))
        queue_tooltip(hp + Vec2{0, -30}, hz.name, hz.short_desc, hz.accent);
    StageReward rw = stage_clear_reward(selected_stage_);
    bool first = meta.stars[static_cast<size_t>(selected_stage_)] == 0;
    float rx = 331;
    auto prize = [&](auto&& paint) {
        Vec2 p{rx, row1};
        disc(g, p, 31, INK);
        disc(g, p, 28, first ? Color{86, 66, 30, 255} : Color{44, 42, 54, 255});
        paint(p);
        if (!first) {
            disc(g, p, 28, Color{14, 12, 22, 150});
            icon(g, Icon::Check, p, 15, Color{130, 240, 150, 255});
        }
        rx += 70;
    };
    if (rw.turret != TurretType::None)
        prize([&](Vec2 p) {
            Camera2D cam{};
            cam.offset = p.to_raylib();
            cam.zoom = 0.66f;
            begin_camera(cam);
            draw_turret(g, rw.turret, 1, {0, 4}, -PI / 2, 0, game.time, 0);
            end_camera();
        });
    if (rw.unit != UnitType::Count)
        prize([&](Vec2 p) { draw_soldier(g, p + Vec2{-2, 10}, 0, rw.unit, 1.25f, game.time); });
    if (rw.new_slot > 0) prize([&](Vec2 p) { icon(g, Icon::Squad, p, 17, Color{150, 220, 255, 255}); });
    if (rw.free_upgrade) prize([&](Vec2 p) { icon(g, Icon::Star, p, 17, GILT); });
    if (rw.bonus_gems > 0) prize([&](Vec2 p) { icon(g, Icon::Gem, p, 16, GEM); });
    if (pointer_in(game, {300, row1 - 32, rx - 331, 64}))
        queue_tooltip({400, row1 - 32}, first ? "FIRST CLEAR" : "CLAIMED", stage_reward_preview(selected_stage_), GILT);

    // One, two or three skulls.
    for (int k = 0; k < 3; ++k) {
        auto dm = static_cast<DifficultyMode>(k);
        bool on = meta.difficulty == dm;
        Rectangle r{220 + fi(k) * 78, tile_y, 70, tile_h};
        Color dc = difficulty_color(dm);
        DrawRectangleRounded({r.x - 3, r.y - 3, r.width + 6, r.height + 6}, 0.3f, 5, on ? GILT : INK);
        DrawRectangleRounded(r, 0.3f, 5, on ? darken(dc, 0.42f) : Color{36, 32, 48, 255});
        for (int q = 0; q <= k; ++q)
            icon(g, Icon::Skull, {r.x + 35 + (fi(q) - fi(k) * 0.5f) * 20, r.y + tile_h * 0.5f}, k == 0 ? 15.0f : 11.5f,
                 on ? WHITE : Color{136, 128, 152, 255});
        if (hit(game, r)) {
            meta.difficulty = dm;
            game.sound.play(Sfx::Click, 0.8f, 1.0f + 0.12f * fi(k));
            game.save();
        }
        if (pointer_in(game, r)) queue_tooltip({r.x + 36, r.y}, difficulty_name(dm), difficulty_spec(dm).desc, dc);
    }
    if (meta.oaths_unlocked()) {
        int n = oath_count(meta.sworn);
        if (medal_button(game, {256, 1100}, 34, Icon::Seal, n ? Color{186, 40, 48, 255} : Color{84, 62, 76, 255}, true,
                         keys * KEY_O, n > 0))
            oaths_open_ = true;
        if (n)
            text(g, std::format("+{}%", oath_bonus_percent(meta.sworn)), {304, 1101}, 27, Color{255, 170, 120, 255},
                 Align::Left);
    }
    float pulse = 1.0f + 0.02f * std::sin(game.time * 5);
    Vec2 pc{570, three ? 1062.0f : 1044.0f};
    Rectangle play{pc.x - 112 * pulse, pc.y - 70 * pulse, 224 * pulse, 140 * pulse};
    glow(g, pc, 170, Color{90, 255, 120, 60});
    if (slab_button(game, play, Icon::Sword, "FIGHT", Color{48, 166, 76, 255}, true, keys * KEY_ENTER, 46)) {
        game.request = {selected_stage_, false, meta.difficulty, meta.oaths_unlocked() ? meta.sworn : 0u};
        game.states.request(GameStateId::Playing);
    }
    dock(game, 2);

    if (!modal) return;
    game.input = real;
    flush_key_badges(g);
    DrawRectangle(0, 0, VIRTUAL_W, VIRTUAL_H, Color{8, 4, 14, 206});
    if (daily_open_) {
        BeginBlendMode(BLEND_ADDITIVE);
        rays(g, {360, 560}, 900, Color{255, 180, 70, 24}, game.time, 16);
        EndBlendMode();
        plate(g, {60, 350, 600, 500}, Color{50, 40, 56, 255}, GILT, 26);
        ribbon(g, {360, 356}, 420, 66, Color{170, 48, 46, 255}, "SUPPLY DROP", 40);
        int streak = meta.last_daily_day == today_index() - 1 ? meta.daily_streak + 1 : 0;
        for (int k = 0; k < 7; ++k) {
            Vec2 p{120 + fi(k) * 80, 470};
            bool today = k == std::min(streak, 6), got = k < std::min(streak, 6);
            medal(g, p, today ? 36.0f : 29.0f,
                  today ? Color{206, 130, 34, 255}
                  : got ? Color{62, 116, 74, 255}
                        : Color{52, 48, 68, 255},
                  BRASS, today, game.time);
            icon(g, got ? Icon::Check : Icon::Gem, p, 14, got ? Color{150, 255, 170, 255} : GEM);
            text(g, std::format("{}", MetaProgress::daily_reward_for(k)), p + Vec2{0, 48}, 20, today ? GILT : PARCH);
        }
        draw_chest(g, {360, 640}, 74, 0.0f, game.time * 0.35f);
        if (slab_button(game, {220, 740, 280, 84}, Icon::Gem, std::format("+{}", daily_amount_),
                        Color{48, 166, 76, 255}, true, KEY_ENTER, 42)) {
            meta.claim_daily(today_index());
            game.sound.play(Sfx::Gem, 1.0f);
            game.save();
            daily_open_ = false;
        }
    } else if (oaths_open_) {
        plate(g, {30, 200, 660, 840}, Color{54, 26, 34, 255}, Color{196, 80, 60, 255}, 26);
        ribbon(g, {360, 206}, 320, 70, Color{150, 28, 36, 255}, "OATHS", 48);
        static constexpr std::array<Icon, OATH_COUNT> marks{Icon::Shield, Icon::Fast,  Icon::Lock,  Icon::Hammer,
                                                            Icon::Crown,  Icon::Close, Icon::Skull, Icon::Turret};
        for (int k = 0; k < OATH_COUNT; ++k) {
            const auto& o = OATH_DEFS[static_cast<size_t>(k)];
            bool on = has_oath(meta.sworn, o.id);
            Vec2 p{126 + fi(k % 4) * 156, 344 + fi(k / 4) * 208};
            if (medal_button(game, p, 62, marks[static_cast<size_t>(k)],
                             on ? Color{196, 40, 46, 255} : Color{70, 50, 62, 255}, true, 0, on)) {
                meta.sworn = toggle_oath(meta.sworn, o.id);
                game.save();
            }
            text(g, std::format("+{}%", o.bonus), p + Vec2{0, 88}, 30, on ? GILT : Color{200, 168, 150, 255});
            if (pointer_in(game, {p.x - 70, p.y - 70, 140, 170})) oath_shown_ = k;
        }
        const auto& told = OATH_DEFS[static_cast<size_t>(oath_shown_)];
        text(g, told.name, {360, 716}, 30, Color{255, 190, 160, 255});
        text_fit(g, told.desc, {360, 754}, 25, 580, WHITE, false);
        for (int k = 0; k < oath_count(meta.sworn); ++k)
            icon(g, Icon::Skull, {360 + (fi(k) - fi(oath_count(meta.sworn) - 1) * 0.5f) * 46, 804}, 18,
                 Color{255, 120, 90, 255});
        text(g, std::format("+{}%", oath_bonus_percent(meta.sworn)), {360, 866}, 60, GILT);
        if (medal_button(game, {360, 960}, 48, Icon::Check, Color{48, 160, 76, 255}, true, KEY_ENTER) ||
            IsKeyPressed(KEY_ESCAPE))
            oaths_open_ = false;
    } else {
        plate(g, {130, 430, 460, 330}, Color{44, 44, 62, 255}, BRASS, 26);
        ribbon(g, {360, 436}, 300, 62, Color{58, 66, 112, 255}, "SETTINGS", 36);
        auto toggle = [&](Vec2 c, Icon on, Icon off, float& v, float full) {
            bool is_on = v > 0.0f;
            if (medal_button(game, c, 62, is_on ? on : off,
                             is_on ? Color{54, 122, 190, 255} : Color{60, 56, 70, 255})) {
                v = is_on ? 0.0f : full;
                game.apply_volumes();
                game.save();
            }
        };
        toggle({270, 566}, Icon::Note, Icon::NoteOff, meta.music_volume, 0.5f);
        toggle({450, 566}, Icon::Sound, Icon::SoundOff, meta.sfx_volume, 0.8f);
        if (medal_button(game, {360, 694}, 42, Icon::Check, Color{48, 160, 76, 255}, true, KEY_ENTER) ||
            IsKeyPressed(KEY_ESCAPE))
            settings_open_ = false;
    }
    game.input.consumed = true;
}

// ---------------------------------------------------------------- Playing

void PlayingState::enter(Game& game) {
    game.paused = false;
    start_run(game);
    build_ground(game, game.run->theme);
}

void PlayingState::exit(Game& game) {
    game.paused = false;
}

void PlayingState::update(Game& game, float dt) {
    auto& run = *game.run;
    if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_P)) {
        if (run.build_slot >= 0) {
            run.build_slot = -1;
        } else if (!run.picking) {
            game.paused = !game.paused;
        }
    }
    if (game.paused) return;
    if (run.picking) {
        if (IsKeyPressed(KEY_ONE)) pick_card(game, 0);
        if (IsKeyPressed(KEY_TWO)) pick_card(game, 1);
        if (IsKeyPressed(KEY_THREE)) pick_card(game, 2);
        if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A))
            run.pick_focus = (run.pick_focus + run.pick_count() - 1) % run.pick_count();
        if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D)) run.pick_focus = (run.pick_focus + 1) % run.pick_count();
    } else {
        float dir = 0.0f;
        if (IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT)) dir -= 1.0f;
        if (IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT)) dir += 1.0f;
        run.squad_target_x += dir * 720.0f * dt;
        if (IsKeyPressed(KEY_SPACE)) trigger_airstrike(game);
        if (IsKeyPressed(KEY_E)) trigger_frenzy(game);
        if (IsKeyPressed(KEY_W)) trigger_salama(game);
        if (IsKeyPressed(KEY_Q)) trigger_ali(game);
        for (int s = 0; s < TURRET_SLOTS; ++s) {
            if (IsKeyPressed(KEY_ONE + s)) {
                run.build_slot = run.build_slot == s ? -1 : s;
                run.build_focus = 0;
            }
        }
    }
    int steps = autopilot_speed();
    float step_dt = dt;
    if (!autopilot_enabled()) {
        if (game.sim_speed >= 1.9f) {
            steps = 2;
            step_dt = dt;
        } else if (game.sim_speed >= 1.4f) {
            steps = 2;
            step_dt = dt * 0.75f;
        }
    }
    for (int i = 0; i < steps && game.run; ++i) {
        if (autopilot_enabled()) autopilot_update(game, dt);
        update_run(game, step_dt);
    }
    if (game.run && game.run->ground_reset) {
        game.run->ground_reset = false;
        game.run->pending_decals.clear();
        build_ground(game, game.run->theme);
    }
    flush_decals(game);
}

void PlayingState::render(Game& game) {
    if (!game.run) return;
    render_world(game);
    if (game.relief == 0) game.bloom.apply(game.canvas, game.canvas_scale, game.touch_ui);
    render_hud(game);
}

// ---------------------------------------------------------------- Results

void ResultsState::enter(Game& game) {
    backdrop_theme(game, game.result.stage);
    autopilot_log_result(game);
    t_ = 0.0f;
    gems_shown_ = 0.0f;
    last_rank_ = 0;
    chest_opened_ = false;
    game.play_music("menu");
}

void ResultsState::update(Game& game, float dt) {
    t_ += dt;
    if (autopilot_enabled() && t_ > 2.5f) {
        autopilot_spend(game);
        const auto& r = game.result;
        game.request = {r.won && r.stage < MAX_STAGE ? r.stage + 1 : r.stage, r.endless, r.difficulty};
        game.states.request(GameStateId::Playing);
    }
    float target = static_cast<float>(game.result.gems);
    if (t_ > 0.8f && gems_shown_ < target) {
        float before = gems_shown_;
        gems_shown_ = std::min(target, gems_shown_ + std::max(1.0f, target * 0.9f) * dt);
        if (static_cast<int>(before / 5) != static_cast<int>(gems_shown_ / 5)) game.sound.play(Sfx::Coin, 0.3f, 1.4f);
    }
}

void ResultsState::render(Game& game) {
    const auto& g = game.gfx;
    const auto& r = game.result;
    draw_backdrop(game, make_theme_cached(r.stage), game.time);
    DrawRectangle(0, 0, VIRTUAL_W, VIRTUAL_H, r.won ? Color{14, 10, 30, 150} : Color{30, 6, 10, 186});
    if (r.won) {
        BeginBlendMode(BLEND_ADDITIVE);
        rays(g, {360, 250}, 1000, Color{255, 190, 80, 26}, game.time, 18);
        EndBlendMode();
    }
    float in = std::min(1.0f, t_ * 3.0f);
    const char* title = r.won       ? (r.stage == MAX_STAGE && !r.endless ? "CHAMPION" : "VICTORY")
                        : r.endless ? "OVERRUN"
                                    : "DEFEAT";
    ribbon(g, {360, 112}, 480 * in, 96, r.won ? Color{186, 116, 20, 255} : Color{140, 26, 34, 255}, title, 66);
    if (r.won && !r.endless) {
        for (int k = 0; k < 3; ++k) {
            float a = std::clamp((t_ - 0.4f - fi(k) * 0.3f) * 4.0f, 0.0f, 1.0f);
            Vec2 p{360 + fi(k - 1) * 128, k == 1 ? 232.0f : 256.0f};
            icon(g, Icon::Star, p + Vec2{0, 4}, 62, INK);
            icon(g, Icon::Star, p, 52, Color{64, 58, 78, 255});
            if (k < r.stars && a > 0) {
                glow(g, p, 110 * a, Color{255, 200, 70, 90});
                icon(g, Icon::Star, p, 56 * (1.0f + (1.0f - a) * 1.2f), with_alpha(GILT, a));
            }
        }
        draw_kid(g, Kid::Omar, {236, 424}, 1.35f, KidPose::Cheer, game.time);
        draw_kid(g, Kid::Salama, {360, 432}, 1.5f, KidPose::Cheer, game.time + 0.2f);
        draw_kid(g, Kid::Ali, {484, 424}, 1.35f, KidPose::Peace, game.time + 0.4f);
    } else {
        // How far the run got, wave by wave.
        icon(g, Icon::Skull, {360, 250}, 62, Color{236, 214, 206, 255});
        if (r.endless) {
            text(g, std::format("{}", r.waves_cleared), {360, 372}, 90, WHITE);
        } else {
            for (int w = 1; w <= WAVES_PER_STAGE; ++w) {
                bool boss = w == MINI_BOSS_WAVE || w == WAVES_PER_STAGE;
                Vec2 p{360 + (fi(w) - 5.5f) * 54, 374};
                disc(g, p, boss ? 24 : 16, INK);
                disc(g, p, boss ? 20 : 12,
                     w <= r.waves_cleared       ? GILT
                     : w == r.waves_cleared + 1 ? Color{226, 56, 50, 255}
                                                : Color{70, 62, 80, 255});
                if (boss) icon(g, Icon::Skull, p, 12, INK);
            }
        }
    }

    // Trophies of the fight, no captions needed.
    const auto& t = r.tally;
    const ChipSpec cells[] = {{Icon::Skull, compact(t.kills), PARCH},
                              {Icon::Flame, std::format("{}", t.max_combo), {255, 140, 60, 255}},
                              {Icon::Squad, std::format("{}", t.max_soldiers), {150, 220, 255, 255}},
                              {Icon::Hammer, std::format("{}", t.breaks), {255, 186, 84, 255}}};
    float cells_in = std::clamp((t_ - 0.3f) * 4.0f, 0.0f, 1.0f);
    if (cells_in > 0.0f) chip_row(g, {360, 484 + (1 - cells_in) * 30}, cells, 27, 26);

    plate(g, {30, 524, 660, 104}, Color{40, 38, 58, 255}, BRASS, 20, false);
    float gp = t_ > 0.8f && gems_shown_ < static_cast<float>(r.gems) ? 1.0f + 0.08f * std::sin(t_ * 40) : 1.0f;
    icon(g, Icon::Gem, {84, 577}, 29 * gp, GEM);
    text(g, std::format("{}", static_cast<int>(gems_shown_)), {126, 578}, 46 * gp, GEM, Align::Left);
    if (int pct = oath_bonus_percent(r.oaths); pct > 0) {
        icon(g, Icon::Seal, {296, 577}, 18, Color{206, 50, 54, 255});
        text(g, std::format("+{}%", pct), {322, 578}, 22, Color{255, 170, 120, 255}, Align::Left);
    }
    {
        // The crest refills level by level, so a defeat still ends on visible progress.
        float k = std::clamp((t_ - 0.9f) / 1.5f, 0.0f, 1.0f);
        int rank = r.rank_before;
        float xp = static_cast<float>(r.rank_xp_before) + static_cast<float>(r.rank_xp) * k * (2.0f - k);
        while (rank < MAX_RANK && xp >= static_cast<float>(rank_xp_needed(rank)))
            xp -= static_cast<float>(rank_xp_needed(rank++));
        rank_crest(game, {424, 576}, rank, xp / static_cast<float>(rank_xp_needed(rank)));
        gauge(g, {484, 566, 176, 20}, xp / static_cast<float>(rank_xp_needed(rank)), GILT);
        text(g, std::format("+{}", r.rank_xp), {572, 604}, 19, GILT);
        if (rank > last_rank_) {
            if (last_rank_ > 0) game.sound.play(Sfx::LevelUp, 0.9f);
            last_rank_ = rank;
        }
    }

    float y = 650;
    if (!r.chest.empty()) {
        float open = std::clamp((t_ - 2.1f) * 3.0f, 0.0f, 1.0f);
        plate(g, {30, y, 660, 168}, Color{58, 40, 30, 255}, GILT, 20, false);
        begin_scissor(40, y + 10, 640, 148);
        draw_chest(g, {142, y + 98}, 72, open, game.time);
        EndScissorMode();
        float cw = 420.0f / fi(static_cast<int>(r.chest.size()));
        for (size_t i = 0; i < r.chest.size(); ++i) {
            float a = std::clamp((t_ - 2.3f - static_cast<float>(i) * 0.25f) * 4.0f, 0.0f, 1.0f);
            if (a <= 0.0f) continue;
            const auto& pz = r.chest[i];
            float cx = 254 + cw * (static_cast<float>(i) + 0.5f);
            Color col = pz.jackpot ? GILT : pz.unit != UnitType::Count ? Color{150, 255, 170, 255} : GEM;
            Vec2 p{cx, y + 72 - (1 - a) * 50};
            glow(g, p, 84 * a, with_alpha(col, 0.45f));
            medal(g, p, 44 * a, darken(col, 0.6f), pz.jackpot ? GILT : BRASS);
            if (pz.unit != UnitType::Count) {
                draw_soldier(g, p + Vec2{-3, 12}, 0, pz.unit, 1.7f * a, game.time);
                text(g, std::format("LV {}", game.meta.unit_level(pz.unit)), {cx, y + 136}, 23, col);
            } else {
                icon(g, Icon::Gem, p, (pz.jackpot ? 26.0f : 20.0f) * a, col);
                text(g, std::format("+{}", pz.gems), {cx, y + 136}, 26, col);
            }
        }
        if (open > 0.0f && !chest_opened_) {
            chest_opened_ = true;
            game.sound.play(Sfx::Victory, 0.6f, 1.4f);
        }
        y += 184;
    }

    // Everything newly unlocked drops in as an object, named only underneath.
    struct Drop {
        std::function<void(Vec2)> paint;
        std::string name;
        Color c;
    };
    std::vector<Drop> drops;
    if (!r.unlocks.empty() && r.won) {
        StageReward rw = stage_clear_reward(r.stage);
        if (rw.turret != TurretType::None)
            drops.push_back({[&g, rw, &game](Vec2 p) { draw_turret(g, rw.turret, 1, p, -PI / 2, 0, game.time, 0); },
                             turret_def(rw.turret).name,
                             {255, 190, 110, 255}});
        if (rw.unit != UnitType::Count)
            drops.push_back(
                {[&g, rw, &game](Vec2 p) { draw_soldier(g, p + Vec2{-3, 12}, 0, rw.unit, 1.8f, game.time); },
                 unit_def(rw.unit).name,
                 {150, 220, 255, 255}});
        if (rw.new_slot > 0)
            drops.push_back({[&g](Vec2 p) { icon(g, Icon::Squad, p, 24, Color{150, 220, 255, 255}); },
                             "SQUAD SLOT",
                             {150, 220, 255, 255}});
        if (rw.endless)
            drops.push_back({[&g](Vec2 p) { icon(g, Icon::Infinity, p, 26, Color{206, 150, 255, 255}); },
                             "ENDLESS",
                             {206, 150, 255, 255}});
        if (rw.free_upgrade) drops.push_back({[&g](Vec2 p) { icon(g, Icon::Star, p, 26, GILT); }, "SQUAD LEVEL", GILT});
        if (rw.bonus_gems > 0)
            drops.push_back({[&g](Vec2 p) { icon(g, Icon::Gem, p, 24, GEM); }, std::format("+{}", rw.bonus_gems), GEM});
    }
    for (int rk : r.rank_ups)
        if (const RelicDef* rel = rank_relic(rk))
            drops.push_back(
                {[&g, rel, &game](Vec2 p) { draw_relic(g, rel->id, p, 32, game.time); }, rel->name, rel->color});
    static constexpr std::array<Kid, HERO_COUNT> kids{Kid::Ali, Kid::Salama, Kid::Omar};
    for (size_t h = 0; h < HERO_COUNT; ++h)
        if (r.hero_ups[h] > 0)
            drops.push_back(
                {[&g, h, &game](Vec2 p) { draw_kid_portrait(g, kids[h], p + Vec2{0, 3}, 32, game.time, true); },
                 std::format("LEVEL {}", r.hero_ups[h]),
                 {255, 170, 200, 255}});
    if (r.new_oath_record)
        drops.push_back({[&g](Vec2 p) { icon(g, Icon::Seal, p, 27, Color{216, 54, 58, 255}); },
                         std::format("{} OATHS", oath_count(r.oaths)),
                         {255, 140, 120, 255}});
    if (drops.size() > 5) drops.resize(5);
    if (!drops.empty()) {
        float gap = std::min(136.0f, 660.0f / fi(static_cast<int>(drops.size())));
        for (size_t i = 0; i < drops.size(); ++i) {
            float a = std::clamp((t_ - 1.2f - static_cast<float>(i) * 0.18f) * 5.0f, 0.0f, 1.0f);
            if (a <= 0.0f) continue;
            Vec2 p{360 + (static_cast<float>(i) - static_cast<float>(drops.size() - 1) * 0.5f) * gap,
                   y + 58 - (1 - a) * 70};
            glow(g, p, 78, with_alpha(drops[i].c, 0.4f * a));
            medal(g, p, 48, darken(drops[i].c, 0.66f), BRASS);
            drops[i].paint(p);
            text_fit(g, drops[i].name, p + Vec2{0, 68}, 19, gap - 8, drops[i].c);
        }
        y += 150;
    }

    if (t_ < 0.6f) return;
    float by = std::max(y + 78, 1120.0f);
    bool can_next = r.won && !r.endless && !r.daily && r.stage < MAX_STAGE;
    auto play = [&](int stage, bool keep) {
        bool again = r.daily && keep;
        RunRequest next{stage, r.endless, r.difficulty, r.daily && !again ? 0u : r.oaths};
        if (again) {
            next.daily = true;
            next.seed = game.request.seed;
        }
        game.request = next;
        game.states.request(GameStateId::Playing);
    };
    if (medal_button(game, {360, by}, 84, can_next ? Icon::Arrow : Icon::Retry, Color{48, 166, 76, 255}, true,
                     KEY_ENTER, true))
        play(can_next ? r.stage + 1 : r.stage, !r.won);
    if (medal_button(game, {170, by + 16}, 54, Icon::Map, Color{70, 84, 128, 255}, true, KEY_M))
        game.states.request(GameStateId::Menu);
    if (medal_button(game, {550, by + 16}, 54, Icon::Tree, Color{170, 86, 46, 255}, true, KEY_A)) {
        game.screen_tab = 0;
        game.states.request(GameStateId::Armory);
    }
    alert(g, {588, by - 22}, affordable_upgrades(game.meta), game.time);
}

// ---------------------------------------------------------------- Armory: tree, squad, heroes

void ArmoryState::enter(Game& game) {
    tab_ = game.screen_tab;
    focus_ = 0;
}

void ArmoryState::render(Game& game) {
    if (IsKeyPressed(KEY_ESCAPE)) game.states.request(GameStateId::Menu);
    if (tab_ == 0)
        render_tree(game);
    else if (tab_ == 1)
        render_squad(game);
    else
        render_heroes(game);
}

void ArmoryState::render_tree(Game& game) {
    const auto& g = game.gfx;
    auto& m = game.meta;
    war_room(g, Color{160, 90, 50, 255}, game.time);

    // Focus: 0..META_COUNT-1 are stat nodes, the rest are keystones.
    struct Node {
        Vec2 p;
        Branch b;
        int id;
    };
    static constexpr float CX[3] = {132, 360, 588};
    static const std::array<Node, META_COUNT> stat_nodes{{
        {{CX[2] - 58, 926}, Branch::Command, static_cast<int>(MetaId::Recruits)},
        {{CX[0] - 58, 926}, Branch::Assault, static_cast<int>(MetaId::Firepower)},
        {{CX[0] + 58, 926}, Branch::Assault, static_cast<int>(MetaId::RateOfFire)},
        {{CX[1] - 58, 926}, Branch::Bastion, static_cast<int>(MetaId::Fortress)},
        {{CX[2] - 67, 728}, Branch::Command, static_cast<int>(MetaId::WarChest)},
        {{CX[2] + 67, 728}, Branch::Command, static_cast<int>(MetaId::Lucky)},
        {{CX[1] + 58, 926}, Branch::Bastion, static_cast<int>(MetaId::TurretTech)},
        {{CX[2] + 58, 926}, Branch::Command, static_cast<int>(MetaId::Commander)},
    }};
    auto key_pos = [&](int s) { return Vec2{CX[s / 4], 812 - fi(s % 4) * 168}; };

    for (int b = 0; b < 3; ++b) {
        Color c = branch_color(static_cast<Branch>(b));
        fill_quad({CX[b] - 26, 180}, {CX[b] + 26, 180}, {CX[b] + 106, 1010}, {CX[b] - 106, 1010}, with_alpha(c, 0.10f));
        icon(g,
             b == 0   ? Icon::Sword
             : b == 1 ? Icon::Shield
                      : Icon::Crown,
             {CX[b], 196}, 30, with_alpha(c, 0.9f), game.time);
    }
    auto vine = [&](Vec2 a, Vec2 b, Color c, bool lit) {
        line(a, b, 15, INK);
        line(a, b, 9, lit ? darken(c, 0.25f) : Color{70, 64, 82, 255});
        if (!lit) return;
        line(a, b, 3, brighten(c, 0.5f));
        float u = std::fmod(game.time * 0.7f + a.x * 0.01f, 1.0f);
        glow(g, a + (b - a) * u, 22, with_alpha(brighten(c, 0.5f), 0.9f));
    };
    for (const auto& n : stat_nodes) {
        Vec2 to = n.p.y > 800 ? key_pos(static_cast<int>(n.b) * 4) : Vec2{CX[2], 728};
        vine(n.p, to, branch_color(n.b), m.levels[static_cast<size_t>(n.id)] > 0);
    }
    for (int s = 0; s < SKILL_COUNT; ++s)
        if (s % 4)
            vine(key_pos(s - 1), key_pos(s), branch_color(SKILL_DEFS[static_cast<size_t>(s)].branch),
                 has_skill(m.skills, static_cast<Skill>(s)));

    for (const auto& n : stat_nodes) {
        auto id = static_cast<MetaId>(n.id);
        const auto& d = meta_def(id);
        int lvl = m.level(id);
        Color c = branch_color(n.b);
        bool sel = focus_ == n.id, afford = m.can_buy(id);
        float k = static_cast<float>(lvl) / fi(d.max_level);
        DrawRing(n.p.to_raylib(), 41, 50, 0, 360, 40, INK);
        DrawRing(n.p.to_raylib(), 42.5f, 48.5f, -90, -90 + 360 * k, 40, brighten(c, 0.2f));
        medal(g, n.p, 41, lvl > 0 ? darken(c, 0.2f) : Color{60, 54, 72, 255}, sel ? GILT : BRASS, sel || afford,
              game.time);
        icon(g, stat_icon(id), n.p + Vec2{0, -4}, 18, lvl > 0 ? WHITE : Color{186, 180, 198, 255}, game.time);
        if (lvl > 0) text(g, std::format("{}", lvl), n.p + Vec2{0, 40}, 23, m.maxed(id) ? GILT : WHITE);
        if (hit(game, {n.p.x - 42, n.p.y - 42, 84, 84})) {
            focus_ = n.id;
            game.sound.play(Sfx::Click, 0.7f);
        }
    }
    for (int s = 0; s < SKILL_COUNT; ++s) {
        const auto& d = SKILL_DEFS[static_cast<size_t>(s)];
        Vec2 p = key_pos(s);
        Color c = branch_color(d.branch);
        bool own = has_skill(m.skills, d.id), reach = skill_reachable(m.skills, d.id), can = m.can_learn(d.id);
        int fid = META_COUNT + s;
        float r = s % 4 == 3 ? 58.0f : 50.0f;
        if (own || can) glow(g, p, r * 1.9f, with_alpha(c, own ? 0.7f : 0.35f + 0.2f * std::sin(game.time * 5)));
        DrawPoly(p.to_raylib(), 6, r + 6, 30, INK);
        DrawPoly(p.to_raylib(), 6, r + 2, 30,
                 focus_ == fid ? GILT
                 : own         ? BRASS_HI
                 : reach       ? BRASS
                               : Color{92, 86, 102, 255});
        DrawPoly(p.to_raylib(), 6, r - 6, 30, INK);
        DrawPoly(p.to_raylib(), 6, r - 9, 30, own ? c : Color{44, 40, 56, 255});
        icon(g, skill_icon(d.id), p, r * 0.42f,
             own     ? WHITE
             : reach ? with_alpha(brighten(c, 0.35f), 0.9f)
                     : Color{104, 98, 116, 255},
             game.time);
        if (!own) {
            if (reach)
                chip(g, p + Vec2{-chip_width(g, std::format("{}", d.cost), 18) * 0.5f, r - 6}, Icon::Tree,
                     std::format("{}", d.cost), can ? GILT : Color{206, 130, 110, 255}, 18);
            else
                icon(g, Icon::Lock, p + Vec2{r * 0.6f, r * 0.5f}, 13, Color{196, 188, 206, 255});
        }
        if (hit(game, {p.x - r, p.y - r, r * 2, r * 2})) {
            focus_ = fid;
            game.sound.play(Sfx::Click, 0.7f);
        }
    }
    int total = META_COUNT + SKILL_COUNT;
    if (IsKeyPressed(KEY_RIGHT)) focus_ = (focus_ + 1) % total;
    if (IsKeyPressed(KEY_LEFT)) focus_ = (focus_ + total - 1) % total;

    plate(g, {12, 1002, 696, 168}, Color{46, 40, 58, 255}, BRASS, 22);
    if (focus_ < META_COUNT) {
        auto id = static_cast<MetaId>(focus_);
        const auto& d = meta_def(id);
        Color c = Color{226, 130, 70, 255};
        for (const auto& n : stat_nodes)
            if (n.id == focus_) c = branch_color(n.b);
        medal(g, {92, 1086}, 56, darken(c, 0.2f));
        icon(g, stat_icon(id), {92, 1086}, 26, WHITE, game.time);
        text_left(g, d.name, {166, 1050}, 32, 312, WHITE);
        text_left(g, d.desc, {166, 1087}, 22, 312, brighten(c, 0.45f), false);
        text(g, std::format("{} / {}", m.level(id), d.max_level), {166, 1122}, 22, PARCH, Align::Left);
        if (m.maxed(id)) {
            icon(g, Icon::Crown, {590, 1086}, 36, GILT);
        } else if (slab_button(game, {492, 1040, 196, 92}, Icon::Gem, compact(m.cost(id)), Color{48, 158, 76, 255},
                               m.can_buy(id), KEY_ENTER, 36)) {
            m.buy(id);
            game.sound.play(Sfx::Build, 0.9f);
            game.save();
        }
    } else {
        const auto& d = SKILL_DEFS[static_cast<size_t>(focus_ - META_COUNT)];
        Color c = branch_color(d.branch);
        DrawPoly({92, 1086}, 6, 60, 30, BRASS);
        DrawPoly({92, 1086}, 6, 50, 30, darken(c, 0.2f));
        icon(g, skill_icon(d.id), {92, 1086}, 26, WHITE, game.time);
        text_left(g, d.name, {166, 1066}, 32, 312, WHITE);
        text_left(g, d.desc, {166, 1106}, 22, 312, brighten(c, 0.45f), false);
        if (has_skill(m.skills, d.id)) {
            icon(g, Icon::Check, {590, 1086}, 34, Color{130, 246, 150, 255});
        } else if (slab_button(game, {492, 1040, 196, 92}, Icon::Tree, std::format("{}", d.cost),
                               Color{186, 120, 30, 255}, m.can_learn(d.id), KEY_ENTER, 38)) {
            m.learn(d.id);
            game.sound.play(Sfx::LevelUp, 1.0f);
            game.save();
        }
    }
    top_bar(game);
    std::string pts = std::format("{}", m.skill_points());
    chip(g, {360 - chip_width(g, pts, 32) * 0.5f, 54}, Icon::Tree, pts, Color{255, 170, 90, 255}, 32);
    if (m.skills != 0 && medal_button(game, {462, 54}, 25, Icon::Retry, Color{120, 62, 62, 255})) {
        m.reset_skills();
        game.save();
    }
    dock(game, 0);
}

void ArmoryState::render_squad(Game& game) {
    const auto& g = game.gfx;
    auto& m = game.meta;
    war_room(g, Color{60, 100, 170, 255}, game.time);
    int slots = m.loadout_slots();
    // The fielded squad stands on its plinths.
    for (int k = 0; k < LOADOUT_SLOTS; ++k) {
        Vec2 p{108 + fi(k) * 168, 356};
        bool open = k < slots;
        int id = m.loadout[static_cast<size_t>(k)];
        bool filled = open && id >= 0 && id < UNIT_COUNT;
        Color c = filled ? unit_def(static_cast<UnitType>(id)).uniform : Color{70, 66, 86, 255};
        if (filled) {
            fill_quad({p.x - 26, 116}, {p.x + 26, 116}, {p.x + 76, p.y + 26}, {p.x - 76, p.y + 26},
                      with_alpha(brighten(c, 0.4f), 0.16f));
            glow(g, p + Vec2{0, -40}, 120, with_alpha(c, 0.4f));
        }
        ellipse(g, p + Vec2{0, 50}, 74, 24, INK);
        ellipse(g, p + Vec2{0, 46}, 71, 21, BRASS_LO);
        ellipse(g, p + Vec2{0, 34}, 71, 21, INK);
        ellipse(g, p + Vec2{0, 32}, 68, 19, filled ? BRASS : Color{92, 88, 106, 255});
        ellipse(g, p + Vec2{0, 31}, 56, 14, darken(c, 0.35f));
        if (filled) {
            auto u = static_cast<UnitType>(id);
            draw_soldier(g, p + Vec2{-10, -12}, 0, u, 4.3f, game.time, -1, m.unit_level(u));
            medal(g, p + Vec2{0, 53}, 20, Color{54, 48, 84, 255});
            text(g, std::format("{}", m.unit_level(u)), p + Vec2{0, 54}, 21, GILT);
            if (hit(game, {p.x - 78, 180, 156, 230})) focus_ = id;
        } else if (open) {
            icon(g, Icon::Plus, p + Vec2{0, -34}, 32, with_alpha(PARCH, 0.4f + 0.3f * std::sin(game.time * 4)));
        } else {
            icon(g, Icon::Lock, p + Vec2{0, -40}, 28, Color{150, 142, 164, 255});
            icon(g, Icon::Flag, p + Vec2{-16, 10}, 13, Color{226, 86, 70, 255}, game.time);
            text(g, std::format("{}", k == 1 ? 1 : k == 2 ? 3 : 5), p + Vec2{14, 11}, 24, PARCH);
        }
    }
    auto syn = compute_synergies(m.squad());
    struct Bond {
        bool on;
        Icon i;
        const char* name;
        const char* desc;
        Color c;
    };
    const Bond bonds[] = {
        {syn.combined_arms, Icon::Sword, "COMBINED ARMS", "Three classes or more\n+15% damage", {130, 240, 156, 255}},
        {syn.bullet_storm, Icon::Bullet, "BULLET HOSE", "Rifleman + Gunner\n+15% fire rate", {255, 212, 92, 255}},
        {syn.heavy_ordnance,
         Icon::Hammer,
         "HEAVY ORDNANCE",
         "Shotgunner + Sniper or Grenadier\n+25% knockback",
         {255, 152, 86, 255}},
        {syn.elemental_fury,
         Icon::Flame,
         "ELEMENTAL FURY",
         "Two of fire, ice, volt\n+22% elemental damage",
         {134, 222, 255, 255}}};
    for (int k = 0; k < 4; ++k) {
        Vec2 p{234 + fi(k) * 84, 466};
        medal(g, p, 29, bonds[k].on ? darken(bonds[k].c, 0.4f) : Color{46, 42, 58, 255},
              bonds[k].on ? GILT : Color{92, 86, 102, 255}, bonds[k].on, game.time);
        icon(g, bonds[k].i, p, 13, bonds[k].on ? WHITE : Color{110, 104, 122, 255}, game.time);
        if (pointer_in(game, {p.x - 30, p.y - 30, 60, 60}))
            queue_tooltip(p + Vec2{0, -28}, bonds[k].name, bonds[k].desc, bonds[k].c);
    }
    for (int k = 0; k < UNIT_COUNT; ++k) {
        auto u = static_cast<UnitType>(k);
        const auto& d = unit_def(u);
        Rectangle r{24 + fi(k % 4) * 171, 516 + fi(k / 4) * 162, 159, 150};
        bool own = m.owns(u), field = m.in_loadout(u), sel = focus_ == k;
        plate(g, r, own ? mix(Color{40, 38, 56, 255}, d.uniform, 0.34f) : Color{30, 28, 40, 255},
              sel     ? GILT
              : field ? Color{110, 220, 130, 255}
              : own   ? BRASS
                      : Color{84, 78, 94, 255},
              16, false);
        begin_scissor(r.x + 10, r.y + 10, r.width - 20, r.height - 22);
        draw_soldier(g, {r.x + 73, r.y + 90}, 0, u, 2.7f, game.time, -1, std::max(1, m.unit_level(u)));
        if (!own) DrawRectangleRec({r.x, r.y, r.width, r.height}, Color{16, 14, 24, 160});
        EndScissorMode();
        if (own) {
            pips(g, {r.x + r.width * 0.5f, r.y + 134}, (m.unit_level(u) + 1) / 2, UNIT_MAX_LEVEL / 2, 6.5f, GILT);
            if (m.can_upgrade_unit(u)) alert(g, {r.x + r.width - 10, r.y + 10}, 1, game.time);
        } else {
            icon(g, Icon::Lock, {r.x + r.width * 0.5f, r.y + 66}, 23, Color{214, 206, 226, 255});
        }
        if (field) {
            disc(g, {r.x + 18, r.y + 18}, 15, INK);
            icon(g, Icon::Check, {r.x + 18, r.y + 18}, 11, Color{130, 246, 150, 255});
        }
        if (hit(game, r)) {
            focus_ = k;
            game.sound.play(Sfx::Click, 0.7f);
        }
    }
    if (IsKeyPressed(KEY_RIGHT)) focus_ = (focus_ + 1) % UNIT_COUNT;
    if (IsKeyPressed(KEY_LEFT)) focus_ = (focus_ + UNIT_COUNT - 1) % UNIT_COUNT;
    focus_ = std::clamp(focus_, 0, UNIT_COUNT - 1);

    auto u = static_cast<UnitType>(focus_);
    const auto& d = unit_def(u);
    int lvl = std::max(1, m.unit_level(u));
    plate(g, {12, 846, 696, 326}, mix(Color{42, 38, 56, 255}, d.uniform, 0.14f), BRASS, 24);
    glow(g, {122, 990}, 130, with_alpha(d.uniform, 0.6f));
    draw_soldier(g, {112, 1024}, std::max(0.0f, std::sin(game.time * 5)) > 0.94f ? 1.0f : 0.0f, u, 5.4f, game.time, -1,
                 lvl);
    ribbon(g, {460, 892}, 372, 52, darken(d.uniform, 0.32f), d.name, 32);
    text_fit(g, d.passive, {460, 940}, 21, 440, Color{255, 226, 160, 255}, false);
    float dmg = d.damage_mult * unit_damage_mult(lvl) * fi(d.pellets), rate = d.rate_mult * unit_rate_mult(lvl);
    float reach = d.shot == Shot::Grenade ? 0.75f : std::min(1.0f, d.speed * d.life / 1700.0f);
    const std::tuple<Icon, float, Color> bars[] = {{Icon::Sword, std::min(1.0f, dmg / 5.0f), {240, 92, 66, 255}},
                                                   {Icon::Fast, std::min(1.0f, rate / 3.4f), {255, 196, 66, 255}},
                                                   {Icon::Target, reach, {96, 192, 255, 255}}};
    for (int k = 0; k < 3; ++k) {
        auto [ic, v, c] = bars[k];
        icon(g, ic, {262, 980 + fi(k) * 34}, 13, c);
        gauge(g, {290, 971 + fi(k) * 34, 380, 18}, v, c);
    }
    bool own = m.owns(u), field = m.in_loadout(u);
    if (!own) {
        if (slab_button(game, {240, 1080, 280, 76}, Icon::Gem, compact(d.unlock_cost), Color{196, 122, 34, 255},
                        m.gems >= d.unlock_cost, KEY_ENTER, 36)) {
            m.buy_unit(u);
            game.sound.play(Sfx::LevelUp, 0.9f);
            game.save();
        }
        icon(g, Icon::Flag, {578, 1118}, 20, Color{226, 86, 70, 255}, game.time);
        text(g, std::format("{}", unit_free_clear_stage(u)), {620, 1119}, 36, PARCH);
    } else {
        if (lvl < UNIT_MAX_LEVEL) {
            if (slab_button(game, {240, 1080, 246, 76}, Icon::Gem, compact(unit_upgrade_cost(lvl)),
                            Color{48, 158, 76, 255}, m.can_upgrade_unit(u), KEY_ENTER, 34)) {
                m.upgrade_unit(u);
                game.sound.play(Sfx::Build, 0.9f);
                game.save();
            }
        } else {
            icon(g, Icon::Crown, {362, 1118}, 32, GILT);
        }
        if (slab_button(game, {502, 1080, 182, 76}, field ? Icon::Close : Icon::Flag, field ? "BENCH" : "FIELD",
                        field ? Color{120, 66, 66, 255} : Color{52, 112, 196, 255}, true, KEY_F, 27)) {
            if (field && m.squad().size() <= 1)
                game.sound.play(Sfx::GateBad, 0.6f);
            else
                m.toggle_loadout(u);
            game.save();
        }
    }
    top_bar(game);
    dock(game, 3);
}

void ArmoryState::render_heroes(Game& game) {
    const auto& g = game.gfx;
    const auto& m = game.meta;
    war_room(g, Color{190, 80, 130, 255}, game.time);
    struct Card {
        Kid who;
        KidPose pose;
        const char* name;
        const char* power;
        const char* evo3;
        const char* evo5;
        Icon i;
        Color c;
    };
    static constexpr std::array<Card, HERO_COUNT> cards{{
        {Kid::Ali,
         KidPose::Peace,
         "ALI",
         "Charms the horde and heals the wall",
         "Charmed foes turn brittle",
         "Hearts burst into flame",
         Icon::Heart,
         {255, 112, 170, 255}},
        {Kid::Salama,
         KidPose::Cheer,
         "SALAMA",
         "Throws giant exploding heads",
         "One more head",
         "Six heads in the air",
         Icon::Skull,
         {82, 150, 250, 255}},
        {Kid::Omar,
         KidPose::Wave,
         "OMAR",
         "Doubles the squad's fire rate",
         "Six fresh soldiers answer",
         "Fourteen soldiers answer",
         Icon::Bolt,
         {255, 158, 42, 255}},
    }};
    for (int h = 0; h < HERO_COUNT; ++h) {
        const auto& c = cards[static_cast<size_t>(h)];
        float y = 122 + fi(h) * 350;
        int lv = m.hero_lv(h), casts = m.hero_casts[static_cast<size_t>(h)];
        Rectangle r{16, y, 688, 332};
        plate(g, r, mix(Color{38, 34, 52, 255}, c.c, 0.18f), lv >= 5 ? GILT : BRASS, 26);
        begin_scissor(r.x + 12, r.y + 12, 226, r.height - 26);
        rays(g, {128, y + 170}, 300, with_alpha(c.c, 0.16f), game.time, 12);
        glow(g, {128, y + 190}, 160, with_alpha(c.c, 0.5f));
        draw_kid(g, c.who, {128, y + 292}, 2.5f, c.pose, game.time);
        EndScissorMode();
        ribbon(g, {458, y + 44}, 330, 54, darken(c.c, 0.4f), c.name, 38);
        text_fit(g, c.power, {458, y + 96}, 21, 440, WHITE, false);
        // Road to the next form.
        float next = lv >= HERO_MAX_LEVEL
                         ? 1.0f
                         : fi(casts - HERO_XP[static_cast<size_t>(lv - 1)]) /
                               fi(HERO_XP[static_cast<size_t>(lv)] - HERO_XP[static_cast<size_t>(lv - 1)]);
        float x0 = 278, x1 = 640, yy = y + 158;
        line({x0, yy}, {x1, yy}, 14, INK);
        line({x0, yy}, {x1, yy}, 8, Color{66, 60, 80, 255});
        float done = (fi(lv - 1) + (lv >= HERO_MAX_LEVEL ? 0.0f : next)) / 4.0f;
        line({x0, yy}, {x0 + (x1 - x0) * std::min(1.0f, done), yy}, 8, c.c);
        for (int k = 1; k <= HERO_MAX_LEVEL; ++k) {
            Vec2 p{x0 + (x1 - x0) * fi(k - 1) / 4, yy};
            bool evo = k == 3 || k == 5, got = lv >= k;
            float rr = evo ? 29.0f : 17.0f;
            medal(g, p, rr, got ? c.c : Color{54, 48, 66, 255}, evo ? GILT : BRASS, got && evo, game.time);
            if (evo)
                icon(g, k == 5 ? Icon::Crown : c.i, p, 13, got ? WHITE : Color{126, 118, 140, 255}, game.time);
            else
                text(g, std::format("{}", k), p, 16, got ? WHITE : Color{140, 132, 152, 255});
        }
        for (int k = 0; k < 2; ++k) {
            bool got = lv >= (k ? 5 : 3);
            float ty = y + 224 + fi(k) * 46;
            icon(g, got ? Icon::Check : Icon::Lock, {276, ty}, 13,
                 got ? Color{130, 246, 150, 255} : Color{146, 138, 160, 255});
            text(g, k ? c.evo5 : c.evo3, {302, ty + 1}, 22, got ? WHITE : Color{174, 166, 188, 255}, Align::Left,
                 false);
        }
    }
    top_bar(game);
    dock(game, 1);
}

// ---------------------------------------------------------------- Missions: quest board and relic vault

void MissionsState::enter(Game& game) {
    tab_ = game.screen_tab;
}

void MissionsState::render(Game& game) {
    const auto& g = game.gfx;
    auto& m = game.meta;
    if (IsKeyPressed(KEY_ESCAPE)) game.states.request(GameStateId::Menu);
    if (tab_ == 1) {
        war_room(g, Color{120, 70, 200, 255}, game.time, false);
        for (int row = 0; row < 4; ++row) {
            float y = 226 + fi(row) * 204;
            DrawRectangleRec({26, y + 62, 668, 24}, INK);
            DrawRectangleRec({29, y + 64, 662, 15}, Color{128, 82, 46, 255});
            DrawRectangleRec({29, y + 64, 662, 4}, Color{190, 134, 80, 255});
        }
        for (int k = 0; k < RELIC_COUNT; ++k) {
            const auto& d = RELIC_DEFS[static_cast<size_t>(k)];
            Vec2 p{112 + fi(k % 4) * 166, 226 + fi(k / 4) * 204};
            bool seen = m.relic_found(d.id);
            if (focus_ == k) glow(g, p, 110, with_alpha(seen ? d.color : Color{150, 140, 170, 255}, 0.7f));
            draw_relic(g, d.id, p + Vec2{0, focus_ == k ? -6 + 4 * std::sin(game.time * 4) : 0}, 55, game.time, seen);
            if (!seen && m.rank < d.unlock_rank) {
                medal(g, p + Vec2{38, 36}, 19, Color{70, 52, 128, 255});
                text(g, std::format("{}", d.unlock_rank), p + Vec2{38, 36}, 19, WHITE);
            }
            if (hit(game, {p.x - 60, p.y - 60, 120, 130})) {
                focus_ = k;
                game.sound.play(Sfx::Click, 0.7f);
            }
        }
        const auto& d = RELIC_DEFS[static_cast<size_t>(focus_)];
        bool seen = m.relic_found(d.id);
        plate(g, {12, 1006, 696, 164}, mix(Color{40, 34, 54, 255}, d.color, seen ? 0.16f : 0.0f), BRASS, 22);
        draw_relic(g, d.id, {98, 1088}, 58, game.time, seen);
        text(g, seen ? d.name : "?", {184, 1050}, 34, seen ? brighten(d.color, 0.3f) : PARCH, Align::Left);
        if (seen) {
            std::string_view body = d.desc;
            auto nl = body.find('\n');
            text(g, body.substr(0, nl), {184, 1092}, 23, WHITE, Align::Left, false);
            if (nl != std::string_view::npos) text(g, body.substr(nl + 1), {184, 1122}, 23, WHITE, Align::Left, false);
        } else if (m.rank < d.unlock_rank) {
            rank_crest(game, {230, 1112}, d.unlock_rank, static_cast<float>(m.rank) / fi(d.unlock_rank));
        }
        top_bar(game);
        dock(game, 4);
        return;
    }
    war_room(g, Color{170, 120, 50, 255}, game.time);
    static constexpr std::array<Icon, MISSION_COUNT> marks{Icon::Skull,    Icon::Crown, Icon::Star,   Icon::Arrow,
                                                           Icon::Squad,    Icon::Relic, Icon::Turret, Icon::Flag,
                                                           Icon::Infinity, Icon::Coin};
    // Notices pinned to the board, two abreast.
    DrawRectangleRec({14, 116, 692, 1046}, INK);
    DrawRectangleRec({18, 120, 684, 1038}, Color{112, 72, 42, 255});
    for (int k = 0; k < 8; ++k) DrawRectangleRec({18, 120 + fi(k) * 130, 684, 4}, Color{84, 52, 30, 255});
    for (int i = 0; i < MISSION_COUNT; ++i) {
        const auto& d = MISSION_DEFS[static_cast<size_t>(i)];
        Rectangle r{34 + fi(i % 2) * 332, 140 + fi(i / 2) * 204, 320, 190};
        int tier = m.mission_tier(i);
        bool done = tier >= 5, claim = m.mission_claimable(i);
        DrawRectangleRec({r.x + 5, r.y + 7, r.width, r.height}, Color{0, 0, 0, 90});
        DrawRectangleRec(r, claim ? Color{255, 236, 184, 255} : done ? Color{188, 172, 138, 255} : PARCH);
        DrawRectangleGradientV(static_cast<int>(r.x), static_cast<int>(r.y + r.height * 0.5f),
                               static_cast<int>(r.width), static_cast<int>(r.height * 0.5f), Color{150, 108, 60, 0},
                               Color{150, 108, 60, 90});
        disc(g, {r.x + r.width * 0.5f, r.y + 9}, 9, Color{120, 20, 24, 255});
        disc(g, {r.x + r.width * 0.5f - 1, r.y + 7}, 6.5f, Color{232, 62, 56, 255});
        medal(g, {r.x + 56, r.y + 70}, 38, claim ? Color{206, 132, 34, 255} : Color{92, 66, 48, 255}, BRASS, claim,
              game.time);
        icon(g, marks[static_cast<size_t>(i)], {r.x + 56, r.y + 70}, 18, WHITE, game.time);
        text_fit(g, d.name, {r.x + 204, r.y + 46}, 25, 200, Color{74, 42, 22, 255}, false);
        pips(g, {r.x + 204, r.y + 82}, tier, 5, 9, Color{216, 60, 50, 255});
        if (done) {
            icon(g, Icon::Crown, {r.x + r.width * 0.5f, r.y + 148}, 26, Color{170, 112, 30, 255});
            continue;
        }
        long long have = m.stat(d.stat), need = d.tiers[static_cast<size_t>(tier)];
        if (claim) {
            if (slab_button(game, {r.x + 60, r.y + 116, 200, 58}, Icon::Gem, std::format("+{}", m.mission_reward(i)),
                            Color{48, 158, 76, 255}, true, 0, 31)) {
                m.claim_mission(i);
                game.sound.play(Sfx::Gem, 1.0f);
                game.save();
            }
        } else {
            gauge(g, {r.x + 24, r.y + 128, 182, 22}, static_cast<float>(have) / static_cast<float>(need),
                  Color{84, 164, 236, 255});
            text(g, std::format("{} / {}", compact(static_cast<double>(have)), compact(static_cast<double>(need))),
                 {r.x + 115, r.y + 168}, 17, Color{92, 58, 32, 255}, Align::Center, false);
            chip(g, {r.x + 218, r.y + 139}, Icon::Gem, std::format("{}", m.mission_reward(i)), GEM, 22);
        }
    }
    top_bar(game);
    dock(game, -1);
}

} // namespace ls
