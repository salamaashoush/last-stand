#include "game/relic_art.hpp"
#include "core/gfx.hpp"
#include <cmath>

namespace ls {

namespace {

void tri(Vec2 a, Vec2 b, Vec2 c, Color col) {
    float cross = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    if (cross > 0) std::swap(b, c);
    DrawTriangle(a.to_raylib(), b.to_raylib(), c.to_raylib(), col);
}

void flame(const Gfx& g, Vec2 c, float s) {
    tri(c + Vec2{0, -s}, c + Vec2{-s * 0.55f, s * 0.2f}, c + Vec2{s * 0.55f, s * 0.2f}, Color{255, 120, 40, 255});
    disc(g, c + Vec2{0, s * 0.3f}, s * 0.56f, Color{255, 120, 40, 255});
    disc(g, c + Vec2{0, s * 0.42f}, s * 0.3f, Color{255, 230, 120, 255});
}

void bolt(Vec2 c, float s, Color col) {
    tri(c + Vec2{s * 0.25f, -s}, c + Vec2{-s * 0.5f, s * 0.12f}, c + Vec2{s * 0.12f, s * 0.12f}, col);
    tri(c + Vec2{-s * 0.25f, s}, c + Vec2{s * 0.5f, -s * 0.12f}, c + Vec2{-s * 0.12f, -s * 0.12f}, col);
}

} // namespace

void draw_relic(const Gfx& g, RelicId id, Vec2 c, float r, float time, bool found) {
    Color tint = found ? relic_def(id).color : Color{84, 88, 108, 255};
    if (found) glow(g, c, r * (1.7f + 0.1f * std::sin(time * 3.0f)), with_alpha(tint, 0.35f));
    DrawPoly(c.to_raylib(), 6, r, 30, darken(tint, 0.7f));
    DrawPoly(c.to_raylib(), 6, r * 0.9f, 30, tint);
    DrawPoly(c.to_raylib(), 6, r * 0.78f, 30, Color{24, 24, 42, 255});
    float s = r * 0.5f;
    Color w{250, 246, 232, 255};
    if (!found) {
        text(g, "?", c, r * 0.95f, tint, Align::Center, false);
        return;
    }
    switch (id) {
    case RelicId::GlassCannon:
        line(c + Vec2{-s * 0.6f, s * 0.5f}, c + Vec2{s * 0.7f, -s * 0.6f}, s * 0.55f, Color{170, 225, 255, 200});
        disc(g, c + Vec2{-s * 0.45f, s * 0.5f}, s * 0.38f, tint);
        line(c + Vec2{-s * 0.1f, -s * 0.4f}, c + Vec2{s * 0.3f, s * 0.2f}, s * 0.08f, w);
        break;
    case RelicId::LoneWolves:
        tri(c + Vec2{-s * 0.75f, -s * 0.9f}, c + Vec2{-s * 0.05f, -s * 0.35f}, c + Vec2{-s * 0.7f, s * 0.1f}, tint);
        tri(c + Vec2{s * 0.75f, -s * 0.9f}, c + Vec2{s * 0.05f, -s * 0.35f}, c + Vec2{s * 0.7f, s * 0.1f}, tint);
        tri(c + Vec2{-s * 0.75f, -s * 0.3f}, c + Vec2{s * 0.75f, -s * 0.3f}, c + Vec2{0, s * 0.95f}, tint);
        disc(g, c + Vec2{-s * 0.28f, 0}, s * 0.12f, Color{20, 20, 40, 255});
        disc(g, c + Vec2{s * 0.28f, 0}, s * 0.12f, Color{20, 20, 40, 255});
        break;
    case RelicId::ComboEngine:
        DrawPoly(c.to_raylib(), 8, s * 0.95f, time * 60.0f, tint);
        disc(g, c, s * 0.5f, Color{24, 24, 42, 255});
        text(g, "x", c + Vec2{0, -s * 0.04f}, s * 1.0f, w, Align::Center, false);
        break;
    case RelicId::GoldenRounds:
        for (int k = -1; k <= 1; ++k) {
            float x = c.x + static_cast<float>(k) * s * 0.55f;
            DrawRectangleRounded({x - s * 0.19f, c.y - s * 0.35f, s * 0.38f, s * 1.1f}, 0.2f, 4, tint);
            disc(g, {x, c.y - s * 0.38f}, s * 0.2f, w);
        }
        break;
    case RelicId::StormFlask:
        disc(g, c + Vec2{0, s * 0.25f}, s * 0.72f, Color{96, 90, 180, 255});
        DrawRectangleRec({c.x - s * 0.2f, c.y - s * 0.95f, s * 0.4f, s * 0.6f}, Color{190, 200, 230, 255});
        bolt(c + Vec2{0, s * 0.25f}, s * 0.55f, Color{255, 240, 140, 255});
        break;
    case RelicId::BloodPact:
        tri(c + Vec2{0, -s}, c + Vec2{-s * 0.55f, s * 0.3f}, c + Vec2{s * 0.55f, s * 0.3f}, tint);
        disc(g, c + Vec2{0, s * 0.35f}, s * 0.58f, tint);
        disc(g, c + Vec2{-s * 0.2f, s * 0.25f}, s * 0.14f, w);
        break;
    case RelicId::PhoenixBanner:
        line(c + Vec2{-s * 0.6f, -s}, c + Vec2{-s * 0.6f, s}, s * 0.16f, w);
        DrawRectangleRec({c.x - s * 0.55f, c.y - s * 0.9f, s * 1.3f, s * 1.1f}, Color{190, 50, 40, 255});
        flame(g, c + Vec2{s * 0.12f, -s * 0.38f}, s * 0.42f);
        break;
    case RelicId::MirrorShield:
        DrawRectangleRounded({c.x - s * 0.7f, c.y - s * 0.85f, s * 1.4f, s * 1.0f}, 0.2f, 4, tint);
        tri(c + Vec2{-s * 0.7f, s * 0.05f}, c + Vec2{s * 0.7f, s * 0.05f}, c + Vec2{0, s}, tint);
        line(c + Vec2{-s * 0.35f, s * 0.2f}, c + Vec2{s * 0.3f, -s * 0.6f}, s * 0.2f, w);
        break;
    case RelicId::TimeCrystal:
        tri(c + Vec2{-s * 0.6f, -s * 0.9f}, c + Vec2{s * 0.6f, -s * 0.9f}, c, tint);
        tri(c + Vec2{-s * 0.6f, s * 0.9f}, c + Vec2{s * 0.6f, s * 0.9f}, c, brighten(tint, 0.35f));
        line(c + Vec2{-s * 0.75f, -s * 0.95f}, c + Vec2{s * 0.75f, -s * 0.95f}, s * 0.16f, w);
        line(c + Vec2{-s * 0.75f, s * 0.95f}, c + Vec2{s * 0.75f, s * 0.95f}, s * 0.16f, w);
        break;
    case RelicId::Overkill:
        disc(g, c + Vec2{0, -s * 0.15f}, s * 0.72f, w);
        DrawRectangleRec({c.x - s * 0.36f, c.y + s * 0.35f, s * 0.72f, s * 0.42f}, w);
        disc(g, c + Vec2{-s * 0.28f, -s * 0.1f}, s * 0.2f, tint);
        disc(g, c + Vec2{s * 0.28f, -s * 0.1f}, s * 0.2f, tint);
        break;
    case RelicId::EchoDrum:
        DrawRectangleRounded({c.x - s * 0.7f, c.y - s * 0.4f, s * 1.4f, s * 1.1f}, 0.3f, 4, Color{170, 60, 80, 255});
        ellipse(g, c + Vec2{0, -s * 0.4f}, s * 0.72f, s * 0.28f, w);
        ring(g, c + Vec2{0, -s * 0.4f}, s * (0.8f + 0.3f * std::fmod(time, 1.0f)), tint);
        break;
    case RelicId::BountyBoard:
        DrawPoly(c.to_raylib(), 4, s * 0.98f, 0, tint);
        DrawPoly((c + Vec2{-s * 0.15f, -s * 0.18f}).to_raylib(), 4, s * 0.42f, 0, w);
        break;
    case RelicId::WarForge:
        DrawRectangleRounded({c.x - s * 0.8f, c.y + s * 0.15f, s * 1.6f, s * 0.35f}, 0.3f, 4,
                             Color{160, 166, 184, 255});
        DrawRectangleRec({c.x - s * 0.3f, c.y + s * 0.45f, s * 0.6f, s * 0.42f}, Color{120, 126, 146, 255});
        line(c + Vec2{-s * 0.1f, -s * 0.05f}, c + Vec2{s * 0.6f, -s * 0.8f}, s * 0.16f, Color{170, 110, 60, 255});
        line(c + Vec2{-s * 0.4f, -s * 0.3f}, c + Vec2{s * 0.1f, s * 0.12f}, s * 0.4f, tint);
        break;
    case RelicId::PowderKeg:
        DrawRectangleRounded({c.x - s * 0.55f, c.y - s * 0.6f, s * 1.1f, s * 1.5f}, 0.3f, 4, tint);
        DrawRectangleRec({c.x - s * 0.55f, c.y - s * 0.25f, s * 1.1f, s * 0.14f}, Color{60, 30, 30, 255});
        DrawRectangleRec({c.x - s * 0.55f, c.y + s * 0.4f, s * 1.1f, s * 0.14f}, Color{60, 30, 30, 255});
        flame(g, c + Vec2{0, -s * 0.85f}, s * 0.3f);
        break;
    case RelicId::ToothedWall:
        DrawRectangleRec({c.x - s * 0.85f, c.y, s * 1.7f, s * 0.7f}, Color{140, 144, 156, 255});
        for (int k = 0; k < 4; ++k) {
            float x = c.x - s * 0.64f + static_cast<float>(k) * s * 0.43f;
            tri({x - s * 0.2f, c.y}, {x + s * 0.2f, c.y}, {x, c.y - s * 0.75f}, tint);
        }
        break;
    case RelicId::WarHorn:
        tri(c + Vec2{-s * 0.9f, s * 0.35f}, c + Vec2{s * 0.7f, -s * 0.8f}, c + Vec2{s * 0.7f, s * 0.6f}, tint);
        ellipse(g, c + Vec2{s * 0.7f, -s * 0.1f}, s * 0.24f, s * 0.7f, Color{110, 70, 30, 255});
        break;
    case RelicId::Count:
        break;
    }
}

} // namespace ls
