#include "core/ui_kit.hpp"
#include "core/game.hpp"
#include "game/pen.hpp"
#include <array>
#include <rlgl.h>

namespace ls::ui {

namespace {

float fi(int i) {
    return static_cast<float>(i);
}
Vec2 polar(float a, float d) {
    return {std::cos(a) * d, std::sin(a) * d};
}

void cut_plate(Rectangle r, float c, Color col) {
    c = std::min({c, r.width * 0.5f, r.height * 0.5f});
    DrawRectangleRec({r.x + c, r.y, r.width - 2 * c, r.height}, col);
    DrawRectangleRec({r.x, r.y + c, c, r.height - 2 * c}, col);
    DrawRectangleRec({r.x + r.width - c, r.y + c, c, r.height - 2 * c}, col);
    fill_tri({r.x, r.y + c}, {r.x + c, r.y}, {r.x + c, r.y + c}, col);
    fill_tri({r.x + r.width, r.y + c}, {r.x + r.width - c, r.y}, {r.x + r.width - c, r.y + c}, col);
    fill_tri({r.x, r.y + r.height - c}, {r.x + c, r.y + r.height}, {r.x + c, r.y + r.height - c}, col);
    fill_tri({r.x + r.width, r.y + r.height - c}, {r.x + r.width - c, r.y + r.height},
             {r.x + r.width - c, r.y + r.height - c}, col);
}

Rectangle inset(Rectangle r, float d) {
    return {r.x + d, r.y + d, r.width - 2 * d, r.height - 2 * d};
}

void star5(Vec2 c, float r, Color col) {
    for (int k = 0; k < 5; ++k) {
        float a = -PI / 2 + fi(k) * 2 * PI / 5;
        Vec2 tip = c + polar(a, r), l = c + polar(a - PI / 5, r * 0.45f), rr = c + polar(a + PI / 5, r * 0.45f);
        fill_tri(c, l, tip, col);
        fill_tri(c, tip, rr, col);
    }
}

void gear_shape(const Gfx& g, Vec2 c, float r, Color t, Color hole) {
    for (int k = 0; k < 8; ++k) line(c, c + polar(fi(k) * PI / 4, r), r * 0.34f, t);
    disc(g, c, r * 0.74f, t);
    disc(g, c, r * 0.32f, hole);
}

} // namespace

void icon(const Gfx& g, Icon i, Vec2 c, float r, Color t, float time) {
    Color d = with_alpha(darken(t, 0.55f), 1.0f);
    auto P = [&](float x, float y) { return c + Vec2{x * r, y * r}; };
    auto L = [&](float x0, float y0, float x1, float y1, float w, Color col) {
        line(P(x0, y0), P(x1, y1), w * r, col);
    };
    auto T = [&](float x0, float y0, float x1, float y1, float x2, float y2, Color col) {
        fill_tri(P(x0, y0), P(x1, y1), P(x2, y2), col);
    };
    auto B = [&](float x, float y, float w, float h, float round, Color col) {
        DrawRectangleRounded({c.x + x * r, c.y + y * r, w * r, h * r}, round, 5, col);
    };
    switch (i) {
    case Icon::None:
        break;
    case Icon::Sword:
        for (float s : {-1.0f, 1.0f}) {
            L(-s * 0.62f, 0.62f, s * 0.5f, -0.56f, 0.24f, t);
            T(s * 0.42f, -0.68f, s * 0.64f, -0.46f, s * 0.86f, -0.92f, t);
            L(-s * 0.72f, 0.24f, -s * 0.26f, 0.7f, 0.17f, d);
            disc(g, P(-s * 0.76f, 0.78f), r * 0.14f, t);
        }
        break;
    case Icon::Shield:
        B(-0.7f, -0.82f, 1.4f, 0.96f, 0.24f, t);
        T(-0.7f, 0.04f, 0.7f, 0.04f, 0, 0.94f, t);
        T(-0.7f, 0.0f, 0, 0.0f, 0, 0.94f, d);
        B(-0.7f, -0.6f, 0.7f, 0.66f, 0.0f, d);
        L(0, -0.62f, 0, 0.6f, 0.14f, t);
        break;
    case Icon::Tree:
        L(0, 0.9f, 0, -0.1f, 0.2f, d);
        for (auto [x, y] :
             {std::array{-0.62f, 0.1f}, std::array{0.62f, 0.1f}, std::array{-0.36f, -0.5f}, std::array{0.36f, -0.5f}}) {
            L(0, y + 0.42f, x, y, 0.13f, d);
            disc(g, P(x, y), r * 0.26f, t);
        }
        disc(g, P(0, -0.74f), r * 0.24f, t);
        L(0, 0.0f, 0, -0.7f, 0.13f, d);
        break;
    case Icon::Hero:
        disc(g, P(0, -0.32f), r * 0.42f, t);
        DrawCircleSector(P(0, 0.88f).to_raylib(), r * 0.78f, 180, 360, 20, t);
        T(-0.42f, -0.56f, 0.42f, -0.56f, 0, -1.06f, d);
        L(-0.42f, -0.5f, 0.42f, -0.5f, 0.16f, d);
        break;
    case Icon::Map:
        fill_quad(P(-0.9f, -0.6f), P(-0.3f, -0.8f), P(-0.3f, 0.62f), P(-0.9f, 0.82f), t);
        fill_quad(P(-0.3f, -0.8f), P(0.3f, -0.6f), P(0.3f, 0.82f), P(-0.3f, 0.62f), brighten(t, 0.25f));
        fill_quad(P(0.3f, -0.6f), P(0.9f, -0.8f), P(0.9f, 0.62f), P(0.3f, 0.82f), t);
        L(-0.62f, 0.4f, -0.1f, 0.02f, 0.11f, d);
        L(-0.1f, 0.02f, 0.44f, 0.14f, 0.11f, d);
        L(0.36f, -0.4f, 0.72f, -0.1f, 0.13f, Color{220, 60, 50, 255});
        L(0.72f, -0.4f, 0.36f, -0.1f, 0.13f, Color{220, 60, 50, 255});
        break;
    case Icon::Squad:
        for (float s : {-1.0f, 1.0f, 0.0f}) {
            float k = s == 0.0f ? 1.0f : 0.78f, y = s == 0.0f ? 0.14f : -0.1f;
            Color col = s == 0.0f ? t : d;
            disc(g, P(s * 0.56f, y - 0.42f * k), r * 0.34f * k, col);
            DrawCircleSector(P(s * 0.56f, y + 0.7f * k).to_raylib(), r * 0.56f * k, 180, 360, 16, col);
            DrawCircleSector(P(s * 0.56f, y - 0.44f * k).to_raylib(), r * 0.42f * k, 180, 360, 16,
                             brighten(col, 0.24f));
        }
        break;
    case Icon::Relic:
        DrawPoly(c.to_raylib(), 6, r * 0.94f, 30, t);
        DrawPoly(c.to_raylib(), 6, r * 0.68f, 30, d);
        fill_quad(P(0, -0.46f), P(0.32f, 0), P(0, 0.46f), P(-0.32f, 0), brighten(t, 0.35f));
        break;
    case Icon::Scroll:
        B(-0.58f, -0.72f, 1.16f, 1.44f, 0.06f, t);
        for (float y : {-0.76f, 0.76f}) {
            B(-0.8f, y - 0.15f, 1.6f, 0.3f, 1.0f, d);
            B(-0.7f, y - 0.1f, 1.4f, 0.12f, 1.0f, brighten(t, 0.2f));
        }
        for (int k = 0; k < 3; ++k)
            L(-0.34f, -0.34f + fi(k) * 0.32f, 0.36f - fi(k) * 0.14f, -0.34f + fi(k) * 0.32f, 0.11f, d);
        break;
    case Icon::Gear:
        gear_shape(g, c, r * 0.95f, t, d);
        break;
    case Icon::Sound:
    case Icon::SoundOff:
        B(-0.86f, -0.28f, 0.5f, 0.56f, 0.1f, t);
        fill_quad(P(-0.5f, -0.28f), P(0.02f, -0.74f), P(0.02f, 0.74f), P(-0.5f, 0.28f), t);
        if (i == Icon::Sound) {
            for (float q : {0.44f, 0.76f}) DrawRing(P(-0.02f, 0).to_raylib(), (q - 0.13f) * r, q * r, -46, 46, 14, t);
        } else {
            L(0.28f, -0.3f, 0.84f, 0.3f, 0.17f, Color{235, 80, 70, 255});
            L(0.84f, -0.3f, 0.28f, 0.3f, 0.17f, Color{235, 80, 70, 255});
        }
        break;
    case Icon::Note:
    case Icon::NoteOff:
        L(-0.3f, 0.52f, -0.3f, -0.62f, 0.15f, t);
        L(0.56f, 0.34f, 0.56f, -0.8f, 0.15f, t);
        fill_quad(P(-0.37f, -0.72f), P(0.63f, -0.94f), P(0.63f, -0.6f), P(-0.37f, -0.38f), t);
        ellipse(g, P(-0.5f, 0.56f), r * 0.29f, r * 0.22f, t);
        ellipse(g, P(0.36f, 0.38f), r * 0.29f, r * 0.22f, t);
        if (i == Icon::NoteOff) L(-0.84f, 0.84f, 0.84f, -0.84f, 0.17f, Color{235, 80, 70, 255});
        break;
    case Icon::Skull:
        disc(g, P(0, -0.16f), r * 0.76f, t);
        B(-0.42f, 0.32f, 0.84f, 0.52f, 0.24f, t);
        for (float s : {-1.0f, 1.0f}) disc(g, P(s * 0.3f, -0.08f), r * 0.22f, d);
        T(-0.1f, 0.3f, 0.1f, 0.3f, 0, 0.08f, d);
        for (int k = -1; k <= 1; ++k) L(fi(k) * 0.2f, 0.5f, fi(k) * 0.2f, 0.82f, 0.07f, d);
        break;
    case Icon::Star:
        star5(P(0, 0.06f), r, t);
        star5(P(0, 0.06f), r * 0.6f, brighten(t, 0.4f));
        break;
    case Icon::Gem:
        fill_quad(P(-0.86f, -0.24f), P(-0.44f, -0.76f), P(0.44f, -0.76f), P(0.86f, -0.24f), brighten(t, 0.3f));
        T(-0.86f, -0.24f, 0.86f, -0.24f, 0, 0.88f, t);
        T(-0.32f, -0.24f, 0.32f, -0.24f, 0, 0.88f, brighten(t, 0.42f));
        T(-0.32f, -0.24f, 0.32f, -0.24f, 0, -0.76f, WHITE);
        break;
    case Icon::Coin:
        disc(g, c, r * 0.92f, Color{150, 96, 20, 255});
        disc(g, c, r * 0.78f, Color{255, 204, 62, 255});
        disc(g, c, r * 0.56f, Color{226, 158, 36, 255});
        star5(P(0, 0.04f), r * 0.44f, Color{255, 240, 170, 255});
        break;
    case Icon::Hammer:
        L(-0.62f, 0.82f, 0.22f, -0.22f, 0.22f, d);
        fill_quad(P(-0.32f, -0.5f), P(0.2f, -0.98f), P(0.92f, -0.2f), P(0.4f, 0.28f), t);
        fill_quad(P(-0.32f, -0.5f), P(0.2f, -0.98f), P(0.34f, -0.83f), P(-0.18f, -0.35f), brighten(t, 0.4f));
        break;
    case Icon::Play:
        T(-0.5f, -0.78f, -0.5f, 0.78f, 0.86f, 0, t);
        break;
    case Icon::Pause:
        B(-0.62f, -0.72f, 0.42f, 1.44f, 0.24f, t);
        B(0.2f, -0.72f, 0.42f, 1.44f, 0.24f, t);
        break;
    case Icon::Fast:
        T(-0.84f, -0.66f, -0.84f, 0.66f, 0.06f, 0, t);
        T(0, -0.66f, 0, 0.66f, 0.9f, 0, t);
        break;
    case Icon::Home:
        T(-0.98f, 0.04f, 0.98f, 0.04f, 0, -0.9f, t);
        B(-0.62f, 0, 1.24f, 0.82f, 0.04f, t);
        B(-0.2f, 0.26f, 0.4f, 0.56f, 0.1f, d);
        break;
    case Icon::Retry:
        DrawRing(c.to_raylib(), r * 0.52f, r * 0.82f, -50, 220, 28, t);
        T(0.2f, -0.98f, 0.94f, -0.72f, 0.36f, -0.2f, t);
        break;
    case Icon::Lock:
        DrawRing(P(0, -0.22f).to_raylib(), r * 0.32f, r * 0.52f, 180, 360, 18, t);
        for (float s : {-1.0f, 1.0f}) L(s * 0.42f, -0.24f, s * 0.42f, 0.06f, 0.2f, t);
        B(-0.68f, 0, 1.36f, 0.88f, 0.2f, t);
        disc(g, P(0, 0.36f), r * 0.15f, d);
        L(0, 0.4f, 0, 0.64f, 0.12f, d);
        break;
    case Icon::Crown:
        T(-0.88f, 0.42f, 0.06f, 0.42f, -0.84f, -0.56f, t);
        T(-0.06f, 0.42f, 0.88f, 0.42f, 0.84f, -0.56f, t);
        T(-0.6f, 0.42f, 0.6f, 0.42f, 0, -0.84f, t);
        B(-0.88f, 0.36f, 1.76f, 0.36f, 0.2f, brighten(t, 0.2f));
        for (float x : {-0.84f, 0.0f, 0.84f}) disc(g, P(x, x == 0.0f ? -0.84f : -0.56f), r * 0.13f, brighten(t, 0.45f));
        break;
    case Icon::Flame: {
        float w = std::sin(time * 9.0f + c.x) * 0.08f;
        T(-0.56f, 0.3f, 0.5f, 0.3f, 0.1f + w, -1.0f, t);
        T(-0.62f, 0.4f, 0.0f, 0.3f, -0.42f - w, -0.42f, t);
        disc(g, P(0, 0.34f), r * 0.6f, t);
        T(-0.26f, 0.46f, 0.26f, 0.46f, w, -0.3f, Color{255, 232, 130, 255});
        disc(g, P(0, 0.5f), r * 0.29f, Color{255, 232, 130, 255});
        break;
    }
    case Icon::Infinity:
        for (float s : {-1.0f, 1.0f}) DrawRing(P(s * 0.46f, 0).to_raylib(), r * 0.24f, r * 0.5f, 0, 360, 24, t);
        break;
    case Icon::Calendar:
        B(-0.76f, -0.64f, 1.52f, 1.44f, 0.16f, t);
        B(-0.76f, -0.64f, 1.52f, 0.46f, 0.2f, Color{214, 62, 58, 255});
        for (float x : {-0.38f, 0.38f}) L(x, -0.9f, x, -0.42f, 0.16f, d);
        star5(P(0, 0.34f), r * 0.4f, d);
        break;
    case Icon::Bullet:
        for (int k = -1; k <= 1; ++k) {
            float x = fi(k) * 0.52f, y = k == 0 ? -0.12f : 0.12f;
            B(x - 0.19f, y - 0.2f, 0.38f, 0.94f, 0.14f, d);
            disc(g, P(x, y - 0.24f), r * 0.2f, t);
            T(x - 0.2f, y - 0.24f, x + 0.2f, y - 0.24f, x, y - 0.78f, t);
        }
        break;
    case Icon::Target:
        DrawRing(c.to_raylib(), r * 0.54f, r * 0.72f, 0, 360, 28, t);
        for (int k = 0; k < 4; ++k)
            line(c + polar(fi(k) * PI / 2, r * 0.36f), c + polar(fi(k) * PI / 2, r * 0.98f), r * 0.16f, t);
        disc(g, c, r * 0.15f, t);
        break;
    case Icon::Clock:
        disc(g, c, r * 0.88f, t);
        disc(g, c, r * 0.68f, d);
        L(0, 0, 0, -0.46f, 0.14f, t);
        L(0, 0, 0.32f, 0.16f, 0.14f, t);
        break;
    case Icon::Heart:
        for (float s : {-1.0f, 1.0f}) disc(g, P(s * 0.38f, -0.24f), r * 0.46f, t);
        T(-0.79f, 0.0f, 0.79f, 0.0f, 0, 0.84f, t);
        disc(g, P(-0.4f, -0.34f), r * 0.14f, brighten(t, 0.6f));
        break;
    case Icon::Bolt:
        T(0.24f, -0.98f, -0.6f, 0.16f, 0.1f, 0.16f, t);
        T(-0.24f, 0.98f, 0.6f, -0.16f, -0.1f, -0.16f, t);
        break;
    case Icon::Plus:
        L(0, -0.74f, 0, 0.74f, 0.4f, t);
        L(-0.74f, 0, 0.74f, 0, 0.4f, t);
        break;
    case Icon::Arrow:
        L(-0.76f, 0, 0.3f, 0, 0.34f, t);
        T(0.12f, -0.66f, 0.12f, 0.66f, 0.92f, 0, t);
        break;
    case Icon::Check:
        L(-0.7f, 0.04f, -0.2f, 0.54f, 0.3f, t);
        L(-0.24f, 0.54f, 0.74f, -0.5f, 0.3f, t);
        break;
    case Icon::Dice:
        fill_quad(P(0, -0.92f), P(0.84f, -0.44f), P(0, 0.04f), P(-0.84f, -0.44f), brighten(t, 0.3f));
        fill_quad(P(-0.84f, -0.4f), P(0, 0.08f), P(0, 0.96f), P(-0.84f, 0.48f), t);
        fill_quad(P(0.84f, -0.4f), P(0, 0.08f), P(0, 0.96f), P(0.84f, 0.48f), darken(t, 0.25f));
        disc(g, P(0, -0.44f), r * 0.13f, d);
        for (float k : {-0.18f, 0.22f}) disc(g, P(-0.42f + k * 0.8f, 0.28f + k), r * 0.1f, d);
        for (float k : {-0.2f, 0.0f, 0.2f}) disc(g, P(0.42f + k, 0.28f + k), r * 0.09f, d);
        break;
    case Icon::Line:
        for (int k = -1; k <= 1; ++k) {
            disc(g, P(fi(k) * 0.62f, -0.28f), r * 0.24f, t);
            disc(g, P(fi(k) * 0.62f, 0.38f), r * 0.24f, d);
        }
        break;
    case Icon::Wedge:
        disc(g, P(0, -0.62f), r * 0.24f, t);
        for (float s : {-1.0f, 1.0f}) {
            disc(g, P(s * 0.38f, 0), r * 0.24f, t);
            disc(g, P(s * 0.76f, 0.62f), r * 0.24f, d);
        }
        disc(g, P(0, 0.58f), r * 0.24f, d);
        break;
    case Icon::Guard:
        L(-0.8f, -0.56f, 0.8f, -0.56f, 0.24f, t);
        for (float s : {-1.0f, 1.0f}) L(s * 0.8f, -0.56f, s * 0.92f, -0.1f, 0.24f, t);
        for (int k = -1; k <= 1; ++k) disc(g, P(fi(k) * 0.52f, 0.2f), r * 0.23f, d);
        break;
    case Icon::Flag:
        L(-0.52f, 0.92f, -0.52f, -0.9f, 0.16f, d);
        for (int k = 0; k < 4; ++k) {
            float x0 = -0.44f + fi(k) * 0.32f, y0 = std::sin(time * 5 + fi(k)) * 0.06f,
                  y1 = std::sin(time * 5 + fi(k + 1)) * 0.06f;
            fill_quad(P(x0, -0.84f + y0), P(x0 + 0.33f, -0.84f + y1), P(x0 + 0.33f, 0.02f + y1), P(x0, 0.02f + y0), t);
        }
        break;
    case Icon::Seal:
        for (int k = 0; k < 12; ++k) disc(g, c + polar(fi(k) * PI / 6, r * 0.74f), r * 0.24f, d);
        disc(g, c, r * 0.8f, t);
        disc(g, c, r * 0.58f, d);
        L(-0.24f, 0.28f, 0.24f, -0.34f, 0.16f, brighten(t, 0.4f));
        L(0.24f, 0.28f, -0.24f, -0.34f, 0.16f, brighten(t, 0.4f));
        break;
    case Icon::Turret:
        L(0, 0.1f, 0.62f, -0.72f, 0.36f, t);
        DrawPoly(P(-0.06f, 0.26f).to_raylib(), 8, r * 0.66f, 22.5f, d);
        DrawPoly(P(-0.06f, 0.26f).to_raylib(), 8, r * 0.42f, 22.5f, t);
        break;
    case Icon::Close:
        L(-0.6f, -0.6f, 0.6f, 0.6f, 0.34f, t);
        L(0.6f, -0.6f, -0.6f, 0.6f, 0.34f, t);
        break;
    }
}

void plate(const Gfx& g, Rectangle r, Color fill, Color rim, float cut, bool rivets) {
    cut_plate({r.x + 2, r.y + 9, r.width, r.height}, cut, Color{0, 0, 0, 120});
    cut_plate(r, cut, INK);
    cut_plate(inset(r, 3), cut - 1, darken(rim, 0.42f));
    cut_plate({r.x + 3, r.y + 3, r.width - 6, r.height - 9}, cut - 1, rim);
    cut_plate(inset(r, 7), cut - 3, INK);
    Rectangle in = inset(r, 9);
    cut_plate(in, cut - 4, fill);
    // Light from above, shade below, both following the cut corners.
    float edge = std::max(2.0f, cut - 4), lit = std::max(edge, in.height * 0.5f),
          dark = std::max(edge, in.height * 0.45f);
    for (float y = 0; y < edge; y += 2) {
        float x = edge - y, h = std::min(2.0f, edge - y);
        DrawRectangleRec({in.x + x, in.y + y, in.width - x * 2, h}, with_alpha(WHITE, 0.1f * (1.0f - y / lit)));
        DrawRectangleRec({in.x + x, in.y + in.height - y - h, in.width - x * 2, h},
                         with_alpha(BLACK, 0.27f * (1.0f - y / dark)));
    }
    DrawRectangleGradientEx({in.x, in.y + edge, in.width, lit - edge}, with_alpha(WHITE, 0.1f * (1.0f - edge / lit)),
                            Color{255, 255, 255, 0}, Color{255, 255, 255, 0},
                            with_alpha(WHITE, 0.1f * (1.0f - edge / lit)));
    DrawRectangleGradientEx({in.x, in.y + in.height - dark, in.width, dark - edge}, Color{0, 0, 0, 0},
                            with_alpha(BLACK, 0.27f * (1.0f - edge / dark)),
                            with_alpha(BLACK, 0.27f * (1.0f - edge / dark)), Color{0, 0, 0, 0});
    line({r.x + cut + 4, r.y + 5}, {r.x + r.width - cut - 4, r.y + 5}, 2, brighten(rim, 0.45f));
    if (rivets && r.width > 120 && r.height > 60) {
        for (float x : {r.x + cut + 4, r.x + r.width - cut - 4})
            for (float y : {r.y + cut + 4, r.y + r.height - cut - 4}) {
                disc(g, {x, y}, 5, darken(rim, 0.6f));
                disc(g, {x, y - 1}, 3.6f, rim);
                disc(g, {x - 1, y - 2}, 1.4f, brighten(rim, 0.6f));
            }
    }
}

void ribbon(const Gfx& g, Vec2 c, float w, float h, Color cloth, std::string_view label, float size, bool tails) {
    Color back = darken(cloth, 0.42f);
    if (tails)
        for (float s : {-1.0f, 1.0f}) {
            float x = c.x + s * w * 0.5f;
            fill_quad({x - s * 26, c.y - h * 0.5f + 10}, {x + s * 34, c.y - h * 0.5f + 10},
                      {x + s * 34, c.y + h * 0.5f + 10}, {x - s * 26, c.y + h * 0.5f + 10}, back);
            fill_tri({x + s * 35, c.y - h * 0.5f + 9}, {x + s * 35, c.y + h * 0.5f + 11}, {x + s * 18, c.y + 10}, INK);
            fill_tri({x - s * 26, c.y + h * 0.5f}, {x, c.y + h * 0.5f}, {x - s * 26, c.y + h * 0.5f + 10},
                     darken(cloth, 0.7f));
        }
    DrawRectangleRec({c.x - w * 0.5f, c.y - h * 0.5f + 4, w, h}, Color{0, 0, 0, 90});
    DrawRectangleRec({c.x - w * 0.5f, c.y - h * 0.5f, w, h}, cloth);
    DrawRectangleGradientV(static_cast<int>(c.x - w * 0.5f), static_cast<int>(c.y - h * 0.5f), static_cast<int>(w),
                           static_cast<int>(h * 0.5f), Color{255, 255, 255, 60}, Color{255, 255, 255, 0});
    for (float s : {-1.0f, 1.0f})
        line({c.x - w * 0.5f, c.y + s * (h * 0.5f - 5)}, {c.x + w * 0.5f, c.y + s * (h * 0.5f - 5)}, 2,
             with_alpha(BRASS_HI, 0.85f));
    text_fit(g, label, {c.x, c.y + 1}, size, w - 24, WHITE);
}

void gauge(const Gfx&, Rectangle r, float k, Color fill, float ghost) {
    k = std::clamp(k, 0.0f, 1.0f);
    float cut = std::min(8.0f, r.height * 0.42f);
    cut_plate({r.x - 4, r.y - 4, r.width + 8, r.height + 8}, cut + 3, INK);
    cut_plate({r.x - 2.5f, r.y - 2.5f, r.width + 5, r.height + 5}, cut + 2, darken(BRASS, 0.35f));
    cut_plate(r, cut, Color{18, 14, 26, 255});
    if (ghost > k)
        DrawRectangleRec({r.x + 2, r.y + 2, (r.width - 4) * std::min(1.0f, ghost), r.height - 4},
                         Color{255, 240, 210, 180});
    if (k <= 0.0f) return;
    Rectangle f{r.x + 2, r.y + 2, std::max(4.0f, (r.width - 4) * k), r.height - 4};
    DrawRectangleRec(f, fill);
    DrawRectangleRec({f.x, f.y, f.width, f.height * 0.36f}, with_alpha(brighten(fill, 0.55f), 0.75f));
    DrawRectangleRec({f.x, f.y + f.height * 0.76f, f.width, f.height * 0.24f}, with_alpha(darken(fill, 0.4f), 0.7f));
    if (k < 0.995f) DrawRectangleRec({f.x + f.width - 3, f.y, 3, f.height}, brighten(fill, 0.75f));
}

void medal(const Gfx& g, Vec2 c, float r, Color face, Color rim, bool lit, float time) {
    if (lit) glow(g, c, r * (1.62f + 0.1f * std::sin(time * 5.0f)), with_alpha(brighten(face, 0.4f), 0.75f));
    disc(g, c + Vec2{0, r * 0.12f}, r * 1.05f, Color{0, 0, 0, 130});
    disc(g, c, r * 1.03f, INK);
    disc(g, c, r * 0.98f, darken(rim, 0.45f));
    disc(g, c + Vec2{0, -r * 0.03f}, r * 0.93f, rim);
    disc(g, c, r * 0.8f, INK);
    disc(g, c, r * 0.76f, darken(face, 0.35f));
    disc(g, c + Vec2{0, -r * 0.05f}, r * 0.7f, face);
    glow(g, c + Vec2{0, -r * 0.34f}, r * 0.6f, Color{255, 255, 255, 80});
    for (int k = 0; k < 8; ++k) disc(g, c + polar(fi(k) * PI / 4 + PI / 8, r * 0.87f), r * 0.045f, brighten(rim, 0.5f));
}

float chip_width(const Gfx& g, std::string_view value, float size) {
    return text_width(g, value, size) + size * 1.95f;
}

void chip(const Gfx& g, Vec2 left, Icon i, std::string_view value, Color tint, float size) {
    float w = chip_width(g, value, size), h = size * 1.42f;
    cut_plate({left.x, left.y - h * 0.5f, w, h}, h * 0.34f, Color{10, 8, 20, 205});
    line({left.x + h * 0.34f, left.y + h * 0.5f - 1.5f}, {left.x + w - h * 0.34f, left.y + h * 0.5f - 1.5f}, 2.5f,
         with_alpha(tint, 0.7f));
    icon(g, i, {left.x + size * 0.72f, left.y}, size * 0.52f, tint);
    text(g, value, {left.x + size * 1.42f, left.y + 1}, size, tint, Align::Left);
}

void pips(const Gfx&, Vec2 c, int filled, int total, float r, Color on) {
    for (int k = 0; k < total; ++k) {
        Vec2 p{c.x + (fi(k) - fi(total - 1) * 0.5f) * r * 2.7f, c.y};
        fill_quad(p + Vec2{0, -r - 2}, p + Vec2{r + 2, 0}, p + Vec2{0, r + 2}, p + Vec2{-r - 2, 0}, INK);
        fill_quad(p + Vec2{0, -r}, p + Vec2{r, 0}, p + Vec2{0, r}, p + Vec2{-r, 0},
                  k < filled ? on : Color{64, 60, 80, 255});
    }
}

void stars(const Gfx&, Vec2 c, int filled, float r, float gap) {
    for (int k = 0; k < 3; ++k) {
        Vec2 p{c.x + fi(k - 1) * gap, c.y - (k == 1 ? r * 0.3f : 0.0f)};
        star5(p + Vec2{0, 2}, r * 1.24f, INK);
        star5(p, r, k < filled ? GILT : Color{70, 66, 84, 255});
        if (k < filled) star5(p, r * 0.56f, Color{255, 244, 180, 255});
    }
}

void alert(const Gfx& g, Vec2 c, int n, float time) {
    if (n <= 0) return;
    float k = 1.0f + 0.1f * std::sin(time * 8.0f);
    disc(g, c, 16 * k, INK);
    disc(g, c, 13.5f * k, Color{236, 58, 50, 255});
    text(g, n > 9 ? "9+" : std::to_string(n), c + Vec2{0, 1}, 18, WHITE, Align::Center, false);
}

void rays(const Gfx&, Vec2 c, float len, Color col, float time, int n) {
    for (int k = 0; k < n; ++k) {
        float a = time * 0.25f + fi(k) * 2 * PI / fi(n);
        fill_tri(c, c + polar(a - PI / fi(n) * 0.5f, len), c + polar(a + PI / fi(n) * 0.5f, len), col);
    }
}

void textured_disc(const Texture2D& t, Rectangle src, Vec2 c, float r, Color tint) {
    constexpr int N = 40;
    float tw = static_cast<float>(t.width), th = static_cast<float>(t.height);
    auto put = [&](Vec2 u) {
        rlTexCoord2f(
            (src.x + (0.5f + u.x * 0.5f) * std::abs(src.width)) / tw,
            (src.height < 0 ? src.y + (0.5f - u.y * 0.5f) * -src.height : src.y + (0.5f + u.y * 0.5f) * src.height) /
                th);
        rlVertex2f(c.x + u.x * r, c.y + u.y * r);
    };
    rlSetTexture(t.id);
    rlBegin(RL_QUADS);
    rlColor4ub(tint.r, tint.g, tint.b, tint.a);
    for (int k = 0; k < N; k += 2) {
        put({0, 0});
        put(polar(fi(k + 2) * 2 * PI / N, 1));
        put(polar(fi(k + 1) * 2 * PI / N, 1));
        put(polar(fi(k) * 2 * PI / N, 1));
    }
    rlEnd();
    rlSetTexture(0);
}

bool show_keys(const Game& game) {
    return !game.touch_ui && (IsKeyDown(KEY_TAB) || game.meta.stat(Lifetime::StagesCleared) < 1);
}

void key_hint(Game& game, Vec2 at, int key) {
    if (key != 0 && show_keys(game)) queue_key_badge(at, key_name(key));
}

bool medal_button(Game& game, Vec2 c, float r, Icon i, Color face, bool enabled, int key, bool lit) {
    const auto& g = game.gfx;
    Rectangle box{c.x - r, c.y - r, r * 2, r * 2};
    bool over = pointer_in(game, box);
    bool held = enabled && over && game.input.down;
    float k = held ? 0.92f : over && enabled ? 1.05f : 1.0f;
    medal(g, c, r * k, enabled ? face : Color{70, 70, 84, 255}, enabled ? BRASS : Color{110, 108, 122, 255},
          lit && enabled, game.time);
    icon(g, i, c, r * 0.42f * k, enabled ? Color{255, 246, 222, 255} : Color{150, 150, 164, 255}, game.time);
    key_hint(game, {c.x + r * 0.7f, c.y - r * 0.8f}, key);
    if (!enabled) return false;
    if ((key != 0 && IsKeyPressed(key)) || hit(game, box)) {
        game.sound.play(Sfx::Click, 0.8f);
        return true;
    }
    return false;
}

bool slab_button(Game& game, Rectangle r, Icon i, std::string_view label, Color face, bool enabled, int key,
                 float size) {
    const auto& g = game.gfx;
    bool over = pointer_in(game, r);
    bool held = enabled && over && game.input.down;
    Color f = enabled ? (over ? brighten(face, 0.1f) : face) : Color{74, 74, 88, 255};
    Rectangle b = r;
    if (held) b.y += 5;
    float cut = std::min(18.0f, r.height * 0.28f);
    cut_plate({r.x, r.y + 9, r.width, r.height}, cut, INK);
    cut_plate({r.x + 3, r.y + 7, r.width - 6, r.height - 1}, cut - 1, darken(f, 0.55f));
    cut_plate(b, cut, INK);
    cut_plate(inset(b, 3), cut - 1, enabled ? BRASS : Color{112, 110, 124, 255});
    cut_plate(inset(b, 7), cut - 3, f);
    DrawRectangleRec({b.x + cut + 2, b.y + 9, b.width - cut * 2 - 4, b.height * 0.32f}, Color{255, 255, 255, 48});
    line({b.x + cut, b.y + 4.5f}, {b.x + b.width - cut, b.y + 4.5f}, 2, enabled ? BRASS_HI : Color{160, 158, 172, 255});
    Color ink = enabled ? WHITE : Color{176, 176, 188, 255};
    Vec2 c{b.x + b.width * 0.5f, b.y + b.height * 0.5f};
    if (label.empty()) {
        icon(g, i, c, b.height * 0.27f, ink, game.time);
    } else {
        float tw = text_width(g, label, size), iw = i == Icon::None ? 0.0f : size * 1.3f;
        float avail = b.width - 30 - iw;
        if (tw > avail) {
            size *= avail / tw;
            tw = avail;
        }
        float x = c.x - (tw + iw) * 0.5f;
        if (i != Icon::None) icon(g, i, {x + size * 0.5f, c.y}, size * 0.5f, i == Icon::Gem ? GEM : ink, game.time);
        text(g, label, {x + iw, c.y + 1}, size, ink, Align::Left);
    }
    key_hint(game, {r.x + r.width - 12, r.y}, key);
    if (!enabled) return false;
    if ((key != 0 && IsKeyPressed(key)) || hit(game, r)) {
        game.sound.play(Sfx::Click, 0.8f);
        return true;
    }
    return false;
}

} // namespace ls::ui
