#pragma once
#include "core/ui_kit.hpp"
#include "game/pen.hpp"

// Small inked objects shared by card and relic art.
namespace ls::emblem {

inline Vec2 polar(float a, float r) {
    return {std::cos(a) * r, std::sin(a) * r};
}

inline Ink pen(const Gfx& g, float s) {
    return {g, ui::INK, std::max(1.2f, s * 0.07f)};
}

// A cartridge standing along `angle`, `len` long.
inline void round(const Ink& ink, Vec2 c, float angle, float len, float wide, Color brass, Color tip) {
    Vec2 d = polar(angle, 1.0f), n{-d.y, d.x};
    Vec2 foot = c - d * (len * 0.5f), neck = c + d * (len * 0.14f);
    float h = wide * 0.5f;
    ink.spike(neck, c + d * (len * 0.56f), h * 0.92f, tip);
    ink.plate(foot + n * h, neck + n * h, neck - n * h, foot - n * h, brass);
    fill_quad(foot + n * h, foot + n * h + d * (len * 0.12f), foot - n * h + d * (len * 0.12f), foot - n * h,
              darken(brass, 0.4f));
    line(foot + n * (h * 0.42f) + d * (len * 0.16f), neck + n * (h * 0.42f), h * 0.36f, Color{255, 255, 255, 150});
}

inline void meteor(const Ink& ink, Vec2 p, float z) {
    Vec2 d = Vec2{1.0f, -1.12f}.normalized(), n{-d.y, d.x};
    for (float q : {-0.62f, 0.62f})
        ink.spike(p + n * (q * z), p + d * (z * 2.3f) + n * (q * z * 0.9f), z * 0.4f, Color{255, 96, 34, 255});
    ink.spike(p, p + d * (z * 3.2f), z * 0.8f, Color{255, 134, 40, 255});
    fill_tri(p + n * (z * 0.45f), p - n * (z * 0.45f), p + d * (z * 2.2f), Color{255, 224, 120, 255});
    disc(ink.g, p, z + ink.w, ink.line_col);
    disc(ink.g, p, z, Color{112, 62, 52, 255});
    disc(ink.g, p + Vec2{z * 0.12f, z * 0.16f}, z * 0.78f, Color{84, 44, 42, 255});
    for (Vec2 q : {Vec2{-0.32f, -0.3f}, Vec2{0.36f, 0.06f}, Vec2{-0.16f, 0.46f}})
        disc(ink.g, p + q * z, z * 0.2f, Color{255, 146, 66, 255});
}

inline void wolf(const Ink& ink, Vec2 c, float s, Color f) {
    auto at = [&](float x, float y) { return c + Vec2{x * s, y * s}; };
    std::array<Vec2, 7> head{at(-0.6f, -0.3f), at(0, -0.42f),    at(0.6f, -0.3f), at(0.62f, 0.1f),
                             at(0.2f, 0.72f),  at(-0.2f, 0.72f), at(-0.62f, 0.1f)};
    for (float q : {-1.0f, 1.0f}) ink.spike(at(q * 0.38f, -0.2f), at(q * 0.58f, -0.92f), s * 0.24f, f);
    auto grown = head;
    for (auto& p : grown) p += (p - c).normalized() * ink.w;
    fill_poly(grown, ink.line_col);
    fill_poly(head, f);
    for (float q : {-1.0f, 1.0f}) {
        fill_tri(at(q * 0.42f, -0.34f), at(q * 0.28f, -0.36f), at(q * 0.52f, -0.72f), darken(f, 0.45f));
        fill_tri(at(q * 0.62f, 0.1f), at(q * 0.2f, 0.72f), at(q * 0.24f, 0.2f), brighten(f, 0.45f));
        fill_tri(at(q * 0.42f, -0.14f), at(q * 0.12f, 0.06f), at(q * 0.36f, 0.08f), ink.line_col);
        disc(ink.g, at(q * 0.29f, 0.03f), s * 0.045f, Color{255, 240, 150, 255});
    }
    fill_poly(std::array{at(-0.17f, 0.18f), at(0.17f, 0.18f), at(0.19f, 0.7f), at(-0.19f, 0.7f)}, brighten(f, 0.7f));
    ellipse(ink.g, at(0, 0.62f), s * 0.13f, s * 0.1f, ink.line_col);
}

inline void wall(const Ink& ink, Vec2 c, float s, Color stone) {
    for (int k = -1; k <= 1; ++k)
        ink.slab(c.x + (static_cast<float>(k) * 0.52f - 0.14f) * s, c.y - s * 0.58f, s * 0.28f, s * 0.4f, 0.12f,
                 brighten(stone, 0.12f));
    ink.slab(c.x - s * 0.66f, c.y - s * 0.24f, s * 1.32f, s * 0.8f, 0.08f, stone);
    for (int row = 0; row < 2; ++row) {
        float y = c.y + (0.02f + static_cast<float>(row) * 0.27f) * s;
        line({c.x - s * 0.66f, y}, {c.x + s * 0.66f, y}, s * 0.05f, darken(stone, 0.4f));
        for (int k = 0; k < 2; ++k) {
            float x = c.x + (static_cast<float>(k) * 0.6f - 0.36f + static_cast<float>(row) * 0.22f) * s;
            line({x, y}, {x, y + s * 0.27f}, s * 0.05f, darken(stone, 0.4f));
        }
    }
}

inline void snowflake(const Ink& ink, Vec2 c, float s, Color col) {
    for (int pass = 0; pass < 2; ++pass) {
        float w = s * 0.13f + (pass == 0 ? ink.w * 2 : 0.0f);
        Color k = pass == 0 ? ink.line_col : col;
        for (int q = 0; q < 6; ++q) {
            float a = static_cast<float>(q) * PI / 3 + PI / 6;
            taper(ink.g, c, c + polar(a, s * 0.78f), w, w, k);
            for (float e : {-0.7f, 0.7f})
                taper(ink.g, c + polar(a, s * 0.44f), c + polar(a, s * 0.44f) + polar(a + e, s * 0.26f), w * 0.8f,
                      w * 0.8f, k);
        }
    }
}

inline void mine(const Ink& ink, Vec2 p, float z, bool lit) {
    for (int q = 0; q < 8; ++q)
        ink.stick(p, p + polar(static_cast<float>(q) * PI / 4, z * 1.36f), z * 0.2f, Color{160, 166, 184, 255});
    ink.blob(p, z, z, Color{88, 98, 78, 255});
    disc(ink.g, p + Vec2{-z * 0.3f, -z * 0.36f}, z * 0.3f, Color{140, 152, 122, 255});
    ink.blob(p, z * 0.36f, z * 0.36f, lit ? Color{255, 86, 62, 255} : Color{140, 36, 36, 255});
}

inline void jet(const Ink& ink, Vec2 c, float s, Color hull, Color mark) {
    auto at = [&](float x, float y) { return c + Vec2{x * s, y * s}; };
    for (float q : {-1.0f, 1.0f}) {
        ink.plate(at(q * 0.1f, -0.16f), at(q * 0.86f, 0.3f), at(q * 0.86f, 0.46f), at(q * 0.1f, 0.3f),
                  darken(hull, 0.12f));
        ink.plate(at(q * 0.08f, 0.42f), at(q * 0.42f, 0.68f), at(q * 0.42f, 0.8f), at(q * 0.08f, 0.68f),
                  darken(hull, 0.2f));
        fill_quad(at(q * 0.56f, 0.12f), at(q * 0.72f, 0.215f), at(q * 0.72f, 0.4f), at(q * 0.56f, 0.38f), mark);
        glow(ink.g, at(q * 0.07f, 0.88f), s * 0.24f, Color{255, 160, 60, 220});
    }
    ink.spike(at(0, -0.42f), at(0, -0.96f), s * 0.16f, hull);
    ink.stick(at(0, -0.4f), at(0, 0.66f), s * 0.32f, hull);
    ellipse(ink.g, at(0, -0.3f), s * 0.09f, s * 0.2f, Color{110, 214, 255, 255});
}

} // namespace ls::emblem
