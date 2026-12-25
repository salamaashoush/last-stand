#include "game/relic_art.hpp"
#include "core/ui_kit.hpp"
#include "game/emblem.hpp"
#include <cmath>

namespace ls {

using namespace emblem;

void draw_relic(const Gfx& g, RelicId id, Vec2 c, float r, float time, bool found) {
    Color tint = found ? relic_def(id).color : Color{84, 88, 108, 255};
    if (found) glow(g, c, r * (1.7f + 0.1f * std::sin(time * 3.0f)), with_alpha(tint, 0.35f));
    // A cut stone in a metal mount, lit from the upper left.
    fill_ngon(c + Vec2{0, r * 0.03f}, 6, r * 1.06f, 30, ui::INK);
    fill_ngon(c, 6, r * 0.96f, 30, darken(tint, 0.42f));
    fill_ngon(c - Vec2{0, r * 0.03f}, 6, r * 0.9f, 30, tint);
    fill_ngon(c, 6, r * 0.77f, 30, ui::INK);
    fill_ngon(c, 6, r * 0.72f, 30, mix(Color{26, 24, 42, 255}, tint, 0.16f));
    glow(g, c - Vec2{0, r * 0.16f}, r * 0.62f, with_alpha(tint, 0.34f));
    for (int k : {3, 4}) {
        float a = 30.0f * DEG2RAD + static_cast<float>(k) * PI / 3;
        line(c - Vec2{0, r * 0.03f} + polar(a, r * 0.86f), c - Vec2{0, r * 0.03f} + polar(a + PI / 3, r * 0.86f),
             r * 0.04f, brighten(tint, 0.6f));
    }
    float s = r * 0.52f;
    if (!found) {
        text(g, "?", c, r * 0.95f, tint, Align::Center, false);
        return;
    }
    Ink ink = pen(g, s * 1.2f);
    auto at = [&](float x, float y) { return c + Vec2{x * s, y * s}; };
    Color steel{190, 198, 218, 255}, wood{150, 96, 56, 255}, cream{250, 240, 214, 255};
    switch (id) {
    case RelicId::GlassCannon:
        ink.stick(at(-0.42f, 0.34f), at(0.56f, -0.52f), s * 0.6f, Color{150, 220, 252, 255});
        line(at(-0.4f, 0.12f), at(0.4f, -0.58f), s * 0.12f, WHITE);
        ink.stick(at(0.4f, -0.72f), at(0.78f, -0.3f), s * 0.18f, tint);
        ink.blob(at(-0.4f, 0.5f), s * 0.36f, s * 0.36f, wood);
        disc(g, at(-0.4f, 0.5f), s * 0.13f, ink.line_col);
        break;
    case RelicId::LoneWolves:
        wolf(ink, at(0, 0.06f), s * 1.1f, tint);
        break;
    case RelicId::ComboEngine:
        ui::icon(g, Icon::Gear, c, s * 1.02f, tint, time);
        disc(g, c, s * 0.5f, ink.line_col);
        text(g, "x2", c + Vec2{0, s * 0.02f}, s * 0.66f, cream, Align::Center, false);
        break;
    case RelicId::GoldenRounds:
        for (int k : {-1, 1, 0})
            round(ink, at(static_cast<float>(k) * 0.56f, k == 0 ? -0.04f : 0.1f), -PI / 2, s * (k == 0 ? 1.7f : 1.4f),
                  s * 0.42f, tint, cream);
        break;
    case RelicId::StormFlask:
        ink.slab(c.x - s * 0.22f, c.y - s * 0.86f, s * 0.44f, s * 0.6f, 0.2f, Color{206, 216, 240, 255});
        ink.slab(c.x - s * 0.28f, c.y - s * 1.0f, s * 0.56f, s * 0.22f, 0.4f, wood);
        ink.blob(at(0, 0.28f), s * 0.72f, s * 0.68f, Color{104, 92, 206, 255});
        ellipse(g, at(-0.28f, 0.02f), s * 0.16f, s * 0.12f, Color{220, 214, 255, 230});
        ui::icon(g, Icon::Bolt, at(0.04f, 0.32f), s * 0.48f, Color{255, 232, 120, 255});
        break;
    case RelicId::BloodPact:
        for (float w : {ink.w, 0.0f}) {
            Color col = w > 0.0f ? ink.line_col : tint;
            disc(g, at(0, 0.32f), s * 0.6f + w, col);
            fill_poly(std::array{at(-0.54f, 0.08f) - Vec2{w, 0}, at(0, -0.94f) - Vec2{0, w * 2.2f},
                                 at(0.54f, 0.08f) + Vec2{w, 0}, at(0, 0.5f)},
                      col);
        }
        ellipse(g, at(-0.24f, 0.24f), s * 0.13f, s * 0.2f, Color{255, 214, 214, 230});
        break;
    case RelicId::PhoenixBanner:
        ink.stick(at(-0.6f, 1.0f), at(-0.6f, -0.94f), s * 0.13f, Color{226, 178, 92, 255});
        ink.plate(at(-0.52f, -0.84f), at(0.84f, -0.7f), at(0.84f, 0.3f), at(-0.52f, 0.36f), Color{196, 46, 40, 255});
        ui::icon(g, Icon::Flame, at(0.17f, -0.22f), s * 0.42f, Color{255, 156, 50, 255}, time);
        break;
    case RelicId::MirrorShield:
        ui::icon(g, Icon::Shield, c, s * 1.06f, tint);
        line(at(-0.44f, 0.24f), at(0.36f, -0.6f), s * 0.18f, Color{255, 255, 255, 190});
        break;
    case RelicId::TimeCrystal:
        ink.plate(at(-0.6f, -0.84f), at(0.6f, -0.84f), at(0.07f, 0), at(-0.07f, 0), Color{206, 246, 244, 255});
        ink.plate(at(-0.07f, 0), at(0.07f, 0), at(0.6f, 0.84f), at(-0.6f, 0.84f), Color{206, 246, 244, 255});
        fill_tri(at(-0.36f, -0.46f), at(0.36f, -0.46f), at(0, -0.02f), tint);
        fill_tri(at(-0.5f, 0.82f), at(0.5f, 0.82f), at(0, 0.3f), tint);
        for (float y : {-0.9f, 0.9f}) ink.stick(at(-0.62f, y), at(0.62f, y), s * 0.17f, Color{226, 178, 92, 255});
        break;
    case RelicId::Overkill:
        ui::icon(g, Icon::Skull, c, s * 1.04f, cream);
        for (float q : {-1.0f, 1.0f}) {
            glow(g, at(q * 0.31f, -0.09f), s * 0.36f, with_alpha(tint, 0.9f));
            disc(g, at(q * 0.31f, -0.09f), s * 0.14f, tint);
        }
        break;
    case RelicId::EchoDrum:
        ink.slab(c.x - s * 0.72f, c.y - s * 0.3f, s * 1.44f, s * 1.1f, 0.34f, Color{178, 52, 78, 255});
        for (int k = 0; k < 4; ++k)
            line(at(-0.6f + static_cast<float>(k) * 0.4f, k % 2 ? 0.68f : -0.06f),
                 at(-0.2f + static_cast<float>(k) * 0.4f - (k == 3 ? 0.2f : 0.0f), k % 2 ? -0.06f : 0.68f), s * 0.07f,
                 cream);
        ink.blob(at(0, -0.3f), s * 0.74f, s * 0.3f, cream);
        for (float q : {-1.0f, 1.0f}) {
            ink.stick(at(q * 0.86f, -0.98f), at(q * 0.2f, -0.44f), s * 0.1f, wood);
            ink.blob(at(q * 0.18f, -0.42f), s * 0.13f, s * 0.11f, tint);
        }
        break;
    case RelicId::BountyBoard:
        ui::icon(g, Icon::Gem, c, s * 1.04f, tint);
        break;
    case RelicId::WarForge:
        ink.plate(at(-0.3f, 0.36f), at(0.3f, 0.36f), at(0.46f, 0.88f), at(-0.46f, 0.88f), darken(steel, 0.35f));
        ink.plate(at(-0.94f, 0.06f), at(0.72f, 0.06f), at(0.56f, 0.44f), at(-0.5f, 0.44f), steel);
        ui::icon(g, Icon::Hammer, at(0.14f, -0.42f), s * 0.62f, tint);
        break;
    case RelicId::PowderKeg:
        ink.stick(at(0, -0.56f), at(0.16f, -0.8f), s * 0.09f, cream);
        ink.slab(c.x - s * 0.6f, c.y - s * 0.5f, s * 1.2f, s * 1.38f, 0.4f, tint);
        for (float y : {-0.2f, 0.52f})
            DrawRectangleRec({c.x - s * 0.6f, c.y + (y - 0.08f) * s, s * 1.2f, s * 0.16f}, Color{70, 34, 34, 255});
        ui::icon(g, Icon::Skull, at(0, 0.16f), s * 0.3f, cream);
        ui::icon(g, Icon::Flame, at(0.18f, -0.9f), s * 0.24f, Color{255, 186, 60, 255}, time);
        break;
    case RelicId::ToothedWall:
        for (int k = 0; k < 4; ++k) {
            float x = -0.66f + static_cast<float>(k) * 0.44f;
            ink.spike(at(x, 0.1f), at(x, -0.84f), s * 0.17f, tint);
        }
        ink.slab(c.x - s * 0.9f, c.y + s * 0.06f, s * 1.8f, s * 0.7f, 0.14f, Color{150, 154, 170, 255});
        line(at(-0.9f, 0.4f), at(0.9f, 0.4f), s * 0.06f, Color{92, 96, 112, 255});
        for (float x : {-0.4f, 0.4f}) line(at(x, 0.08f), at(x, 0.4f), s * 0.06f, Color{92, 96, 112, 255});
        line(at(0, 0.4f), at(0, 0.74f), s * 0.06f, Color{92, 96, 112, 255});
        break;
    case RelicId::WarHorn: {
        std::array<Vec2, 20> p{};
        std::array<float, 20> w{}, inked{};
        for (size_t k = 0; k < p.size(); ++k) {
            float u = static_cast<float>(k) / 19.0f, v = 1.0f - u;
            p[k] = at(-0.92f, -0.36f) * (v * v) + at(-0.2f, 1.1f) * (2 * u * v) + at(0.6f, -0.24f) * (u * u);
            w[k] = s * (0.16f + 0.62f * u * u);
            inked[k] = w[k] + ink.w * 2;
        }
        disc(g, p.front(), inked.front() * 0.62f, ink.line_col);
        band(p, inked, ink.line_col);
        band(p, w, tint);
        disc(g, p.front(), w.front() * 0.62f, Color{136, 84, 36, 255});
        for (size_t k : {6u, 12u}) {
            Vec2 d = (p[k + 1] - p[k - 1]).normalized(), n{-d.y, d.x};
            line(p[k] - n * (w[k] * 0.52f), p[k] + n * (w[k] * 0.52f), s * 0.13f, Color{136, 84, 36, 255});
        }
        ink.stick(p.back() + Vec2{-s * 0.3f, -s * 0.12f}, p.back() + Vec2{s * 0.3f, s * 0.12f}, s * 0.26f,
                  Color{255, 226, 150, 255});
        ink.stick(p.back() + Vec2{-s * 0.2f, -s * 0.1f}, p.back() + Vec2{s * 0.2f, s * 0.06f}, s * 0.06f,
                  Color{84, 48, 26, 255});
        break;
    }
    case RelicId::Count:
        break;
    }
}

} // namespace ls
