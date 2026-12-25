#include "game/card_art.hpp"
#include "core/game.hpp"
#include "core/ui_kit.hpp"
#include "game/pen.hpp"
#include "game/render.hpp"
#include <cmath>

namespace ls {

namespace {
constexpr Color GOLD_TINT{255, 205, 60, 255};
}

void draw_card_icon(Game& game, CardId id, Vec2 c, float s) {
    const auto& g = game.gfx;
    Color w{255, 245, 220, 255};
    auto bullet = [&](Vec2 p, float ang, float len) {
        Vec2 d{std::cos(ang), std::sin(ang)};
        line(p - d * len * 0.5f, p + d * len * 0.5f, s * 0.12f, Color{255, 210, 90, 255});
        disc(g, p + d * len * 0.5f, s * 0.08f, w);
    };
    switch (id) {
    case CardId::Multishot:
        for (int k = -1; k <= 1; ++k)
            bullet(c + Vec2{static_cast<float>(k) * s * 0.3f, 0}, -PI / 2 + static_cast<float>(k) * 0.35f, s * 0.8f);
        break;
    case CardId::RapidFire:
        for (int k = 0; k < 3; ++k) {
            float y = c.y + s * 0.3f - static_cast<float>(k) * s * 0.3f;
            line({c.x - s * 0.35f, y + s * 0.15f}, {c.x, y - s * 0.12f}, s * 0.12f, w);
            line({c.x + s * 0.35f, y + s * 0.15f}, {c.x, y - s * 0.12f}, s * 0.12f, w);
        }
        break;
    case CardId::HeavyRounds:
        DrawRectangleRounded({c.x - s * 0.32f, c.y - s * 0.25f, s * 0.64f, s * 0.85f}, 0.15f, 4,
                             Color{190, 140, 50, 255});
        DrawRectangleRounded({c.x - s * 0.32f, c.y + s * 0.42f, s * 0.64f, s * 0.18f}, 0.3f, 4,
                             Color{150, 100, 30, 255});
        disc(g, c + Vec2{0, -s * 0.25f}, s * 0.32f, Color{230, 190, 90, 255});
        DrawRectangleRounded({c.x - s * 0.2f, c.y - s * 0.4f, s * 0.12f, s * 0.7f}, 0.5f, 4, Color{255, 240, 200, 120});
        break;
    case CardId::Piercing:
        disc(g, c, s * 0.3f, Color{200, 80, 80, 255});
        line(c + Vec2{0, s * 0.6f}, c + Vec2{0, -s * 0.6f}, s * 0.1f, w);
        DrawTriangle({c.x, c.y - s * 0.75f}, {c.x - s * 0.15f, c.y - s * 0.5f}, {c.x + s * 0.15f, c.y - s * 0.5f}, w);
        break;
    case CardId::Ricochet:
        line(c + Vec2{-s * 0.5f, s * 0.5f}, c + Vec2{-s * 0.1f, -s * 0.4f}, s * 0.1f, w);
        line(c + Vec2{-s * 0.1f, -s * 0.4f}, c + Vec2{s * 0.2f, s * 0.2f}, s * 0.1f, w);
        line(c + Vec2{s * 0.2f, s * 0.2f}, c + Vec2{s * 0.5f, -s * 0.5f}, s * 0.1f, w);
        break;
    case CardId::Incendiary:
    case CardId::Inferno:
        BeginBlendMode(BLEND_ADDITIVE);
        glow(g, c + Vec2{0, s * 0.1f}, s * 0.9f, Color{255, 90, 20, 200});
        glow(g, c + Vec2{0, -s * 0.05f}, s * 0.6f, Color{255, 170, 50, 230});
        glow(g, c + Vec2{0, s * 0.1f}, s * 0.28f, Color{255, 250, 210, 255});
        EndBlendMode();
        if (id == CardId::Inferno) ring(g, c, s * 0.8f, Color{255, 120, 40, 255});
        break;
    case CardId::Cryo:
    case CardId::Shatter:
        for (int k = 0; k < 3; ++k) {
            float a = static_cast<float>(k) * PI / 3.0f;
            Vec2 d{std::cos(a) * s * 0.6f, std::sin(a) * s * 0.6f};
            line(c - d, c + d, s * 0.1f, Color{190, 235, 255, 255});
        }
        if (id == CardId::Shatter) {
            for (int k = 0; k < 6; ++k) {
                float a = static_cast<float>(k) * PI / 3.0f + 0.5f;
                disc(g, c + Vec2{std::cos(a), std::sin(a)} * s * 0.8f, s * 0.08f, w);
            }
        }
        break;
    case CardId::Explosive:
        DrawPoly(c.to_raylib(), 8, s * 0.6f, 22.5f, Color{255, 140, 40, 255});
        DrawPoly(c.to_raylib(), 8, s * 0.35f, 0, Color{255, 230, 120, 255});
        break;
    case CardId::Critical:
        ring(g, c, s * 0.55f, Color{255, 90, 70, 255});
        line(c + Vec2{-s * 0.7f, 0}, c + Vec2{s * 0.7f, 0}, s * 0.07f, Color{255, 90, 70, 255});
        line(c + Vec2{0, -s * 0.7f}, c + Vec2{0, s * 0.7f}, s * 0.07f, Color{255, 90, 70, 255});
        disc(g, c, s * 0.1f, w);
        break;
    case CardId::ChainLightning:
    case CardId::ThunderGod: {
        Color b{200, 190, 255, 255};
        Vec2 pts[] = {{c.x + s * 0.2f, c.y - s * 0.7f},
                      {c.x - s * 0.2f, c.y},
                      {c.x + s * 0.15f, c.y},
                      {c.x - s * 0.2f, c.y + s * 0.7f}};
        for (int k = 0; k < 3; ++k) line(pts[k], pts[k + 1], s * 0.14f, b);
        if (id == CardId::ThunderGod) glow(g, c, s * 1.2f, Color{200, 190, 255, 120});
        break;
    }
    case CardId::Airstrike:
    case CardId::OrbitalStrike:
        if (id == CardId::OrbitalStrike) {
            BeginBlendMode(BLEND_ADDITIVE);
            glow(g, c, s * 1.0f, Color{255, 90, 180, 170});
            EndBlendMode();
        }
        if (auto* t = game.assets.get_texture("plane")) {
            DrawTexturePro(*t, {0, 0, static_cast<float>(t->width), static_cast<float>(t->height)},
                           {c.x, c.y, s * 1.6f, s * 1.6f}, {s * 0.8f, s * 0.8f}, 0,
                           id == CardId::OrbitalStrike ? Color{255, 190, 230, 255} : WHITE);
        }
        break;
    case CardId::Reinforcements:
        for (int k = 0; k < 3; ++k)
            draw_soldier_preview(game, c.x + static_cast<float>(k - 1) * s * 0.55f,
                                 c.y + (k == 1 ? -s * 0.1f : s * 0.15f), s / 34.0f, 0);
        break;
    case CardId::Fortify:
    case CardId::FortressOverdrive:
        DrawRectangleRec({c.x - s * 0.6f, c.y - s * 0.2f, s * 1.2f, s * 0.6f}, Color{170, 160, 150, 255});
        for (int k = 0; k < 3; ++k)
            DrawRectangleRec({c.x - s * 0.6f + static_cast<float>(k) * s * 0.45f, c.y - s * 0.45f, s * 0.3f, s * 0.3f},
                             Color{190, 180, 170, 255});
        line(c + Vec2{-s * 0.6f, s * 0.1f}, c + Vec2{s * 0.6f, s * 0.1f}, 3, Color{90, 80, 70, 255});
        if (id == CardId::FortressOverdrive) ring(g, c, s * 0.82f, Color{120, 230, 255, 255});
        break;
    case CardId::Plunder:
        for (int k = 0; k < 3; ++k)
            ui::icon(g, Icon::Coin,
                     c + Vec2{static_cast<float>(k - 1) * s * 0.35f, static_cast<float>(k % 2) * s * 0.2f}, s * 0.3f,
                     WHITE);
        break;
    case CardId::CallIn:
        for (int k = 0; k < 3; ++k) {
            draw_soldier_preview(game, c.x + static_cast<float>(k - 1) * s * 0.55f,
                                 c.y + (k == 1 ? -s * 0.1f : s * 0.15f), s / 34.0f, 1 + k * 2);
        }
        break;
    case CardId::GateMaster:
        DrawRectangleRounded({c.x - s * 0.6f, c.y - s * 0.3f, s * 1.2f, s * 0.6f}, 0.3f, 4, Color{60, 170, 255, 200});
        text(g, "+", c, s * 0.8f, w);
        break;
    case CardId::BulletStorm:
        for (int k = -2; k <= 2; ++k)
            bullet(c + Vec2{static_cast<float>(k) * s * 0.22f, 0}, -PI / 2 + static_cast<float>(k) * 0.25f, s * 0.9f);
        break;
    case CardId::Overclock:
        DrawPoly(c.to_raylib(), 8, s * 0.52f, 22.5f, Color{255, 195, 70, 255});
        disc(g, c, s * 0.26f, Color{40, 44, 64, 255});
        ring(g, c, s * 0.72f, Color{120, 220, 255, 220});
        break;
    case CardId::FieldRepair:
        DrawRectangleRounded({c.x - s * 0.22f, c.y - s * 0.58f, s * 0.44f, s * 1.16f}, 0.3f, 4,
                             Color{110, 245, 145, 255});
        DrawRectangleRounded({c.x - s * 0.58f, c.y - s * 0.22f, s * 1.16f, s * 0.44f}, 0.3f, 4,
                             Color{110, 245, 145, 255});
        break;
    case CardId::Executioner:
        line(c + Vec2{-s * 0.5f, -s * 0.5f}, c + Vec2{s * 0.5f, s * 0.5f}, s * 0.16f, Color{255, 85, 75, 255});
        line(c + Vec2{s * 0.5f, -s * 0.5f}, c + Vec2{-s * 0.5f, s * 0.5f}, s * 0.16f, Color{255, 85, 75, 255});
        ring(g, c, s * 0.62f, GOLD_TINT);
        break;
    case CardId::ShockwaveRounds:
        ring(g, c, s * 0.75f, Color{130, 225, 255, 240});
        ring(g, c, s * 0.48f, Color{190, 240, 255, 220});
        disc(g, c, s * 0.2f, w);
        break;
    case CardId::Adrenaline:
        BeginBlendMode(BLEND_ADDITIVE);
        glow(g, c, s * 0.85f, Color{255, 165, 50, 200});
        EndBlendMode();
        DrawTriangle({c.x, c.y - s * 0.65f}, {c.x - s * 0.45f, c.y + s * 0.1f}, {c.x + s * 0.1f, c.y + s * 0.1f},
                     GOLD_TINT);
        DrawTriangle({c.x, c.y + s * 0.65f}, {c.x + s * 0.45f, c.y - s * 0.1f}, {c.x - s * 0.1f, c.y - s * 0.1f}, w);
        break;
    case CardId::PhantomBarrage:
        BeginBlendMode(BLEND_ADDITIVE);
        glow(g, c, s * 0.9f, Color{185, 120, 255, 180});
        EndBlendMode();
        for (int k = -1; k <= 1; k += 2) {
            line(c + Vec2{0, s * 0.5f}, c + Vec2{static_cast<float>(k) * s * 0.5f, -s * 0.5f}, s * 0.13f,
                 Color{210, 165, 255, 255});
        }
        disc(g, c + Vec2{0, s * 0.5f}, s * 0.16f, w);
        break;
    case CardId::Skyfall:
    case CardId::Armageddon: {
        bool evo = id == CardId::Armageddon;
        for (int k = evo ? -1 : 0; k <= (evo ? 1 : 0); ++k) {
            Vec2 p = c + Vec2{static_cast<float>(k) * s * 0.5f - s * 0.14f,
                              s * (0.34f - 0.22f * std::abs(static_cast<float>(k)))};
            float z = s * (evo ? 0.24f : 0.36f);
            fill_tri(p + Vec2{-z, -z * 0.4f}, p + Vec2{z * 0.5f, z * 0.9f}, p + Vec2{z * 2.4f, -z * 2.6f},
                     Color{255, 110, 36, 255});
            fill_tri(p + Vec2{-z * 0.5f, -z * 0.3f}, p + Vec2{z * 0.3f, z * 0.5f}, p + Vec2{z * 1.6f, -z * 1.8f},
                     Color{255, 220, 110, 255});
            DrawPoly(p.to_raylib(), 7, z, 10, Color{104, 54, 44, 255});
            DrawPoly((p - Vec2{z * 0.2f, z * 0.2f}).to_raylib(), 6, z * 0.5f, 0, Color{255, 150, 70, 255});
        }
        break;
    }
    case CardId::SawDrone:
    case CardId::Buzzstorm: {
        Color m = id == CardId::Buzzstorm ? Color{255, 206, 84, 255} : Color{206, 214, 232, 255};
        for (int k = 0; k < 10; ++k) {
            float a = static_cast<float>(k) * 0.628f + game.time * 2.0f;
            Vec2 d{std::cos(a), std::sin(a)}, l{std::cos(a + 0.45f), std::sin(a + 0.45f)};
            fill_tri(c + d * (s * 0.44f), c + l * (s * 0.44f), c + l * (s * 0.8f), m);
        }
        disc(g, c, s * 0.52f, m);
        disc(g, c, s * 0.38f, darken(m, 0.3f));
        disc(g, c, s * 0.16f, Color{90, 226, 255, 255});
        break;
    }
    case CardId::FrostOrb:
    case CardId::WinterStar:
        for (int k = 0; k < 8; ++k) {
            float a = static_cast<float>(k) * PI / 4 + (id == CardId::WinterStar ? game.time * 0.6f : 0.0f);
            Vec2 d{std::cos(a), std::sin(a)}, n{-d.y, d.x};
            fill_tri(c + d * (s * 0.3f) + n * (s * 0.14f), c + d * (s * 0.3f) - n * (s * 0.14f),
                     c + d * (s * (k % 2 ? 0.62f : 0.86f)), Color{150, 228, 255, 255});
        }
        disc(g, c, s * 0.4f, Color{70, 170, 232, 255});
        disc(g, c + Vec2{-s * 0.1f, -s * 0.12f}, s * 0.2f, WHITE);
        break;
    case CardId::GravityWell:
    case CardId::BlackHole: {
        Color a1 = id == CardId::BlackHole ? Color{255, 150, 70, 255} : Color{170, 100, 255, 255};
        for (int arm = 0; arm < 3; ++arm)
            for (int k = 0; k < 12; ++k) {
                float u = static_cast<float>(k) / 12.0f,
                      a = static_cast<float>(arm) * 2.094f + u * 3.6f - game.time * 1.4f;
                disc(g, c + Vec2{std::cos(a), std::sin(a)} * (s * (0.8f - 0.58f * u)), s * (0.13f - 0.07f * u),
                     brighten(a1, u * 0.5f));
            }
        disc(g, c, s * 0.24f, Color{8, 2, 20, 255});
        break;
    }
    case CardId::Minefield:
    case CardId::Doomfield:
        for (int k = 0; k < (id == CardId::Doomfield ? 3 : 1); ++k) {
            Vec2 p = c + (id == CardId::Doomfield
                              ? Vec2{(static_cast<float>(k) - 1) * s * 0.52f, k == 1 ? -s * 0.24f : s * 0.24f}
                              : Vec2{});
            float z = s * (id == CardId::Doomfield ? 0.3f : 0.52f);
            for (int q = 0; q < 8; ++q)
                line(p,
                     p + Vec2{std::cos(static_cast<float>(q) * PI / 4), std::sin(static_cast<float>(q) * PI / 4)} *
                             (z * 1.4f),
                     z * 0.24f, Color{150, 156, 172, 255});
            disc(g, p, z, Color{84, 92, 76, 255});
            disc(g, p, z * 0.36f,
                 std::sin(game.time * 6 + static_cast<float>(k)) > 0 ? Color{255, 80, 60, 255}
                                                                     : Color{120, 30, 30, 255});
        }
        break;
    case CardId::WolfPack:
    case CardId::AlphaPack: {
        Color f = id == CardId::AlphaPack ? Color{255, 208, 92, 255} : Color{146, 204, 255, 255};
        for (float q : {-1.0f, 1.0f})
            fill_tri(c + Vec2{q * s * 0.6f, -s * 0.78f}, c + Vec2{q * s * 0.08f, -s * 0.3f}, c + Vec2{q * s * 0.58f, 0},
                     f);
        fill_tri(c + Vec2{-s * 0.62f, -s * 0.24f}, c + Vec2{s * 0.62f, -s * 0.24f}, c + Vec2{0, s * 0.82f}, f);
        fill_tri(c + Vec2{-s * 0.2f, s * 0.24f}, c + Vec2{s * 0.2f, s * 0.24f}, c + Vec2{0, s * 0.8f},
                 brighten(f, 0.6f));
        for (float q : {-1.0f, 1.0f})
            fill_tri(c + Vec2{q * s * 0.34f, -s * 0.1f}, c + Vec2{q * s * 0.12f, s * 0.06f},
                     c + Vec2{q * s * 0.3f, s * 0.08f}, Color{20, 20, 44, 255});
        disc(g, c + Vec2{0, s * 0.7f}, s * 0.09f, Color{20, 20, 44, 255});
        break;
    }
    case CardId::Count:
        break;
    }
}

} // namespace ls
