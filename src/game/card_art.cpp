#include "game/card_art.hpp"
#include "core/game.hpp"
#include "core/ui_kit.hpp"
#include "game/emblem.hpp"
#include "game/render.hpp"
#include <cmath>

namespace ls {

using namespace emblem;

namespace {

constexpr Color JACKET{255, 200, 84, 255};
constexpr Color COPPER{236, 128, 66, 255};
constexpr Color BOLT_VIOLET{206, 190, 255, 255};

float fi(int i) {
    return static_cast<float>(i);
}

void arrow_path(const Ink& ink, std::span<const Vec2> p, float w, Color c) {
    for (int pass = 0; pass < 2; ++pass) {
        float t = w + (pass == 0 ? ink.w * 2 : 0.0f);
        for (size_t k = 0; k + 1 < p.size(); ++k) taper(ink.g, p[k], p[k + 1], t, t, pass == 0 ? ink.line_col : c);
    }
    Vec2 d = (p.back() - p[p.size() - 2]).normalized();
    ink.spike(p.back() - d * (w * 0.2f), p.back() + d * (w * 2.4f), w * 1.5f, c);
}

} // namespace

void draw_card_icon(Game& game, CardId id, Vec2 c, float s) {
    const auto& g = game.gfx;
    Ink ink = pen(g, s);
    float t = game.time;
    auto at = [&](float x, float y) { return c + Vec2{x * s, y * s}; };
    switch (id) {
    case CardId::Multishot:
    case CardId::BulletStorm: {
        int n = id == CardId::Multishot ? 1 : 2;
        for (int k = -n; k <= n; ++k)
            round(ink, at(fi(k) * (n == 1 ? 0.42f : 0.3f), std::abs(fi(k)) * 0.09f), -PI / 2 + fi(k) * 0.24f,
                  s * (n == 1 ? 1.2f : 1.1f), s * 0.24f, JACKET, COPPER);
        break;
    }
    case CardId::RapidFire:
        for (int k = 2; k >= 0; --k) {
            float y = -0.36f + fi(k) * 0.36f;
            Color f = mix(Color{255, 236, 150, 255}, Color{255, 128, 48, 255}, fi(k) / 2.0f);
            ink.joint(at(-0.5f, y + 0.3f), at(0, y - 0.1f), at(0.5f, y + 0.3f), s * 0.2f, f);
        }
        break;
    case CardId::HeavyRounds:
        round(ink, c, -PI / 2, s * 1.6f, s * 0.66f, Color{226, 172, 74, 255}, Color{196, 204, 222, 255});
        break;
    case CardId::Piercing: {
        ink.blob(at(0.04f, 0.04f), s * 0.46f, s * 0.46f, Color{124, 190, 92, 255});
        ink.blob(at(0.04f, 0.04f), s * 0.17f, s * 0.17f, Color{150, 32, 40, 255});
        round(ink, at(0.12f, -0.12f), -PI / 4, s * 1.7f, s * 0.24f, JACKET, Color{230, 238, 250, 255});
        break;
    }
    case CardId::Ricochet: {
        for (float q : {-1.0f, 1.0f})
            ink.slab(c.x + (q * 0.76f - 0.08f) * s, c.y - s * 0.7f, s * 0.16f, s * 1.4f, 0.3f,
                     Color{132, 142, 168, 255});
        arrow_path(ink, std::array{at(-0.5f, 0.72f), at(0.52f, 0.3f), at(-0.5f, -0.1f), at(0.24f, -0.5f)}, s * 0.15f,
                   JACKET);
        break;
    }
    case CardId::Incendiary:
        ui::icon(g, Icon::Flame, at(0, 0), s * 0.86f, Color{255, 124, 40, 255}, t);
        break;
    case CardId::Inferno:
        for (int k = 0; k < 10; ++k) {
            float a = fi(k) * PI / 5 + t * 0.4f;
            ink.spike(c + polar(a, s * 0.5f), c + polar(a, s * (k % 2 ? 0.82f : 0.98f)), s * 0.15f,
                      k % 2 ? Color{255, 190, 60, 255} : Color{236, 66, 34, 255});
        }
        ink.blob(c, s * 0.58f, s * 0.58f, Color{120, 24, 26, 255});
        ui::icon(g, Icon::Flame, at(0, -0.02f), s * 0.54f, Color{255, 146, 44, 255}, t);
        break;
    case CardId::Cryo:
        snowflake(ink, c, s, Color{178, 236, 255, 255});
        break;
    case CardId::Shatter:
        for (int k = 0; k < 6; ++k) {
            float a = fi(k) * PI / 3;
            ink.spike(c + polar(a, s * 0.56f), c + polar(a, s * 1.0f), s * 0.13f,
                      k % 2 ? WHITE : Color{120, 206, 250, 255});
        }
        snowflake(ink, c, s * 0.7f, Color{210, 246, 255, 255});
        break;
    case CardId::Explosive:
        ink.joint(at(0.26f, -0.38f), at(0.46f, -0.72f), at(0.7f, -0.62f), s * 0.08f, Color{212, 186, 140, 255});
        ink.blob(at(-0.08f, 0.18f), s * 0.6f, s * 0.6f, Color{62, 66, 86, 255});
        ink.slab(c.x + s * 0.08f, c.y - s * 0.5f, s * 0.32f, s * 0.2f, 0.3f, Color{112, 118, 142, 255});
        ellipse(g, at(-0.28f, -0.04f), s * 0.17f, s * 0.13f, Color{196, 204, 226, 220});
        for (int k = 0; k < 6; ++k)
            ink.spike(at(0.72f, -0.62f), at(0.72f, -0.62f) + polar(fi(k) * PI / 3 + t * 3, s * 0.27f), s * 0.07f,
                      Color{255, 210, 84, 255});
        break;
    case CardId::Critical:
        ui::icon(g, Icon::Target, c, s * 0.9f, Color{255, 92, 74, 255});
        break;
    case CardId::ChainLightning:
        ui::icon(g, Icon::Bolt, c, s * 0.92f, BOLT_VIOLET);
        break;
    case CardId::ThunderGod:
        ui::icon(g, Icon::Bolt, at(-0.5f, 0.2f), s * 0.6f, darken(BOLT_VIOLET, 0.25f));
        ui::icon(g, Icon::Bolt, at(0.5f, 0.2f), s * 0.6f, darken(BOLT_VIOLET, 0.25f));
        ui::icon(g, Icon::Bolt, at(0, -0.04f), s * 0.92f, Color{255, 236, 140, 255});
        break;
    case CardId::Airstrike:
        jet(ink, c, s, Color{198, 206, 224, 255}, Color{226, 66, 58, 255});
        break;
    case CardId::OrbitalStrike:
        glow(g, c, s * 1.3f, Color{255, 90, 190, 150});
        jet(ink, c, s, Color{255, 186, 228, 255}, Color{150, 40, 150, 255});
        break;
    case CardId::Reinforcements:
    case CardId::CallIn:
        for (int k : {1, 0, 2})
            draw_soldier_preview(game, c.x + fi(k - 1) * s * 0.56f, c.y + (k == 1 ? -s * 0.06f : s * 0.26f), s / 34.0f,
                                 id == CardId::CallIn ? 1 + k * 2 : 0);
        break;
    case CardId::Fortify:
        wall(ink, c, s * 1.1f, Color{176, 168, 158, 255});
        break;
    case CardId::FortressOverdrive:
        ink.blob(c, s * 0.98f, s * 0.98f, Color{70, 188, 232, 255});
        disc(g, c, s * 0.86f, Color{24, 60, 92, 255});
        glow(g, c, s * 0.9f, Color{120, 226, 255, 130});
        wall(ink, at(0, 0.04f), s * 0.8f, Color{236, 190, 96, 255});
        break;
    case CardId::Plunder:
        for (Vec2 q : {Vec2{-0.4f, 0.26f}, Vec2{0.4f, 0.26f}, Vec2{0, -0.3f}})
            ui::icon(g, Icon::Coin, c + q * s, s * 0.44f, WHITE);
        break;
    case CardId::GateMaster:
        fill_poly(std::array{at(-0.56f, -0.38f), at(0.56f, -0.38f), at(0.56f, 0.48f), at(-0.56f, 0.48f)},
                  Color{52, 146, 246, 255});
        fill_poly(std::array{at(-0.56f, -0.38f), at(0.56f, -0.38f), at(0.56f, -0.1f), at(-0.56f, -0.1f)},
                  Color{128, 200, 255, 255});
        for (float q : {-1.0f, 1.0f}) {
            ink.slab(c.x + (q * 0.68f - 0.12f) * s, c.y - s * 0.52f, s * 0.24f, s * 1.14f, 0.2f,
                     Color{128, 136, 160, 255});
            ink.blob(at(q * 0.68f, -0.62f), s * 0.17f, s * 0.17f, Color{120, 212, 255, 255});
        }
        ui::icon(g, Icon::Plus, at(0, 0.04f), s * 0.42f, WHITE);
        break;
    case CardId::Overclock:
        ui::icon(g, Icon::Gear, c, s * 0.92f, Color{255, 196, 74, 255});
        ui::icon(g, Icon::Bolt, c, s * 0.5f, Color{150, 232, 255, 255});
        break;
    case CardId::FieldRepair:
        ui::icon(g, Icon::Hammer, at(-0.12f, -0.02f), s * 0.8f, Color{198, 206, 224, 255});
        ui::icon(g, Icon::Plus, at(0.5f, 0.5f), s * 0.38f, Color{116, 240, 146, 255});
        break;
    case CardId::Executioner: {
        for (float q : {-1.0f, 1.0f}) {
            ink.stick(at(-q * 0.64f, 0.78f), at(q * 0.46f, -0.5f), s * 0.12f, Color{140, 92, 56, 255});
            ink.plate(at(q * 0.3f, -0.6f), at(q * 0.36f, -1.0f), at(q * 1.0f, -0.4f), at(q * 0.58f, -0.3f),
                      Color{206, 214, 232, 255});
            line(at(q * 0.4f, -0.94f), at(q * 0.95f, -0.42f), s * 0.08f, WHITE);
        }
        ui::icon(g, Icon::Skull, at(0, 0.16f), s * 0.56f, Color{255, 236, 214, 255});
        break;
    }
    case CardId::ShockwaveRounds: {
        const std::pair<float, Color> bands[] = {{0.92f, {52, 142, 206, 255}},
                                                 {0.74f, {20, 44, 84, 255}},
                                                 {0.56f, {92, 202, 250, 255}},
                                                 {0.38f, {20, 44, 84, 255}}};
        disc(g, c, s * 0.92f + ink.w, ink.line_col);
        for (auto [r, col] : bands) disc(g, c, s * r, col);
        round(ink, c, -PI / 2, s * 0.9f, s * 0.24f, JACKET, WHITE);
        break;
    }
    case CardId::Adrenaline:
        ui::icon(g, Icon::Heart, c, s * 0.96f, Color{244, 74, 84, 255});
        ui::icon(g, Icon::Bolt, at(0, 0.02f), s * 0.5f, Color{255, 226, 104, 255});
        break;
    case CardId::PhantomBarrage:
        for (int k = 0; k < 3; ++k) glow(g, at(fi(k - 1) * 0.5f, 0.3f), s * 0.66f, Color{180, 110, 255, 150});
        for (int k = -1; k <= 1; k += 2)
            round(ink, at(fi(k) * 0.46f, 0.12f), -PI / 2 + fi(k) * 0.36f, s * 1.12f, s * 0.26f,
                  Color{146, 96, 226, 255}, Color{214, 180, 255, 255});
        round(ink, at(0, -0.06f), -PI / 2, s * 1.4f, s * 0.32f, Color{196, 150, 255, 255}, WHITE);
        break;
    case CardId::Skyfall:
        meteor(ink, at(-0.28f, 0.34f), s * 0.42f);
        break;
    case CardId::Armageddon:
        meteor(ink, at(0.34f, -0.18f), s * 0.22f);
        meteor(ink, at(-0.62f, 0.0f), s * 0.22f);
        meteor(ink, at(-0.12f, 0.52f), s * 0.32f);
        break;
    case CardId::SawDrone:
    case CardId::Buzzstorm: {
        Color m = id == CardId::Buzzstorm ? Color{255, 206, 84, 255} : Color{212, 220, 238, 255};
        for (int k = 0; k < 10; ++k) {
            float a = fi(k) * PI / 5 + t * 2.0f;
            ink.spike(c + polar(a, s * 0.5f), c + polar(a + 0.36f, s * 0.95f), s * 0.17f, m);
        }
        ink.blob(c, s * 0.62f, s * 0.62f, m);
        disc(g, c, s * 0.46f, darken(m, 0.24f));
        for (int k = 0; k < 4; ++k) disc(g, c + polar(fi(k) * PI / 2 + t * 2, s * 0.35f), s * 0.07f, ink.line_col);
        ink.blob(c, s * 0.17f, s * 0.17f, id == CardId::Buzzstorm ? Color{255, 92, 60, 255} : Color{90, 226, 255, 255});
        break;
    }
    case CardId::FrostOrb:
    case CardId::WinterStar: {
        bool star = id == CardId::WinterStar;
        for (int k = 0; k < 8; ++k) {
            float a = fi(k) * PI / 4 + (star ? t * 0.6f : 0.0f);
            ink.spike(c + polar(a, s * 0.34f), c + polar(a, s * (k % 2 ? 0.7f : 1.0f)), s * 0.15f,
                      star ? (k % 2 ? Color{255, 226, 140, 255} : WHITE) : Color{160, 230, 255, 255});
        }
        ink.blob(c, s * 0.48f, s * 0.48f, Color{66, 160, 228, 255});
        disc(g, at(0.05f, 0.07f), s * 0.38f, Color{44, 122, 200, 255});
        disc(g, at(-0.04f, -0.03f), s * 0.36f, Color{96, 194, 246, 255});
        disc(g, at(-0.16f, -0.17f), s * 0.15f, WHITE);
        break;
    }
    case CardId::GravityWell:
    case CardId::BlackHole: {
        Color arm = id == CardId::BlackHole ? Color{255, 150, 70, 255} : Color{176, 108, 255, 255};
        for (int pass = 0; pass < 2; ++pass)
            for (int k = 0; k < 3; ++k) {
                std::array<Vec2, 24> p{};
                std::array<float, 24> w{};
                for (size_t q = 0; q < p.size(); ++q) {
                    float u = static_cast<float>(q) / 23.0f;
                    p[q] = c + polar(fi(k) * 2.094f + u * 3.3f - t * 1.4f, s * (0.96f - 0.66f * u));
                    w[q] = s * (0.05f + 0.27f * u) + (pass == 0 ? ink.w * 2 : 0.0f);
                }
                Color col = pass == 0 ? ink.line_col : k == 0 ? brighten(arm, 0.35f) : arm;
                band(p, w, col);
                disc(g, p.front(), w.front() * 0.5f, col);
            }
        ink.blob(c, s * 0.34f, s * 0.34f, brighten(arm, 0.5f));
        disc(g, c, s * 0.27f, Color{8, 2, 20, 255});
        break;
    }
    case CardId::Minefield:
        mine(ink, c, s * 0.62f, std::sin(t * 6) > 0);
        break;
    case CardId::Doomfield:
        for (int k = 0; k < 3; ++k)
            mine(ink, at(fi(k - 1) * 0.54f, k == 1 ? -0.36f : 0.32f), s * 0.34f, std::sin(t * 6 + fi(k)) > 0);
        break;
    case CardId::WolfPack:
        wolf(ink, at(0, 0.06f), s * 1.02f, Color{136, 192, 250, 255});
        break;
    case CardId::AlphaPack:
        for (float q : {-0.56f, 0.56f}) wolf(ink, at(q, 0.24f), s * 0.54f, Color{206, 146, 60, 255});
        wolf(ink, at(0, 0.02f), s * 0.9f, Color{255, 208, 92, 255});
        break;
    case CardId::Count:
        break;
    }
}

} // namespace ls
