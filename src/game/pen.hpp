#pragma once
#include "core/gfx.hpp"
#include <algorithm>
#include <cmath>
#include <utility>

namespace ls {

inline void fill_tri(Vec2 a, Vec2 b, Vec2 c, Color col) {
    float cross = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    if (cross > 0) std::swap(b, c);
    DrawTriangle(a.to_raylib(), b.to_raylib(), c.to_raylib(), col);
}

inline void fill_quad(Vec2 a, Vec2 b, Vec2 c, Vec2 d, Color col) {
    fill_tri(a, b, c, col);
    fill_tri(a, c, d, col);
}

// Inked brushes for small characters: every part lays its own outline first, so figures are
// built back to front and still read as one drawing at thirty pixels.
struct Ink {
    const Gfx& g;
    Color line_col;
    float w;

    void blob(Vec2 p, float rx, float ry, Color c) const {
        ellipse(g, p, rx + w, ry + w, line_col);
        ellipse(g, p, rx, ry, c);
    }
    void stick(Vec2 a, Vec2 b, float t, Color c) const {
        line(a, b, t + w * 2, line_col);
        disc(g, a, t * 0.5f + w, line_col);
        disc(g, b, t * 0.5f + w, line_col);
        line(a, b, t, c);
        disc(g, a, t * 0.5f, c);
        disc(g, b, t * 0.5f, c);
    }
    void joint(Vec2 a, Vec2 m, Vec2 b, float t, Color c) const {
        line(a, m, t + w * 2, line_col);
        line(m, b, t + w * 2, line_col);
        for (Vec2 q : {a, m, b}) disc(g, q, t * 0.5f + w, line_col);
        line(a, m, t, c);
        line(m, b, t, c);
        for (Vec2 q : {a, m, b}) disc(g, q, t * 0.5f, c);
    }
    void spike(Vec2 base, Vec2 tip, float t, Color c) const {
        Vec2 d = (tip - base).normalized();
        Vec2 n{-d.y, d.x};
        fill_tri(base + n * (t + w), base - n * (t + w), tip + d * (w * 1.7f), line_col);
        fill_tri(base + n * t, base - n * t, tip, c);
    }
    void slab(float x, float y, float sx, float sy, float round, Color c) const {
        DrawRectangleRounded({x - w, y - w, sx + w * 2, sy + w * 2}, round, 4, line_col);
        DrawRectangleRounded({x, y, sx, sy}, round, 4, c);
    }
    void plate(Vec2 a, Vec2 b, Vec2 c, Vec2 d, Color col) const {
        Vec2 m = (a + b + c + d) * 0.25f;
        auto grow = [&](Vec2 q) { return q + (q - m).normalized() * (w * 1.5f); };
        fill_quad(grow(a), grow(b), grow(c), grow(d), line_col);
        fill_quad(a, b, c, d, col);
    }
};

} // namespace ls
