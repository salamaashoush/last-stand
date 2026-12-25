#include "game/render.hpp"
#include "core/game.hpp"
#include "core/sprite_cache.hpp"
#include "core/ui_kit.hpp"
#include "game/ability_art.hpp"
#include "game/boss_art.hpp"
#include "game/formation.hpp"
#include "game/hostile_art.hpp"
#include "game/kids.hpp"
#include "game/monster_art.hpp"
#include "game/pen.hpp"
#include "game/render_parts.hpp"
#include "game/sim.hpp"
#include "game/soldier_art.hpp"
#include "game/stage_art.hpp"
#include "game/turrets.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <functional>
#include <rlgl.h>
#include <vector>

namespace ls {

// Grounds are cached per theme; blood and scorch decals are painted into the active one.
struct GroundSlot {
    int key{-1};
    RenderTexture2D tex{};
    unsigned use{};
};
#ifdef __EMSCRIPTEN__
constexpr size_t GROUND_CACHE_SLOTS = 2;
#else
constexpr size_t GROUND_CACHE_SLOTS = 6;
#endif
std::array<GroundSlot, GROUND_CACHE_SLOTS> g_grounds{};
unsigned g_ground_clock = 0;

GroundSlot* find_ground(int key) {
    for (auto& s : g_grounds) {
        if (s.key == key) {
            s.use = ++g_ground_clock;
            return &s;
        }
    }
    return nullptr;
}

const Texture2D* ptex(Game& g, int id) {
    switch (id) {
    case PSmoke:
        if (auto* t = g.assets.get_texture("p_smoke")) return t;
        break;
    case PStar:
        if (auto* t = g.assets.get_texture("p_star")) return t;
        break;
    default:
        break;
    }
    return &g.gfx.atlas;
}

Rectangle psrc(const Gfx& g, const Texture2D& t, int id) {
    if (&t != &g.atlas) return {0, 0, static_cast<float>(t.width), static_cast<float>(t.height)};
    if (id == PFire || id == PGlow) return g.glow_rect;
    if (id == PRing) return g.ring_rect;
    return g.disc_rect;
}

void sprite(const Texture2D& t, Vec2 p, float w, float h, float rot_deg, Color c) {
    Rectangle src{0, 0, static_cast<float>(t.width), static_cast<float>(t.height)};
    DrawTexturePro(t, src, {p.x, p.y, w, h}, {w * 0.5f, h * 0.5f}, rot_deg, c);
}

void star_shape(const Gfx&, Vec2 c, float r, Color col) {
    Vector2 pts[12];
    pts[0] = c.to_raylib();
    for (int i = 0; i <= 10; ++i) {
        float a = -PI / 2 - static_cast<float>(i) * PI / 5.0f;
        float rr = (i % 2 == 0) ? r : r * 0.45f;
        pts[i + 1] = {c.x + std::cos(a) * rr, c.y + std::sin(a) * rr};
    }
    DrawTriangleFan(pts, 12, col);
}

void tri(Vec2 a, Vec2 b, Vec2 c, Color col) {
    fill_tri(a, b, c, col);
}

// Enemies and bosses dress for the battleground they march across.
void draw_dress(const Gfx& g, int biome, Vec2 c, float r, float ry, float time, bool big) {
    switch (biome) {
    case 0: {
        Color leaf{86, 150, 60, 255};
        Vec2 top = c + Vec2{r * 0.1f, -ry * 0.88f};
        for (int k = -1; k <= 1; ++k) {
            Vec2 q = top + Vec2{static_cast<float>(k) * r * 0.22f, std::abs(static_cast<float>(k)) * r * 0.08f};
            ellipse(g, q, r * 0.2f + 1.5f, r * 0.11f + 1.5f, darken(leaf, 0.5f));
            ellipse(g, q, r * 0.2f, r * 0.11f, k == 0 ? brighten(leaf, 0.15f) : leaf);
        }
        if (big) disc(g, top + Vec2{r * 0.3f, -r * 0.05f}, r * 0.09f, Color{240, 120, 160, 255});
        break;
    }
    case 1: {
        Color cloth{214, 190, 140, 255};
        Rectangle band{c.x - r * 0.98f, c.y - ry * 0.62f, r * 1.96f, ry * 0.26f};
        DrawRectangleRounded({band.x - 1.5f, band.y - 1.5f, band.width + 3, band.height + 3}, 0.6f, 6,
                             darken(cloth, 0.55f));
        DrawRectangleRounded(band, 0.6f, 6, cloth);
        line({band.x + 4, band.y + band.height * 0.5f}, {band.x + band.width - 4, band.y + band.height * 0.5f}, 1.5f,
             darken(cloth, 0.25f));
        Vec2 knot{c.x + r * 0.95f, c.y - ry * 0.5f};
        float sway = std::sin(time * 4.0f + c.x) * r * 0.06f;
        tri(knot, knot + Vec2{r * 0.35f, r * 0.15f + sway}, knot + Vec2{r * 0.25f, r * 0.42f + sway},
            darken(cloth, 0.1f));
        break;
    }
    case 2: {
        Color snow{246, 250, 255, 255};
        float sw = big ? 0.45f : 0.66f;
        float sy = big ? 0.93f : 0.8f;
        ellipse(g, c + Vec2{r * 0.1f, -ry * sy}, r * sw + 1.5f, r * sw * 0.36f + 1.5f, Color{150, 170, 200, 255});
        ellipse(g, c + Vec2{r * 0.1f, -ry * sy}, r * sw, r * sw * 0.36f, snow);
        ellipse(g, c + Vec2{-r * 0.05f, -ry * (sy + 0.1f)}, r * sw * 0.5f, r * sw * 0.22f, snow);
        for (int k = -1; k <= 1; k += 2) {
            Vec2 base = c + Vec2{static_cast<float>(k) * r * 0.45f, -ry * 0.66f};
            tri(base + Vec2{-r * 0.07f, 0}, base + Vec2{r * 0.07f, 0}, base + Vec2{0, r * 0.22f},
                Color{200, 230, 255, 230});
        }
        break;
    }
    case 3: {
        ellipse(g, c + Vec2{0, -ry * 0.62f}, r * 0.7f, r * 0.28f, Color{40, 30, 30, 160});
        float k = 0.6f + 0.4f * std::sin(time * 5.0f + c.x * 0.1f);
        Color lava{255, 130, 45, static_cast<unsigned char>(215 * k)};
        line(c + Vec2{-r * 0.55f, -r * 0.1f}, c + Vec2{-r * 0.2f, r * 0.15f}, std::max(2.0f, r * 0.07f), lava);
        line(c + Vec2{-r * 0.2f, r * 0.15f}, c + Vec2{-r * 0.3f, r * 0.45f}, std::max(2.0f, r * 0.07f), lava);
        line(c + Vec2{r * 0.5f, -r * 0.3f}, c + Vec2{r * 0.25f, r * 0.05f}, std::max(2.0f, r * 0.07f), lava);
        break;
    }
    case 4: {
        // Blighted Mire: glowing toxic swamp cap & spore dots.
        Color cap{142, 215, 76, 255};
        Vec2 top = c + Vec2{0, -ry * 0.85f};
        ellipse(g, top, r * 0.52f + 1.5f, r * 0.24f + 1.5f, Color{34, 62, 26, 255});
        ellipse(g, top, r * 0.52f, r * 0.24f, cap);
        disc(g, top + Vec2{-r * 0.2f, -r * 0.04f}, r * 0.09f, Color{220, 255, 140, 255});
        disc(g, top + Vec2{r * 0.18f, r * 0.02f}, r * 0.07f, Color{220, 255, 140, 255});
        if (big) glow(g, top, r * 0.65f, Color{150, 255, 90, 95});
        break;
    }
    case 5: {
        // Astral Citadel: floating arcane rune halo.
        Vec2 halo = c + Vec2{0, -ry * 1.05f + std::sin(time * 4.0f + c.x) * r * 0.06f};
        glow(g, halo, r * 0.68f, Color{175, 115, 255, 105});
        DrawEllipseLines(static_cast<int>(halo.x), static_cast<int>(halo.y), r * 0.5f, r * 0.16f,
                         Color{205, 160, 255, 235});
        break;
    }
    case 6: {
        // Sunken Abyss: glowing coral crown & sea-kelp crest.
        Color coral{72, 230, 220, 255};
        for (int k = -1; k <= 1; ++k) {
            Vec2 base = c + Vec2{static_cast<float>(k) * r * 0.28f, -ry * 0.78f};
            Vec2 tip = base + Vec2{static_cast<float>(k) * r * 0.22f, -r * (k == 0 ? 0.36f : 0.26f)};
            line(base, tip, std::max(2.0f, r * 0.12f), darken(coral, 0.45f));
            line(base, tip, std::max(1.5f, r * 0.08f), coral);
            disc(g, tip, r * 0.09f, Color{190, 255, 245, 255});
        }
        break;
    }
    case 7: {
        // Iron Foundry: brass cog & steam-plate headband.
        Vec2 cog = c + Vec2{0, -ry * 0.86f};
        fill_ngon(cog, 6, r * 0.3f + 1.5f, time * 25.0f, Color{42, 34, 28, 255});
        fill_ngon(cog, 6, r * 0.28f, time * 25.0f, Color{218, 162, 68, 255});
        disc(g, cog, r * 0.12f, Color{64, 52, 46, 255});
        break;
    }
    case 8: {
        // Necropolis: floating spectral soul flame above the brow.
        Vec2 wisp = c + Vec2{0, -ry * 1.02f + std::sin(time * 5.0f + c.x) * r * 0.08f};
        glow(g, wisp, r * 0.55f, Color{115, 245, 195, 125});
        disc(g, wisp, r * 0.16f, Color{165, 255, 220, 235});
        break;
    }
    case 9: {
        // Cosmic Rift: twin orbiting starlight motes.
        for (int k = 0; k < 2; ++k) {
            float a = time * 3.5f + static_cast<float>(k) * PI + c.x * 0.05f;
            Vec2 orb = c + Vec2{std::cos(a) * r * 0.72f, -ry * 0.88f + std::sin(a) * r * 0.16f};
            glow(g, orb, r * 0.32f, Color{235, 120, 255, 150});
            disc(g, orb, r * 0.10f, Color{255, 235, 255, 245});
        }
        break;
    }
    default:
        break;
    }
}

void draw_barrel(const Gfx& g, Vec2 p, float r, float flash, float hp_ratio, float time) {
    Color red{196, 52, 36, 255};
    Color dark{90, 20, 14, 255};
    Color hoop{70, 66, 70, 255};
    ellipse(g, p + Vec2{0, r * 0.95f}, r * 0.95f, r * 0.32f, Color{0, 0, 0, 90});
    if (hp_ratio < 0.99f)
        glow(g, p, r * 2.4f, Color{255, 140, 40, static_cast<unsigned char>(60 + 60 * std::sin(time * 14.0f))});
    Rectangle body{p.x - r * 0.8f, p.y - r * 0.75f, r * 1.6f, r * 1.6f};
    DrawRectangleRounded({body.x - 2.5f, body.y - 2.5f, body.width + 5, body.height + 5}, 0.35f, 6,
                         Color{30, 10, 8, 255});
    DrawRectangleRounded(body, 0.35f, 6, red);
    DrawRectangleRounded({body.x, body.y + body.height * 0.55f, body.width, body.height * 0.45f}, 0.35f, 6,
                         darken(red, 0.25f));
    DrawRectangleRec({body.x, body.y + body.height * 0.22f, body.width, r * 0.14f}, hoop);
    DrawRectangleRec({body.x, body.y + body.height * 0.7f, body.width, r * 0.14f}, hoop);
    ellipse(g, {p.x, body.y + 1}, r * 0.8f, r * 0.3f, Color{30, 10, 8, 255});
    ellipse(g, {p.x, body.y + 1}, r * 0.74f, r * 0.25f, brighten(red, 0.2f));
    ellipse(g, {p.x + r * 0.3f, body.y + 1}, r * 0.14f, r * 0.08f, dark);
    Vec2 sym{p.x, p.y + r * 0.1f};
    tri(sym + Vec2{0, -r * 0.38f}, sym + Vec2{-r * 0.36f, r * 0.26f}, sym + Vec2{r * 0.36f, r * 0.26f},
        Color{20, 16, 10, 255});
    tri(sym + Vec2{0, -r * 0.3f}, sym + Vec2{-r * 0.28f, r * 0.21f}, sym + Vec2{r * 0.28f, r * 0.21f},
        Color{255, 210, 50, 255});
    DrawRectangleV({sym.x - r * 0.04f, sym.y - r * 0.15f}, {r * 0.08f, r * 0.2f}, Color{20, 16, 10, 255});
    disc(g, sym + Vec2{0, r * 0.12f}, r * 0.045f, Color{20, 16, 10, 255});
    DrawRectangleRounded({body.x + r * 0.15f, body.y + r * 0.2f, r * 0.18f, body.height * 0.6f}, 0.6f, 4,
                         Color{255, 255, 255, 50});
    if (flash > 0.0f)
        DrawRectangleRounded(body, 0.35f, 6,
                             Color{255, 255, 255, static_cast<unsigned char>(std::min(1.0f, flash / 0.09f) * 150)});
}

constexpr Vec2 CREATURE_MID{0.0f, -0.28f};

// How a creature's movement is sampled. A gait that is one clean cycle loops; where several
// rhythms overlap no loop length fits them all, so those play forward and back, which has no seam.
struct Gait {
    float period;
    bool loop;
};
Gait gait_of(EnemyType t) {
    switch (t) {
    case EnemyType::Walker:
    case EnemyType::Brute:
    case EnemyType::Shielder:
        return {2.0f * PI / 9.0f, true};
    case EnemyType::Runner:
        return {4.0f * PI / 17.0f, true};
    case EnemyType::Berserker:
        return {0.42f, false};
    default:
        return {0.9f, false};
    }
}

const SpriteCache::Sprite* creature_sprite(const Gfx& g, EnemyType type, float r, float anim, Color body, int variant,
                                           float rage, bool frozen, int dress) {
    constexpr int FRAMES = 8;
    if (!sprites().enabled || r > 62.0f) return nullptr;
    float size = base_stats(type).radius * 1.2f; // painted once at its usual size, elites are stamped larger
    Gait gait = gait_of(type);
    float u = std::fmod(anim / gait.period, gait.loop ? 1.0f : 2.0f);
    if (u > 1.0f) u = 2.0f - u;
    int frame = frozen ? 0 : std::min(FRAMES - 1, static_cast<int>(u * FRAMES));
    int look = type == EnemyType::Walker ? variant % 6 : 0;
    int fury = static_cast<int>(std::lround(rage * 2.0f));
    // Wide-winged and tall creatures need more room than their body suggests.
    float half =
        size * (type == EnemyType::Flyer || type == EnemyType::Warlord || type == EnemyType::Berserker ? 2.0f : 1.62f);
    return sprites().get(sprite_key(3, type, look, frame, fury, key_color(body), dress + 1, frozen), half,
                         [&g, type, size, body, look, fury, frozen, dress, frame, gait](Vec2 at) {
                             float t = (static_cast<float>(frame) + 0.5f) / FRAMES * gait.period;
                             Vec2 p = at - CREATURE_MID * size;
                             MonsterHead h = draw_creature(
                                 g, {type, p, size, t, t, body, look, 0.0f, static_cast<float>(fury) * 0.5f, frozen});
                             if (dress >= 0) draw_dress(g, dress, h.at, h.r, h.r, t, false);
                             return SpriteCache::Mark{h.at - p, h.r};
                         });
}

// A jagged crystal grown around whatever got caught, thicker at the foot.
void draw_ice(const Gfx& g, Vec2 p, float r) {
    static constexpr std::array<std::pair<float, float>, 9> rim{{{-0.5f, -1.32f},
                                                                 {0.16f, -1.5f},
                                                                 {0.78f, -1.12f},
                                                                 {1.2f, -0.3f},
                                                                 {1.12f, 0.6f},
                                                                 {0.62f, 1.1f},
                                                                 {-0.66f, 1.1f},
                                                                 {-1.14f, 0.52f},
                                                                 {-1.12f, -0.46f}}};
    std::array<Vec2, 9> q{};
    for (size_t k = 0; k < q.size(); ++k) q[k] = p + Vec2{rim[k].first, rim[k].second} * r;
    fill_poly(q, Color{120, 206, 250, 96});
    Vec2 heart = p + Vec2{-0.18f, -0.3f} * r;
    fill_poly(std::array{q[0], q[1], heart}, Color{236, 252, 255, 110});
    fill_poly(std::array{q[8], q[0], heart}, Color{236, 252, 255, 64});
    fill_poly(std::array{q[3], q[4], heart}, Color{40, 120, 190, 60});
    fill_poly(std::array{q[4], q[5], heart}, Color{40, 120, 190, 90});
    float w = std::max(1.5f, r * 0.07f);
    for (size_t k = 0; k < q.size(); ++k) {
        line(q[k], q[(k + 1) % q.size()], w, Color{232, 250, 255, 235});
        disc(g, q[k], w * 0.5f, Color{232, 250, 255, 235});
        if (k % 3 == 0) line(heart, q[k], w * 0.5f, Color{232, 250, 255, 110});
    }
    Ink ink{g, Color{58, 122, 170, 255}, std::max(1.0f, r * 0.05f)};
    for (auto [x, h, lean] : {std::array{-1.0f, 0.62f, -0.22f}, std::array{-0.52f, 0.4f, -0.06f},
                              std::array{0.44f, 0.46f, 0.08f}, std::array{0.98f, 0.7f, 0.24f}})
        ink.spike(p + Vec2{x, 1.14f} * r, p + Vec2{x + lean, 1.14f - h} * r, r * 0.17f, Color{186, 236, 255, 255});
}

void draw_monster(const Gfx& g, EnemyType type, Vec2 p, float r, float anim, float flash, bool slowed, bool elite,
                  float time, float shield_ratio, float shield_flash, bool armored, Color tint, float tint_amount,
                  int biome, float hurt, bool frozen, bool burrowed, bool corroded, bool buffed, float rage_k,
                  int variant) {
    if (type == EnemyType::Barrel) {
        draw_barrel(g, p, r, flash, 1.0f, time);
        return;
    }
    if (burrowed) {
        // Rumbling dirt mound while underground.
        float wobble = std::sin(time * 24.0f + p.x) * 2.5f;
        ellipse(g, p + Vec2{0, r * 0.4f}, r * 1.15f, r * 0.45f, Color{56, 42, 28, 220});
        ellipse(g, p + Vec2{wobble, r * 0.25f}, r * 0.92f, r * 0.36f, Color{118, 92, 62, 240});
        ellipse(g, p + Vec2{-wobble, r * 0.12f}, r * 0.55f, r * 0.22f, Color{156, 124, 84, 230});
        for (int k = -1; k <= 1; ++k) {
            disc(g, p + Vec2{static_cast<float>(k) * r * 0.42f + wobble, r * 0.2f}, r * 0.14f, Color{72, 54, 36, 255});
        }
        return;
    }
    Color base = blend(enemy_body_color(type), tint, tint_amount);
    if (rage_k > 0.05f) base = mix(base, Color{255, 50, 35, 255}, rage_k * 0.55f);
    if (corroded) base = mix(base, Color{150, 235, 70, 255}, 0.35f);
    if (slowed || frozen) base = mix(base, Color{170, 220, 255, 255}, frozen ? 0.65f : 0.45f);
    if (elite) glow(g, p, r * 2.4f, Color{255, 210, 60, static_cast<unsigned char>(110 + 50 * std::sin(time * 6.0f))});
    if (buffed) glow(g, p, r * 1.9f, Color{255, 180, 60, 90});
    if (rage_k > 0.2f) {
        glow(g, p, r * (1.75f + rage_k * 0.8f), Color{255, 65, 35, static_cast<unsigned char>(135 * rage_k)});
    }
    if (type == EnemyType::Warlord) {
        float pulse = 0.65f + 0.35f * std::sin(time * 5.0f);
        ring(g, p, r * 1.35f + 4.0f * pulse, Color{255, 185, 65, static_cast<unsigned char>(110 * pulse)});
    }
    // Upright figures fill less of their collision circle than the old round bodies did.
    float figure =
        type == EnemyType::Exploder || type == EnemyType::Juggernaut || type == EnemyType::Splitter ? 1.05f : 1.2f;
    bool bare_headed = type == EnemyType::Walker || type == EnemyType::Runner || type == EnemyType::Splitter;
    bool dressed = biome >= 0 && bare_headed && !armored;
    MonsterHead head{};
    if (const auto* s =
            creature_sprite(g, type, r * figure, anim, base, variant, rage_k, frozen, dressed ? biome : -1)) {
        float k = r * figure / (base_stats(type).radius * 1.2f);
        Vec2 at = p - Vec2{0, hurt * r * figure * 0.05f};
        sprites().stamp(*s, at + CREATURE_MID * (r * figure), k);
        head = {at + s->mark * k, s->mark_r * k};
    } else {
        head = draw_creature(g, {type, p, r * figure, anim, time, base, variant, hurt, rage_k, frozen});
        if (dressed) draw_dress(g, biome, head.at, head.r, head.r, time, false);
    }
    Vec2 c = p;
    float ow = std::max(2.0f, r * 0.1f);
    float crown_y = 1.02f;
    if (armored && type != EnemyType::Juggernaut && type != EnemyType::Shielder && type != EnemyType::Warlord) {
        // Riveted half-helm, worn high enough to leave the face showing.
        Vec2 hc = head.at - Vec2{0, head.r * 0.42f};
        float hr = head.r * 0.98f, edge = std::max(1.5f, head.r * 0.1f);
        DrawCircleSector(hc.to_raylib(), hr + edge, 180, 360, 24, Color{26, 28, 38, 255});
        DrawCircleSector(hc.to_raylib(), hr, 180, 360, 24, Color{150, 158, 176, 255});
        line(hc - Vec2{0, hr * 0.96f}, hc, std::max(1.5f, head.r * 0.16f), Color{206, 212, 228, 255});
        line(hc + Vec2{-hr - edge, 0}, hc + Vec2{hr + edge, 0}, head.r * 0.2f + edge * 2, Color{26, 28, 38, 255});
        line(hc + Vec2{-hr, 0}, hc + Vec2{hr, 0}, head.r * 0.2f, Color{108, 114, 134, 255});
        for (float d : {-0.66f, 0.0f, 0.66f}) disc(g, hc + Vec2{d * hr, 0}, head.r * 0.055f, Color{214, 220, 234, 255});
        crown_y = 1.38f;
    }
    if (elite) {
        float cw = head.r * 0.85f;
        float ch = cw * 0.55f;
        Vec2 cb{head.at.x, head.at.y - head.r * crown_y};
        Color gold{255, 205, 60, 255};
        Color gold_dark{170, 110, 20, 255};
        DrawRectangleRounded({cb.x - cw - 1.5f, cb.y - ch * 0.45f - 1.5f, cw * 2 + 3, ch * 0.5f + 3}, 0.3f, 4,
                             gold_dark);
        for (int k = 0; k < 3; ++k) {
            float x0 = cb.x - cw + static_cast<float>(k) * (2.0f * cw / 3.0f);
            float x1 = x0 + 2.0f * cw / 3.0f;
            tri({x0 - 1.5f, cb.y - ch * 0.3f}, {x1 + 1.5f, cb.y - ch * 0.3f}, {(x0 + x1) * 0.5f, cb.y - ch * 1.25f},
                gold_dark);
            tri({x0, cb.y - ch * 0.35f}, {x1, cb.y - ch * 0.35f}, {(x0 + x1) * 0.5f, cb.y - ch * 1.1f}, gold);
        }
        DrawRectangleRounded({cb.x - cw, cb.y - ch * 0.45f, cw * 2, ch * 0.5f}, 0.3f, 4, gold);
    }
    if (frozen) {
        draw_ice(g, p, r * figure);
    }
    if (corroded) {
        float b1 = std::fmod(time * 2.0f + p.x, 1.0f);
        disc(g, c + Vec2{-r * 0.3f, -r * 0.4f - b1 * r * 0.5f}, r * 0.14f, Color{165, 255, 90, 200});
        disc(g, c + Vec2{r * 0.35f, -r * 0.1f - std::fmod(b1 + 0.5f, 1.0f) * r * 0.5f}, r * 0.11f,
             Color{165, 255, 90, 180});
    }
    if (flash > 0.0f)
        glow(g, c, (r + ow) * 1.35f,
             Color{255, 255, 255, static_cast<unsigned char>(std::min(1.0f, flash / 0.09f) * 215)});

    if (shield_ratio > 0.0f) {
        // A curved tower shield carried in front, dented as it fails.
        Color steel = mix(Color{186, 66, 56, 255}, Color{92, 60, 58, 255}, 1.0f - shield_ratio);
        if (shield_flash > 0.0f) steel = brighten(steel, 0.6f);
        Ink ink{g, Color{30, 24, 34, 255}, std::max(1.5f, r * 0.08f)};
        float w = r * 0.86f, top = c.y - r * 0.02f, bot = c.y + r * 1.24f;
        ink.slab(c.x - w, top, w * 2, bot - top, 0.35f, Color{222, 176, 92, 255});
        DrawRectangleRounded({c.x - w + r * 0.12f, top + r * 0.12f, w * 2 - r * 0.24f, bot - top - r * 0.24f}, 0.3f, 6,
                             steel);
        DrawRectangleRounded({c.x - w + r * 0.18f, top + r * 0.18f, r * 0.24f, bot - top - r * 0.36f}, 0.8f, 6,
                             with_alpha(WHITE, 0.24f));
        for (float s : {-1.0f, 1.0f}) {
            line({c.x, c.y + r * 0.6f}, {c.x + s * w * 0.72f, top + r * 0.3f}, r * 0.1f, Color{240, 200, 110, 255});
            line({c.x, c.y + r * 0.6f}, {c.x + s * w * 0.72f, bot - r * 0.3f}, r * 0.1f, Color{240, 200, 110, 255});
        }
        ink.blob({c.x, c.y + r * 0.6f}, r * 0.22f, r * 0.22f, Color{248, 214, 130, 255});
        if (shield_ratio < 0.6f) {
            line({c.x - w * 0.6f, top + 2}, {c.x - w * 0.2f, c.y + r * 0.7f}, 2.5f, ink.line_col);
            line({c.x - w * 0.2f, c.y + r * 0.7f}, {c.x - w * 0.5f, bot - 3}, 2.0f, ink.line_col);
        }
        if (shield_ratio < 0.3f) line({c.x + w * 0.7f, bot - 3}, {c.x + w * 0.2f, top + r * 0.2f}, 2.5f, ink.line_col);
    }
}

// Bosses are drawn as one silhouette: every limb's outline goes down first, then every fill,
// so arms and shoulders grow out of the body instead of sitting on top of it.
void draw_brute_boss(const Gfx& g, const BossGenome& gen, int biome, Vec2 p, float r, float anim, bool enraged,
                     float time, bool phase2) {
    Color base = enraged  ? mix(gen.body, Color{200, 30, 20, 255}, 0.4f + 0.15f * std::sin(time * 10.0f))
                 : phase2 ? mix(gen.body, gen.accent, 0.15f + 0.08f * std::sin(time * 6.0f))
                          : gen.body;
    Color body = darken(base, 0.08f);
    Color shade = darken(base, 0.42f);
    Color rim = brighten(base, 0.28f);
    Color outline = darken(base, 0.82f);
    Color bone{232, 220, 192, 255};
    Color eye = enraged ? Color{255, 60, 30, 255} : gen.accent;
    float breathe = std::sin(time * 2.4f) * 0.03f;
    float step = std::sin(anim * 5.0f);
    Vec2 c = p - Vec2{0, std::abs(step) * r * 0.05f};
    float rx = r * gen.girth * (1.0f + breathe);
    float ry = r * (1.0f - breathe * 0.5f);
    float ow = std::max(3.0f, r * 0.075f);

    glow(g, p + Vec2{0, r * 0.4f}, r * 2.2f, Color{0, 0, 0, 110});
    glow(g, c, r * 2.1f, with_alpha(eye, enraged ? 0.45f : 0.26f));
    ellipse(g, p + Vec2{0, r * 0.98f}, rx * 1.1f, r * 0.32f, Color{0, 0, 0, 110});

    struct Limb {
        Vec2 shoulder, elbow, hand;
    };
    Limb limbs[2];
    for (int side = 0; side < 2; ++side) {
        float sx = side == 0 ? -1.0f : 1.0f;
        float reach = (side == 0 ? -step : step) * r * 0.12f;
        limbs[side].shoulder = c + Vec2{sx * rx * 0.72f, -ry * 0.1f};
        limbs[side].elbow = c + Vec2{sx * rx * 1.02f, ry * 0.35f + reach * 0.5f};
        limbs[side].hand = c + Vec2{sx * rx * 0.8f, ry * 0.82f + reach};
    }
    float arm_w = r * 0.46f;
    float fist = r * 0.32f;
    Vec2 feet[2] = {p + Vec2{-rx * 0.42f, r * 0.95f + step * r * 0.06f},
                    p + Vec2{rx * 0.42f, r * 0.95f - step * r * 0.06f}};

    // Biome-specific boss back-silhouette accents (tentacle fins, forge chimneys, lich mantle, cosmic rings!)
    if (biome == 6) {
        // Sunken Abyss: swaying abyssal tentacle-fins behind torso!
        for (int side = -1; side <= 1; side += 2) {
            float sx = static_cast<float>(side);
            for (int t = 0; t < 2; ++t) {
                float sway = std::sin(time * 3.2f + static_cast<float>(t) * 1.4f + sx) * r * 0.12f;
                Vec2 b0 = c + Vec2{sx * rx * 0.72f, ry * (-0.35f + 0.48f * static_cast<float>(t))};
                Vec2 b1 = b0 + Vec2{sx * r * 0.52f, -r * 0.18f + sway};
                Vec2 b2 = b1 + Vec2{sx * r * 0.34f, r * 0.22f - sway * 0.8f};
                line(b0, b1, r * 0.26f + ow, outline);
                line(b1, b2, r * 0.16f + ow, outline);
                line(b0, b1, r * 0.24f, darken(gen.body, 0.18f));
                line(b1, b2, r * 0.14f, gen.accent);
                disc(g, b2, r * 0.08f, brighten(gen.accent, 0.35f));
            }
        }
    } else if (biome == 7) {
        // Iron Foundry: twin heavy furnace exhaust chimneys rising behind shoulders!
        for (int side = -1; side <= 1; side += 2) {
            float sx = static_cast<float>(side);
            Vec2 st = c + Vec2{sx * rx * 0.78f, -ry * 0.65f};
            Rectangle ch{st.x - r * 0.14f, st.y - r * 0.62f, r * 0.28f, r * 0.62f};
            DrawRectangleRounded({ch.x - ow * 0.6f, ch.y - ow * 0.6f, ch.width + ow * 1.2f, ch.height + ow * 1.2f},
                                 0.2f, 4, outline);
            DrawRectangleRounded(ch, 0.2f, 4, Color{78, 82, 92, 255});
            DrawRectangleRec({ch.x - r * 0.04f, ch.y, ch.width + r * 0.08f, r * 0.12f}, Color{135, 138, 148, 255});
            float pf = 0.6f + 0.4f * std::sin(time * 7.0f + sx * 2.0f);
            glow(g, {st.x, ch.y - r * 0.08f}, r * 0.36f * pf, Color{255, 145, 45, 175});
            disc(g, {st.x, ch.y - r * 0.05f}, r * 0.10f * pf, Color{255, 220, 110, 230});
        }
    } else if (biome == 8) {
        // Necropolis: tattered shadowed lich mantle flaring behind shoulders!
        for (int side = -1; side <= 1; side += 2) {
            float sx = static_cast<float>(side);
            float flutter = std::sin(time * 4.0f + sx) * r * 0.06f;
            Vec2 m0 = c + Vec2{sx * rx * 0.45f, -ry * 0.55f};
            Vec2 m1 = c + Vec2{sx * rx * 1.48f, ry * 0.42f + flutter};
            Vec2 m2 = c + Vec2{sx * rx * 0.92f, ry * 1.02f - flutter};
            tri(m0, m1, m2, outline);
            tri(m0 + Vec2{0, ow}, m1 + Vec2{-sx * ow, 0}, m2 + Vec2{0, -ow}, Color{36, 30, 54, 235});
            line(m1, m2, 2.2f, Color{120, 248, 200, 145});
        }
    } else if (biome == 9) {
        // Cosmic Rift: glowing singularity halo & floating prismatic void shards!
        float rot = time * 42.0f;
        ring(g, c, r * 1.52f, with_alpha(gen.accent, 0.55f));
        DrawPolyLinesEx(c.to_raylib(), 6, r * 1.44f, rot, 2.5f, Color{235, 125, 255, 145});
        for (int k = 0; k < 4; ++k) {
            float a = time * 1.6f + static_cast<float>(k) * (PI * 0.5f);
            Vec2 sh = c + Vec2{std::cos(a) * rx * 1.38f, std::sin(a) * ry * 1.18f};
            fill_ngon(sh, 4, r * 0.17f, a * RAD2DEG, outline);
            fill_ngon(sh, 4, r * 0.13f, a * RAD2DEG, k % 2 == 0 ? Color{255, 215, 95, 240} : gen.accent);
        }
    }

    // Silhouette outline pass.
    for (const auto& f : feet) ellipse(g, f, r * 0.34f + ow, r * 0.2f + ow, outline);
    for (const auto& l : limbs) {
        line(l.shoulder, l.elbow, arm_w + ow * 2, outline);
        line(l.elbow, l.hand, arm_w * 0.9f + ow * 2, outline);
        disc(g, l.elbow, arm_w * 0.5f + ow, outline);
        disc(g, l.hand, fist + ow, outline);
    }
    ellipse(g, c + Vec2{0, -ry * 0.05f}, rx * 1.08f + ow, ry * 0.78f + ow, outline);
    ellipse(g, c, rx + ow, ry + ow, outline);

    // Back spikes sit behind the fill so they read as part of the hide.
    for (int k = 0; k < gen.spikes; ++k) {
        float a = -PI * 0.88f + PI * 0.76f * static_cast<float>(k) / static_cast<float>(std::max(1, gen.spikes - 1));
        Vec2 dir{std::cos(a), std::sin(a)};
        Vec2 n{-dir.y, dir.x};
        Vec2 base_pt = c + Vec2{dir.x * rx * 0.85f, dir.y * ry * 0.85f};
        Vec2 tip = c + Vec2{dir.x * rx * 1.35f, dir.y * ry * 1.35f};
        tri(base_pt + n * (r * 0.16f + ow), base_pt - n * (r * 0.16f + ow), tip + dir * ow, outline);
        tri(base_pt + n * r * 0.14f, base_pt - n * r * 0.14f, tip, shade);
        tri(base_pt + n * r * 0.05f, base_pt - n * r * 0.02f, tip - dir * r * 0.05f, darken(gen.accent, 0.25f));
    }

    // Fill pass: one continuous body.
    for (const auto& f : feet) ellipse(g, f, r * 0.34f, r * 0.2f, shade);
    for (const auto& l : limbs) {
        line(l.shoulder, l.elbow, arm_w, body);
        line(l.elbow, l.hand, arm_w * 0.9f, body);
        disc(g, l.elbow, arm_w * 0.5f, body);
    }
    ellipse(g, c + Vec2{0, -ry * 0.05f}, rx * 1.08f, ry * 0.78f, body);
    ellipse(g, c, rx, ry, body);

    // Shading: a dark belly that fades up into a lit back.
    for (int k = 0; k < 4; ++k) {
        float t = static_cast<float>(k) / 3.0f;
        ellipse(g, c + Vec2{0, ry * (0.5f - 0.12f * t)}, rx * (0.92f - 0.1f * t), ry * (0.5f - 0.08f * t),
                with_alpha(shade, 0.35f));
    }
    glow(g, c + Vec2{-rx * 0.2f, -ry * 0.55f}, rx * 0.8f, with_alpha(rim, 0.5f));
    glow(g, c + Vec2{-rx * 0.35f, -ry * 0.62f}, rx * 0.25f, Color{255, 255, 255, 60});
    for (const auto& l : limbs) {
        line(l.shoulder + Vec2{0, -arm_w * 0.2f}, l.elbow + Vec2{0, -arm_w * 0.2f}, arm_w * 0.35f,
             with_alpha(rim, 0.45f));
    }

    if (gen.plates || biome == 7) {
        for (int k = -1; k <= 1; ++k) {
            Vec2 q =
                c + Vec2{static_cast<float>(k) * rx * 0.5f, -ry * 0.5f + std::abs(static_cast<float>(k)) * ry * 0.18f};
            fill_ngon(q, 6, r * 0.22f + ow * 0.6f, 30, outline);
            fill_ngon(q, 6, r * 0.22f, 30, biome == 7 ? Color{88, 92, 106, 255} : Color{110, 112, 124, 255});
            fill_ngon((q - Vec2{r * 0.04f, r * 0.05f}), 6, r * 0.12f, 30,
                      biome == 7 ? Color{255, 175, 65, 235} : Color{170, 174, 188, 255});
        }
    }
    if (biome == 6) {
        // Abyssal glowing bioluminescent gill stripes on flanks!
        for (int side = -1; side <= 1; side += 2) {
            float sx = static_cast<float>(side);
            for (int gl = 0; gl < 3; ++gl) {
                Vec2 g0 = c + Vec2{sx * rx * 0.62f, ry * (0.04f + 0.15f * static_cast<float>(gl))};
                line(g0, g0 + Vec2{sx * r * 0.18f, -r * 0.05f}, std::max(2.0f, r * 0.045f), Color{105, 250, 245, 210});
            }
        }
    }
    if (biome == 8) {
        // Necropolis: orbiting spectral soul wisps around the Dread-Lich!
        for (int k = 0; k < 3; ++k) {
            float a = time * 2.6f + static_cast<float>(k) * (2.0f * PI / 3.0f);
            Vec2 wp = c + Vec2{std::cos(a) * rx * 1.18f, std::sin(a) * ry * 0.85f};
            glow(g, wp, r * 0.34f, Color{115, 255, 200, 145});
            disc(g, wp, r * 0.10f, Color{185, 255, 230, 245});
        }
    }
    if (phase2 || enraged) {
        // Glowing energy fissure cracks across the boss's hide in Phase 2 / Enrage!
        Color crack = enraged ? Color{255, 130, 50, 215} : brighten(gen.accent, 0.25f);
        line(c + Vec2{-rx * 0.55f, -ry * 0.2f}, c + Vec2{-rx * 0.18f, ry * 0.08f}, std::max(2.0f, r * 0.045f), crack);
        line(c + Vec2{rx * 0.52f, -ry * 0.15f}, c + Vec2{rx * 0.16f, ry * 0.14f}, std::max(2.0f, r * 0.045f), crack);
    }

    // Scars.
    line(c + Vec2{rx * 0.15f, -ry * 0.25f}, c + Vec2{rx * 0.5f, ry * 0.1f}, std::max(2.0f, r * 0.05f),
         with_alpha(outline, 0.6f));
    line(c + Vec2{rx * 0.22f, -ry * 0.12f}, c + Vec2{rx * 0.38f, -ry * 0.18f}, std::max(2.0f, r * 0.04f),
         with_alpha(outline, 0.6f));

    // Fists with claws.
    for (const auto& l : limbs) {
        disc(g, l.hand, fist, body);
        disc(g, l.hand + Vec2{0, fist * 0.3f}, fist * 0.8f, with_alpha(shade, 0.5f));
        for (int k = -1; k <= 1; ++k) {
            Vec2 at = l.hand + Vec2{static_cast<float>(k) * fist * 0.55f, fist * 0.75f};
            tri(at + Vec2{-fist * 0.18f, 0}, at + Vec2{fist * 0.18f, 0}, at + Vec2{0, fist * 0.55f}, bone);
        }
    }

    // Curved, tapering horns.
    for (int k = 0; k < gen.horns; ++k) {
        float side = (k % 2 == 0) ? -1.0f : 1.0f;
        float tier = static_cast<float>(k / 2);
        Vec2 root = c + Vec2{side * rx * (0.42f + 0.22f * tier), -ry * (0.72f - 0.18f * tier)};
        float len = r * (0.85f - 0.2f * tier);
        float thick = r * (0.17f - 0.03f * tier);
        std::array<Vec2, 14> q{};
        std::array<float, 14> w{}, inked{};
        for (size_t i = 0; i < q.size(); ++i) {
            float t = static_cast<float>(i) / 13.0f;
            q[i] = root + Vec2{side * len * (0.55f * t + 0.25f * t * t), -len * (0.9f * t - 0.35f * t * t)};
            w[i] = thick * 2.0f * (1.0f - 0.9f * t);
            inked[i] = w[i] + ow * 1.7f;
        }
        disc(g, q.front(), inked.front() * 0.5f, outline);
        band(q, inked, outline);
        disc(g, q.back(), inked.back() * 0.5f, outline);
        disc(g, q.front(), w.front() * 0.5f, bone);
        band(q, w, bone);
        // Growth rings.
        for (size_t i = 2; i < 11; i += 2) {
            Vec2 d = (q[i + 1] - q[i - 1]).normalized(), n{-d.y * w[i] * 0.48f, d.x * w[i] * 0.48f};
            line(q[i] - n, q[i] + n, thick * 0.16f, darken(bone, 0.3f));
        }
    }

    // Brow, eyes and maw.
    float er = r * (gen.eyes == 1 ? 0.26f : gen.eyes == 2 ? 0.19f : 0.15f);
    float span = gen.eyes == 1 ? 0.0f : rx * 0.42f;
    Vec2 brow_l = c + Vec2{-rx * 0.55f, -ry * 0.32f};
    Vec2 brow_r = c + Vec2{rx * 0.55f, -ry * 0.32f};
    Vec2 brow_mid = c + Vec2{0, -ry * 0.08f};
    float bw = r * 0.16f;
    line(brow_l, brow_mid, bw + ow, outline);
    line(brow_mid, brow_r, bw + ow, outline);
    line(brow_l, brow_mid, bw, shade);
    line(brow_mid, brow_r, bw, shade);
    for (int k = 0; k < gen.eyes; ++k) {
        float x = gen.eyes == 1 ? 0.0f : (static_cast<float>(k) - static_cast<float>(gen.eyes - 1) * 0.5f) * span;
        Vec2 e = c + Vec2{x, -ry * 0.02f};
        float slant = (x < 0 ? 1.0f : x > 0 ? -1.0f : 0.0f) * er * 0.6f;
        glow(g, e, er * 3.2f, with_alpha(eye, 0.72f));
        tri(e + Vec2{-er * 1.25f, -er * 0.45f - slant}, e + Vec2{er * 1.25f, -er * 0.45f + slant},
            e + Vec2{0, er * 0.8f}, Color{20, 6, 6, 255});
        tri(e + Vec2{-er * 1.0f, -er * 0.3f - slant * 0.8f}, e + Vec2{er * 1.0f, -er * 0.3f + slant * 0.8f},
            e + Vec2{0, er * 0.6f}, eye);
        tri(e + Vec2{-er * 0.4f, -er * 0.15f}, e + Vec2{er * 0.4f, -er * 0.15f}, e + Vec2{0, er * 0.3f},
            Color{255, 250, 220, 255});
    }
    Vec2 m = c + Vec2{0, ry * 0.42f};
    float mw = rx * 0.5f;
    float mh = ry * (0.2f + 0.05f * std::sin(time * 6.0f));
    ellipse(g, m, mw + ow * 0.6f, mh + ow * 0.6f, outline);
    ellipse(g, m, mw, mh, Color{50, 6, 10, 255});
    ellipse(g, m + Vec2{0, mh * 0.2f}, mw * 0.6f, mh * 0.5f, with_alpha(eye, 0.45f));
    constexpr int TEETH = 6;
    for (int k = 0; k < TEETH; ++k) {
        float t = (static_cast<float>(k) + 0.5f) / TEETH - 0.5f;
        float x = m.x + t * mw * 1.8f;
        float edge = std::sqrt(std::max(0.0f, 1.0f - 4.0f * t * t));
        float tw = mw * 0.15f;
        float top = m.y - mh * edge;
        float bottom = m.y + mh * edge;
        tri({x - tw, top}, {x + tw, top}, {x, top + mh * (0.9f + 0.3f * (k % 2))}, bone);
        tri({x - tw * 0.8f, bottom}, {x + tw * 0.8f, bottom}, {x, bottom - mh * 0.7f}, bone);
    }

    draw_dress(g, biome, c, r, ry, time, true);
    if (gen.crown) {
        float cw = r * 0.55f;
        float ch = cw * 0.55f;
        Vec2 cb{c.x, c.y - ry - ch * 0.05f};
        Color gold = gen.accent;
        Color gold_dark = darken(gold, 0.5f);
        DrawRectangleRounded({cb.x - cw - 1.5f, cb.y - ch * 0.45f - 1.5f, cw * 2 + 3, ch * 0.5f + 3}, 0.3f, 4,
                             gold_dark);
        for (int k = 0; k < 3; ++k) {
            float x0 = cb.x - cw + static_cast<float>(k) * (2.0f * cw / 3.0f);
            float x1 = x0 + 2.0f * cw / 3.0f;
            tri({x0 - 1.5f, cb.y - ch * 0.3f}, {x1 + 1.5f, cb.y - ch * 0.3f}, {(x0 + x1) * 0.5f, cb.y - ch * 1.25f},
                gold_dark);
            tri({x0, cb.y - ch * 0.35f}, {x1, cb.y - ch * 0.35f}, {(x0 + x1) * 0.5f, cb.y - ch * 1.1f}, gold);
        }
        DrawRectangleRounded({cb.x - cw, cb.y - ch * 0.45f, cw * 2, ch * 0.5f}, 0.3f, 4, gold);
    }
}

void draw_boss(const Gfx& g, const BossGenome& gen, int biome, Vec2 p, float r, float anim, float flash, bool enraged,
               float time, float shield_ratio, bool phase2) {
    if (!draw_boss_body(g, gen, p, r, anim, enraged, time, phase2)) {
        draw_brute_boss(g, gen, biome, p, r, anim, enraged, time, phase2);
    }
    Vec2 c = p;
    float rx = r * 0.95f;
    float ry = r * 0.95f;
    if (phase2 || enraged) {
        Color aura = enraged ? Color{255, 90, 35, 195} : with_alpha(brighten(gen.accent, 0.15f), 0.75f);
        for (int k = 0; k < 4; ++k) {
            float a = time * 3.2f + static_cast<float>(k) * 1.57f;
            glow(g, c + Vec2{std::cos(a) * rx * 0.95f, -ry * 0.85f + std::sin(a * 2.0f) * r * 0.12f}, r * 0.28f, aura);
        }
    }
    if (flash > 0.0f)
        glow(g, c, r * 1.35f, Color{255, 255, 255, static_cast<unsigned char>(std::min(1.0f, flash / 0.09f) * 150)});
    if (shield_ratio > 0.0f) {
        // A faceted bubble that loses panes as it drains.
        constexpr int PANES = 14;
        for (int k = 0; k < PANES; ++k) {
            if (static_cast<float>(k) >= shield_ratio * PANES) continue;
            float a0 = static_cast<float>(k) * 2 * PI / PANES + time * 0.3f, a1 = a0 + 2 * PI / PANES * 0.86f;
            Vec2 p0 = c + Vec2{std::cos(a0), std::sin(a0)} * (r * 1.42f),
                 p1 = c + Vec2{std::cos(a1), std::sin(a1)} * (r * 1.42f);
            Vec2 q0 = c + Vec2{std::cos(a0), std::sin(a0)} * (r * 1.22f),
                 q1 = c + Vec2{std::cos(a1), std::sin(a1)} * (r * 1.22f);
            fill_quad(p0, p1, q1, q0, Color{110, 190, 255, 60});
            line(p0, p1, 3.0f, Color{190, 234, 255, 220});
        }
    }
}

void draw_soldier(const Gfx& g, Vec2 p, float recoil, UnitType u, float scale, float time, int biome, int level) {
    const SpriteCache::Sprite* s = nullptr;
    constexpr Vec2 MID{1.5f, -6.0f}; // the gun makes a soldier taller than its feet suggest
    if (scale <= 2.0f) {
        int tier = level >= 8 ? 8 : level >= 5 ? 5 : 1, kick = static_cast<int>(std::lround(recoil * 3.0f));
        int frame = static_cast<int>(time * 8.0f + p.x * 0.05f) & 3;
        s = sprites().get(sprite_key(2, u, tier, biome + 1, kick, frame), 24.0f * SOLDIER_SCALE,
                          [&g, u, tier, biome, kick, frame, MID](Vec2 at) {
                              draw_trooper(g, at - MID * SOLDIER_SCALE, static_cast<float>(kick) / 3.0f, u,
                                           SOLDIER_SCALE, static_cast<float>(frame) * 0.125f, biome, tier);
                              return SpriteCache::Mark{};
                          });
    }
    if (s) {
        sprites().stamp(*s, p + MID * scale, scale / SOLDIER_SCALE);
    } else {
        draw_trooper(g, p, recoil, u, scale, time, biome, level);
    }
    if (recoil > 0.35f) draw_muzzle(g, p + muzzle_offset(static_cast<int>(u), scale), u, recoil, scale, time);
}

// Small world details living on the battlements: snow piling up over the run, rain
// splashes, sand drifting against the wall, grass along its foot.
void draw_wall_weather(const Run& run) {
    const Theme& th = run.theme;
    float t = run.time;
    if (th.weather == Weather::Snow) {
        float acc = std::min(1.0f, 0.25f + t / 120.0f);
        for (float x = 4; x < VIRTUAL_W; x += 52.0f) {
            float h = 2.5f + 4.5f * acc;
            DrawRectangleRounded({x - 1, WALL_TOP - 17.0f - h * 0.5f, 36.0f, h}, 0.8f, 6, Color{248, 251, 255, 240});
        }
        DrawRectangleRounded({0, WALL_TOP + 5, static_cast<float>(VIRTUAL_W), 2.5f + 3.5f * acc}, 0.8f, 6,
                             Color{240, 246, 255, 200});
    } else if (th.weather == Weather::Rain) {
        for (int i = 0; i < 14; ++i) {
            float fi = static_cast<float>(i);
            float phase = std::fmod(t * 1.7f + fi * 0.37f, 1.0f);
            float x = std::fmod(fi * 173.0f + std::floor(t * 1.7f + fi * 0.37f) * 97.0f, VIRTUAL_W);
            float y = i % 2 ? WALL_TOP - 2.0f : WALL_TOP - 40.0f - std::fmod(fi * 53.0f, 300.0f);
            DrawEllipseLines(static_cast<int>(x), static_cast<int>(y), 3.0f + phase * 12.0f, 1.5f + phase * 4.0f,
                             Color{210, 225, 255, static_cast<unsigned char>(180 * (1.0f - phase))});
        }
        DrawRectangle(0, static_cast<int>(WALL_TOP), VIRTUAL_W, static_cast<int>(WALL_BOTTOM - WALL_TOP),
                      Color{20, 30, 60, 40});
    } else if (th.weather == Weather::Dust || th.biome == 1) {
        Color sand = with_alpha(th.light, 0.42f);
        for (float x = 0; x < VIRTUAL_W + 40; x += 72.0f) {
            float w = 34.0f + std::fmod(x * 13.0f, 20.0f);
            DrawEllipse(static_cast<int>(x), static_cast<int>(WALL_TOP - 21), w, 6.0f, sand);
        }
    } else if (th.biome == 0) {
        for (float x = 6; x < VIRTUAL_W; x += 11.0f) {
            float h = 8.0f + std::fmod(x * 17.0f, 9.0f);
            float sway = std::sin(t * 2.2f + x * 0.08f) * 3.0f;
            Color blade = std::fmod(x, 3.0f) < 1.0f ? th.dark : darken(th.dark, 0.2f);
            DrawLineEx({x, WALL_TOP - 14}, {x + sway, WALL_TOP - 14 - h}, 2.5f, blade);
            DrawLineEx({x + 4, WALL_TOP - 14}, {x + 6 + sway, WALL_TOP - 12 - h * 0.7f}, 2.0f, th.light);
        }
    } else if (th.biome == 3) {
        BeginBlendMode(BLEND_ADDITIVE);
        for (float x = 30; x < VIRTUAL_W; x += 140.0f) {
            float k = 0.6f + 0.4f * std::sin(t * 2.0f + x);
            DrawEllipse(static_cast<int>(x), static_cast<int>(WALL_TOP - 12), 36.0f, 8.0f,
                        Color{255, 90, 30, static_cast<unsigned char>(70 * k)});
        }
        EndBlendMode();
    } else if (th.biome == 4) {
        // Hanging swamp vines & moss along the wall.
        for (float x = 22; x < VIRTUAL_W; x += 58.0f) {
            float sway = std::sin(t * 2.0f + x * 0.05f) * 4.0f;
            line({x, WALL_TOP}, {x + sway, WALL_TOP + 28.0f + std::fmod(x * 7.0f, 18.0f)}, 3.5f,
                 Color{56, 108, 48, 220});
            DrawCircleV({x + sway, WALL_TOP + 16.0f}, 3.0f, Color{150, 235, 85, 200});
        }
    } else if (th.biome == 5) {
        // Glowing arcane trim & flanking rune pillars placed clear of turret slots.
        float k = 0.55f + 0.45f * std::sin(t * 3.0f);
        Color rc = with_alpha(th.accent, 0.7f * k);
        line({0, WALL_TOP + 3}, {VIRTUAL_W, WALL_TOP + 3}, 3.0f, with_alpha(rc, 0.65f));
        for (float x : {22.0f, 164.0f, 360.0f, 556.0f, 698.0f}) {
            DrawRectangleRec({x - 2.5f, WALL_TOP + 12, 5, 44}, rc);
            DrawCircleV({x, WALL_TOP + 34}, 7.0f * k, with_alpha(rc, 0.45f));
        }
    } else if (th.biome == 6) {
        // Sunken Abyss: swaying glowing kelp & rising seafoam along the seawall!
        for (float x = 18; x < VIRTUAL_W; x += 48.0f) {
            float sway = std::sin(t * 2.5f + x * 0.06f) * 5.0f;
            line({x, WALL_TOP + 6}, {x + sway, WALL_TOP - 16.0f}, 3.5f, Color{54, 175, 165, 210});
            DrawCircleV({x + sway, WALL_TOP - 18.0f}, 2.8f, Color{130, 250, 240, 195});
        }
    } else if (th.biome == 7) {
        // Iron Foundry: glowing orange smelter exhaust vents along the bunker!
        BeginBlendMode(BLEND_ADDITIVE);
        for (float x : {164.0f, 360.0f, 556.0f}) {
            float k = 0.65f + 0.35f * std::sin(t * 6.0f + x);
            DrawRectangleRec({x - 22, WALL_TOP + 22, 44, 10}, Color{255, 130, 40, static_cast<unsigned char>(170 * k)});
        }
        EndBlendMode();
    } else if (th.biome == 8) {
        // Crimson Necropolis: flickering emerald soul braziers!
        BeginBlendMode(BLEND_ADDITIVE);
        for (float x : {164.0f, 360.0f, 556.0f}) {
            float k = 0.65f + 0.35f * std::sin(t * 7.0f + x);
            DrawCircleV({x, WALL_TOP - 12}, 14.0f * k, Color{115, 250, 195, static_cast<unsigned char>(115 * k)});
        }
        EndBlendMode();
    } else if (th.biome == 9) {
        // Cosmic Rift: pulsing prismatic starlight barrier line!
        float k = 0.6f + 0.4f * std::sin(t * 4.0f);
        line({0, WALL_TOP + 2}, {VIRTUAL_W, WALL_TOP + 2}, 3.5f,
             Color{235, 125, 255, static_cast<unsigned char>(185 * k)});
    }
    // Fortress banners fluttering along the battlements.
    for (float x : {164.0f, 360.0f, 556.0f}) {
        float wave = std::sin(t * 5.0f + x * 0.03f) * 5.0f;
        DrawRectangleRec({x - 10, WALL_TOP + 6, 20, 34}, darken(th.accent, 0.35f));
        tri({x - 10, WALL_TOP + 40}, {x + 10, WALL_TOP + 40}, {x + wave, WALL_TOP + 54}, darken(th.accent, 0.35f));
        DrawRectangleRec({x - 7, WALL_TOP + 8, 14, 29}, th.accent);
        tri({x - 7, WALL_TOP + 37}, {x + 7, WALL_TOP + 37}, {x + wave * 0.8f, WALL_TOP + 48}, th.accent);
    }
    // Aegis Wall regenerating energy barrier!
    if (run.wall_shield > 0.0f && run.wall_shield_max > 0.0f) {
        float sr = std::clamp(run.wall_shield / run.wall_shield_max, 0.0f, 1.0f);
        float pulse = 0.7f + 0.3f * std::sin(t * 7.0f);
        BeginBlendMode(BLEND_ADDITIVE);
        DrawRectangleGradientV(0, static_cast<int>(WALL_TOP) - 28, VIRTUAL_W, 24, Color{90, 210, 255, 0},
                               Color{100, 225, 255, static_cast<unsigned char>(130 * sr * pulse)});
        line({0, WALL_TOP - 16}, {VIRTUAL_W, WALL_TOP - 16}, 4.5f,
             Color{150, 240, 255, static_cast<unsigned char>(210 * sr)});
        EndBlendMode();
    }
}

void draw_courtyard(const Theme& b) {
    DrawRectangle(0, static_cast<int>(WALL_BOTTOM), VIRTUAL_W, static_cast<int>(VIRTUAL_H - WALL_BOTTOM), b.court);
    Color seam = darken(b.court, 0.15f);
    for (int y = static_cast<int>(WALL_BOTTOM) + 18; y < VIRTUAL_H; y += 36) {
        auto fy = static_cast<float>(y);
        line({0.0f, fy}, {static_cast<float>(VIRTUAL_W), fy}, 1.0f, seam);
        for (int x = ((y / 36) % 2) * 36; x < VIRTUAL_W; x += 72) {
            auto fx = static_cast<float>(x);
            line({fx, fy}, {fx, fy + 36.0f}, 1.0f, seam);
        }
    }
}

// The wall breaks up brick by brick: each block falls after a delay that ripples out from
// the centre, tumbles, and leaves a growing heap of rubble.
void draw_wall_collapse(const Run& run, const Gfx& g) {
    const Theme& th = run.theme;
    float t = run.collapse_t;
    Color stone = mix(th.stone, Color{110, 70, 60, 255}, 0.35f);
    Rng rubble{777};
    float pile = std::min(1.0f, t / 1.2f);
    for (int i = 0; i < 40; ++i) {
        float x = rubble.uniform(-20, VIRTUAL_W + 20);
        float r = rubble.uniform(14, 30) * pile;
        if (r < 1.0f) continue;
        float y = WALL_BOTTOM - 8.0f + rubble.uniform(-10, 18);
        DrawPoly({x + 2, y + 4}, 6, r, rubble.uniform(0, 60), Color{0, 0, 0, 70});
        DrawPoly({x, y}, 6, r, rubble.uniform(0, 60), darken(stone, rubble.uniform(0.1f, 0.45f)));
    }
    constexpr float BW = 60.0f;
    constexpr float BH = 17.0f;
    for (int row = -1; row < 4; ++row) {
        float y0 = row < 0 ? WALL_TOP - 16.0f : WALL_TOP + 8.0f + static_cast<float>(row) * BH;
        float w = row < 0 ? 34.0f : BW;
        float h = row < 0 ? 22.0f : BH;
        float step = row < 0 ? 52.0f : BW;
        float start = row < 0 ? 4.0f : ((row % 2) ? -10.0f : 20.0f);
        for (float x = start; x < VIRTUAL_W; x += step) {
            Rng r{static_cast<uint64_t>((row + 2) * 1000 + static_cast<int>(x))};
            float centre = std::abs(x + w * 0.5f - VIRTUAL_W * 0.5f) / (VIRTUAL_W * 0.5f);
            float delay = centre * 0.5f + r.uniform(0.0f, 0.35f) + static_cast<float>(3 - row) * 0.05f;
            float ft = std::max(0.0f, t - delay);
            float dy = 0.5f * 1800.0f * ft * ft;
            float dx = r.uniform(-60, 60) * ft;
            float rot = r.uniform(-260, 260) * ft;
            float landed = WALL_BOTTOM + r.uniform(0, 70);
            Vec2 c{x + w * 0.5f + dx, y0 + h * 0.5f + dy};
            if (c.y > landed) c.y = landed;
            float fade = std::clamp(1.0f - (t - delay - 0.8f), 0.0f, 1.0f);
            if (fade <= 0.0f) continue;
            Color fill = with_alpha(row < 0 ? brighten(stone, 0.15f) : stone, fade);
            DrawRectanglePro({c.x, c.y, w, h}, {w * 0.5f, h * 0.5f}, rot, with_alpha(darken(stone, 0.45f), fade));
            DrawRectanglePro({c.x, c.y, w - 4, h - 4}, {(w - 4) * 0.5f, (h - 4) * 0.5f}, rot, fill);
        }
    }
    (void)g;
}

void draw_wall(const Run& run) {
    const Theme& b = run.theme;
    draw_courtyard(b);
    if (run.collapse_t >= 0.0f) return;

    float jolt = run.wall_jolt;
    Vec2 shake{std::sin(run.time * 70.0f) * jolt * 3.0f, std::cos(run.time * 53.0f) * jolt * 2.0f};
    rlPushMatrix();
    rlTranslatef(shake.x, shake.y, 0);

    Color stone = b.stone;
    float ratio = std::clamp(run.wall_hp / run.stats.wall_max, 0.0f, 1.0f);
    stone = mix(stone, Color{110, 70, 60, 255}, (1.0f - ratio) * 0.35f);
    int wt = wall_tier(run);
    // Biome-specific wall masonry & architectural styling!
    DrawRectangleGradientV(0, static_cast<int>(WALL_TOP), VIRTUAL_W, static_cast<int>(WALL_BOTTOM - WALL_TOP),
                           brighten(stone, 0.14f), darken(stone, 0.28f));
    if (b.biome == 4) {
        // Blighted Mire: vertical timber palisade logs with iron strapping.
        for (float x = 0; x < VIRTUAL_W; x += 26.0f) {
            Color log_c = (static_cast<int>(x / 26) % 2) ? darken(stone, 0.08f) : brighten(stone, 0.06f);
            DrawRectangleRec({x, WALL_TOP, 24.0f, WALL_BOTTOM - WALL_TOP}, log_c);
            DrawLineEx({x, WALL_TOP}, {x, WALL_BOTTOM}, 2.0f, darken(stone, 0.45f));
        }
        DrawRectangleRec({0, WALL_TOP + 16, VIRTUAL_W, 8}, Color{54, 58, 66, 255});
        DrawRectangleRec({0, WALL_BOTTOM - 22, VIRTUAL_W, 8}, Color{54, 58, 66, 255});
    } else {
        for (int row = 0; row < 4; ++row) {
            float y = WALL_TOP + 8.0f + static_cast<float>(row) * 17.0f;
            Color mortar = b.biome == 3 ? Color{210, 75, 25, 130} : darken(stone, 0.32f);
            DrawLineEx({0, y}, {VIRTUAL_W, y}, 2.0f, mortar);
            for (float x = (row % 2) ? 20.0f : 50.0f; x < VIRTUAL_W; x += 60.0f) {
                DrawLineEx({x, y}, {x, y + 17}, 2.0f, mortar);
            }
        }
        if (b.biome == 0) {
            // Verdant Frontier: timber parapet beam along the top rim.
            DrawRectangleRec({0, WALL_TOP + 2, VIRTUAL_W, 7}, Color{118, 82, 48, 255});
            DrawLineEx({0, WALL_TOP + 9}, {VIRTUAL_W, WALL_TOP + 9}, 2.0f, Color{64, 42, 24, 255});
        } else if (b.biome == 1) {
            // Scorched Badlands: desert gold sun-band inlay across the masonry.
            DrawRectangleRec({0, WALL_TOP + 34, VIRTUAL_W, 6}, Color{218, 168, 66, 180});
        } else if (b.biome == 5) {
            // Astral Citadel: gilded royal trim along top & bottom edges.
            DrawRectangleRec({0, WALL_TOP + 1, VIRTUAL_W, 5}, Color{215, 175, 85, 210});
            DrawRectangleRec({0, WALL_BOTTOM - 10, VIRTUAL_W, 4}, Color{185, 135, 255, 170});
        }
    }
    // Fortified defense wall upgrades: Tier 1+ steel armor band & front thorns spikes!
    if (wt >= 1) {
        Color plate = wt >= 2 ? Color{190, 170, 108, 255} : Color{118, 126, 142, 255};
        Color edge = darken(plate, 0.55f);
        DrawRectangleRec({0, WALL_TOP + 54, VIRTUAL_W, 12}, edge);
        DrawRectangleRec({0, WALL_TOP + 56, VIRTUAL_W, 8}, plate);
        for (float x = 14.0f; x < VIRTUAL_W; x += 36.0f) {
            DrawCircleV({x, WALL_TOP + 60}, 2.2f, edge);
        }
        // Front defensive spikes that reflect thorns damage to melee attackers!
        float sp_h = wt >= 2 ? 18.0f : 13.0f;
        Color sp_col = wt >= 2 ? Color{220, 238, 255, 255} : Color{176, 186, 202, 255};
        for (float x = 18.0f; x < VIRTUAL_W; x += 26.0f) {
            tri({x - 6.0f, WALL_TOP - 2.0f}, {x + 6.0f, WALL_TOP - 2.0f}, {x, WALL_TOP - 2.0f - sp_h},
                Color{32, 36, 46, 255});
            tri({x - 4.0f, WALL_TOP - 2.0f}, {x + 4.0f, WALL_TOP - 2.0f}, {x, WALL_TOP - 1.0f - sp_h * 0.88f}, sp_col);
        }
    }
    // Battlements break away one by one as the wall takes damage; shaped uniquely per biome!
    int index = 0;
    for (float x = 4; x < VIRTUAL_W; x += 52.0f, ++index) {
        float threshold = std::fmod(static_cast<float>(index) * 0.618f, 1.0f) * 0.85f;
        if (1.0f - ratio > threshold + 0.1f) {
            DrawRectangleRec({x + 4, WALL_TOP - 6.0f, 26.0f, 12.0f}, darken(stone, 0.3f));
            DrawPoly({x + 10, WALL_TOP - 4}, 5, 5, 20, darken(stone, 0.15f));
            continue;
        }
        Rectangle m{x, WALL_TOP - 16.0f, 34.0f, 22.0f};
        if (b.biome == 1) {
            // Sandstone dome merlons (crisp scalloped desert battlements!)
            Vector2 dome{m.x + m.width * 0.5f, m.y + 8.0f};
            DrawCircleV(dome, m.width * 0.44f + 2.0f, darken(stone, 0.38f));
            DrawCircleV(dome, m.width * 0.44f, brighten(stone, 0.20f));
            DrawRectangleRec({m.x, m.y + 8, m.width, m.height - 8}, brighten(stone, 0.14f));
            DrawRectangleLinesEx({m.x, m.y + 8, m.width, m.height - 8}, 2.0f, darken(stone, 0.35f));
            DrawCircleV({dome.x, dome.y - m.width * 0.44f}, 2.5f, Color{235, 190, 80, 255});
        } else if (b.biome == 2) {
            // Jagged ice-capped rampart merlons
            DrawRectangleRec(m, brighten(stone, 0.14f));
            tri({m.x + 2, m.y}, {m.x + m.width - 2, m.y}, {m.x + m.width * 0.5f, m.y - 10}, Color{185, 232, 255, 240});
            DrawRectangleLinesEx(m, 2.0f, darken(stone, 0.35f));
        } else if (b.biome == 3) {
            // Jagged volcanic obsidian teeth
            DrawRectangleRec(m, darken(stone, 0.1f));
            tri({m.x, m.y + 4}, {m.x + 12, m.y + 4}, {m.x + 6, m.y - 10}, Color{54, 42, 42, 255});
            tri({m.x + 22, m.y + 4}, {m.x + 34, m.y + 4}, {m.x + 28, m.y - 10}, Color{54, 42, 42, 255});
            DrawRectangleLinesEx(m, 2.0f, Color{220, 85, 30, 170});
        } else if (b.biome == 5) {
            // Enchanted Astral merlons with glowing crystal tips
            DrawRectangleRec(m, brighten(stone, 0.12f));
            DrawRectangleLinesEx(m, 2.0f, Color{205, 165, 90, 220});
            DrawPoly({m.x + m.width * 0.5f, m.y - 5}, 4, 6.5f, 0, Color{195, 145, 255, 235});
        } else if (b.biome == 6) {
            // Sunken Abyss: coral-crested seawall merlons
            DrawRectangleRec(m, brighten(stone, 0.10f));
            DrawRectangleLinesEx(m, 2.0f, Color{42, 92, 108, 220});
            tri({m.x + 8, m.y}, {m.x + m.width - 8, m.y}, {m.x + m.width * 0.5f, m.y - 11}, Color{80, 235, 225, 230});
        } else if (b.biome == 7) {
            // Iron Foundry: riveted brass-trimmed bunker shields
            DrawRectangleRec(m, Color{84, 86, 98, 255});
            DrawRectangleRec({m.x, m.y, m.width, 5}, Color{220, 165, 65, 240});
            DrawRectangleLinesEx(m, 2.0f, Color{34, 34, 42, 255});
        } else if (b.biome == 8) {
            // Necropolis: spiked wrought-iron crypt battlements
            DrawRectangleRec(m, darken(stone, 0.12f));
            DrawRectangleLinesEx(m, 2.0f, Color{115, 245, 195, 175});
            tri({m.x + 4, m.y}, {m.x + 14, m.y}, {m.x + 9, m.y - 12}, Color{48, 46, 60, 255});
            tri({m.x + m.width - 14, m.y}, {m.x + m.width - 4, m.y}, {m.x + m.width - 9, m.y - 12},
                Color{48, 46, 60, 255});
        } else if (b.biome == 9) {
            // Cosmic Rift: levitating prism crystal battlements
            DrawRectangleRec(m, darken(stone, 0.08f));
            DrawRectangleLinesEx(m, 2.0f, Color{235, 125, 255, 210});
            DrawPoly({m.x + m.width * 0.5f, m.y - 8}, 4, 7.5f, 0, Color{255, 210, 85, 245});
        } else {
            DrawRectangleRec(m, brighten(stone, 0.15f));
            DrawRectangleLinesEx(m, 2.0f, darken(stone, 0.35f));
        }
    }
    DrawRectangle(0, static_cast<int>(WALL_BOTTOM) - 6, VIRTUAL_W, 6, darken(stone, 0.45f));

    Rng crack{4242};
    int cracks = static_cast<int>((1.0f - ratio) * 18.0f);
    for (int k = 0; k < cracks; ++k) {
        Vec2 p{crack.uniform(20, VIRTUAL_W - 20), crack.uniform(WALL_TOP + 6, WALL_BOTTOM - 10)};
        for (int s = 0; s < 4; ++s) {
            Vec2 q = p + Vec2{crack.uniform(-18, 18), crack.uniform(4, 14)};
            line(p, q, 2.5f, Color{40, 30, 30, 200});
            p = q;
        }
    }
    // Below half health the wall burns with layered flickering flames along the battlements.
    int fires = ratio < 0.5f ? 1 + static_cast<int>((0.5f - ratio) * 10.0f) : 0;
    Rng fire_rng{99};
    BeginBlendMode(BLEND_ADDITIVE);
    for (int k = 0; k < fires; ++k) {
        Vec2 p{fire_rng.uniform(38, VIRTUAL_W - 38), WALL_TOP + fire_rng.uniform(-2, 8)};
        float flick = 0.78f + 0.22f * std::sin(run.time * (11.0f + static_cast<float>(k)) + static_cast<float>(k));
        float sway = std::sin(run.time * 8.0f + static_cast<float>(k) * 2.1f) * 4.5f;
        DrawCircleV({p.x, p.y - 4.0f}, 18.0f * flick, Color{255, 75, 18, 85});
        tri({p.x - 11.0f * flick, p.y + 3.0f}, {p.x + 11.0f * flick, p.y + 3.0f}, {p.x + sway, p.y - 28.0f * flick},
            Color{255, 92, 22, 165});
        tri({p.x - 6.5f * flick, p.y + 2.0f}, {p.x + 6.5f * flick, p.y + 2.0f},
            {p.x + sway * 0.7f, p.y - 19.0f * flick}, Color{255, 198, 65, 210});
        DrawCircleV({p.x, p.y - 4.0f * flick}, 4.5f * flick, Color{255, 245, 185, 220});
    }
    EndBlendMode();
    draw_wall_weather(run);
    if (run.wall_flash > 0.0f) {
        DrawRectangle(0, static_cast<int>(WALL_TOP) - 16, VIRTUAL_W, static_cast<int>(WALL_BOTTOM - WALL_TOP) + 16,
                      Color{255, 80, 60, static_cast<unsigned char>(run.wall_flash / 0.12f * 70)});
    }
    rlPopMatrix();
}

// The mastered forms. Each has its own silhouette so a glance along the wall tells the build.
void draw_mastery(const Gfx& g, TurretType type, int spec, bool apex, Vec2 p, float aim, float recoil, float time,
                  float charge) {
    Color col = turret_def(type).color;
    Color metal = apex ? Color{232, 184, 78, 255} : Color{104, 110, 128, 255};
    Vec2 d{std::cos(aim), std::sin(aim)}, n{-d.y, d.x};
    Vec2 c = p - d * (recoil * 7.0f);
    Ink ink{g, Color{18, 16, 26, 255}, 2.2f};
    auto at = [&](float along, float side) { return c + d * along + n * side; };
    auto turn = [](float a, float r) { return Vec2{std::cos(a), std::sin(a)} * r; };
    bool first = spec == 1;
    switch (type) {
    case TurretType::Cannon:
        if (first) {
            ink.stick(at(-4, 0), at(23, 0), 27, darken(metal, 0.2f));
            ink.blob(at(27, 0), 17, 17, metal);
            disc(g, at(28, 0), 11, Color{20, 16, 22, 255});
            disc(g, at(28, 0), 8, with_alpha(col, 0.35f + 0.65f * charge));
            for (float s : {-1.0f, 1.0f}) ink.stick(at(-15, s * 19), at(9, s * 19), 7, col);
        } else {
            for (int k = 0; k < 5; ++k) {
                float a = time * 13.0f + static_cast<float>(k) * PI * 0.4f;
                float side = std::cos(a) * 8.0f;
                ink.stick(at(6, side), at(38, side), 3.6f,
                          std::sin(a) > 0 ? brighten(metal, 0.25f) : darken(metal, 0.25f));
            }
            ink.stick(at(28, -11), at(28, 11), 5, col);
            ink.blob(at(-4, 0), 17, 17, darken(col, 0.2f));
            ink.stick(at(-9, 21), at(7, 21), 11, Color{120, 96, 56, 255});
        }
        disc(g, at(-5, 0), 7, brighten(col, 0.3f));
        break;
    case TurretType::Tesla: {
        int orbs = first ? 3 : 1;
        ink.blob(p, 20, 20, metal);
        for (int k = 0; k < orbs; ++k) {
            Vec2 o = first ? p + turn(time * 1.6f + static_cast<float>(k) * PI * 2 / 3, 19) + Vec2{0, -14}
                           : p + TESLA_ORB + Vec2{0, -8};
            ink.stick(p, o, first ? 4.0f : 11.0f, Color{208, 130, 66, 255});
            float r = first ? 7.0f : 14.0f + 2.0f * std::sin(time * 9.0f);
            glow(g, o, r * 3.2f, Color{130, 205, 255, 210});
            disc(g, o, r, Color{170, 225, 255, 255});
            disc(g, o, r * 0.55f, WHITE);
            Rng arc{static_cast<uint64_t>(time * 20.0f) + static_cast<uint64_t>(k) * 13 + 5};
            for (int q = 0; q < 3; ++q) {
                Vec2 end = o + turn(arc.uniform(0, 2 * PI), r + 13.0f);
                Vec2 mid = (o + end) * 0.5f + Vec2{arc.uniform(-5, 5), arc.uniform(-5, 5)};
                line(o, mid, 2.2f, Color{220, 244, 255, 230});
                line(mid, end, 1.6f, Color{190, 230, 255, 190});
            }
        }
        break;
    }
    case TurretType::Flamer:
        if (first) {
            for (float s : {-1.0f, 1.0f}) {
                ink.spike(at(8, s * 7), at(-11, s * 24), 5, Color{240, 220, 178, 255});
                ink.spike(at(14, s * 6), at(41, s * 5), 6, metal);
            }
            ink.stick(at(-12, 0), at(17, 0), 19, Color{172, 54, 38, 255});
            for (float s : {-1.0f, 1.0f}) {
                disc(g, at(14, s * 5.5f), 4.6f, ink.line_col);
                disc(g, at(14, s * 5.5f), 3.2f, Color{255, 230, 90, 255});
            }
            glow(g, at(35, 0), 15 + 4 * std::sin(time * 28.0f), Color{255, 150, 50, 240});
        } else {
            ink.blob(p, 25, 25, Color{70, 62, 66, 255});
            float heat = 0.75f + 0.25f * std::sin(time * 9.0f);
            glow(g, p, 44 * heat, Color{255, 120, 30, 230});
            disc(g, p, 17, Color{255, static_cast<unsigned char>(130 * heat + 30), 40, 255});
            disc(g, p, 9, Color{255, 236, 150, 255});
            for (int k = -2; k <= 2; ++k)
                line(p + Vec2{static_cast<float>(k) * 7.5f, -17}, p + Vec2{static_cast<float>(k) * 7.5f, 17}, 3.4f,
                     Color{30, 24, 30, 255});
            for (int k = 0; k < 6; ++k) ink.blob(p + turn(static_cast<float>(k) * PI / 3, 25), 4, 4, metal);
        }
        break;
    case TurretType::Laser:
        if (first) {
            for (int k = -1; k <= 1; ++k) {
                Vec2 e = c + turn(aim + static_cast<float>(k) * 0.42f, 36);
                ink.stick(c, e, 6, metal);
                glow(g, e, 9 + 12 * charge, with_alpha(col, 0.35f + 0.6f * charge));
                disc(g, e, 5, brighten(col, 0.35f));
            }
            fill_ngon(c, 3, 23, aim * RAD2DEG, ink.line_col);
            fill_ngon(c, 3, 18, aim * RAD2DEG, Color{222, 244, 255, 255});
            fill_ngon(c, 3, 10, aim * RAD2DEG, col);
        } else {
            for (float s : {-1.0f, 1.0f}) ink.stick(at(-13, s * 7), at(50, s * 5), 5.5f, metal);
            line(at(-8, 0), at(50, 0), 2.5f + 4.0f * charge, with_alpha(brighten(col, 0.4f), 0.35f + 0.65f * charge));
            for (int k = 0; k < 3; ++k)
                ink.stick(at(8 + static_cast<float>(k) * 13, -10), at(8 + static_cast<float>(k) * 13, 10), 3.5f, col);
            glow(g, at(52, 0), 8 + 16 * charge, with_alpha(col, charge));
            ink.blob(at(-9, 0), 13, 13, darken(col, 0.25f));
            disc(g, at(-9, 0), 6, WHITE);
        }
        break;
    case TurretType::Frost: {
        Color ice{170, 238, 255, 255};
        if (first) {
            for (int k = 0; k < 6; ++k) {
                float a = time * 1.1f + static_cast<float>(k) * PI / 3;
                ink.spike(p + turn(a, 12), p + turn(a, 34), 6, k % 2 ? ice : Color{96, 176, 226, 255});
            }
            glow(g, p, 36, Color{170, 240, 255, 190});
            ink.blob(p, 14, 14, Color{84, 160, 206, 255});
            disc(g, p, 7 + std::sin(time * 6.0f), WHITE);
        } else {
            for (int k = -1; k <= 1; ++k)
                ink.spike(at(14, static_cast<float>(k) * 9),
                          at(42 - 7 * std::abs(static_cast<float>(k)), static_cast<float>(k) * 15), 6,
                          k == 0 ? WHITE : ice);
            ink.stick(at(-10, 0), at(22, 0), 15, Color{70, 126, 168, 255});
            glow(g, at(24, 0), 20, Color{170, 240, 255, 170});
            ink.blob(at(-8, 0), 14, 14, metal);
            disc(g, at(-8, 0), 7, ice);
        }
        break;
    }
    case TurretType::Missile:
        if (first) {
            ink.plate(at(-19, -23), at(-19, 23), at(21, 23), at(21, -23), darken(metal, 0.25f));
            for (int row = 0; row < 3; ++row)
                for (int k = 0; k < 3; ++k) {
                    Vec2 q = at(-10 + static_cast<float>(row) * 12, static_cast<float>(k - 1) * 13);
                    disc(g, q, 5.6f, ink.line_col);
                    disc(g, q, 4.0f, col);
                    disc(g, q + d * 1.4f, 1.6f, Color{255, 232, 180, 255});
                }
        } else {
            for (float s : {-1.0f, 1.0f}) ink.stick(at(-18, s * 15), at(15, s * 15), 7, metal);
            glow(g, at(-22, 0), 20, with_alpha(Color{255, 170, 60, 255}, 0.4f + 0.5f * charge));
            for (float s : {-1.0f, 1.0f}) ink.spike(at(-9, s * 7), at(-23, s * 20), 6, col);
            ink.stick(at(-13, 0), at(20, 0), 19, Color{232, 234, 240, 255});
            ink.spike(at(23, 0), at(45, 0), 10, col);
            line(at(5, -9.5f), at(5, 9.5f), 5, Color{250, 204, 50, 255});
        }
        break;
    case TurretType::None:
    case TurretType::Count:
        break;
    }
}

void draw_turret(const Gfx& g, TurretType type, int level, Vec2 p, float aim, float recoil, float time, float charge,
                 int spec) {
    Color stone = level >= 5   ? Color{168, 152, 114, 255}
                  : level >= 3 ? Color{138, 138, 146, 255}
                               : Color{128, 124, 118, 255};
    Color steel{92, 96, 108, 255};
    Color black{22, 22, 28, 255};
    const auto& def = turret_def(type);
    if (level >= 5) {
        glow(g, p, 48.0f + 5.0f * std::sin(time * 5.0f), with_alpha(def.color, 0.38f));
    }
    fill_ngon((p + Vec2{0, 5}), 8, 33, 22.5f, Color{0, 0, 0, 90});
    fill_ngon(p, 8, 33, 22.5f, level >= 5 ? Color{210, 165, 50, 255} : darken(stone, 0.5f));
    fill_ngon(p, 8, 30, 22.5f, stone);
    fill_ngon(p, 8, 23, 22.5f, darken(stone, 0.2f));
    if (level >= 3) ring(g, p, 29.0f, with_alpha(def.color, level >= 5 ? 0.75f : 0.4f));
    for (int k = 0; k < 8; ++k) {
        float a = static_cast<float>(k) * PI / 4.0f + PI / 8.0f;
        disc(g, p + Vec2{std::cos(a), std::sin(a)} * 26.5f, 2.2f,
             level >= 5 ? Color{255, 215, 80, 255} : darken(stone, 0.55f));
    }
    Vec2 d{std::cos(aim), std::sin(aim)};
    Vec2 n{-d.y, d.x};
    Vec2 c = p - d * (recoil * 6.0f);
    auto barrel = [&](Vec2 from, float len, float w, Color col) {
        Vec2 to = from + d * len;
        line(from, to + d * 1.8f, w + 3.6f, black);
        line(from, to, w, col);
        line(from + n * (w * 0.22f), to + n * (w * 0.22f), std::max(1.0f, w * 0.22f), Color{255, 255, 255, 70});
    };
    if (level == 2) {
        for (int k = 0; k < 4; ++k) {
            Vec2 q{std::cos(static_cast<float>(k) * PI / 2 + PI / 4),
                   std::sin(static_cast<float>(k) * PI / 2 + PI / 4)};
            line(p + q * 21.0f, p + q * 31.0f, 9.0f, black);
            line(p + q * 22.0f, p + q * 30.0f, 6.0f, def.color);
        }
    }
    if (spec > 0) {
        draw_mastery(g, type, spec, level >= 5, p, aim, recoil, time, charge);
        return;
    }
    switch (type) {
    case TurretType::Cannon: {
        int barrels = level >= 3 ? 2 : 1;
        for (int k = 0; k < barrels; ++k) {
            float off = barrels == 1 ? 0.0f : (k == 0 ? -6.5f : 6.5f);
            Vec2 from = c + n * off;
            barrel(from, TURRET_BARREL + (level >= 5 ? 4.0f : 0.0f), barrels == 1 ? 9.5f : 7.0f, steel);
            Vec2 tip = from + d * (TURRET_BARREL - 3.0f + (level >= 5 ? 4.0f : 0.0f));
            line(tip, tip + d * 5.0f, barrels == 1 ? 14.0f : 12.0f, black);
            line(tip, tip + d * 5.0f, barrels == 1 ? 11.0f : 9.0f,
                 level >= 5 ? Color{225, 180, 70, 255} : darken(steel, 0.2f));
        }
        disc(g, c, 20, black);
        disc(g, c, 18, darken(def.color, 0.15f));
        disc(g, c + d * 3.0f, 12, def.color);
        if (level >= 5) ring(g, c, 15.5f, Color{255, 220, 85, 240});
        disc(g, c - d * 8.0f, 6, darken(def.color, 0.45f));
        disc(g, c + Vec2{-5, -5}, 4.5f, Color{255, 255, 255, 70});
        break;
    }
    case TurretType::Tesla: {
        Color copper = level >= 5 ? Color{236, 194, 72, 255} : Color{208, 128, 64, 255};
        disc(g, p, 19, black);
        disc(g, p, 17, steel);
        if (level >= 3) {
            for (int side = -1; side <= 1; side += 2) {
                Vec2 rod = p + Vec2{static_cast<float>(side) * 19.0f, -6.0f};
                line(p + Vec2{static_cast<float>(side) * 15.0f, 6.0f}, rod, 4.5f, black);
                line(p + Vec2{static_cast<float>(side) * 15.0f, 6.0f}, rod, 2.5f, copper);
                disc(g, rod, 3.8f, Color{165, 232, 255, 255});
            }
        }
        for (int r = 0; r < 4; ++r) {
            Vec2 q = p + Vec2{0, -static_cast<float>(r) * 4.5f};
            float rr = 13.0f - static_cast<float>(r) * 2.2f;
            disc(g, q, rr + 1.5f, darken(copper, 0.5f));
            disc(g, q, rr, r % 2 ? copper : brighten(copper, 0.15f));
        }
        Vec2 orb = p + TESLA_ORB;
        float k = 0.6f + 0.4f * std::sin(time * 14.0f);
        glow(g, orb, (level >= 5 ? 34.0f : 26.0f) * k + 10.0f, Color{140, 215, 255, 220});
        disc(g, orb, level >= 5 ? 9.0f : 7.5f, Color{170, 225, 255, 255});
        disc(g, orb, 4.8f, WHITE);
        Rng arc{static_cast<uint64_t>(time * 20.0f) + 7};
        int arcs = level >= 5 ? 4 : 3;
        for (int a = 0; a < arcs; ++a) {
            float ang = arc.uniform(0, 2 * PI);
            Vec2 mid = orb + Vec2{std::cos(ang), std::sin(ang)} * 11.0f + Vec2{arc.uniform(-3, 3), arc.uniform(-3, 3)};
            Vec2 end = orb + Vec2{std::cos(ang), std::sin(ang)} * (level >= 5 ? 25.0f : 21.0f);
            line(orb, mid, 2.0f, Color{210, 240, 255, 230});
            line(mid, end, 1.5f, Color{210, 240, 255, 180});
        }
        break;
    }
    case TurretType::Flamer: {
        Vec2 tank = c - d * 14.0f;
        line(tank - n * 10.0f, tank + n * 10.0f, 15.0f, black);
        line(tank - n * 9.0f, tank + n * 9.0f, 12.0f, level >= 5 ? Color{255, 110, 40, 255} : def.color);
        line(tank - n * 9.0f + d * 2.0f, tank + n * 9.0f + d * 2.0f, 3.0f, Color{255, 220, 170, 120});
        barrel(c, TURRET_BARREL - 5.0f, level >= 3 ? 12.0f : 10.0f, steel);
        Vec2 tip = c + d * (TURRET_BARREL - 5.0f);
        line(tip, tip + d * 6.0f, level >= 3 ? 18.0f : 15.0f, black);
        line(tip, tip + d * 6.0f, level >= 3 ? 14.0f : 12.0f,
             level >= 5 ? Color{225, 170, 60, 255} : darken(steel, 0.25f));
        float k = 0.7f + 0.3f * std::sin(time * 30.0f);
        glow(g, c + d * (TURRET_BARREL + 1.0f), (level >= 5 ? 15.0f : 10.0f) * k, Color{255, 150, 50, 235});
        disc(g, c, 15, black);
        disc(g, c, 13, Color{100, 96, 90, 255});
        if (level >= 3) ring(g, c, 10.0f, Color{255, 165, 55, 200});
        disc(g, c + Vec2{-4, -4}, 3.5f, Color{255, 255, 255, 60});
        break;
    }
    case TurretType::Laser: {
        for (int k = -1; k <= 1; k += 2)
            barrel(c + n * (static_cast<float>(k) * 7.0f), TURRET_BARREL + (level >= 5 ? 5.0f : 2.0f),
                   level >= 3 ? 5.5f : 4.5f, level >= 5 ? Color{155, 145, 175, 255} : steel);
        if (level >= 3) {
            for (int r = 1; r <= 2; ++r) {
                Vec2 m = c + d * (10.0f + static_cast<float>(r) * 8.0f);
                line(m - n * 9.5f, m + n * 9.5f, 3.0f, with_alpha(def.color, 0.85f));
            }
        }
        float glow_k = std::clamp(charge, 0.0f, 1.0f);
        line(c, c + d * TURRET_BARREL, level >= 5 ? 5.0f : 3.5f, with_alpha(def.color, 0.4f + 0.6f * glow_k));
        glow(g, c + d * TURRET_BARREL, 6.0f + 13.0f * glow_k, with_alpha(def.color, glow_k));
        fill_ngon(c, 6, 18, aim * RAD2DEG, black);
        fill_ngon(c, 6, 16, aim * RAD2DEG, level >= 5 ? Color{220, 170, 75, 255} : darken(def.color, 0.3f));
        disc(g, c, 10, def.color);
        disc(g, c, 5.0f, Color{255, 235, 245, 255});
        break;
    }
    case TurretType::Frost: {
        // Cryo Nova mortar: crystalline dome with rotating frost collar & Lv5 orbiting ice crystals!
        barrel(c, TURRET_BARREL - 4.0f, level >= 3 ? 13.0f : 11.0f, Color{106, 158, 192, 255});
        Vec2 tip = c + d * (TURRET_BARREL - 4.0f);
        disc(g, tip, 8.0f, black);
        disc(g, tip, 5.8f, Color{165, 240, 255, 255});
        fill_ngon(c, 6, 20, time * 25.0f, black);
        fill_ngon(c, 6, 18, time * 25.0f, level >= 5 ? Color{110, 195, 240, 255} : Color{72, 148, 192, 255});
        fill_ngon(c, 6, 12, -time * 40.0f, Color{165, 238, 255, 255});
        if (level >= 3) {
            for (int k = 0; k < (level >= 5 ? 4 : 2); ++k) {
                float a = time * 2.5f + static_cast<float>(k) * (2.0f * PI / static_cast<float>(level >= 5 ? 4 : 2));
                fill_ngon((c + Vec2{std::cos(a), std::sin(a)} * 22.0f), 4, 5.0f, a * RAD2DEG,
                          Color{205, 248, 255, 240});
            }
        }
        glow(g, c, 18.0f + 5.0f * std::sin(time * 8.0f), Color{150, 238, 255, 195});
        disc(g, c, 5.8f, WHITE);
        break;
    }
    case TurretType::Missile: {
        // Armored Homing Missile Pod: twin tubes (Lv1) -> quad rack + radar (Lv3) -> 6-tube gold siege pod (Lv5)!
        int tubes = level >= 5 ? 3 : level >= 3 ? 2 : 2;
        float pod_w = level >= 5 ? 24.0f : level >= 3 ? 20.0f : 16.0f;
        Vec2 back = c - d * 12.0f;
        Vec2 front = c + d * (TURRET_BARREL - 6.0f);
        line(back, front, pod_w + 6.0f, black);
        line(back, front, pod_w + 2.0f, level >= 5 ? Color{210, 155, 58, 255} : Color{86, 88, 98, 255});
        line(back + d * 4.0f, front - d * 3.0f, pod_w - 4.0f, Color{52, 54, 62, 255});
        // Warheads seated in the mouth of the pod.
        Ink pen{g, black, 1.8f};
        line(back - d * 1.6f, back, pod_w + 6.0f, black);
        for (int k = 0; k < tubes; ++k) {
            float off = tubes == 2 ? (k == 0 ? -4.6f : 4.6f) : (static_cast<float>(k - 1) * 7.2f);
            pen.spike(front + n * off - d * 1.0f, front + n * off + d * 9.0f, 3.4f, Color{255, 82, 58, 255});
        }
        line(front - d * 3.0f, front, pod_w + 6.0f, black);
        line(front - d * 2.0f, front - d * 0.6f, pod_w + 2.0f, Color{132, 136, 150, 255});
        // Central laser-lock radar sensor!
        disc(g, c - d * 3.0f, 9.0f, black);
        disc(g, c - d * 3.0f, 7.2f, darken(def.color, 0.25f));
        float pulse = 0.6f + 0.4f * std::sin(time * 10.0f);
        glow(g, c - d * 3.0f, (level >= 5 ? 16.0f : 11.0f) * pulse, Color{255, 110, 70, 210});
        disc(g, c - d * 3.0f, 3.5f, Color{255, 235, 185, 255});
        break;
    }
    case TurretType::None:
    case TurretType::Count:
        break;
    }
}

void draw_turrets(Game& game, const Run& run) {
    const auto& g = game.gfx;
    // Linked neighbours share a live conduit along the wall.
    for (int s = 0; s + 1 < TURRET_SLOTS; ++s) {
        Link l = slot_link(run, s);
        if (l == Link::None) continue;
        Color c = link_def(l).color;
        Vec2 a{TURRET_SLOT_X[s] + 38, TURRET_Y + 8}, b{TURRET_SLOT_X[s + 1] - 38, TURRET_Y + 8};
        line(a, b, 11, Color{14, 12, 22, 255});
        line(a, b, 6, darken(c, 0.35f));
        line(a, b, 2.5f, brighten(c, 0.35f));
        for (int k = 0; k < 3; ++k) {
            float f = std::fmod(game.time * 0.9f + static_cast<float>(k) / 3.0f, 1.0f);
            glow(g, a + (b - a) * f, 13, c);
            disc(g, a + (b - a) * f, 3.5f, WHITE);
        }
    }
    for (int s = 0; s < TURRET_SLOTS; ++s) {
        const auto& t = run.turrets[static_cast<size_t>(s)];
        Vec2 p{TURRET_SLOT_X[s], TURRET_Y};
        bool selected = run.build_slot == s;
        if (selected) {
            TurretType preview_type =
                t.type != TurretType::None
                    ? t.type
                    : TURRET_DISPLAY_ORDER[static_cast<size_t>(std::clamp(run.build_focus, 0, TURRET_KINDS - 1))];
            float rng = turret_def(preview_type).range;
            Color rc = turret_def(preview_type).color;
            DrawCircleV(p.to_raylib(), rng, with_alpha(rc, 0.12f));
            DrawCircleLinesV(p.to_raylib(), rng + 1.5f, Color{10, 12, 24, 110});
            DrawCircleLinesV(p.to_raylib(), rng, with_alpha(rc, 0.72f));
        }
        if (t.type == TurretType::None) {
            int cheapest = turret_upgrade_cost(TURRET_DEFS[0].type, 0, run.turret_cost_mult);
            bool afford = run.coins >= cheapest;
            float pulse = afford ? 0.5f + 0.5f * std::sin(game.time * 5.0f) : 0.0f;
            Color c = afford ? Color{255, 220, 90, 255} : Color{210, 210, 210, 150};
            if (afford) glow(g, p, 60, Color{255, 220, 90, static_cast<unsigned char>(40 + pulse * 50)});
            fill_ngon(p, 8, 29, 22.5f, Color{20, 20, 30, 150});
            ring(g, p, 31 + pulse * 3, c);
            line(p - Vec2{11, 0}, p + Vec2{11, 0}, 5, c);
            line(p - Vec2{0, 11}, p + Vec2{0, 11}, 5, c);
        } else {
            float interval =
                turret_interval(t.type, t.level) * (t.spec > 0 ? turret_spec(t.type, t.spec).interval_mult : 1.0f);
            float ready = 1.0f - std::clamp(t.cooldown / interval, 0.0f, 1.0f);
            Color tc = turret_def(t.type).color;
            if (t.ult_flash > 0.0f)
                glow(g, p, 150.0f * t.ult_flash + 40.0f, with_alpha(tc, std::min(1.0f, t.ult_flash * 2.0f)));
            if (t.overdrive_t > 0.0f) glow(g, p, 62.0f + 6.0f * std::sin(game.time * 14.0f), Color{255, 130, 40, 170});
            DrawRing(p.to_raylib(), 34, 41, 0, 360, 40, Color{12, 10, 20, 210});
            DrawRing(p.to_raylib(), 35.5f, 39.5f, -90, -90 + 360 * t.charge, 40,
                     t.charge >= 1.0f ? Color{255, 236, 150, 255} : tc);
            draw_turret(g, t.type, t.level, p, t.aim, t.recoil, game.time + static_cast<float>(s), ready, t.spec);
            for (int l = 0; l < t.level; ++l) {
                float x = p.x - static_cast<float>(t.level - 1) * 7.0f + static_cast<float>(l) * 14.0f;
                star_shape(g, {x, p.y + 41}, 7.5f, Color{30, 22, 8, 255});
                star_shape(g, {x, p.y + 41}, 5.5f, Color{255, 205, 60, 255});
            }
            if (t.jam_timer > 0.0f) {
                float flick = 0.55f + 0.45f * std::sin(game.time * 22.0f + static_cast<float>(s));
                ring(g, p, 36.0f + 3.0f * flick, Color{95, 235, 255, static_cast<unsigned char>(210 * flick)});
                disc(g, p, 24.0f, Color{15, 35, 55, 145});
                text(g, "EMP", p + Vec2{0, -1}, 16, Color{150, 245, 255, 255}, Align::Center, true);
            }
        }
        if (selected) ring(g, p, 44 + std::sin(game.time * 8) * 2, Color{255, 255, 255, 230});
    }
}

void draw_op(Vec2 c, char op, float size, Color col) {
    float t = size * 0.2f;
    float h = size * 0.38f;
    Color edge{20, 16, 30, col.a};
    std::pair<Vec2, Vec2> bars[2];
    Vec2 dots[2];
    int bar_n = 0;
    int dot_n = 0;
    switch (op) {
    case '+':
        bars[bar_n++] = {c - Vec2{h, 0}, c + Vec2{h, 0}};
        bars[bar_n++] = {c - Vec2{0, h}, c + Vec2{0, h}};
        break;
    case '-':
        bars[bar_n++] = {c - Vec2{h, 0}, c + Vec2{h, 0}};
        break;
    case 'x':
        bars[bar_n++] = {c - Vec2{h * 0.8f, h * 0.8f}, c + Vec2{h * 0.8f, h * 0.8f}};
        bars[bar_n++] = {c - Vec2{h * 0.8f, -h * 0.8f}, c + Vec2{h * 0.8f, -h * 0.8f}};
        break;
    case '/':
        bars[bar_n++] = {c - Vec2{h, 0}, c + Vec2{h, 0}};
        dots[dot_n++] = c - Vec2{0, h * 0.75f};
        dots[dot_n++] = c + Vec2{0, h * 0.75f};
        break;
    default:
        break;
    }
    for (int i = 0; i < bar_n; ++i) line(bars[i].first, bars[i].second, t + 4.0f, edge);
    for (int i = 0; i < dot_n; ++i) DrawCircleV(dots[i].to_raylib(), t * 0.75f + 2.0f, edge);
    for (int i = 0; i < bar_n; ++i) line(bars[i].first, bars[i].second, t, col);
    for (int i = 0; i < dot_n; ++i) DrawCircleV(dots[i].to_raylib(), t * 0.75f, col);
}

// Two pylons with a charged curtain between them. The strip along the foot is the charge: one
// segment per step, so how much is left to earn reads at a glance.
void draw_gate(Game& game, const Gate& gate) {
    const auto& g = game.gfx;
    const auto& st = gate.state;
    bool good = st.good(), purified = st.cursed && good;
    Color base = !good                      ? Color{226, 44, 66, 255}
                 : purified                 ? Color{255, 184, 54, 255}
                 : st.kind == GateKind::Add ? Color{54, 156, 255, 255}
                                            : Color{44, 196, 142, 255};
    float half = gate.w * 0.5f, t = game.time;
    float top = gate.y - GATE_H * 0.5f, foot = gate.y + GATE_H * 0.5f;
    float inner = half - 14.0f;
    glow(g, {gate.x, gate.y}, gate.w * 0.62f, with_alpha(base, st.maxed() ? 0.5f + 0.1f * std::sin(t * 6.0f) : 0.24f));
    ellipse(g, {gate.x, foot + 8}, half + 6, 9, Color{0, 0, 0, 90});

    DrawRectangleGradientV(static_cast<int>(gate.x - inner), static_cast<int>(top), static_cast<int>(inner * 2),
                           static_cast<int>(GATE_H), with_alpha(darken(base, 0.45f), 0.62f),
                           with_alpha(darken(base, 0.15f), 0.86f));
    begin_scissor(gate.x - inner, top, inner * 2, GATE_H);
    for (int k = 0; k < 9; ++k) {
        float x = gate.x - inner + (static_cast<float>(k) + 0.5f) * inner * 2.0f / 9.0f +
                  std::sin(t * 1.3f + static_cast<float>(k)) * 5.0f;
        float travel = std::fmod(t * 70.0f + static_cast<float>(k * 37), GATE_H + 40.0f);
        float y = good ? foot + 20.0f - travel : top - 20.0f + travel;
        line({x, y - 13}, {x, y + 13}, 4.0f, with_alpha(brighten(base, 0.5f), 0.34f));
    }
    if (gate.hit_flash > 0.0f) DrawRectangleRec({gate.x - inner, top, inner * 2, GATE_H}, Color{255, 255, 255, 36});
    EndScissorMode();
    line({gate.x - inner, top}, {gate.x + inner, top}, 5, darken(base, 0.55f));
    line({gate.x - inner, top}, {gate.x + inner, top}, 2.5f, brighten(base, 0.5f));
    if (!good) {
        for (int k = 0; k < 7; ++k) {
            float x = gate.x - inner + (static_cast<float>(k) + 0.5f) * inner * 2.0f / 7.0f;
            float tall = 11.0f + 4.0f * static_cast<float>(k % 2);
            tri({x - 6, top}, {x + 6, top}, {x, top - tall}, Color{44, 10, 22, 255});
            tri({x - 3, top}, {x + 3, top}, {x, top - tall + 4}, Color{168, 34, 50, 255});
        }
    }
    for (float s : {-1.0f, 1.0f}) {
        float x = gate.x + s * (half - 8.0f);
        DrawRectangleRec({x - 11, top - 12, 22, GATE_H + 18}, Color{16, 14, 24, 255});
        DrawRectangleRec({x - 8, top - 9, 16, GATE_H + 12}, Color{82, 86, 106, 255});
        DrawRectangleRec({x - 8, top - 9, 5, GATE_H + 12}, Color{132, 138, 160, 255});
        DrawRectangleRec({x - 13, foot - 2, 26, 10}, Color{16, 14, 24, 255});
        DrawRectangleRec({x - 11, foot, 22, 6}, Color{104, 108, 128, 255});
        glow(g, {x, top - 14}, 20, with_alpha(base, 0.8f));
        disc(g, {x, top - 14}, 9, Color{16, 14, 24, 255});
        disc(g, {x, top - 14}, 6.5f, brighten(base, 0.25f));
        disc(g, {x - 2, top - 16}, 2.2f, WHITE);
    }

    Icon mark = st.kind == GateKind::Rate     ? Icon::Fast
                : st.kind == GateKind::Power  ? Icon::Bullet
                : st.kind == GateKind::Crit   ? Icon::Target
                : st.kind == GateKind::Turret ? Icon::Turret
                                              : Icon::Squad;
    int v = st.value();
    std::string num = st.kind == GateKind::Mul && v == 100
                          ? std::string("x2")
                          : std::format("{}{}{}", v > 0 ? "+" : "-", std::abs(v), st.kind == GateKind::Add ? "" : "%");
    float size = (gate.w < 200.0f ? 32.0f : 38.0f) * (1.0f + gate.pulse * 0.22f);
    float tw = text_width(g, num, size), total = tw + 40.0f, y = gate.y - 7.0f;
    ui::icon(g, mark, {gate.x - total * 0.5f + 15.0f, y}, 15.0f, WHITE, t);
    text(g, num, {gate.x + 20.0f, y + 1.0f}, size, WHITE);

    int steps = GATE_LEVELS - 1;
    float sw = (inner * 2 - 16.0f) / static_cast<float>(steps);
    for (int k = 0; k < steps; ++k) {
        Rectangle seg{gate.x - inner + 8.0f + static_cast<float>(k) * sw + 2.0f, foot - 15.0f, sw - 4.0f, 9.0f};
        DrawRectangleRec({seg.x - 2, seg.y - 2, seg.width + 4, seg.height + 4}, Color{12, 10, 20, 230});
        float fill = k < st.level ? 1.0f : k == st.level ? st.charge : 0.0f;
        bool prize = st.ladder[static_cast<size_t>(k) + 1] > 0;
        Color c = !prize ? Color{255, 120, 80, 255} : st.cursed ? Color{255, 212, 84, 255} : Color{190, 244, 255, 255};
        DrawRectangleRec(seg, with_alpha(c, 0.18f));
        DrawRectangleRec({seg.x, seg.y, seg.width * fill, seg.height}, c);
    }
}

void draw_prism(Game& game, const Prism& p) {
    static constexpr std::array<std::pair<Icon, Color>, static_cast<size_t>(PrismKind::Count)> looks{{
        {Icon::Line, {120, 220, 255, 255}},
        {Icon::Flame, {255, 138, 56, 255}},
        {Icon::Gem, {170, 236, 255, 255}},
        {Icon::Arrow, {255, 96, 170, 255}},
        {Icon::Target, {150, 255, 130, 255}},
    }};
    const auto& g = game.gfx;
    auto [mark, col] = looks[static_cast<size_t>(p.kind)];
    float a = std::min({1.0f, p.t * 3.0f, (p.life - p.t) * 1.2f});
    if (a <= 0.0f) return;
    float half = p.w * 0.5f * std::min(1.0f, a * 1.2f), y = p.pos.y + std::sin(p.t * 2.4f + p.seed) * 3.0f;
    ellipse(g, {p.pos.x, y + 34}, half * 0.9f, 8, with_alpha(BLACK, 0.25f * a));
    glow(g, {p.pos.x, y}, half * 1.1f, with_alpha(col, (0.22f + 0.3f * p.pulse) * a));
    DrawRectangleRec({p.pos.x - half, y - 9, half * 2, 18}, with_alpha(darken(col, 0.6f), 0.85f * a));
    DrawRectangleRec({p.pos.x - half, y - 6, half * 2, 12}, with_alpha(col, (0.55f + 0.45f * p.pulse) * a));
    DrawRectangleRec({p.pos.x - half, y - 6, half * 2, 4}, with_alpha(WHITE, 0.6f * a));
    float shine = std::fmod(game.time * 130.0f + p.seed * 40.0f, half * 2.0f);
    DrawRectangleRec({p.pos.x - half + shine * 0.92f, y - 6, half * 0.12f, 12}, with_alpha(WHITE, 0.5f * a));
    for (float s : {-1.0f, 1.0f}) {
        Vec2 e{p.pos.x + s * half, y};
        fill_ngon(e, 4, 17, 0, with_alpha(ui::INK, a));
        fill_ngon(e, 4, 13, 0, with_alpha(ui::BRASS, a));
        fill_ngon(e, 4, 7, 0, with_alpha(brighten(col, 0.4f), a));
    }
    disc(g, {p.pos.x, y}, 25, with_alpha(ui::INK, a));
    disc(g, {p.pos.x, y}, 22, with_alpha(ui::BRASS, a));
    disc(g, {p.pos.x, y}, 18, with_alpha(darken(col, 0.45f), a));
    if (p.kind == PrismKind::Split) {
        for (int k = -1; k <= 1; ++k)
            line({p.pos.x, y + 9}, {p.pos.x + static_cast<float>(k) * 9.0f, y - 10}, 3.0f, with_alpha(WHITE, a));
    } else {
        ui::icon(g, mark, {p.pos.x, y}, 11, with_alpha(WHITE, a), game.time);
    }
}

// Render textures accumulate alpha below 1 wherever translucent shapes were drawn into them,
// so the ground is copied with blending off; otherwise whatever is beneath shows through.
void draw_opaque(const Texture2D& t, Vec2 at) {
    rlDrawRenderBatchActive();
    rlDisableColorBlend();
    Rectangle src{0, 0, static_cast<float>(t.width), -static_cast<float>(t.height)};
    DrawTexturePro(t, src, {at.x, at.y, static_cast<float>(t.width), static_cast<float>(t.height)}, {0, 0}, 0, WHITE);
    rlDrawRenderBatchActive();
    rlEnableColorBlend();
}

bool ground_ready(int key) {
    return find_ground(key) != nullptr;
}

// What is inside, sized to sit within a 44 unit window with room around it.
void draw_loot_content(Game& game, const Loot& f, Vec2 c) {
    const auto& g = game.gfx;
    switch (f.kind) {
    case LootKind::Soldiers:
        draw_soldier(g, c + Vec2{-3, 5}, 0, f.unit, 1.0f, game.time);
        break;
    case LootKind::Turret:
        rlPushMatrix();
        rlTranslatef(c.x, c.y + 2.0f, 0.0f);
        rlScalef(0.56f, 0.56f, 1.0f);
        draw_turret(g, f.turret, 1, {0, 0}, -PI / 2, 0, game.time, 1.0f);
        rlPopMatrix();
        break;
    case LootKind::Card: {
        Ink ink{g, Color{24, 16, 30, 255}, 2.0f};
        ink.slab(c.x - 12, c.y - 17, 24, 34, 0.24f, Color{236, 226, 204, 255});
        DrawRectangleRounded({c.x - 9.5f, c.y - 14.5f, 19, 29}, 0.2f, 6, Color{126, 74, 200, 255});
        ui::icon(g, Icon::Star, c, 8, Color{255, 214, 84, 255});
        break;
    }
    case LootKind::Coins:
        for (Vec2 q : {Vec2{-9, 6}, Vec2{9, 6}, Vec2{0, -7}}) ui::icon(g, Icon::Coin, c + q, 10.5f, WHITE);
        break;
    case LootKind::Gems:
        for (Vec2 q : {Vec2{-9, -6}, Vec2{9, -5}, Vec2{0, 7}})
            ui::icon(g, Icon::Gem, c + q, 10.5f, Color{120, 226, 255, 255});
        break;
    }
}

// A thief running off with the reward on its back.
void draw_goblin(Game& game, const Loot& f) {
    const auto& g = game.gfx;
    float s = f.run_dir, stride = std::sin(game.time * 17.0f + f.seed);
    Vec2 p = f.pos + Vec2{0, -std::abs(stride) * 5.0f};
    Color skin{116, 186, 74, 255}, cloth{124, 60, 134, 255};
    Ink ink{g, Color{20, 14, 24, 255}, 2.6f};
    ellipse(g, f.pos + Vec2{0, 36}, 30, 7, Color{0, 0, 0, 90});
    glow(g, p, 62, Color{255, 214, 90, 70});
    ink.stick(p + Vec2{-6, 16}, p + Vec2{-6 + stride * 13, 33}, 8, skin);
    ink.stick(p + Vec2{6, 16}, p + Vec2{6 - stride * 13, 33}, 8, darken(skin, 0.15f));
    Vec2 sack = p + Vec2{-s * 17, -13};
    ink.blob(sack, 26, 27, Color{186, 136, 78, 255});
    ellipse(g, sack + Vec2{-6, -8}, 12, 10, Color{222, 178, 116, 255});
    ink.stick(sack + Vec2{s * 9, -24}, sack + Vec2{s * 17, -30}, 7, Color{150, 100, 54, 255});
    draw_loot_content(game, f, sack);
    ink.blob(p + Vec2{s * 4, 9}, 15, 14, cloth);
    ink.joint(p + Vec2{s * 8, 2}, p + Vec2{s * 17, -6}, sack + Vec2{s * 18, -20}, 6, skin);
    Vec2 head = p + Vec2{s * 15, -9};
    ink.spike(head + Vec2{-s * 5, -3}, head + Vec2{-s * 27, -13}, 6, skin);
    ink.blob(head, 13, 12, skin);
    ink.spike(head + Vec2{s * 9, 1}, head + Vec2{s * 22, 4}, 4, brighten(skin, 0.12f));
    disc(g, head + Vec2{s * 5, -3}, 4.4f, Color{255, 244, 190, 255});
    disc(g, head + Vec2{s * 6.5f, -3}, 2.0f, Color{30, 10, 20, 255});
    line(head + Vec2{s * 1, 6}, head + Vec2{s * 9, 5}, 2.2f, Color{40, 20, 24, 255});
    if (f.hit_flash > 0.0f) glow(g, p, 40, Color{255, 255, 255, 150});
    bar({p.x - 27, f.pos.y + 42, 54, 7}, f.hp / f.max_hp, Color{255, 206, 72, 255}, Color{0, 0, 0, 150});
}

void draw_loot(Game& game, const Loot& f) {
    const auto& g = game.gfx;
    float half = LOOT_SIZE * 0.5f;
    float bob = std::sin(game.time * 2.0f + f.seed) * 2.0f;
    Vec2 c = f.pos + Vec2{0, bob};
    Rectangle r{c.x - half, c.y - half, LOOT_SIZE, LOOT_SIZE};
    Color accent = lock_color(f.lock);
    float ratio = std::clamp(f.hp / f.max_hp, 0.0f, 1.0f);
    if (f.goblin) {
        draw_goblin(game, f);
        return;
    }
    glow(g, c, LOOT_SIZE * 1.1f, with_alpha(brighten(accent, 0.3f), 0.25f + 0.12f * std::sin(game.time * 4.0f)));
    bool falling = f.pos.y < f.ground_y;
    float drop = std::max(0.0f, f.ground_y - f.pos.y);
    ellipse(g, {f.pos.x, f.pos.y + half + 8 + std::min(drop, 90.0f)}, half * (falling ? 0.6f : 0.9f), 8,
            Color{0, 0, 0, 80});
    if (falling) {
        Vec2 top = c + Vec2{std::sin(game.time * 2.0f + f.seed) * 7.0f, -half - 62.0f};
        for (float s : {-1.0f, -0.35f, 0.35f, 1.0f})
            line(top + Vec2{s * 44.0f, 8.0f}, c + Vec2{s * half * 0.8f, -half}, 2.0f, Color{240, 230, 206, 200});
        DrawCircleSector((top + Vec2{0, 10}).to_raylib(), 50, 180, 360, 24, Color{20, 14, 24, 255});
        for (int k = 0; k < 6; ++k) {
            DrawCircleSector((top + Vec2{0, 9}).to_raylib(), 46, 180.0f + static_cast<float>(k) * 30.0f,
                             210.0f + static_cast<float>(k) * 30.0f, 6,
                             k % 2 ? Color{244, 236, 220, 255} : brighten(accent, 0.05f));
        }
    } else if (f.life < 4.0f && std::fmod(f.life * (f.life < 1.8f ? 6.0f : 3.0f), 1.0f) < 0.4f) {
        ring(g, c, half + 14, Color{255, 90, 70, 220});
    }

    bool light_cracks = f.lock == LockKind::Ice || f.lock == LockKind::Crystal;
    switch (f.lock) {
    case LockKind::Ice:
        DrawRectangleRounded({r.x - 3, r.y - 3, r.width + 6, r.height + 6}, 0.22f, 6, Color{40, 96, 130, 255});
        DrawRectangleRounded(r, 0.22f, 8, Color{74, 146, 196, 255});
        glow(g, c, 34, Color{196, 238, 255, 150});
        draw_loot_content(game, f, c);
        DrawRectangleRounded(r, 0.22f, 8, Color{170, 226, 255, 54});
        begin_scissor(r.x, r.y, r.width, r.height);
        line({r.x, r.y + r.height * 0.55f}, {r.x + r.width * 0.55f, r.y}, 7.0f, Color{255, 255, 255, 70});
        line({r.x + r.width * 0.35f, r.y + r.height}, {r.x + r.width, r.y + r.height * 0.3f}, 4.0f,
             Color{255, 255, 255, 50});
        EndScissorMode();
        DrawRectangleRoundedLinesEx(r, 0.22f, 6, 2.5f, Color{230, 250, 255, 220});
        break;
    case LockKind::Crate: {
        Color wood{156, 104, 58, 255};
        DrawRectangleRec({r.x - 3, r.y - 3, r.width + 6, r.height + 6}, Color{60, 36, 18, 255});
        DrawRectangleRec(r, wood);
        for (int k = 1; k < 4; ++k) {
            float y = r.y + r.height * static_cast<float>(k) / 4.0f;
            DrawLineEx({r.x, y}, {r.x + r.width, y}, 2.0f, darken(wood, 0.4f));
        }
        Rectangle win{c.x - 23, c.y - 23, 46, 46};
        DrawRectangleRec(win, Color{40, 26, 14, 255});
        draw_loot_content(game, f, c);
        DrawRectangleLinesEx(win, 3.0f, darken(wood, 0.5f));
        for (Vec2 k : {Vec2{r.x, r.y}, Vec2{r.x + r.width - 12, r.y}, Vec2{r.x, r.y + r.height - 12},
                       Vec2{r.x + r.width - 12, r.y + r.height - 12}}) {
            DrawRectangleRec({k.x, k.y, 12, 12}, Color{110, 112, 120, 255});
            disc(g, k + Vec2{6, 6}, 2, Color{60, 60, 66, 255});
        }
        break;
    }
    case LockKind::Stone: {
        Color st{150, 144, 136, 255};
        DrawRectangleRec({r.x - 3, r.y - 3, r.width + 6, r.height + 6}, darken(st, 0.6f));
        DrawRectangleRec(r, st);
        for (int row = 0; row < 4; ++row) {
            float y = r.y + static_cast<float>(row) * r.height / 4.0f;
            DrawLineEx({r.x, y}, {r.x + r.width, y}, 2.0f, darken(st, 0.4f));
            for (float x = r.x + ((row % 2) ? 12.0f : 24.0f); x < r.x + r.width; x += 24.0f) {
                DrawLineEx({x, y}, {x, y + r.height / 4.0f}, 2.0f, darken(st, 0.4f));
            }
        }
        DrawRectangleRounded({c.x - 23, c.y - 20, 46, 44}, 0.5f, 6, Color{36, 32, 30, 255});
        draw_loot_content(game, f, c + Vec2{0, 1});
        DrawRectangleRoundedLinesEx({c.x - 23, c.y - 20, 46, 44}, 0.5f, 6, 3.0f, darken(st, 0.5f));
        break;
    }
    case LockKind::Cage: {
        DrawRectangleRec(r, Color{30, 30, 36, 200});
        draw_loot_content(game, f, c);
        Color iron{84, 86, 96, 255};
        for (int k = 0; k <= 5; ++k) {
            float x = r.x + 4 + static_cast<float>(k) * (r.width - 8) / 5.0f;
            line({x, r.y}, {x, r.y + r.height}, 5.0f, darken(iron, 0.5f));
            line({x, r.y}, {x, r.y + r.height}, 3.0f, iron);
            line({x - 0.8f, r.y}, {x - 0.8f, r.y + r.height}, 1.0f, Color{200, 200, 210, 120});
        }
        DrawRectangleRec({r.x - 3, r.y - 3, r.width + 6, 9}, iron);
        DrawRectangleRec({r.x - 3, r.y + r.height - 6, r.width + 6, 9}, iron);
        ui::icon(g, Icon::Lock, {c.x, r.y + r.height - 3}, 10, Color{255, 206, 84, 255});
        break;
    }
    case LockKind::Crystal: {
        Color cr = accent;
        fill_ngon(c, 6, half + 7, 30, darken(cr, 0.7f));
        fill_ngon(c, 6, half + 3, 30, darken(cr, 0.36f));
        glow(g, c, 34, with_alpha(brighten(cr, 0.4f), 0.7f));
        draw_loot_content(game, f, c);
        fill_ngon(c, 6, half + 3, 30, with_alpha(brighten(cr, 0.3f), 0.2f));
        Vec2 a = c + Vec2{0, -half - 3}, b = c + Vec2{-(half + 3) * 0.866f, -(half + 3) * 0.5f};
        fill_poly(std::array{a, b, b + Vec2{9, 8}, a + Vec2{0, 11}}, Color{255, 255, 255, 120});
        fill_poly(std::array{b, b + Vec2{0, half + 3}, b + Vec2{8, half - 2}, b + Vec2{9, 8}},
                  Color{255, 255, 255, 60});
        break;
    }
    }

    // Damage spreads as fractures from one point of impact out to the rim.
    int rays = f.lock == LockKind::Cage ? 0 : static_cast<int>(std::ceil((1.0f - ratio) * 6.0f));
    if (rays > 0) {
        Rng crack{static_cast<uint64_t>(f.seed * 1000.0f) + 3};
        Color dark = light_cracks ? Color{20, 70, 110, 150} : Color{24, 16, 14, 255};
        Color lit = light_cracks ? WHITE : with_alpha(WHITE, 0.25f);
        Vec2 hit = c + Vec2{crack.uniform(-9, 9), crack.uniform(-16, -6)};
        float reach = f.lock == LockKind::Crystal ? half * 0.86f : half * 1.4f;
        float turn = crack.uniform(0, 2 * PI);
        begin_scissor(r.x, r.y, r.width, r.height);
        for (int k = 0; k < rays; ++k) {
            float a = turn + static_cast<float>(k) * 2.4f;
            std::array<Vec2, 4> q{hit};
            std::array<float, 4> w{4.2f, 3.2f, 2.2f, 0.8f}, thin{1.6f, 1.2f, 0.9f, 0.4f};
            for (size_t j = 1; j < q.size(); ++j) {
                float b = a + crack.uniform(-0.5f, 0.5f);
                q[j] = q[j - 1] + Vec2{std::cos(b), std::sin(b)} * (reach / 3.0f);
            }
            band(q, w, dark);
            band(q, thin, lit);
        }
        EndScissorMode();
    }
    if (f.hit_flash > 0.0f) DrawRectangleRounded(r, 0.22f, 6, Color{255, 255, 255, 80});
    bar({r.x + 4, r.y + r.height + 6, r.width - 8, 8}, ratio, brighten(accent, 0.2f), Color{0, 0, 0, 150});
    if (f.kind == LootKind::Soldiers || f.kind == LootKind::Coins || f.kind == LootKind::Gems) {
        text(g, std::format("+{}", f.amount), {c.x, r.y - 15}, 25, brighten(accent, 0.5f));
    }
}

void draw_particles(Game& game, const Run& run, bool additive) {
    for (const auto& p : run.particles) {
        bool add = p.additive || p.tex == PFire || p.tex == PGlow || p.tex == PStar || p.tex == PRing;
        if (add != additive) continue;
        float k = 1.0f - p.life / p.max_life;
        // Fast explosive ease-out for shockwave rings so blast waves snap outward realistically!
        float ek = p.tex == PRing ? 1.0f - (1.0f - k) * (1.0f - k) : k;
        float size = p.size + (p.size_end - p.size) * ek;
        if (size <= 0.1f) continue;
        float alpha =
            p.zgrav > 0.0f ? std::min(1.0f, p.life / (p.max_life * 0.3f)) : std::min(1.0f, p.life / p.max_life * 1.6f);
        if (p.streak) {
            float spd = p.vel.length();
            if (spd > 15.0f) {
                Vec2 dir = p.vel * (1.0f / spd);
                float len = std::clamp(spd * 0.048f, 6.0f, 34.0f) * (1.0f - k * 0.45f);
                Vec2 tail = p.pos - dir * len;
                line(tail, p.pos, size * 1.75f, with_alpha(p.color, alpha * 0.55f));
                line(p.pos - dir * (len * 0.65f), p.pos, size * 0.72f, with_alpha(WHITE, alpha * 0.95f));
            }
            continue;
        }
        if (p.zgrav > 0.0f) {
            ellipse(game.gfx, p.pos + Vec2{0, size * 0.4f}, size * 0.9f, size * 0.4f,
                    Color{0, 0, 0, static_cast<unsigned char>(60 * alpha)});
            Vec2 at = p.pos - Vec2{0, p.z};
            if (size > 4.0f) {
                ellipse(game.gfx, at, size + 2.0f, size * 0.85f + 2.0f, with_alpha(darken(p.color, 0.55f), alpha));
            }
            ellipse(game.gfx, at, size, size * 0.85f, with_alpha(p.color, alpha));
            if (size > 4.0f) {
                ellipse(game.gfx, at - Vec2{size * 0.3f, size * 0.3f}, size * 0.35f, size * 0.25f,
                        Color{255, 255, 255, static_cast<unsigned char>(70 * alpha)});
            }
            continue;
        }
        const Texture2D* t = ptex(game, p.tex);
        Rectangle src = psrc(game.gfx, *t, p.tex);
        float d = size * 2.0f;
        DrawTexturePro(*t, src, {p.pos.x, p.pos.y, d, d}, {size, size}, p.rot, with_alpha(p.color, alpha));
    }
}

void draw_ambient(Game& game, const Theme& th, float time) {
    const auto& g = game.gfx;
#ifdef __EMSCRIPTEN__
    int step = 2;
#else
    int step = game.touch_ui ? 2 : 1;
#endif
    switch (th.weather) {
    case Weather::Snow:
        for (int i = 0; i < 80; i += step) {
            float fi = static_cast<float>(i);
            float x = std::fmod(fi * 97.0f + std::sin(time * 0.7f + fi) * 30.0f + time * 15.0f, VIRTUAL_W);
            float y = std::fmod(fi * 173.0f + time * (40.0f + std::fmod(fi * 7.0f, 30.0f)), WALL_TOP);
            disc(g, {x, y}, 2.0f + std::fmod(fi, 3.0f), Color{255, 255, 255, 190});
        }
        break;
    case Weather::Embers:
        BeginBlendMode(BLEND_ADDITIVE);
        for (int i = 0; i < 45; i += step) {
            float fi = static_cast<float>(i);
            float x = std::fmod(fi * 131.0f + std::sin(time + fi) * 20.0f, VIRTUAL_W);
            float y = WALL_TOP - std::fmod(fi * 211.0f + time * (30.0f + std::fmod(fi * 5.0f, 25.0f)), WALL_TOP);
            glow(g, {x, y}, 6.0f, Color{255, 120, 40, 170});
        }
        EndBlendMode();
        break;
    case Weather::Leaves:
        for (int i = 0; i < 16; i += step) {
            float fi = static_cast<float>(i);
            float x = std::fmod(fi * 211.0f + time * 25.0f, VIRTUAL_W + 40) - 20;
            float y = std::fmod(fi * 337.0f + time * 35.0f, WALL_TOP);
            ellipse(g, {x, y}, 5, 3, Color{170, 210, 90, 170});
        }
        break;
    case Weather::Rain:
        for (int i = 0; i < 90; i += step) {
            float fi = static_cast<float>(i);
            float x = std::fmod(fi * 89.0f + time * 120.0f, VIRTUAL_W + 60) - 30;
            float y = std::fmod(fi * 151.0f + time * 900.0f, WALL_TOP);
            line({x, y}, {x - 6, y + 22}, 1.6f, Color{200, 220, 255, 110});
        }
        break;
    case Weather::Dust:
        DrawRectangle(0, 0, VIRTUAL_W, static_cast<int>(WALL_TOP), Color{220, 180, 120, 26});
        for (int i = 0; i < 50; i += step) {
            float fi = static_cast<float>(i);
            float x = std::fmod(fi * 67.0f + time * (90.0f + std::fmod(fi * 13.0f, 60.0f)), VIRTUAL_W + 40) - 20;
            float y = std::fmod(fi * 193.0f + std::sin(time + fi) * 12.0f, WALL_TOP);
            ellipse(g, {x, y}, 3.5f, 1.6f, Color{240, 210, 160, 150});
        }
        break;
    case Weather::Fireflies:
        BeginBlendMode(BLEND_ADDITIVE);
        for (int i = 0; i < 26; i += step) {
            float fi = static_cast<float>(i);
            float x = std::fmod(fi * 131.0f + std::sin(time * 0.6f + fi) * 40.0f, VIRTUAL_W);
            float y = std::fmod(fi * 233.0f + std::cos(time * 0.5f + fi * 2.0f) * 30.0f, WALL_TOP);
            float blink = 0.5f + 0.5f * std::sin(time * 3.0f + fi * 1.7f);
            glow(g, {x, y}, 8.0f, Color{200, 255, 120, static_cast<unsigned char>(200 * blink)});
        }
        EndBlendMode();
        break;
    case Weather::Spores:
        BeginBlendMode(BLEND_ADDITIVE);
        for (int i = 0; i < 38; i += step) {
            float fi = static_cast<float>(i);
            float x = std::fmod(fi * 113.0f + std::sin(time * 0.8f + fi) * 35.0f, VIRTUAL_W);
            float y = WALL_TOP - std::fmod(fi * 197.0f + time * (16.0f + std::fmod(fi * 5.0f, 18.0f)), WALL_TOP);
            float pulse = 0.55f + 0.45f * std::sin(time * 2.4f + fi);
            glow(g, {x, y}, 7.0f + 3.0f * pulse, Color{150, 240, 85, static_cast<unsigned char>(155 * pulse)});
        }
        EndBlendMode();
        break;
    case Weather::Starlight:
        BeginBlendMode(BLEND_ADDITIVE);
        for (int i = 0; i < 44; i += step) {
            float fi = static_cast<float>(i);
            float x = std::fmod(fi * 139.0f + std::sin(time * 0.4f + fi) * 22.0f, VIRTUAL_W);
            float y = std::fmod(fi * 227.0f + time * (12.0f + std::fmod(fi * 3.0f, 12.0f)), WALL_TOP);
            float tw = 0.4f + 0.6f * std::sin(time * 3.5f + fi * 1.3f);
            Color sc = (i % 2) ? Color{190, 140, 255, static_cast<unsigned char>(190 * tw)}
                               : Color{125, 225, 255, static_cast<unsigned char>(175 * tw)};
            glow(g, {x, y}, 6.0f, sc);
        }
        EndBlendMode();
        break;
    case Weather::Bubbles:
        for (int i = 0; i < 48; i += step) {
            float fi = static_cast<float>(i);
            float x = std::fmod(fi * 117.0f + std::sin(time * 1.4f + fi) * 24.0f, VIRTUAL_W);
            float y = WALL_TOP - std::fmod(fi * 181.0f + time * (32.0f + std::fmod(fi * 9.0f, 28.0f)), WALL_TOP);
            float br = 2.5f + std::fmod(fi * 1.7f, 4.5f);
            DrawCircleLinesV({x, y}, br, Color{165, 245, 255, 165});
            disc(g, {x - br * 0.3f, y - br * 0.3f}, br * 0.25f, Color{240, 255, 255, 180});
        }
        break;
    case Weather::Sparks:
        BeginBlendMode(BLEND_ADDITIVE);
        for (int i = 0; i < 44; i += step) {
            float fi = static_cast<float>(i);
            float x = std::fmod(fi * 127.0f + time * 42.0f + std::sin(time * 2.0f + fi) * 28.0f, VIRTUAL_W);
            float y = std::fmod(fi * 193.0f + time * (55.0f + std::fmod(fi * 7.0f, 35.0f)), WALL_TOP);
            line({x, y}, {x - 5.0f, y - 9.0f}, 2.2f, Color{255, 185, 65, 195});
            glow(g, {x, y}, 5.5f, Color{255, 130, 40, 150});
        }
        EndBlendMode();
        break;
    case Weather::Souls:
        BeginBlendMode(BLEND_ADDITIVE);
        for (int i = 0; i < 32; i += step) {
            float fi = static_cast<float>(i);
            float x = std::fmod(fi * 149.0f + std::sin(time * 0.9f + fi) * 38.0f, VIRTUAL_W);
            float y = WALL_TOP - std::fmod(fi * 211.0f + time * (20.0f + std::fmod(fi * 5.0f, 18.0f)), WALL_TOP);
            float pulse = 0.5f + 0.5f * std::sin(time * 3.0f + fi);
            glow(g, {x, y}, 9.0f + 3.0f * pulse, Color{115, 248, 198, static_cast<unsigned char>(145 * pulse)});
        }
        EndBlendMode();
        break;
    case Weather::Meteors:
        BeginBlendMode(BLEND_ADDITIVE);
        for (int i = 0; i < 46; i += step) {
            float fi = static_cast<float>(i);
            float x = std::fmod(fi * 131.0f + std::sin(time * 0.5f + fi) * 18.0f, VIRTUAL_W);
            float y = std::fmod(fi * 223.0f + time * (16.0f + std::fmod(fi * 4.0f, 14.0f)), WALL_TOP);
            float tw = 0.4f + 0.6f * std::sin(time * 4.0f + fi * 1.7f);
            Color sc = (i % 3 == 0) ? Color{255, 210, 85, static_cast<unsigned char>(185 * tw)}
                                    : Color{235, 120, 255, static_cast<unsigned char>(185 * tw)};
            glow(g, {x, y}, 5.5f, sc);
        }
        for (int i = 0; i < 4; ++i) {
            float fi = static_cast<float>(i);
            float ph = std::fmod(time * 0.55f + fi * 0.27f, 1.0f);
            if (ph < 0.35f) {
                float k = ph / 0.35f;
                float sx = 80.0f + fi * 170.0f + k * 210.0f;
                float sy = HUD_TOP + 30.0f + fi * 130.0f + k * 140.0f;
                line({sx - 28.0f, sy - 18.0f}, {sx, sy}, 2.4f,
                     Color{255, 225, 145, static_cast<unsigned char>(180 * (1.0f - k))});
            }
        }
        EndBlendMode();
        break;
    case Weather::Clear:
        break;
    }
}

void build_ground(Game& game, const Theme& th) {
    GroundSlot* slot = find_ground(th.key);
    if (!slot) {
        slot = &g_grounds[0];
        for (auto& s : g_grounds) {
            if (s.key == -1) {
                slot = &s;
                break;
            }
            if (s.use < slot->use) slot = &s;
        }
        if (slot->key == -1) {
            // Full VIRTUAL_H height so menu/armory/results backdrops have zero seam below WALL_TOP.
            slot->tex = load_target(VIRTUAL_W, VIRTUAL_H);
            SetTextureFilter(slot->tex.texture, TEXTURE_FILTER_BILINEAR);
        }
        slot->key = th.key;
        slot->use = ++g_ground_clock;
    }
    BeginTextureMode(slot->tex);
    paint_stage(game.gfx, th);
    EndTextureMode();
}

void flush_decals(Game& game) {
    if (!game.run || game.run->pending_decals.empty()) return;
    auto& run = *game.run;
    GroundSlot* slot = find_ground(run.theme.key);
    if (!slot) {
        build_ground(game, run.theme);
        slot = find_ground(run.theme.key);
    }
    BeginTextureMode(slot->tex);
    for (const auto& d : run.pending_decals) {
        if (d.kind == 1) {
            if (auto* t = game.assets.get_texture("p_scorch")) {
                sprite(*t, d.pos, d.radius * 2.6f, d.radius * 2.6f, d.rot, Color{20, 14, 10, 62});
            }
        } else {
            Rng r{static_cast<uint64_t>(d.pos.x * 31 + d.pos.y * 17)};
            Color edge = with_alpha(d.color, 0.55f);
            for (int k = 0; k < 7; ++k) {
                float a = r.uniform(0, 2 * PI);
                float dist = d.radius * r.uniform(0.35f, 0.9f);
                Vec2 q = d.pos + Vec2{std::cos(a) * dist, std::sin(a) * dist * 0.65f};
                ellipse(game.gfx, q, d.radius * r.uniform(0.25f, 0.45f), d.radius * r.uniform(0.18f, 0.32f), edge);
            }
            ellipse(game.gfx, d.pos, d.radius * 0.75f, d.radius * 0.5f, d.color);
            ellipse(game.gfx, d.pos, d.radius * 0.4f, d.radius * 0.26f, darken(d.color, 0.3f));
            for (int k = 0; k < 6; ++k) {
                float a = r.uniform(0, 2 * PI);
                float dist = d.radius * r.uniform(1.1f, 1.8f);
                disc(game.gfx, d.pos + Vec2{std::cos(a) * dist, std::sin(a) * dist * 0.65f}, r.uniform(1.5f, 3.5f),
                     d.color);
            }
        }
    }
    EndTextureMode();
    run.pending_decals.clear();
}

void unload_ground() {
    for (auto& s : g_grounds) {
        if (s.key != -1) UnloadRenderTexture(s.tex);
        s.key = -1;
    }
}

// Night battlegrounds are lit by torches on the wall and the muzzle glow of the squad.
void draw_night_lights(Game& game, const Run& run) {
    const Theme& th = run.theme;
    if (th.night <= 0.0f && th.biome != 3) return;
    const auto& g = game.gfx;
    float strength = th.night > 0.0f ? 1.0f : 0.5f;
    BeginBlendMode(BLEND_ADDITIVE);
    for (float x = 60.0f; x < VIRTUAL_W; x += 150.0f) {
        float flick = 0.85f + 0.15f * std::sin(run.time * 13.0f + x);
        glow(g, {x, WALL_TOP - 20}, 150.0f * flick, Color{255, 150, 60, static_cast<unsigned char>(70 * strength)});
        glow(g, {x, WALL_TOP - 26}, 16.0f * flick, Color{255, 220, 120, 230});
    }
    glow(g, {run.squad_x, SQUAD_Y}, 160.0f, Color{255, 200, 120, static_cast<unsigned char>(40 * strength)});
    EndBlendMode();
    if (run.collapse_t >= 0.0f) return;
    for (float x = 60.0f; x < VIRTUAL_W; x += 150.0f) {
        DrawRectangleRec({x - 3, WALL_TOP - 22, 6, 14}, Color{60, 40, 26, 255});
        DrawRectangleRec({x - 6, WALL_TOP - 24, 12, 4}, Color{40, 36, 34, 255});
        float flick = 0.8f + 0.2f * std::sin(run.time * 17.0f + x);
        ellipse(g, {x, WALL_TOP - 30}, 5 * flick, 9 * flick, Color{255, 140, 40, 255});
        ellipse(g, {x, WALL_TOP - 28}, 2.5f * flick, 5 * flick, Color{255, 240, 160, 255});
    }
}

// Ground markers for strikes aimed at the squad's own deck: fill sweeps up, then it lands.
void draw_deck_strikes(Game& game, const Run& run) {
    const auto& g = game.gfx;
    constexpr float TOP = WALL_BOTTOM - 4.0f;
    constexpr float BOTTOM = PANEL_TOP - 4.0f;
    for (const auto& s : run.strikes) {
        if (s.delay > 0.0f) {
            if (s.delay < 0.6f) {
                line({s.x - s.half, TOP}, {s.x + s.half, TOP}, 4.0f, with_alpha(run.strike_color, 0.35f));
            }
            continue;
        }
        float k = std::clamp(s.t / s.warn, 0.0f, 1.0f);
        float blink = k > 0.7f ? 0.5f + 0.5f * std::sin(game.time * 40.0f) : 0.0f;
        Color c = mix(run.strike_color, Color{255, 60, 40, 255}, 0.55f);
        Rectangle lane{s.x - s.half, TOP, s.half * 2.0f, BOTTOM - TOP};
        DrawRectangleRec(lane, with_alpha(c, 0.20f + 0.25f * blink));
        float h = lane.height * k;
        DrawRectangleGradientV(static_cast<int>(lane.x), static_cast<int>(BOTTOM - h), static_cast<int>(lane.width),
                               static_cast<int>(h), with_alpha(c, 0.75f), with_alpha(c, 0.25f));
        begin_scissor(lane.x, lane.y, lane.width, lane.height);
        for (float x = lane.x - lane.height + std::fmod(game.time * 60.0f, 34.0f); x < lane.x + lane.width;
             x += 34.0f) {
            line({x, BOTTOM}, {x + lane.height, TOP}, 7.0f, with_alpha(BLACK, 0.22f));
        }
        EndScissorMode();
        for (float x : {lane.x, lane.x + lane.width}) line({x, TOP}, {x, BOTTOM}, 4.0f, brighten(c, 0.35f));
        line({lane.x, TOP}, {lane.x + lane.width, TOP}, 5.0f, brighten(c, 0.5f));
        // The blow itself only shows for the last third, falling fast enough to read as an impact.
        if (k > 0.66f) {
            float u = (k - 0.66f) / 0.34f;
            float y = TOP - 640.0f * (1.0f - u * u);
            int n = std::max(1, static_cast<int>(s.half / 48.0f));
            for (int q = 0; q < n; ++q) {
                float x = s.x - s.half + (static_cast<float>(q) + 0.5f) * s.half * 2.0f / static_cast<float>(n);
                fill_tri({x - 15, y}, {x + 15, y}, {x, y - 150}, with_alpha(run.strike_color, 0.6f));
                fill_tri({x - 7, y}, {x + 7, y}, {x, y - 90}, with_alpha(WHITE, 0.75f));
                glow(g, {x, y}, 44, with_alpha(run.strike_color, 0.9f));
                disc(g, {x, y}, 15, brighten(run.strike_color, 0.3f));
                disc(g, {x, y}, 7, WHITE);
            }
        }
        // Chevrons point at the ground the squad must leave.
        for (float x = s.x - s.half + 22.0f; x <= s.x + s.half - 18.0f; x += 40.0f) {
            float y = TOP + 18.0f + 9.0f * std::sin(game.time * 11.0f);
            fill_tri({x - 11, y}, {x + 11, y}, {x, y + 15}, Color{255, 246, 214, 235});
        }
    }
    for (const auto& m : run.boss_meteors) {
        if (!m.alive || m.t < 0.0f || m.target.y < WALL_BOTTOM) continue;
        float k = std::clamp(m.t / m.duration, 0.0f, 1.0f);
        disc(g, m.target, m.radius, with_alpha(m.color, 0.25f + 0.2f * k));
        ring(g, m.target, m.radius, Color{255, 110, 70, 255});
        ring(g, m.target, m.radius * (1.0f - 0.8f * k), Color{255, 245, 200, 255});
    }
    for (const auto& h : run.hostiles) draw_hostile_mark(g, h, game.time);
    for (const auto& e : run.enemies) {
        // The end of a charge lane, painted where the squad stands.
        bool charging = e.assault == 1 || (e.telegraph_kind == 1 && e.telegraph_t > 0.0f);
        if (run.collapse_t >= 0.0f || e.dead || e.type != EnemyType::Boss || !charging) continue;
        float half = e.radius * 1.15f, flash = 0.5f + 0.5f * std::sin(game.time * 24.0f);
        bool locked = e.assault == 1 || e.telegraph_t < 0.75f;
        Rectangle lane{e.telegraph_x - half, WALL_BOTTOM, half * 2, PANEL_TOP - WALL_BOTTOM - 6};
        DrawRectangleRec(lane, Color{255, 60, 40, static_cast<unsigned char>(locked ? 90 + 70 * flash : 50)});
        for (float x : {lane.x, lane.x + lane.width})
            line({x, lane.y}, {x, lane.y + lane.height}, 4.0f, Color{255, 170, 120, 255});
    }
}

void draw_vignette() {
    DrawRectangleGradientH(0, 0, 90, VIRTUAL_H, Color{0, 0, 0, 70}, Color{0, 0, 0, 0});
    DrawRectangleGradientH(VIRTUAL_W - 90, 0, 90, VIRTUAL_H, Color{0, 0, 0, 0}, Color{0, 0, 0, 70});
}

void draw_backdrop(Game& game, const Theme& th, float time) {
    ClearBackground(th.ground);
    if (GroundSlot* slot = find_ground(th.key)) draw_opaque(slot->tex.texture, {0.0f, 0.0f});
    animate_stage(game.gfx, th, time);
    DrawRectangleGradientV(0, 0, VIRTUAL_W, 420, with_alpha(th.fog, 0.85f), with_alpha(th.fog, 0.0f));
    draw_ambient(game, th, time);
}

void draw_night(const Theme& th) {
    if (th.night <= 0.0f) return;
    DrawRectangle(0, 0, VIRTUAL_W, VIRTUAL_H, Color{10, 14, 40, static_cast<unsigned char>(th.night * 255)});
}

void draw_enemy_preview(Game& game, int type, float x, float y, float scale, float anim) {
    EnemyType t = static_cast<EnemyType>(type);
    if (t == EnemyType::Boss) {
        static const BossGenome preview = make_boss(1, false);
        draw_boss(game.gfx, preview, -1, {x, y}, base_stats(t).radius * scale, anim, 0, false, game.time, 0);
        return;
    }
    draw_monster(game.gfx, t, {x, y}, base_stats(t).radius * scale, anim, 0.0f, false, false, game.time);
}

void draw_turret_preview(Game& game, int type, int level, float x, float y, float aim) {
    draw_turret(game.gfx, static_cast<TurretType>(type), level, {x, y}, aim, 0.0f, game.time, 1.0f);
}

void draw_soldier_preview(Game& game, float x, float y, float scale, int weapon) {
    draw_soldier(game.gfx, {x, y}, 0.0f, static_cast<UnitType>(weapon), scale, game.time);
}

void draw_corpses(Game& game, const Run& run) {
    for (const auto& k : run.corpses) {
        float shrink = std::min(1.0f, k.life / 0.35f);
        ellipse(game.gfx, k.pos + Vec2{0, 8}, 12 * shrink, 5 * shrink, Color{0, 0, 0, 70});
        rlPushMatrix();
        rlTranslatef(k.pos.x, k.pos.y - k.z, 0);
        rlRotatef(k.rot, 0, 0, 1);
        draw_soldier(game.gfx, {0, 0}, 0, k.unit, SOLDIER_SCALE * shrink, game.time, run.theme.biome);
        rlPopMatrix();
    }
}

void draw_boss_death(Game& game, const Run& run, const BossDeath& b) {
    const auto& g = game.gfx;
    const BossGenome& gen = b.mini ? run.mini_boss : run.boss;
    float dur = b.mini ? 1.3f : 2.1f;
    float k = std::clamp(b.t / dur, 0.0f, 1.0f);
    Vec2 jitter{std::sin(b.t * 70.0f) * b.radius * 0.06f * (0.4f + k),
                std::cos(b.t * 63.0f) * b.radius * 0.04f * (0.4f + k)};
    float swell = 1.0f + 0.15f * k * k;
    BeginBlendMode(BLEND_ADDITIVE);
    glow(g, b.pos, b.radius * (2.0f + 1.5f * k), Color{255, 120, 40, static_cast<unsigned char>(80 + 120 * k)});
    EndBlendMode();
    draw_boss(g, gen, run.theme.biome, b.pos + jitter, b.radius * swell, b.t * 3.0f,
              std::sin(b.t * 40.0f) > 0.0f ? 0.09f : 0.0f, true, game.time, 0.0f);
    BeginBlendMode(BLEND_ADDITIVE);
    Rng rays{static_cast<uint64_t>(b.pos.x * 13.0f + b.pos.y)};
    int n = 4 + static_cast<int>(k * 8.0f);
    for (int i = 0; i < n; ++i) {
        float a = rays.uniform(0, 2 * PI);
        float len = b.radius * (0.3f + 1.4f * k) * rays.uniform(0.6f, 1.0f);
        Vec2 d{std::cos(a), std::sin(a)};
        line(b.pos + jitter, b.pos + jitter + d * len, 10.0f * (0.5f + k), Color{255, 160, 60, 120});
        line(b.pos + jitter, b.pos + jitter + d * len * 0.9f, 3.5f, Color{255, 240, 200, 220});
    }
    EndBlendMode();
}

void draw_shells(Game& game, const Run& run) {
    const auto& g = game.gfx;
    for (const auto& s : run.shells) {
        if (s.missile) {
            Vec2 dir = s.vel.length_sq() > 1.0f ? s.vel.normalized() : Vec2{0, -1};
            Vec2 perp{-dir.y, dir.x};
            if (s.radius > 110.0f) {
                Ink ink{g, Color{20, 18, 28, 255}, 2.4f};
                ellipse(g, s.pos + Vec2{0, 30}, 18, 7, Color{0, 0, 0, 80});
                glow(g, s.pos - dir * 26.0f, 40.0f + 8.0f * std::sin(game.time * 40.0f), Color{255, 150, 50, 230});
                for (float f : {-1.0f, 1.0f})
                    ink.spike(s.pos - dir * 12.0f + perp * (f * 7.0f), s.pos - dir * 24.0f + perp * (f * 18.0f), 6,
                              Color{255, 90, 60, 255});
                ink.stick(s.pos - dir * 16.0f, s.pos + dir * 13.0f, 18, Color{234, 236, 242, 255});
                ink.spike(s.pos + dir * 16.0f, s.pos + dir * 36.0f, 10, Color{255, 82, 56, 255});
                continue;
            }
            ellipse(g, s.pos + Vec2{0, 14}, 7, 3, Color{0, 0, 0, 55});
            // Thruster flame + white rocket fuselage + red warhead nose!
            glow(g, s.pos - dir * 10.0f, 14.0f, Color{255, 145, 50, 210});
            tri(s.pos - dir * 15.0f, s.pos - dir * 6.0f + perp * 4.0f, s.pos - dir * 6.0f - perp * 4.0f,
                Color{255, 210, 80, 240});
            line(s.pos - dir * 7.0f, s.pos + dir * 6.0f, 7.2f, Color{26, 26, 32, 255});
            line(s.pos - dir * 6.5f, s.pos + dir * 5.0f, 4.8f, Color{235, 238, 245, 255});
            tri(s.pos + dir * 11.0f, s.pos + dir * 3.5f + perp * 3.8f, s.pos + dir * 3.5f - perp * 3.8f,
                Color{255, 72, 52, 255});
            continue;
        }
        float k = s.t / s.duration;
        Vec2 ground = s.from + (s.to - s.from) * k;
        if (s.bomb) {
            float h = (1.0f - k) * 230.0f;
            Vec2 bpos = ground + Vec2{0, -h * 0.18f};
            Color rc = s.napalm ? Color{255, 95, 190, 255} : Color{255, 85, 50, 255};
            // Ground tactical crosshair target reticle + shrinking lock ring!
            float tr = s.radius * (0.28f + 0.72f * k);
            DrawCircleV(s.to.to_raylib(), tr, with_alpha(rc, 0.10f + 0.12f * k));
            ring(g, s.to, tr, with_alpha(rc, 0.45f + 0.45f * k));
            ring(g, s.to, s.radius * (1.0f - k * 0.75f), with_alpha(Color{255, 235, 130, 255}, 0.75f * k));
            float tk = 10.0f + 8.0f * (1.0f - k);
            line(s.to + Vec2{-tk, 0}, s.to + Vec2{-4, 0}, 2.0f, with_alpha(rc, 0.85f));
            line(s.to + Vec2{4, 0}, s.to + Vec2{tk, 0}, 2.0f, with_alpha(rc, 0.85f));
            line(s.to + Vec2{0, -tk}, s.to + Vec2{0, -4}, 2.0f, with_alpha(rc, 0.85f));
            line(s.to + Vec2{0, 4}, s.to + Vec2{0, tk}, 2.0f, with_alpha(rc, 0.85f));
            ellipse(g, s.to, 16 * k + 5, 7 * k + 2, Color{0, 0, 0, 95});
            // Sleek finned aerial bomb dropping steeply toward target!
            Vec2 bdir = (s.to - s.from).normalized();
            Vec2 bperp{-bdir.y, bdir.x};
            glow(g, bpos - bdir * 11.0f, 13.0f, with_alpha(rc, 0.75f));
            tri(bpos - bdir * 14.0f + bperp * 6.5f, bpos - bdir * 14.0f - bperp * 6.5f, bpos - bdir * 4.0f,
                s.napalm ? Color{255, 120, 200, 255} : Color{210, 60, 45, 255});
            line(bpos - bdir * 10.0f, bpos + bdir * 7.0f, 11.0f, Color{24, 24, 30, 255});
            line(bpos - bdir * 9.0f, bpos + bdir * 6.0f, 8.0f,
                 s.napalm ? Color{195, 58, 135, 255} : Color{68, 72, 82, 255});
            disc(g, bpos + bdir * 8.0f, 4.2f, Color{255, 210, 85, 255});
        } else if (s.frost) {
            float h = std::sin(k * PI) * 110.0f;
            ellipse(g, ground, 8, 4, Color{0, 0, 0, 70});
            fill_ngon((ground + Vec2{0, -h}), 6, 9, k * 360.0f, Color{140, 232, 255, 255});
            disc(g, ground + Vec2{0, -h}, 4.5f, WHITE);
        } else if (s.grenade) {
            float h = std::sin(k * PI) * 90.0f;
            ellipse(g, ground, 6, 3, Color{0, 0, 0, 70});
            disc(g, ground + Vec2{0, -h}, 6.5f, Color{40, 56, 30, 255});
            disc(g, ground + Vec2{0, -h}, 5.0f, Color{96, 128, 64, 255});
            disc(g, ground + Vec2{-1.5f, -h - 1.5f}, 1.8f, Color{255, 255, 255, 110});
        } else {
            if (s.duration < 0.4f) {
                Vec2 d = (s.to - s.from).normalized();
                line(ground - d * 22.0f, ground, 5.0f, Color{255, 150, 60, 150});
                line(ground - d * 10.0f, ground + d * 4.0f, 3.5f, Color{255, 244, 190, 255});
                continue;
            }
            float h = std::sin(k * PI) * (s.radius > 100.0f ? 210.0f : 120.0f);
            if (s.radius > 100.0f) {
                ring(g, s.to, s.radius * (1.0f - 0.6f * k),
                     Color{255, 170, 80, static_cast<unsigned char>(60 + 120 * k)});
                disc(g, ground + Vec2{0, -h}, 15, Color{24, 20, 26, 255});
                disc(g, ground + Vec2{0, -h}, 12, Color{74, 66, 72, 255});
                glow(g, ground + Vec2{0, -h}, 24, Color{255, 140, 50, 130});
            }
            ellipse(g, ground, 8, 4, Color{0, 0, 0, 70});
            disc(g, ground + Vec2{0, -h}, 8, Color{40, 36, 34, 255});
            disc(g, ground + Vec2{-2, -h - 2}, 3, Color{255, 255, 255, 90});
        }
    }
}

void draw_projectiles(Game& game, const Run& run) {
    const auto& g = game.gfx;
    BeginBlendMode(BLEND_ADDITIVE);
    for (const auto& bl : run.bullets) draw_round(g, bl, game.time);
    for (const auto& bolt : run.bolts) {
        float a = bolt.life / bolt.max_life;
        for (size_t i = 1; i < bolt.points.size(); ++i) {
            line(bolt.points[i - 1], bolt.points[i], bolt.width * 2.5f, with_alpha(bolt.color, a * 0.35f));
            line(bolt.points[i - 1], bolt.points[i], bolt.width * 0.6f, with_alpha(WHITE, a));
        }
    }
    EndBlendMode();
    for (const auto& h : run.hostiles) draw_hostile(g, h, game.time);
}

void render_world(Game& game) {
    auto& run = *game.run;
    const auto& g = game.gfx;
    Vec2 shake{};
    if (run.shake > 0.0f) {
        shake = {std::sin(game.time * 91.0f) * run.shake * 0.6f, std::cos(game.time * 77.0f) * run.shake * 0.6f};
    }
    Camera2D cam{};
    float zoom = 1.0f + 0.05f * run.zoom_kick * run.zoom_kick;
    cam.target = {VIRTUAL_W * 0.5f, VIRTUAL_H * 0.5f};
    cam.offset = {VIRTUAL_W * 0.5f + shake.x, VIRTUAL_H * 0.5f + shake.y};
    cam.zoom = zoom;
    begin_camera(cam);

    draw_backdrop(game, run.theme, game.time);
    draw_stage_zones(game, run);
    draw_night(run.theme);

    draw_abilities_ground(g, run, game.time);

    // Tactical carpet-bombing corridor while Airstrike V-Squadron is sweeping overhead!
    if (run.plane_t >= 0.0f) {
        float fade = run.plane_t < 0.15f   ? run.plane_t / 0.15f
                     : run.plane_t > 1.15f ? std::max(0.0f, (1.38f - run.plane_t) / 0.23f)
                                           : 1.0f;
        Color lc = run.stats.orbital_strike ? Color{255, 95, 195, 255} : Color{255, 90, 50, 255};
        float lane_y = run.plane_y - 84.0f;
        DrawRectangleRec({0, lane_y, VIRTUAL_W, 168.0f}, with_alpha(lc, 0.12f * fade));
        line({0, lane_y}, {VIRTUAL_W, lane_y}, 3.0f, with_alpha(lc, 0.68f * fade));
        line({0, lane_y + 168.0f}, {VIRTUAL_W, lane_y + 168.0f}, 3.0f, with_alpha(lc, 0.68f * fade));
        float scroll = std::fmod(game.time * 240.0f, 72.0f);
        for (float cx = scroll - 72.0f; cx < VIRTUAL_W + 40.0f; cx += 72.0f) {
            line({cx, run.plane_y - 26.0f}, {cx + 22.0f, run.plane_y}, 3.5f, with_alpha(lc, 0.42f * fade));
            line({cx + 22.0f, run.plane_y}, {cx, run.plane_y + 26.0f}, 3.5f, with_alpha(lc, 0.42f * fade));
        }
    }

    // Sandstorm wind gust streaks!
    if (run.wind_timer > 0.0f) {
        float dir = run.wind_force > 0.0f ? 1.0f : -1.0f;
        for (int i = 0; i < 28; ++i) {
            float fi = static_cast<float>(i);
            float x = std::fmod(fi * 97.0f + game.time * 420.0f * dir + VIRTUAL_W * 4.0f, VIRTUAL_W + 120.0f) - 60.0f;
            float y = HUD_TOP + std::fmod(fi * 173.0f, WALL_TOP - HUD_TOP);
            line({x, y}, {x + dir * 75.0f, y + 8.0f}, 2.2f, Color{245, 215, 155, 115});
        }
    }

    // Boss attack telegraphs on the ground before impact.
    for (const auto& e : run.enemies) {
        if (e.dead || e.type != EnemyType::Boss || e.telegraph_t <= 0.0f) continue;
        float flash = 0.5f + 0.5f * std::sin(game.time * 24.0f);
        if (e.telegraph_kind == 1) {
            // The lane runs from the boss to where it will hit, and hardens once it locks.
            float half = e.radius * 0.95f;
            bool locked = e.telegraph_t < 0.75f;
            Vec2 a = e.pos, b{e.telegraph_x, WALL_TOP};
            fill_quad(a + Vec2{-half * 0.7f, 0}, a + Vec2{half * 0.7f, 0}, b + Vec2{half, 0}, b + Vec2{-half, 0},
                      Color{255, 60, 40, static_cast<unsigned char>(locked ? 60 + 60 * flash : 40)});
            for (float q : {-1.0f, 1.0f})
                line(a + Vec2{q * half * 0.7f, 0}, b + Vec2{q * half, 0}, 4.0f,
                     Color{255, 130, 84, static_cast<unsigned char>(locked ? 235 : 130)});
            for (int k = 0; k < 4; ++k) {
                float u = std::fmod(game.time * 1.8f + static_cast<float>(k) * 0.25f, 1.0f);
                Vec2 at = a + (b - a) * u;
                float w = half * 0.55f;
                line(at + Vec2{-w, -w * 0.5f}, at, 8.0f,
                     Color{255, 214, 150, static_cast<unsigned char>(200 * (1 - u * 0.4f))});
                line(at + Vec2{w, -w * 0.5f}, at, 8.0f,
                     Color{255, 214, 150, static_cast<unsigned char>(200 * (1 - u * 0.4f))});
            }
        } else if (e.telegraph_kind == 2) {
            ring(g, e.pos, e.radius * (1.2f + 1.0f * (1.0f - e.telegraph_t / 0.8f)),
                 Color{255, 200, 70, static_cast<unsigned char>(180 * flash)});
        } else if (e.telegraph_kind == 3) {
            line(e.pos, {e.pos.x, WALL_TOP}, 3.5f, Color{255, 80, 170, static_cast<unsigned char>(170 + 70 * flash)});
        } else if (e.telegraph_kind == 4) {
            ring(g, e.pos, e.radius * (1.1f + 0.8f * flash), Color{255, 120, 50, 210});
        } else if (e.telegraph_kind == 5) {
            ring(g, e.pos, e.radius * (1.15f + 0.7f * flash), Color{95, 235, 255, 220});
        } else if (e.telegraph_kind == 6) {
            ring(g, e.pos, e.radius * (1.2f + 0.8f * flash), Color{145, 240, 255, 225});
        } else if (e.telegraph_kind == 7) {
            // Phase Blink origin + destination warning rings!
            ring(g, e.pos, e.radius * 1.15f, Color{215, 120, 255, static_cast<unsigned char>(180 * flash)});
            Vec2 dest{std::clamp(e.telegraph_x, e.radius + 24.0f, VIRTUAL_W - e.radius - 24.0f), e.pos.y + 30.0f};
            ring(g, dest, e.radius * (0.75f + 0.35f * flash), Color{225, 130, 255, 225});
            line(e.pos, dest, 3.0f, Color{215, 120, 255, 145});
        }
    }

    // Telegraphed Boss Meteor / Ice Lance skyfalls!
    for (const auto& m : run.boss_meteors) {
        if (!m.alive || m.t < 0.0f) continue;
        float k = std::clamp(m.t / m.duration, 0.0f, 1.0f);
        Color rim = m.frost ? Color{135, 240, 255, 255} : m.color;
        DrawCircleV(m.target.to_raylib(), m.radius, with_alpha(rim, 0.22f + 0.22f * k));
        ring(g, m.target, m.radius, with_alpha(rim, 0.85f));
        ring(g, m.target, m.radius * (1.0f - k * 0.82f), Color{255, 248, 200, 240});
        // Crosshair ticks so danger zone is unmistakable!
        for (int a = 0; a < 4; ++a) {
            float ang = static_cast<float>(a) * (PI * 0.5f);
            Vec2 d{std::cos(ang), std::sin(ang)};
            line(m.target + d * (m.radius * 0.72f), m.target + d * (m.radius * 1.08f), 3.0f, Color{255, 240, 195, 225});
        }
        // Blazing falling comet/ice-lance streaking diagonally down into the reticle!
        float fall_h = (1.0f - k) * 460.0f;
        Vec2 mp = m.target + Vec2{(1.0f - k) * 95.0f, -fall_h};
        Vec2 tail = mp + Vec2{38.0f, -110.0f};
        BeginBlendMode(BLEND_ADDITIVE);
        glow(g, mp, m.frost ? 36.0f : 44.0f, with_alpha(rim, 0.85f));
        line(mp, tail, 18.0f, with_alpha(rim, 0.55f));
        line(mp, mp + Vec2{22.0f, -64.0f}, 9.0f, Color{255, 240, 175, 225});
        EndBlendMode();
        disc(g, mp, m.frost ? 12.0f : 16.0f, m.frost ? Color{180, 248, 255, 255} : rim);
        disc(g, mp, 7.5f, WHITE);
    }

    // Traveling EMP Disruptor Bolts!
    if (!run.emp_bolts.empty()) {
        BeginBlendMode(BLEND_ADDITIVE);
        for (const auto& eb : run.emp_bolts) {
            if (!eb.alive) continue;
            glow(g, eb.pos, 26.0f, with_alpha(eb.color, 0.85f));
            disc(g, eb.pos, 8.0f, WHITE);
            ring(g, eb.pos, 14.0f + 3.0f * std::sin(game.time * 24.0f), eb.color);
        }
        EndBlendMode();
    }

    // Warlord tactical 190px ground aura rings drawn cleanly beneath all enemies.
    for (const auto& e : run.enemies) {
        if (e.dead || e.type != EnemyType::Warlord || e.freeze_timer > 0.0f) continue;
        float pulse = 0.65f + 0.35f * std::sin(game.time * 5.0f);
        DrawCircleLinesV(e.pos.to_raylib(), 190.0f, Color{255, 180, 65, static_cast<unsigned char>(65 * pulse)});
    }

    // Active boss seismic waves and sweeping eye beams in a single batched additive pass.
    if (!run.boss_waves.empty() || !run.boss_beams.empty()) {
        BeginBlendMode(BLEND_ADDITIVE);
        for (const auto& w : run.boss_waves) {
            ellipse(g, w.pos, w.width * 0.65f, 22.0f, with_alpha(w.color, 0.55f));
            line({w.pos.x - w.width * 0.5f, w.pos.y}, {w.pos.x + w.width * 0.5f, w.pos.y}, 8.0f, WHITE);
        }
        for (const auto& b : run.boss_beams) {
            float dy = WALL_TOP - b.origin.y;
            float hit_x = b.origin.x + dy / std::max(0.12f, std::tan(b.angle));
            line(b.origin, {hit_x, WALL_TOP}, 28.0f, with_alpha(b.color, 0.4f));
            line(b.origin, {hit_x, WALL_TOP}, 12.0f, with_alpha(b.color, 0.85f));
            line(b.origin, {hit_x, WALL_TOP}, 5.0f, WHITE);
            glow(g, {hit_x, WALL_TOP}, 36.0f, with_alpha(b.color, 0.85f));
        }
        EndBlendMode();
    }

    draw_shells(game, run);
    // Giant spinning, laughing Dad Salama heads arcing across the battlefield!
    for (const auto& h : run.salama_heads) {
        if (h.t < 0.0f) continue;
        float k = std::clamp(h.t / h.duration, 0.0f, 1.0f);
        Vec2 ground = h.from + (h.to - h.from) * k;
        float arc = std::sin(k * PI) * (h.bounces > 0 ? 155.0f : 95.0f);
        float puff = k > 0.75f ? (k - 0.75f) / 0.25f : 0.0f;
        ellipse(g, ground, 22.0f + 14.0f * k, 8.0f + 5.0f * k, Color{0, 0, 0, 95});
        ring(g, h.to, h.radius * (0.25f + 0.75f * k), Color{255, 215, 65, static_cast<unsigned char>(175 * k)});
        draw_salama_head(g, ground + Vec2{0, -arc}, 34.0f + 10.0f * std::sin(k * PI), h.rot, game.time, puff);
    }

    static std::vector<const Enemy*> order;
    order.clear();
    if (order.capacity() < run.enemies.size()) order.reserve(run.enemies.size());
    for (const auto& e : run.enemies) {
        if (!e.dead) order.push_back(&e);
    }
    // A boss sorts by its feet and then some, so the crowd around it never swallows it.
    std::ranges::sort(order, {},
                      [](const Enemy* e) { return e->pos.y + (e->type == EnemyType::Boss ? e->radius * 1.6f : 0.0f); });
    for (const Enemy* e : order) {
        if (e->type == EnemyType::Boss) {
            const BossGenome& gen = e->mini_boss ? run.mini_boss : run.boss;
            draw_boss(g, gen, run.theme.biome, e->pos, e->radius, e->anim, e->flash, e->enraged, game.time,
                      e->shield_max > 0.0f ? std::max(0.0f, e->shield_hp / e->shield_max) : 0.0f,
                      e->phase2 || e->phase3);
            if (e->entering || e->phase_invuln > 0.0f) {
                float p = 0.6f + 0.4f * std::sin(game.time * 18.0f);
                ring(g, e->pos, e->radius * (1.35f + 0.1f * p),
                     Color{255, 235, 145, static_cast<unsigned char>(210 * p)});
            }
            if (e->exposed_t > 0.0f) {
                float p = 0.5f + 0.5f * std::sin(game.time * 16.0f);
                DrawRing(e->pos.to_raylib(), e->radius * 1.2f, e->radius * 1.2f + 5.0f + 4.0f * p, 0, 360, 48,
                         Color{255, 236, 130, static_cast<unsigned char>(150 + 100 * p)});
            }
            if (e->broken_t > 0.0f) {
                for (int k = 0; k < 5; ++k) {
                    float a = game.time * 4.0f + static_cast<float>(k) * 2.0f * PI / 5.0f;
                    Vec2 q = e->pos + Vec2{std::cos(a) * e->radius * 0.8f, -e->radius * 1.05f + std::sin(a) * 14.0f};
                    star_shape(g, q, 13.0f, Color{120, 80, 10, 255});
                    star_shape(g, q, 10.0f, Color{255, 230, 100, 255});
                }
            }
            if (e->telegraph_t > 0.0f) {
                // Every wind-up reads the same way: a closing amber ring that says "shoot now".
                float k = std::clamp(e->telegraph_t / 1.15f, 0.0f, 1.0f);
                float rad = e->radius * (1.2f + 0.9f * k);
                DrawRing(e->pos.to_raylib(), rad - 3.0f, rad + 3.0f, 0, 360, 48, Color{255, 226, 110, 235});
                for (int q = 0; q < 4; ++q) {
                    float a = static_cast<float>(q) * PI * 0.5f + game.time * 1.4f;
                    Vec2 d{std::cos(a), std::sin(a)}, n{-d.y, d.x};
                    Vec2 at = e->pos + d * (rad + 5.0f);
                    fill_tri(at + n * 13.0f + d * 17.0f, at - n * 13.0f + d * 17.0f, at, Color{255, 240, 170, 255});
                }
            }
            if (e->plate_timer > 0.0f) {
                DrawPolyLinesEx(e->pos.to_raylib(), 6, e->radius * 1.32f, game.time * 24.0f, 4.5f,
                                Color{245, 210, 110, 230});
            }
            if (e->is_clone) {
                for (int q = 0; q < 3; ++q) {
                    float y = std::fmod(game.time * 90.0f + static_cast<float>(q) * e->radius * 0.8f, e->radius * 2.4f);
                    line(e->pos + Vec2{-e->radius, y - e->radius * 1.2f},
                         e->pos + Vec2{e->radius, y - e->radius * 1.2f}, 4.0f, Color{230, 160, 255, 90});
                }
            }
            continue;
        }
        if (e->type == EnemyType::Flyer) continue;
        if (e->type == EnemyType::Barrel) {
            draw_barrel(g, e->pos, e->radius, e->flash, e->hp / e->max_hp, game.time);
            continue;
        }
        if (e->charm > 0.0f) {
            float bob = std::sin(game.time * 5.0f + e->wobble_seed) * 3.0f;
            draw_heart(e->pos + Vec2{0, -e->radius - 14 + bob}, std::max(4.0f, e->radius * 0.28f),
                       Color{255, 110, 160, 230});
        }
        if (e->soul_shield_t > 0.0f) {
            ring(g, e->pos, e->radius * 1.26f, Color{120, 255, 205, 195});
        }
        if (e->phase_ghost_t > 0.0f) {
            glow(g, e->pos, e->radius * 2.0f, Color{205, 120, 255, 160});
            ring(g, e->pos, e->radius * 1.35f, Color{235, 175, 255, 210});
            continue;
        }
        float rage_k = e->type == EnemyType::Berserker ? std::clamp(1.0f - e->hp / e->max_hp, 0.0f, 1.0f) : 0.0f;
        draw_monster(g, e->type, e->pos, e->radius, e->anim, e->flash, e->slow_timer > 0.0f, e->elite, game.time,
                     e->shield_max > 0.0f ? std::max(0.0f, e->shield_hp / e->shield_max) : 0.0f, e->shield_flash,
                     e->armor > 0.0f, run.theme.enemy_tint, run.theme.enemy_tint_amount, run.theme.biome, e->hurt,
                     e->freeze_timer > 0.0f, e->burrowed, e->corrode_timer > 0.0f,
                     e->warlord_buff > 0.0f || e->rally_t > 0.0f, rage_k, static_cast<int>(e->wobble_seed));
        bool show_bar =
            (e->type == EnemyType::Brute || e->type == EnemyType::Spitter || e->type == EnemyType::Exploder ||
             e->type == EnemyType::Splitter || e->type == EnemyType::Shielder || e->type == EnemyType::Healer ||
             e->type == EnemyType::Burrower || e->type == EnemyType::Berserker || e->type == EnemyType::Warlord ||
             e->type == EnemyType::Phantom || e->type == EnemyType::Juggernaut || e->type == EnemyType::Disruptor ||
             e->type == EnemyType::Necromancer || e->elite || e->mini_boss) &&
            e->hp < e->max_hp && !e->burrowed;
        if (show_bar && !(e->type == EnemyType::Boss && !e->mini_boss)) {
            float w = e->radius * 1.8f;
            bar({e->pos.x - w * 0.5f, e->pos.y - e->radius - 16, w, 7}, e->hp / e->max_hp, Color{240, 70, 60, 255},
                Color{0, 0, 0, 150});
        }
    }

    draw_abilities_air(g, run, game.time);
    for (const auto& b : run.boss_deaths) draw_boss_death(game, run, b);
    for (const auto& p : run.prisms) draw_prism(game, p);
    for (const auto& gate : run.gates) draw_gate(game, gate);
    for (const Enemy* e : order) {
        if (e->type != EnemyType::Flyer) continue;
        draw_monster(g, e->type, e->pos, e->radius, e->anim, e->flash, e->slow_timer > 0.0f, e->elite, game.time, 0.0f,
                     0.0f, false, run.theme.enemy_tint, run.theme.enemy_tint_amount, run.theme.biome, e->hurt,
                     e->freeze_timer > 0.0f);
    }
    for (const auto& f : run.loot) draw_loot(game, f);

    draw_night_lights(game, run);
    draw_projectiles(game, run);

    draw_particles(game, run, false);
    BeginBlendMode(BLEND_ADDITIVE);
    draw_particles(game, run, true);
    EndBlendMode();

    draw_wall(run);
    if (run.collapse_t < 0.0f) draw_turrets(game, run);

    draw_deck_strikes(game, run);
    int visible = visible_soldiers(run.soldiers);
    // Dynamic tactical formation guide hugging the actual soldier extents in every formation!
    if (visible > 0 && run.collapse_t < 0.0f) {
        float min_x = 1e9f, max_x = -1e9f, min_y = 1e9f, max_y = -1e9f;
        for (int i = 0; i < visible; ++i) {
            Vec2 o = run.soldier_off_cur[static_cast<size_t>(i)];
            min_x = std::min(min_x, o.x);
            max_x = std::max(max_x, o.x);
            min_y = std::min(min_y, o.y);
            max_y = std::max(max_y, o.y);
        }
        float pad_x = 22.0f;
        float pad_top = 18.0f;
        float pad_bot = 16.0f;
        Rectangle box{run.squad_x + min_x - pad_x, SQUAD_Y + min_y - pad_top, (max_x - min_x) + pad_x * 2.0f,
                      (max_y - min_y) + pad_top + pad_bot};
        Color fc = run.formation == Formation::Wedge   ? Color{255, 195, 70, 80}
                   : run.formation == Formation::Guard ? Color{110, 220, 150, 75}
                                                       : Color{110, 195, 255, 70};
        if (run.formation == Formation::Wedge) {
            Vec2 tip{run.squad_x, box.y - 2.0f};
            Vec2 bl{box.x, box.y + box.height};
            Vec2 br{box.x + box.width, box.y + box.height};
            tri(tip, bl, br, with_alpha(fc, 0.22f));
            line(bl, tip, 3.0f, fc);
            line(br, tip, 3.0f, fc);
        } else {
            DrawRectangleRounded(box, 0.3f, 6, with_alpha(fc, 0.32f));
            DrawRectangleRoundedLinesEx(box, 0.3f, 6, 2.0f, fc);
        }
    }
    for (int i = visible - 1; i >= 0; --i) {
        Vec2 p = Vec2{run.squad_x, SQUAD_Y} + run.soldier_off_cur[static_cast<size_t>(i)];
        float bob = std::sin(game.time * 10.0f + static_cast<float>(i)) *
                    (std::abs(run.squad_target_x - run.squad_x) > 4 ? 2.0f : 0.0f);
        UnitType u = run.squad[static_cast<size_t>(i) % run.squad.size()];
        float join = std::min(1.0f, run.soldier_join[static_cast<size_t>(i)]);
        float drop = join > 0.0f ? -std::sin(join * PI * 0.5f) * 60.0f : 0.0f;
        float pop = join > 0.0f ? 1.0f + 0.35f * std::sin(join * PI) : 1.0f;
        if (run.frenzy_t > 0.0f) glow(g, p + Vec2{0, bob}, 24.0f, Color{255, 200, 60, 80});
        if (join > 0.0f) ellipse(g, p + Vec2{0, 9}, 11.0f * (1.0f - join * 0.6f), 4.0f, Color{0, 0, 0, 60});
        draw_soldier(g, p + Vec2{0, bob + drop}, run.soldier_recoil[static_cast<size_t>(i)], u, SOLDIER_SCALE * pop,
                     game.time, run.theme.biome, run.unit_levels[static_cast<size_t>(u)]);
    }
    draw_corpses(game, run);
    if (run.collapse_t < 0.0f && run.soldiers > 0) {
        KidPose pose = run.frenzy_t > 0.0f           ? KidPose::Rally
                       : run.phase == WavePhase::Won ? KidPose::Cheer
                                                     : KidPose::Idle;
        draw_kid(g, Kid::Omar, {omar_x(run.squad_x, visible, run.formation), SQUAD_Y + 22}, 0.95f, pose, game.time);
    }
    if (run.collapse_t >= 0.0f) draw_wall_collapse(run, g);
    if (run.ali_t >= 0.0f) {
        float t = run.ali_t;
        float rise = t < 0.25f ? 1.0f - t / 0.25f : t > 1.9f ? (t - 1.9f) / 0.3f : 0.0f;
        float hop = std::abs(std::sin(t * 6.0f)) * 10.0f * (1.0f - rise);
        Vec2 feet{VIRTUAL_W * 0.5f, WALL_TOP - 8.0f + rise * 120.0f - hop};
        glow(g, feet + Vec2{0, -60}, 150, Color{255, 140, 190, static_cast<unsigned char>(125 * (1.0f - rise))});
        draw_kid(g, Kid::Ali, feet, 1.6f * (1.0f - 0.3f * rise), KidPose::Peace, game.time);
    }
    if (run.salama_t >= 0.0f) {
        float t = run.salama_t;
        float rise = t < 0.25f ? 1.0f - t / 0.25f : t > 1.9f ? (t - 1.9f) / 0.3f : 0.0f;
        float hop = std::abs(std::sin(t * 7.0f)) * 12.0f * (1.0f - rise);
        Vec2 feet{VIRTUAL_W * 0.5f, WALL_TOP - 8.0f + rise * 120.0f - hop};
        glow(g, feet + Vec2{0, -64}, 160, Color{255, 215, 75, static_cast<unsigned char>(135 * (1.0f - rise))});
        draw_kid(g, Kid::Salama, feet, 1.65f * (1.0f - 0.3f * rise), KidPose::BabaThrow, game.time);
    }

    if (run.plane_t >= 0.0f) {
        // 3-Jet V-Formation Strike Squadron: crisp swept-wing fighter jets flying left-to-right!
        float lead_x = -120.0f + run.plane_t * (VIRTUAL_W + 280.0f) / 1.35f;
        const Vec2 offsets[3] = {{0.0f, -42.0f}, {-88.0f, -112.0f}, {-88.0f, 28.0f}};
        const float scales[3] = {1.0f, 0.78f, 0.78f};
        bool orb = run.stats.orbital_strike;
        Color hull = orb ? Color{118, 92, 146, 255} : Color{116, 130, 148, 255};
        Color hull_hi = brighten(hull, 0.28f);
        Color hull_lo = darken(hull, 0.34f);
        Color stripe = orb ? Color{255, 95, 200, 255} : Color{235, 75, 50, 255};
        Color ab_outer = orb ? Color{255, 95, 200, 235} : Color{255, 130, 40, 235};
        Color ab_inner = Color{255, 245, 190, 250};

        auto draw_jet_shape = [&](Vec2 c, float s, Color col) {
            // Swept delta main wings
            tri(c + Vec2{24 * s, 0}, c + Vec2{-24 * s, -54 * s}, c + Vec2{-34 * s, -50 * s}, col);
            tri(c + Vec2{24 * s, 0}, c + Vec2{-34 * s, -50 * s}, c + Vec2{-14 * s, 0}, col);
            tri(c + Vec2{24 * s, 0}, c + Vec2{-14 * s, 0}, c + Vec2{-34 * s, 50 * s}, col);
            tri(c + Vec2{24 * s, 0}, c + Vec2{-34 * s, 50 * s}, c + Vec2{-24 * s, 54 * s}, col);
            // Tail stabilizers
            tri(c + Vec2{-22 * s, 0}, c + Vec2{-44 * s, -24 * s}, c + Vec2{-48 * s, -20 * s}, col);
            tri(c + Vec2{-22 * s, 0}, c + Vec2{-48 * s, -20 * s}, c + Vec2{-38 * s, 0}, col);
            tri(c + Vec2{-22 * s, 0}, c + Vec2{-38 * s, 0}, c + Vec2{-48 * s, 20 * s}, col);
            tri(c + Vec2{-22 * s, 0}, c + Vec2{-48 * s, 20 * s}, c + Vec2{-44 * s, 24 * s}, col);
            // Sleek pointed fuselage
            tri(c + Vec2{56 * s, 0}, c + Vec2{18 * s, -10 * s}, c + Vec2{18 * s, 10 * s}, col);
            DrawRectangleRounded({c.x - 42 * s, c.y - 10 * s, 62 * s, 20 * s}, 0.5f, 4, col);
        };

        // Ground shadows swept dramatically beneath each fighter jet
        for (int j = 0; j < 3; ++j) {
            Vec2 jp{lead_x + offsets[j].x, run.plane_y + offsets[j].y};
            draw_jet_shape(jp + Vec2{-28.0f, 88.0f}, scales[j] * 0.92f, Color{10, 14, 24, 72});
        }
        // Single batched additive pass for contrails + roaring twin afterburners!
        BeginBlendMode(BLEND_ADDITIVE);
        for (int j = 0; j < 3; ++j) {
            Vec2 jp{lead_x + offsets[j].x, run.plane_y + offsets[j].y};
            float s = scales[j];
            float flick = 0.78f + 0.22f * std::sin(game.time * 48.0f + static_cast<float>(j) * 2.1f);
            line({jp.x - 28.0f * s, jp.y - 52.0f * s}, {jp.x - 170.0f * s, jp.y - 52.0f * s}, 3.2f * s,
                 Color{225, 240, 255, 110});
            line({jp.x - 28.0f * s, jp.y + 52.0f * s}, {jp.x - 170.0f * s, jp.y + 52.0f * s}, 3.2f * s,
                 Color{225, 240, 255, 110});
            for (int e = -1; e <= 1; e += 2) {
                Vec2 eng = jp + Vec2{-42.0f * s, static_cast<float>(e) * 7.5f * s};
                glow(g, eng, 26.0f * s * flick, ab_outer);
                tri(eng + Vec2{0, -5.5f * s}, eng + Vec2{0, 5.5f * s}, eng + Vec2{-46.0f * s * flick, 0}, ab_outer);
                tri(eng + Vec2{0, -3.0f * s}, eng + Vec2{0, 3.0f * s}, eng + Vec2{-26.0f * s * flick, 0}, ab_inner);
            }
        }
        EndBlendMode();
        // Crisp fighter jet bodies, squadron wing stripes, glass canopies & navigation strobes!
        for (int j = 0; j < 3; ++j) {
            Vec2 jp{lead_x + offsets[j].x, run.plane_y + offsets[j].y};
            float s = scales[j];
            draw_jet_shape(jp, s * 1.06f, Color{24, 28, 38, 255});
            draw_jet_shape(jp, s, hull);
            // Wing squadron stripes & fuselage highlight
            line(jp + Vec2{-14 * s, -34 * s}, jp + Vec2{-25 * s, -45 * s}, 5.0f * s, stripe);
            line(jp + Vec2{-14 * s, 34 * s}, jp + Vec2{-25 * s, 45 * s}, 5.0f * s, stripe);
            line(jp + Vec2{44 * s, 0}, jp + Vec2{-32 * s, 0}, 5.0f * s, hull_hi);
            // Twin dark engine nozzles
            DrawRectangleRec({jp.x - 45 * s, jp.y - 11 * s, 8 * s, 7 * s}, hull_lo);
            DrawRectangleRec({jp.x - 45 * s, jp.y + 4 * s, 8 * s, 7 * s}, hull_lo);
            // Glowing cyan glass canopy
            ellipse(g, jp + Vec2{16 * s, 0}, 15 * s, 5.8f * s, Color{22, 34, 48, 255});
            ellipse(g, jp + Vec2{17 * s, 0}, 12.5f * s, 4.4f * s, Color{110, 225, 255, 255});
            ellipse(g, jp + Vec2{20 * s, -1.5f * s}, 5.5f * s, 1.8f * s, Color{235, 252, 255, 230});
            // Wingtip navigation strobes
            float blink = std::sin(game.time * 18.0f + static_cast<float>(j)) > 0.0f ? 1.0f : 0.35f;
            disc(g, jp + Vec2{-28 * s, -52 * s}, 3.6f * s, with_alpha(Color{255, 70, 60, 255}, blink));
            disc(g, jp + Vec2{-28 * s, 52 * s}, 3.6f * s, with_alpha(Color{80, 255, 120, 255}, blink));
        }
    }

    for (const auto& f : run.coin_flies) {
        disc(g, f.pos, 10, Color{150, 100, 10, 255});
        disc(g, f.pos, 8, Color{255, 205, 50, 255});
        disc(g, f.pos + Vec2{-2, -2}, 3, Color{255, 255, 220, 200});
    }

    for (const auto& t : run.texts) {
        float age = t.max_life - t.life;
        float pop = age < 0.1f ? 0.6f + 4.0f * age : 1.0f;
        float a = std::min(1.0f, t.life / (t.max_life * 0.35f));
        text(g, t.text, t.pos, t.size * pop, with_alpha(t.color, a));
    }

    end_camera();
    draw_vignette();

    if (run.flash > 0.0f) {
        DrawRectangle(0, 0, VIRTUAL_W, VIRTUAL_H, Color{255, 255, 255, static_cast<unsigned char>(run.flash * 180)});
    }
    float ratio = run.wall_hp / run.stats.wall_max;
    if (ratio < 0.3f && run.phase != WavePhase::Won) {
        float k = (0.3f - ratio) / 0.3f * (0.6f + 0.4f * std::sin(game.time * 6.0f));
        DrawRectangleGradientV(0, VIRTUAL_H - 420, VIRTUAL_W, 420, Color{255, 0, 0, 0},
                               Color{255, 0, 0, static_cast<unsigned char>(k * 90)});
    }
}

} // namespace ls
