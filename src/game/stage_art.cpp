#include "game/stage_art.hpp"
#include "core/constants.hpp"
#include "core/gfx.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace ls {

namespace {

constexpr float W = static_cast<float>(VIRTUAL_W);
constexpr float H = static_cast<float>(VIRTUAL_H);
constexpr float TAU = 2.0f * PI;

Color rgba(int r, int g, int b, int a = 255) {
    return {static_cast<unsigned char>(r), static_cast<unsigned char>(g), static_cast<unsigned char>(b),
            static_cast<unsigned char>(a)};
}
Vec2 polar(float a, float d) {
    return {std::cos(a) * d, std::sin(a) * d};
}
float fi(int i) {
    return static_cast<float>(i);
}
float wave(float t) {
    return 0.5f + 0.5f * std::sin(t);
}
float loop(float t) {
    return t - std::floor(t);
}

void tri(Vec2 a, Vec2 b, Vec2 c, Color col) {
    float cross = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    if (cross > 0) std::swap(b, c);
    DrawTriangle(a.to_raylib(), b.to_raylib(), c.to_raylib(), col);
}
void quad(Vec2 a, Vec2 b, Vec2 c, Vec2 d, Color col) {
    tri(a, b, c, col);
    tri(a, c, d, col);
}
void fan(const std::vector<Vec2>& pts, Color col) {
    Vec2 mid{};
    for (auto p : pts) mid += p;
    mid = mid * (1.0f / static_cast<float>(pts.size()));
    for (size_t i = 0; i < pts.size(); ++i) tri(mid, pts[i], pts[(i + 1) % pts.size()], col);
}
void outline(const std::vector<Vec2>& pts, float w, Color col) {
    for (size_t i = 0; i < pts.size(); ++i) line(pts[i], pts[(i + 1) % pts.size()], w, col);
}
void box(float x, float y, float w, float h, Color c) {
    DrawRectangleRec({x, y, w, h}, c);
}

template <typename F>
void ribbon(F&& x_at, float half, Color c, float from = -20.0f, float to = H + 20.0f) {
    constexpr float STEP = 14.0f;
    for (float y = from; y < to; y += STEP) {
        float a = x_at(y), b = x_at(y + STEP);
        quad({a - half, y}, {a + half, y}, {b + half, y + STEP}, {b - half, y + STEP}, c);
    }
}

void crack(Rng& r, Vec2 p, int segs, float reach, float w, Color dark, Color lit) {
    float a = r.uniform(0, TAU);
    for (int i = 0; i < segs; ++i) {
        a += r.uniform(-0.8f, 0.8f);
        Vec2 q = p + polar(a, r.uniform(0.5f, 1.0f) * reach);
        line(p, q, w, dark);
        if (lit.a > 0) line(p, q, w * 0.4f, lit);
        if (r.chance(0.35f)) line(q, q + polar(a + r.uniform(-1.2f, 1.2f), reach * 0.5f), w * 0.6f, dark);
        p = q;
    }
}

void mottling(const Gfx& g, const Theme& th, Rng& r, int n, float strength) {
    for (int i = 0; i < n; ++i) {
        Vec2 p{r.uniform(-60, W + 60), r.uniform(-60, H + 60)};
        glow(g, p, r.uniform(60, 180),
             with_alpha(r.chance(0.5f) ? th.dark : th.light, r.uniform(0.3f, 0.7f) * strength));
    }
}

// A lump of rock with a lit crown; the building block for every rocky stage.
void rock(const Gfx& g, Rng& r, Vec2 p, float s, Color c) {
    ellipse(g, p + Vec2{s * 0.15f, s * 0.5f}, s * 1.15f, s * 0.45f, rgba(0, 0, 0, 80));
    std::vector<Vec2> pts, top;
    int n = r.range(6, 8);
    float off = r.uniform(0, TAU);
    for (int i = 0; i < n; ++i) {
        Vec2 d = polar(off + fi(i) / fi(n) * TAU, s * r.uniform(0.82f, 1.1f));
        pts.push_back(p + Vec2{d.x, d.y * 0.78f});
        top.push_back(p + Vec2{d.x * 0.68f - s * 0.08f, d.y * 0.5f - s * 0.22f});
    }
    fan(pts, darken(c, 0.35f));
    outline(pts, 2.5f, darken(c, 0.65f));
    fan(top, c);
    line(top[0], pts[0], 2.0f, darken(c, 0.5f));
    line(top[static_cast<size_t>(n / 2)], pts[static_cast<size_t>(n / 2)], 2.0f, darken(c, 0.5f));
}

void crystal(const Gfx& g, Vec2 p, float h, float lean, Color c) {
    glow(g, p + Vec2{0, -h * 0.3f}, h * 0.8f, with_alpha(c, 0.35f));
    Vec2 tip = p + Vec2{lean * h, -h};
    float w = h * 0.2f;
    tri(p + Vec2{-w - 2, 2}, p + Vec2{w + 2, 2}, tip + Vec2{0, -4}, darken(c, 0.7f));
    tri(p + Vec2{-w, 0}, p, tip, brighten(c, 0.35f));
    tri(p, p + Vec2{w, 0}, tip, darken(c, 0.25f));
}

void crystal_cluster(const Gfx& g, Rng& r, Vec2 p, float s, Color c) {
    ellipse(g, p + Vec2{0, 3}, s * 0.7f, s * 0.2f, rgba(0, 0, 0, 80));
    for (int k : {-2, 2, -1, 1, 0})
        crystal(g, p + Vec2{fi(k) * s * 0.17f, std::abs(fi(k)) * -2.0f},
                s * r.uniform(0.7f, 1.0f) * (1.0f - 0.18f * std::abs(fi(k))), fi(k) * 0.2f, c);
}

void column(const Gfx& g, Vec2 p, float w, float h, Color c, bool broken) {
    ellipse(g, p + Vec2{6, 6}, w * 1.1f, w * 0.35f, rgba(0, 0, 0, 90));
    box(p.x - w * 0.72f - 2, p.y - 10, w * 1.44f + 4, 14, darken(c, 0.65f));
    box(p.x - w * 0.72f, p.y - 9, w * 1.44f, 11, darken(c, 0.12f));
    box(p.x - w * 0.5f - 2, p.y - h, w + 4, h - 8, darken(c, 0.65f));
    box(p.x - w * 0.5f, p.y - h, w, h - 8, c);
    for (int k = 0; k < 4; ++k) box(p.x - w * 0.42f + fi(k) * w * 0.24f, p.y - h, w * 0.08f, h - 9, darken(c, 0.28f));
    box(p.x - w * 0.5f, p.y - h, w * 0.18f, h - 9, with_alpha(WHITE, 0.16f));
    if (broken) {
        tri(p + Vec2{-w * 0.55f, -h + 2}, p + Vec2{w * 0.55f, -h + 2}, p + Vec2{w * 0.2f, -h - w * 0.5f}, c);
    } else {
        box(p.x - w * 0.75f - 2, p.y - h - 11, w * 1.5f + 4, 14, darken(c, 0.65f));
        box(p.x - w * 0.75f, p.y - h - 9, w * 1.5f, 10, brighten(c, 0.18f));
    }
}

void bone(const Gfx& g, Vec2 a, Vec2 b, float w, Color c) {
    line(a, b, w + 3, darken(c, 0.65f));
    for (Vec2 e : {a, b}) disc(g, e, w * 0.85f + 1.5f, darken(c, 0.65f));
    line(a, b, w, c);
    for (Vec2 e : {a, b}) disc(g, e, w * 0.85f, c);
}

void skull(const Gfx& g, Vec2 p, float s, Color c) {
    disc(g, p, s + 2, darken(c, 0.7f));
    disc(g, p, s, c);
    box(p.x - s * 0.5f, p.y + s * 0.5f, s, s * 0.65f, c);
    for (float k : {-1.0f, 1.0f}) disc(g, p + Vec2{k * s * 0.38f, s * 0.1f}, s * 0.27f, rgba(24, 16, 26));
    tri(p + Vec2{-s * 0.1f, s * 0.55f}, p + Vec2{s * 0.1f, s * 0.55f}, p + Vec2{0, s * 0.3f}, rgba(24, 16, 26));
    for (int k = -1; k <= 1; ++k)
        line(p + Vec2{fi(k) * s * 0.24f, s * 0.75f}, p + Vec2{fi(k) * s * 0.24f, s * 1.12f}, 1.5f, darken(c, 0.6f));
}

// Arched rib cage lying open across the field.
void ribcage(const Gfx& g, Vec2 p, float s, int ribs, Color c) {
    bone(g, p + Vec2{0, -s}, p + Vec2{0, s}, s * 0.09f, c);
    for (int k = 0; k < ribs; ++k) {
        float y = -s * 0.85f + fi(k) * s * 1.7f / fi(ribs - 1);
        float w = s * (0.95f - 0.35f * std::abs(fi(k) / fi(ribs - 1) - 0.4f) * 2.0f);
        for (float d : {-1.0f, 1.0f}) {
            Vec2 a = p + Vec2{0, y};
            Vec2 m = a + Vec2{d * w * 0.65f, -s * 0.13f};
            Vec2 e = a + Vec2{d * w, s * 0.12f};
            for (int pass = 0; pass < 2; ++pass) {
                Color col = pass == 0 ? darken(c, 0.65f) : c;
                float t = s * 0.07f + (pass == 0 ? 3.0f : 0.0f);
                line(a, m, t, col);
                line(m, e, t * 0.8f, col);
                disc(g, m, t * 0.5f, col);
            }
        }
    }
}

void gear(const Gfx& g, Vec2 p, float r, int teeth, float rot, Color c) {
    for (int pass = 0; pass < 2; ++pass) {
        Color col = pass == 0 ? darken(c, 0.65f) : c;
        float k = pass == 0 ? 3.0f : 0.0f;
        for (int i = 0; i < teeth; ++i) {
            float a = rot + fi(i) / fi(teeth) * TAU;
            Vec2 d = polar(a, 1.0f);
            line(p + d * (r * 0.7f), p + d * (r * 1.16f + k), r * 0.26f + k * 2, col);
        }
        disc(g, p, r + k, col);
    }
    disc(g, p, r * 0.76f, darken(c, 0.22f));
    for (int i = 0; i < 4; ++i) disc(g, p + polar(rot + fi(i) * PI * 0.5f, r * 0.47f), r * 0.17f, darken(c, 0.62f));
    disc(g, p, r * 0.2f, brighten(c, 0.3f));
}

void water_glint(Vec2 p, float w, float time, Color c) {
    float k = std::max(0.0f, std::sin(time));
    line(p - Vec2{w * k, 0}, p + Vec2{w * k, 0}, 2.0f, with_alpha(c, k));
}

void candle(const Gfx& g, Vec2 p, float h) {
    box(p.x - 4, p.y - h, 8, h, rgba(60, 50, 44));
    box(p.x - 3, p.y - h, 6, h - 1, rgba(232, 220, 190));
    ellipse(g, p, 9, 3, rgba(200, 186, 150));
}
void candle_flame(const Gfx& g, Vec2 p, float time, Color c) {
    float k = 0.85f + 0.15f * std::sin(time * 13.0f + p.x);
    glow(g, p, 34 * k, with_alpha(c, 0.55f));
    ellipse(g, p, 3.4f * k, 7 * k, c);
    ellipse(g, p + Vec2{0, 2}, 1.8f, 3.5f, rgba(255, 252, 220));
}

void flagstones(Rng& r, float cw, float ch, Color base, Color seam, float amount) {
    int row = 0;
    for (float y = 0; y < H; y += ch, ++row) {
        for (float x = (row % 2) ? -cw * 0.5f : 0.0f; x < W; x += cw) {
            Color c = r.chance(0.5f) ? darken(base, r.uniform(0, amount)) : brighten(base, r.uniform(0, amount * 0.6f));
            box(x, y, cw, ch, seam);
            box(x + 1.5f, y + 1.5f, cw - 3, ch - 3, c);
            box(x + 1.5f, y + 1.5f, cw - 3, 2.5f, with_alpha(WHITE, 0.07f));
        }
    }
}

float road_curve(float y) {
    return 360.0f + std::sin(y * 0.0072f + 0.6f) * 62.0f;
}

// ------------------------------------------------------------------ 1. Sunlit Outpost

constexpr Vec2 MILL{602, 300};

void paint_outpost(const Gfx& g, const Theme& th, Rng& r) {
    ClearBackground(th.ground);
    mottling(g, th, r, 120, 0.9f);
    // Crop fields, one ripe and one green, stitched along the road.
    struct Plot {
        float x, y, w, h;
        Color a, b;
    };
    for (const Plot& f : {Plot{18, 470, 196, 230, rgba(214, 178, 74), rgba(184, 146, 54)},
                          Plot{506, 610, 196, 250, rgba(112, 166, 70), rgba(82, 132, 52)},
                          Plot{-20, 1060, 260, 230, rgba(150, 112, 74), rgba(122, 88, 56)}}) {
        box(f.x - 5, f.y - 5, f.w + 10, f.h + 10, rgba(112, 82, 50));
        for (float x = f.x; x < f.x + f.w; x += 14) {
            box(x, f.y, 14, f.h, f.b);
            box(x + 2, f.y, 8, f.h, f.a);
            for (float y = f.y + 5; y < f.y + f.h; y += 11) {
                tri({x + 6, y - 8}, {x + 2, y + 3}, {x + 10, y + 3}, brighten(f.a, r.uniform(0.0f, 0.25f)));
            }
        }
        for (float x = f.x - 6; x <= f.x + f.w + 6; x += 34) {
            for (float y : {f.y - 8, f.y + f.h + 6}) {
                box(x - 3, y - 16, 6, 20, rgba(84, 58, 36));
                box(x - 2, y - 16, 3, 18, rgba(150, 110, 70));
            }
        }
        for (float y : {f.y - 16, f.y + f.h - 2}) box(f.x - 6, y, f.w + 12, 4, rgba(150, 110, 70));
    }
    ribbon(road_curve, 74, rgba(96, 116, 58));
    ribbon(road_curve, 64, rgba(142, 116, 76));
    ribbon(road_curve, 52, rgba(176, 146, 100));
    for (float s : {-22.0f, 22.0f}) ribbon([s](float y) { return road_curve(y) + s; }, 6, rgba(150, 122, 82));
    for (int i = 0; i < 90; ++i) {
        float y = r.uniform(0, H);
        float w = r.uniform(4, 9);
        ellipse(g, {road_curve(y) + r.uniform(-52, 52), y}, w, w * 0.6f,
                r.chance(0.5f) ? rgba(200, 176, 134) : rgba(136, 110, 76));
    }
    for (int i = 0; i < 420; ++i) {
        Vec2 p{r.uniform(0, W), r.uniform(0, H)};
        if (std::abs(p.x - road_curve(p.y)) < 78) continue;
        Color c = darken(th.dark, r.uniform(0, 0.25f));
        for (int k = -1; k <= 1; ++k) line(p, p + Vec2{fi(k) * 4, -r.uniform(6, 11)}, 2, c);
    }
    // Farmhouse seen from above at an angle.
    Vec2 f{112, 300};
    ellipse(g, f + Vec2{16, 66}, 92, 26, rgba(0, 0, 0, 70));
    box(f.x - 62, f.y, 124, 62, rgba(70, 48, 34));
    box(f.x - 58, f.y, 116, 58, rgba(232, 214, 178));
    for (float x : {-58.0f, 0.0f, 52.0f}) box(f.x + x, f.y, 6, 58, rgba(120, 84, 54));
    box(f.x - 14, f.y + 20, 28, 38, rgba(96, 62, 38));
    for (float x : {-44.0f, 24.0f}) {
        box(f.x + x, f.y + 16, 22, 20, rgba(70, 48, 34));
        box(f.x + x + 2, f.y + 18, 18, 16, rgba(255, 224, 130));
    }
    quad(f + Vec2{-82, 8}, f + Vec2{82, 8}, f + Vec2{52, -62}, f + Vec2{-52, -62}, rgba(92, 30, 26));
    quad(f + Vec2{-76, 4}, f + Vec2{76, 4}, f + Vec2{49, -58}, f + Vec2{-49, -58}, rgba(204, 78, 58));
    for (int k = 0; k < 5; ++k)
        line(f + Vec2{-73 + fi(k) * 6, -6 - fi(k) * 11}, f + Vec2{73 - fi(k) * 6, -6 - fi(k) * 11}, 2,
             rgba(150, 48, 38));
    box(f.x + 22, f.y - 82, 18, 32, rgba(120, 96, 88));
    // Windmill tower; the sails turn live.
    ellipse(g, MILL + Vec2{16, 116}, 66, 20, rgba(0, 0, 0, 70));
    quad(MILL + Vec2{-46, 112}, MILL + Vec2{46, 112}, MILL + Vec2{30, 0}, MILL + Vec2{-30, 0}, rgba(84, 72, 62));
    quad(MILL + Vec2{-42, 109}, MILL + Vec2{42, 109}, MILL + Vec2{27, 2}, MILL + Vec2{-27, 2}, rgba(226, 216, 196));
    for (int k = 0; k < 4; ++k)
        line(MILL + Vec2{-30 - fi(k) * 3, 24 + fi(k) * 24}, MILL + Vec2{30 + fi(k) * 3, 24 + fi(k) * 24}, 2,
             rgba(176, 162, 140));
    box(MILL.x - 11, MILL.y + 76, 22, 33, rgba(96, 62, 38));
    tri(MILL + Vec2{-38, 6}, MILL + Vec2{38, 6}, MILL + Vec2{0, -40}, rgba(70, 44, 30));
    tri(MILL + Vec2{-33, 3}, MILL + Vec2{33, 3}, MILL + Vec2{0, -34}, rgba(178, 112, 66));
    for (Vec2 b : {Vec2{254, 792}, Vec2{470, 520}, Vec2{232, 430}, Vec2{484, 930}}) {
        ellipse(g, b + Vec2{4, 12}, 26, 9, rgba(0, 0, 0, 70));
        disc(g, b, 21, rgba(140, 104, 40));
        disc(g, b, 18, rgba(226, 186, 88));
        for (float q : {13.0f, 8.0f, 3.5f}) DrawCircleLinesV(b.to_raylib(), q, rgba(170, 128, 50));
    }
    static const std::array<Color, 4> petals{rgba(255, 120, 150), rgba(255, 220, 90), rgba(250, 250, 255),
                                             rgba(170, 130, 255)};
    for (int c = 0; c < 16; ++c) {
        Vec2 q{r.chance(0.5f) ? r.uniform(20, 230) : r.uniform(490, 700), r.uniform(120, 1240)};
        for (int k = 0; k < 7; ++k) {
            Vec2 p = q + Vec2{r.uniform(-26, 26), r.uniform(-16, 16)};
            for (int j = 0; j < 5; ++j)
                disc(g, p + polar(fi(j) * TAU / 5, 3.4f), 2.6f, petals[static_cast<size_t>(c % 4)]);
            disc(g, p, 2.2f, rgba(250, 190, 60));
        }
    }
}

void live_outpost(const Gfx& g, float t) {
    for (int i = 0; i < 3; ++i) {
        float x = std::fmod(fi(i) * 330 + t * (16 + fi(i) * 5), W + 640) - 320;
        glow(g, {x, 260 + fi(i) * 280}, 250, rgba(10, 30, 10, 60));
        glow(g, {x + 130, 300 + fi(i) * 280}, 180, rgba(10, 30, 10, 48));
    }
    Vec2 hub = MILL + Vec2{0, -6};
    for (int k = 0; k < 4; ++k) {
        float a = t * 0.8f + fi(k) * PI * 0.5f;
        Vec2 d = polar(a, 1), n{-d.y, d.x};
        line(hub + Vec2{10, 14}, hub + d * 86 + Vec2{10, 14}, 14, rgba(0, 0, 0, 40));
        line(hub, hub + d * 88, 5, rgba(92, 62, 40));
        quad(hub + d * 22, hub + d * 86, hub + d * 86 + n * 21, hub + d * 22 + n * 17, rgba(80, 60, 46));
        quad(hub + d * 24 + n * 2, hub + d * 84 + n * 2, hub + d * 84 + n * 19, hub + d * 24 + n * 15,
             rgba(248, 240, 220));
        for (int j = 1; j < 4; ++j)
            line(hub + d * (24 + fi(j) * 15), hub + d * (24 + fi(j) * 15) + n * 17, 1.5f, rgba(170, 150, 120));
    }
    disc(g, hub, 8, rgba(92, 62, 40));
    for (int k = 0; k < 3; ++k) {
        float ph = loop(t * 0.22f + fi(k) / 3);
        disc(g, {143 + std::sin(ph * 5 + fi(k)) * 9, 218 - ph * 90}, 6 + ph * 17,
             rgba(235, 235, 240, static_cast<int>(120 * (1 - ph))));
    }
    for (int k = 0; k < 7; ++k) {
        float a = t * (0.7f + 0.1f * fi(k)) + fi(k) * 2;
        Vec2 p{(k % 2 ? 580.0f : 140.0f) + std::cos(a) * 80, 240 + fi(k) * 105 + std::sin(a * 1.7f) * 34};
        float flap = std::abs(std::sin(t * 16 + fi(k)));
        Color c = k % 3 == 0 ? rgba(255, 180, 60) : k % 3 == 1 ? rgba(120, 190, 255) : rgba(255, 250, 240);
        for (float s : {-1.0f, 1.0f}) ellipse(g, p + Vec2{s * 4 * flap, 0}, 4.5f * flap + 0.6f, 4.5f, c);
    }
    // Wind combing the wheat.
    for (int k = 0; k < 3; ++k) {
        float x = 18 + loop(t * 0.35f + fi(k) * 0.33f) * 196;
        box(x, 470, 12, 230, rgba(255, 246, 170, 46));
    }
}

// ------------------------------------------------------------------ 2. Golden Dunes

constexpr Vec2 OASIS{560, 640};

void palm(const Gfx& g, Vec2 p, float s, float lean) {
    Vec2 top = p + Vec2{lean * s, -s};
    ellipse(g, p + Vec2{s * 0.4f, 4}, s * 0.6f, s * 0.14f, rgba(0, 0, 0, 60));
    for (int k = 0; k < 8; ++k) {
        float u = fi(k) / 7;
        Vec2 q = p + Vec2{lean * s * u * u, -s * u};
        disc(g, q, s * 0.085f + 2, rgba(66, 44, 28));
        disc(g, q, s * 0.085f, k % 2 ? rgba(156, 112, 68) : rgba(134, 94, 56));
    }
    for (int k = 0; k < 8; ++k) {
        float a = fi(k) / 8 * TAU + 0.2f;
        Vec2 d{std::cos(a), std::sin(a) * 0.62f};
        Vec2 m = top + d * (s * 0.42f) + Vec2{0, -s * 0.1f}, e = top + d * (s * 0.78f) + Vec2{0, s * 0.12f};
        Vec2 n{-d.y, d.x};
        for (int pass = 0; pass < 2; ++pass) {
            float o = pass == 0 ? 3.0f : 0.0f;
            Color c = pass == 0 ? rgba(24, 58, 32) : (k % 2 ? rgba(84, 156, 68) : rgba(62, 130, 58));
            tri(top, m + n * (s * 0.1f + o), m - n * (s * 0.1f + o), c);
            tri(e + d * o, m + n * (s * 0.1f + o), m - n * (s * 0.1f + o), c);
        }
    }
    for (int k = -1; k <= 1; ++k) disc(g, top + Vec2{fi(k) * 6, 4}, 4.5f, rgba(120, 72, 36));
}

void paint_dunes(const Gfx& g, const Theme& th, Rng& r) {
    ClearBackground(th.ground);
    mottling(g, th, r, 90, 0.8f);
    // Crescent dunes: a lit windward face and a long blue shadow.
    for (int i = 0; i < 11; ++i) {
        Vec2 p{r.uniform(0, W), 110 + fi(i) * 112};
        float s = r.uniform(130, 230);
        for (float x = -s; x < s; x += 10) {
            float u = x / s;
            float crest = p.y - (1 - u * u) * s * 0.26f;
            float foot = p.y + (1 - u * u) * s * 0.17f;
            box(p.x + x, crest, 10.5f, (foot - crest) * 0.42f, with_alpha(th.light, 0.75f));
            box(p.x + x, crest + (foot - crest) * 0.42f, 10.5f, (foot - crest) * 0.58f,
                with_alpha(darken(th.dark, 0.12f), 0.55f * (1 - u * u)));
        }
    }
    for (float y = 100; y < H; y += 26) {
        for (float x = 0; x < W; x += 24) {
            if (r.chance(0.45f))
                line({x, y + std::sin(x * 0.03f + y) * 5}, {x + 22, y + std::sin((x + 22) * 0.03f + y) * 5}, 2,
                     with_alpha(th.dark, 0.3f));
        }
    }
    // Leviathan bones surfacing on the left.
    ribcage(g, {128, 540}, 104, 6, rgba(238, 224, 192));
    skull(g, {128, 398}, 33, rgba(238, 224, 192));
    for (float s : {-1.0f, 1.0f})
        tri({128 + s * 26, 384}, {128 + s * 32, 404}, {128 + s * 82, 356}, rgba(224, 206, 170));
    // Oasis.
    ellipse(g, OASIS, 142, 84, rgba(116, 146, 62));
    ellipse(g, OASIS, 122, 68, rgba(204, 170, 112));
    ellipse(g, OASIS, 108, 58, rgba(24, 110, 134));
    ellipse(g, OASIS + Vec2{-6, -6}, 92, 45, rgba(52, 168, 184));
    ellipse(g, OASIS + Vec2{-26, -16}, 42, 16, rgba(150, 230, 232));
    for (int k = 0; k < 26; ++k) {
        Vec2 p = OASIS + Vec2{std::cos(fi(k) * 0.24f) * 124, std::sin(fi(k) * 0.24f) * 72};
        for (int j = -1; j <= 1; ++j) line(p, p + Vec2{fi(j) * 5, -r.uniform(12, 24)}, 3, rgba(72, 128, 54));
    }
    palm(g, OASIS + Vec2{-112, 14}, 100, -0.3f);
    palm(g, OASIS + Vec2{96, -34}, 118, 0.22f);
    palm(g, OASIS + Vec2{58, 74}, 84, 0.3f);
    // Caravan camp.
    struct Tent {
        Vec2 p;
        Color c;
    };
    for (const Tent& e : {Tent{{120, 848}, rgba(200, 66, 60)}, Tent{{222, 900}, rgba(58, 118, 176)}}) {
        ellipse(g, e.p + Vec2{12, 30}, 74, 18, rgba(0, 0, 0, 60));
        tri(e.p + Vec2{-68, 34}, e.p + Vec2{68, 34}, e.p + Vec2{0, -58}, rgba(60, 36, 28));
        for (int k = 0; k < 6; ++k) {
            float a = -62 + fi(k) * 20.7f;
            tri(e.p + Vec2{a, 30}, e.p + Vec2{a + 20.7f, 30}, e.p + Vec2{0, -52}, k % 2 ? rgba(246, 230, 196) : e.c);
        }
        tri(e.p + Vec2{-14, 31}, e.p + Vec2{14, 31}, e.p + Vec2{0, -8}, rgba(46, 28, 26));
        line(e.p + Vec2{0, -54}, e.p + Vec2{0, -78}, 3, rgba(90, 62, 40));
        tri(e.p + Vec2{0, -78}, e.p + Vec2{0, -64}, e.p + Vec2{22, -71}, e.c);
    }
    // Distant half-buried pyramid by the gate.
    Vec2 y{566, 262};
    tri(y + Vec2{-120, 62}, y + Vec2{20, 62}, y + Vec2{0, -92}, rgba(232, 194, 122));
    tri(y + Vec2{20, 62}, y + Vec2{124, 62}, y + Vec2{0, -92}, rgba(164, 120, 68));
    for (int k = 1; k < 7; ++k)
        line(y + Vec2{-120 * fi(k) / 7, -92 + 154 * fi(k) / 7}, y + Vec2{124 * fi(k) / 7, -92 + 154 * fi(k) / 7}, 2,
             rgba(128, 92, 52, 150));
    for (float x = -140; x < 140; x += 12) ellipse(g, y + Vec2{x, 64 + std::sin(x * 0.05f) * 5}, 16, 9, th.ground);
    for (int k = 0; k < 7; ++k) {
        Vec2 p{r.chance(0.5f) ? r.uniform(36, 250) : r.uniform(470, 690), r.uniform(180, 1240)};
        rock(g, r, p, r.uniform(10, 20), rgba(196, 148, 92));
    }
}

void live_dunes(const Gfx& g, float t) {
    for (int k = 0; k < 6; ++k)
        water_glint(OASIS + Vec2{-60 + fi(k) * 24, -16 + fi((k * 7) % 4) * 11}, 12, t * 2 + fi(k) * 1.3f,
                    rgba(240, 255, 255));
    // A dust devil wandering the open sand.
    Vec2 d{350 + std::sin(t * 0.21f) * 230, 500 + std::cos(t * 0.14f) * 190};
    ellipse(g, d + Vec2{0, 4}, 26, 8, rgba(90, 60, 30, 70));
    for (int k = 0; k < 46; ++k) {
        float rise = std::fmod(fi(k) * 6.1f + t * 70, 150.0f);
        float a = t * 8 + fi(k) * 0.8f;
        disc(g, d + Vec2{std::cos(a) * (6 + rise * 0.32f), -rise + std::sin(a) * (3 + rise * 0.08f)}, 3.4f,
             rgba(232, 200, 146, static_cast<int>(190 * (1 - rise / 150))));
    }
    float speed = 84, x = std::fmod(t * speed, W + 200) - 100, hop = std::abs(std::sin(t * 3.2f)) * 26;
    ellipse(g, {x, 760}, 17, 5, rgba(0, 0, 0, 50));
    for (int k = 0; k < 9; ++k) {
        Vec2 q = polar(t * 3 + fi(k) * 0.7f, 15);
        line(Vec2{x, 742 - hop} - q, Vec2{x, 742 - hop} + q, 2, k % 2 ? rgba(134, 100, 56) : rgba(98, 70, 38));
    }
    // Sand blowing off the crests.
    for (int k = 0; k < 14; ++k) {
        float u = loop(t * 0.35f + fi(k) * 0.071f);
        float yy = 130 + fi(k) * 62;
        line({u * (W + 160) - 80, yy}, {u * (W + 160) - 20, yy - 3}, 2,
             rgba(255, 238, 196, static_cast<int>(90 * std::sin(u * PI))));
    }
}

// ------------------------------------------------------------------ 3. Crystal Glacier

float ice_river(float y) {
    return 372 + std::sin(y * 0.0058f + 2.1f) * 96;
}

void pine(const Gfx& g, Vec2 p, float s, Color leaf, bool snow) {
    ellipse(g, p + Vec2{s * 0.15f, 4}, s * 0.5f, s * 0.15f, rgba(0, 20, 50, 70));
    box(p.x - s * 0.06f, p.y - s * 0.2f, s * 0.12f, s * 0.22f, rgba(72, 50, 40));
    for (int k = 0; k < 4; ++k) {
        float y = p.y - s * (0.12f + 0.25f * fi(k)), w = s * (0.44f - 0.09f * fi(k));
        tri({p.x - w - 3, y + 2}, {p.x + w + 3, y + 2}, {p.x, y - s * 0.4f - 3}, darken(leaf, 0.6f));
        tri({p.x - w, y}, {p.x + w, y}, {p.x, y - s * 0.4f}, leaf);
        if (snow)
            tri({p.x - w * 0.55f, y - s * 0.16f}, {p.x + w * 0.5f, y - s * 0.18f}, {p.x, y - s * 0.4f},
                rgba(244, 250, 255));
    }
}

void paint_glacier(const Gfx& g, const Theme& th, Rng& r) {
    ClearBackground(th.ground);
    mottling(g, th, r, 100, 0.8f);
    for (int i = 0; i < 30; ++i) {
        Vec2 p{r.uniform(0, W), r.uniform(60, H)};
        float s = r.uniform(50, 120);
        ellipse(g, p + Vec2{0, 8}, s, s * 0.26f, rgba(120, 160, 205, 80));
        ellipse(g, p, s, s * 0.24f, rgba(250, 253, 255, 170));
    }
    ribbon(ice_river, 116, rgba(236, 246, 255));
    ribbon(ice_river, 100, rgba(84, 146, 196));
    ribbon(ice_river, 90, rgba(118, 186, 224));
    ribbon([](float y) { return ice_river(y) - 26; }, 34, rgba(160, 216, 240));
    for (int i = 0; i < 26; ++i) {
        float y = r.uniform(60, H);
        crack(r, {ice_river(y) + r.uniform(-70, 70), y}, 4, 36, 3.5f, rgba(70, 128, 180, 150),
              rgba(250, 255, 255, 230));
    }
    for (int i = 0; i < 14; ++i) {
        float y = r.uniform(80, 1240);
        Vec2 p{ice_river(y) + r.uniform(-80, 80), y};
        disc(g, p, r.uniform(3, 8), rgba(230, 248, 255, 150));
    }
    // A longship locked in the ice.
    Vec2 s{ice_river(560) - 6, 560};
    fan({s + Vec2{-26, -104}, s + Vec2{26, -104}, s + Vec2{40, 0}, s + Vec2{22, 92}, s + Vec2{0, 116},
         s + Vec2{-22, 92}, s + Vec2{-40, 0}},
        rgba(52, 36, 30));
    fan({s + Vec2{-20, -98}, s + Vec2{20, -98}, s + Vec2{33, 0}, s + Vec2{17, 86}, s + Vec2{0, 106}, s + Vec2{-17, 86},
         s + Vec2{-33, 0}},
        rgba(140, 98, 64));
    for (int k = -3; k <= 3; ++k) line(s + Vec2{-27, fi(k) * 26}, s + Vec2{27, fi(k) * 26}, 5, rgba(98, 66, 44));
    line(s + Vec2{-58, -8}, s + Vec2{64, 14}, 8, rgba(66, 44, 34));
    quad(s + Vec2{-52, -4}, s + Vec2{58, 16}, s + Vec2{46, 58}, s + Vec2{-40, 40}, rgba(206, 90, 84));
    quad(s + Vec2{-16, 3}, s + Vec2{18, 9}, s + Vec2{13, 51}, s + Vec2{-12, 46}, rgba(240, 236, 226));
    for (int k = 0; k < 4; ++k)
        disc(g, s + Vec2{k % 2 ? 36.0f : -36.0f, -50 + fi(k / 2) * 34}, 9,
             k % 3 ? rgba(216, 180, 80) : rgba(80, 120, 170));
    for (int k = 0; k < 10; ++k)
        ellipse(g, s + Vec2{r.uniform(-52, 52), r.uniform(-108, 108)}, r.uniform(10, 24), 7, rgba(246, 251, 255, 230));
    Vec2 ig{118, 850};
    ellipse(g, ig + Vec2{10, 26}, 84, 22, rgba(60, 100, 150, 70));
    DrawCircleSector({ig.x, ig.y + 24}, 72, 180, 360, 30, rgba(120, 160, 200));
    DrawCircleSector({ig.x, ig.y + 24}, 68, 180, 360, 30, rgba(238, 246, 255));
    for (int k = 1; k < 4; ++k)
        DrawCircleSectorLines({ig.x, ig.y + 24}, 68 - fi(k) * 17, 180, 360, 24, rgba(160, 196, 226));
    for (int k = 1; k < 6; ++k)
        line(ig + Vec2{0, 24}, ig + Vec2{0, 24} + polar(PI + fi(k) * PI / 6, 68), 1.5f, rgba(170, 204, 232));
    DrawCircleSector({ig.x, ig.y + 24}, 24, 180, 360, 20, rgba(48, 74, 110));
    for (Vec2 p : {Vec2{60, 260}, Vec2{132, 330}, Vec2{52, 430}, Vec2{668, 300}, Vec2{620, 420}, Vec2{684, 520},
                   Vec2{606, 760}, Vec2{676, 860}, Vec2{70, 640}, Vec2{660, 1180}, Vec2{70, 1160}})
        pine(g, p, r.uniform(74, 112), rgba(60, 116, 116), true);
    for (Vec2 p : {Vec2{150, 560}, Vec2{596, 610}, Vec2{632, 200}, Vec2{196, 990}, Vec2{560, 960}})
        crystal_cluster(g, r, p, r.uniform(58, 92), rgba(110, 214, 255));
}

void live_glacier(const Gfx& g, float t) {
    for (int k = 0; k < 9; ++k) {
        float y = 150 + fi(k) * 96;
        water_glint({ice_river(y) - 50 + fi((k * 5) % 7) * 16, y}, 20, t * 1.4f + fi(k) * 0.9f, WHITE);
    }
    BeginBlendMode(BLEND_ADDITIVE);
    for (int band = 0; band < 2; ++band) {
        for (int k = 0; k < 24; ++k) {
            float x = fi(k) * 32;
            float y = 130 + fi(band) * 70 + std::sin(x * 0.011f + t * 0.6f + fi(band) * 2) * 38;
            float a = 0.4f + 0.6f * wave(x * 0.02f + t * 0.9f);
            DrawRectangleGradientV(static_cast<int>(x), static_cast<int>(y), 33, 130,
                                   rgba(band ? 120 : 60, band ? 90 : 230, band ? 255 : 170, static_cast<int>(54 * a)),
                                   rgba(20, 90, 120, 0));
        }
    }
    for (Vec2 p : {Vec2{150, 530}, Vec2{596, 580}, Vec2{632, 170}, Vec2{196, 960}}) {
        float k = std::max(0.0f, std::sin(t * 2.2f + p.x));
        line(p - Vec2{14 * k, 0}, p + Vec2{14 * k, 0}, 2, WHITE);
        line(p - Vec2{0, 14 * k}, p + Vec2{0, 14 * k}, 2, WHITE);
    }
    EndBlendMode();
}

// ------------------------------------------------------------------ 4. Obsidian Caldera

float lava_river(float y) {
    return 360 + std::sin(y * 0.0085f) * 190;
}

void paint_caldera(const Gfx& g, const Theme& th, Rng& r) {
    ClearBackground(darken(th.ground, 0.15f));
    // Basalt hexagon causeway.
    constexpr float S = 34;
    int row = 0;
    for (float y = 0; y < H + S; y += S * 1.5f, ++row) {
        for (float x = (row % 2) ? S * 0.87f : 0; x < W + S; x += S * 1.74f) {
            float k = r.uniform(-0.18f, 0.24f);
            Color c = k > 0 ? brighten(th.ground, k * 0.5f) : darken(th.ground, -k * 1.6f);
            DrawPoly({x, y}, 6, S - 1, 30, darken(th.dark, 0.55f));
            DrawPoly({x, y - 1}, 6, S - 4, 30, c);
            DrawPoly({x - 3, y - 5}, 6, S - 14, 30, with_alpha(brighten(c, 0.2f), 0.6f));
        }
    }
    ribbon(lava_river, 58, rgba(26, 14, 14));
    ribbon(lava_river, 48, rgba(120, 28, 14));
    ribbon(lava_river, 39, rgba(232, 84, 22));
    ribbon(lava_river, 22, rgba(255, 158, 44));
    for (int k = 0; k < 40; ++k) {
        float y = r.uniform(0, H);
        ellipse(g, {lava_river(y) + r.uniform(-32, 32), y}, r.uniform(6, 17), r.uniform(3, 7), rgba(70, 22, 14, 210));
    }
    // Stone bridges where the horde can cross.
    for (float y : {330.0f, 700.0f, 1160.0f}) {
        float x = lava_river(y);
        ellipse(g, {x, y + 26}, 98, 18, rgba(0, 0, 0, 120));
        box(x - 88, y - 28, 176, 52, rgba(24, 18, 20));
        for (int k = 0; k < 7; ++k) {
            box(x - 84 + fi(k) * 24.4f, y - 25, 22, 46, k % 2 ? rgba(104, 92, 92) : rgba(88, 78, 80));
            box(x - 84 + fi(k) * 24.4f, y - 25, 22, 4, rgba(140, 126, 122));
        }
        for (float s : {-1.0f, 1.0f}) {
            box(x + s * 80 - 9, y - 46, 18, 34, rgba(24, 18, 20));
            box(x + s * 80 - 7, y - 44, 14, 30, rgba(120, 106, 104));
        }
    }
    // The volcano itself shoulders into the top corner.
    Vec2 v{596, 300};
    quad(v + Vec2{-150, 70}, v + Vec2{170, 70}, v + Vec2{46, -110}, v + Vec2{-40, -110}, rgba(22, 16, 20));
    quad(v + Vec2{-140, 66}, v + Vec2{0, 66}, v + Vec2{4, -104}, v + Vec2{-36, -104}, rgba(96, 72, 70));
    quad(v + Vec2{0, 66}, v + Vec2{164, 66}, v + Vec2{42, -104}, v + Vec2{4, -104}, rgba(58, 42, 46));
    ellipse(g, v + Vec2{2, -106}, 42, 14, rgba(20, 10, 10));
    ellipse(g, v + Vec2{2, -105}, 34, 10, rgba(255, 128, 36));
    for (float s : {-22.0f, 8.0f, 30.0f}) {
        Vec2 p = v + Vec2{s, -98};
        for (int k = 0; k < 6; ++k) {
            Vec2 q = p + Vec2{s * 0.28f + r.uniform(-9, 9), 25};
            line(p, q, 9 - fi(k), rgba(150, 36, 16));
            line(p, q, 5 - fi(k) * 0.5f, rgba(255, 140, 40));
            p = q;
        }
    }
    for (Vec2 p : {Vec2{74, 250}, Vec2{120, 470}, Vec2{650, 560}, Vec2{70, 760}, Vec2{612, 860}, Vec2{160, 920},
                   Vec2{660, 1100}, Vec2{60, 1120}}) {
        for (int k = -2; k <= 2; ++k) {
            float h = r.uniform(46, 96) * (1 - 0.16f * std::abs(fi(k)));
            Vec2 b = p + Vec2{fi(k) * 17, std::abs(fi(k)) * -3};
            tri(b + Vec2{-13, 4}, b + Vec2{13, 4}, b + Vec2{fi(k) * 7, -h - 5}, rgba(8, 6, 12));
            tri(b + Vec2{-10, 1}, b + Vec2{1, 1}, b + Vec2{fi(k) * 7, -h}, rgba(92, 80, 116));
            tri(b + Vec2{1, 1}, b + Vec2{10, 1}, b + Vec2{fi(k) * 7, -h}, rgba(40, 32, 54));
        }
    }
    for (int k = 0; k < 9; ++k)
        crack(r, {r.uniform(30, 690), r.uniform(160, 1240)}, 4, 34, 5, rgba(30, 12, 10), rgba(255, 110, 36, 230));
}

void live_caldera(const Gfx& g, float t) {
    BeginBlendMode(BLEND_ADDITIVE);
    for (int k = 0; k < 18; ++k) {
        float y = std::fmod(fi(k) * 74 + t * 46, H + 60) - 30;
        glow(g, {lava_river(y), y}, 58 + 14 * std::sin(t * 2 + fi(k)), rgba(255, 110, 30, 92));
        ellipse(g, {lava_river(y) + std::sin(fi(k) * 2.3f) * 20, y}, 13, 5, rgba(255, 220, 110, 190));
    }
    Vec2 v{598, 194};
    glow(g, v, 86 + 10 * std::sin(t * 3), rgba(255, 100, 30, 150));
    for (int k = 0; k < 22; ++k) {
        float ph = loop(t * 0.55f + fi(k) * 0.0454f);
        float dir = std::sin(fi(k) * 12.9f);
        Vec2 p = v + Vec2{dir * 130 * ph, -150 * ph + 230 * ph * ph};
        disc(g, p, 4.5f * (1 - ph) + 1, rgba(255, 190, 80, static_cast<int>(255 * (1 - ph))));
    }
    EndBlendMode();
    for (int k = 0; k < 6; ++k) {
        float ph = loop(t * 0.13f + fi(k) / 6);
        disc(g, v + Vec2{ph * 60 + std::sin(ph * 7 + fi(k)) * 12, -20 - ph * 90}, 14 + ph * 44,
             rgba(44, 34, 38, static_cast<int>(130 * (1 - ph))));
    }
    for (int k = 0; k < 6; ++k) {
        float ph = loop(t * 0.7f + fi(k) * 0.37f);
        float y = 210 + fi(k) * 150;
        ring(g, {lava_river(y) + fi(k % 3 - 1) * 16, y}, 3 + ph * 13,
             rgba(255, 226, 140, static_cast<int>(230 * (1 - ph))));
    }
}

// ------------------------------------------------------------------ 5. Venom Hollow

float boardwalk(float y) {
    return 352 + std::sin(y * 0.0066f + 1.2f) * 84;
}

void mushroom(const Gfx& g, Vec2 p, float s, Color cap) {
    ellipse(g, p + Vec2{s * 0.1f, 3}, s * 0.6f, s * 0.16f, rgba(0, 0, 0, 90));
    glow(g, p + Vec2{0, -s * 0.6f}, s * 1.1f, with_alpha(cap, 0.35f));
    quad(p + Vec2{-s * 0.17f, 0}, p + Vec2{s * 0.17f, 0}, p + Vec2{s * 0.11f, -s * 0.7f},
         p + Vec2{-s * 0.11f, -s * 0.7f}, rgba(214, 208, 176));
    quad(p + Vec2{s * 0.04f, 0}, p + Vec2{s * 0.17f, 0}, p + Vec2{s * 0.11f, -s * 0.7f}, p + Vec2{s * 0.03f, -s * 0.7f},
         rgba(150, 148, 120));
    DrawCircleSector({p.x, p.y - s * 0.6f}, s * 0.62f + 3, 180, 360, 24, darken(cap, 0.75f));
    ellipse(g, p + Vec2{0, -s * 0.6f}, s * 0.62f + 3, s * 0.15f + 3, darken(cap, 0.75f));
    DrawCircleSector({p.x, p.y - s * 0.6f}, s * 0.62f, 180, 360, 24, cap);
    ellipse(g, p + Vec2{0, -s * 0.6f}, s * 0.6f, s * 0.14f, darken(cap, 0.5f));
    for (Vec2 q : {Vec2{-0.32f, -0.84f}, Vec2{0.05f, -1.02f}, Vec2{0.34f, -0.8f}, Vec2{-0.08f, -0.76f}})
        ellipse(g, p + q * s, s * 0.1f, s * 0.075f, brighten(cap, 0.65f));
}

void paint_hollow(const Gfx& g, const Theme& th, Rng& r) {
    ClearBackground(rgba(30, 58, 48));
    // Black water with weed-choked islands.
    for (int i = 0; i < 60; ++i)
        glow(g, {r.uniform(0, W), r.uniform(0, H)}, r.uniform(60, 150),
             r.chance(0.5f) ? rgba(20, 42, 44, 170) : rgba(58, 100, 58, 140));
    for (int i = 0; i < 34; ++i) {
        Vec2 p{i % 2 ? r.uniform(-20, 220) : r.uniform(500, 740), r.uniform(60, H)};
        float s = r.uniform(54, 118);
        ellipse(g, p + Vec2{0, 7}, s, s * 0.46f, rgba(12, 26, 26));
        ellipse(g, p, s, s * 0.44f, darken(th.dark, 0.1f));
        ellipse(g, p + Vec2{-4, -5}, s * 0.88f, s * 0.36f, th.ground);
        for (int k = 0; k < 9; ++k) {
            Vec2 b = p + Vec2{r.uniform(-s, s) * 0.8f, r.uniform(-s, s) * 0.28f};
            line(b, b + Vec2{r.uniform(-5, 5), -r.uniform(8, 18)}, 2.5f,
                 r.chance(0.5f) ? rgba(120, 164, 70) : rgba(66, 104, 52));
        }
    }
    for (int i = 0; i < 34; ++i) {
        Vec2 p{r.uniform(150, 580), r.uniform(90, H)};
        float s = r.uniform(9, 18);
        DrawCircleSector(p.to_raylib(), s + 2, 25, 335, 18, rgba(20, 44, 28));
        DrawCircleSector(p.to_raylib(), s, 25, 335, 18, rgba(92, 156, 74));
        if (i % 4 == 0)
            for (int k = 0; k < 6; ++k) ellipse(g, p + polar(fi(k) * TAU / 6, 5), 4, 3.4f, rgba(240, 170, 220));
    }
    // Rickety boardwalk.
    for (float y = -10; y < H; y += 21) {
        float x = boardwalk(y), tilt = r.uniform(-4, 4);
        if (r.chance(0.06f)) continue;
        quad({x - 68, y + tilt + 5}, {x + 68, y - tilt + 5}, {x + 68, y - tilt + 22}, {x - 68, y + tilt + 22},
             rgba(10, 18, 16));
        Color c = mix(rgba(118, 94, 66), rgba(92, 100, 66), r.unit());
        quad({x - 64, y + tilt}, {x + 64, y - tilt}, {x + 64, y - tilt + 16}, {x - 64, y + tilt + 16}, c);
        line({x - 64, y + tilt + 2}, {x + 64, y - tilt + 2}, 2, brighten(c, 0.22f));
        for (float s : {-54.0f, 54.0f}) disc(g, {x + s, y + 8}, 2, rgba(40, 32, 26));
    }
    for (float y = 40; y < H; y += 126) {
        for (float s : {-72.0f, 72.0f}) {
            float x = boardwalk(y) + s;
            box(x - 6, y - 30, 12, 44, rgba(30, 24, 20));
            box(x - 4, y - 28, 8, 40, rgba(110, 86, 60));
        }
    }
    // The witch's stilt hut.
    Vec2 h{112, 330};
    for (float x : {-46.0f, 0.0f, 44.0f}) line(h + Vec2{x, 40}, h + Vec2{x * 1.2f, 96}, 8, rgba(48, 36, 30));
    box(h.x - 58, h.y - 24, 116, 72, rgba(28, 20, 20));
    for (int k = 0; k < 8; ++k)
        box(h.x - 54 + fi(k) * 13.6f, h.y - 20, 12.4f, 64, k % 2 ? rgba(104, 78, 58) : rgba(88, 66, 50));
    box(h.x - 40, h.y - 4, 28, 26, rgba(28, 20, 20));
    box(h.x - 37, h.y - 1, 22, 20, rgba(190, 255, 110));
    box(h.x + 12, h.y - 6, 26, 50, rgba(44, 30, 28));
    tri(h + Vec2{-84, -16}, h + Vec2{84, -16}, h + Vec2{-14, -112}, rgba(20, 20, 24));
    tri(h + Vec2{-74, -21}, h + Vec2{74, -21}, h + Vec2{-13, -102}, rgba(82, 72, 90));
    for (int k = 1; k < 5; ++k)
        line(h + Vec2{-74 + fi(k) * 13, -21 - fi(k) * 17}, h + Vec2{74 - fi(k) * 18, -21 - fi(k) * 17}, 2,
             rgba(50, 44, 58));
    struct M {
        Vec2 p;
        float s;
        Color c;
    };
    for (const M& m : {M{{632, 300}, 124, rgba(150, 82, 190)}, M{{556, 380}, 70, rgba(190, 220, 70)},
                       M{{78, 640}, 96, rgba(200, 74, 110)}, M{{176, 700}, 54, rgba(150, 82, 190)},
                       M{{650, 700}, 104, rgba(96, 190, 110)}, M{{574, 760}, 56, rgba(200, 74, 110)},
                       M{{98, 930}, 72, rgba(190, 220, 70)}, M{{640, 960}, 66, rgba(150, 82, 190)},
                       M{{90, 1210}, 92, rgba(96, 190, 110)}, M{{632, 1220}, 110, rgba(200, 74, 110)}})
        mushroom(g, m.p, m.s, m.c);
}

void live_hollow(const Gfx& g, float t) {
    for (int k = 0; k < 16; ++k) {
        float ph = loop(t * 0.5f + fi(k) * 0.29f);
        Vec2 p{k % 2 ? 188 + fi(k % 5) * 14 : 500 + fi(k % 4) * 16, 150 + fi(k) * 52};
        ring(g, p, 3 + ph * 15, rgba(170, 240, 120, static_cast<int>(180 * (1 - ph))));
        if (ph < 0.4f) disc(g, p, 4 + ph * 6, rgba(140, 220, 90, 170));
    }
    BeginBlendMode(BLEND_ADDITIVE);
    glow(g, {86, 338}, 46 + 6 * std::sin(t * 7), rgba(170, 255, 90, 120));
    for (Vec2 p : {Vec2{632, 226}, Vec2{78, 582}, Vec2{650, 638}, Vec2{98, 887}})
        glow(g, p, 80 + 18 * std::sin(t * 1.8f + p.y), rgba(150, 255, 110, 52));
    for (int k = 0; k < 20; ++k) {
        Vec2 p{360 + std::sin(t * 0.4f + fi(k) * 1.9f) * 330, 180 + fi(k) * 42 + std::cos(t * 0.7f + fi(k)) * 26};
        float b = std::max(0.0f, std::sin(t * 2.6f + fi(k) * 1.7f));
        glow(g, p, 13, rgba(220, 255, 120, static_cast<int>(230 * b)));
    }
    EndBlendMode();
    for (int k = 0; k < 5; ++k) {
        float x = std::fmod(fi(k) * 210 + t * 20, W + 500) - 250;
        ellipse(g, {x, 240 + fi(k) * 170}, 190, 26, rgba(170, 215, 150, 26));
    }
}

// ------------------------------------------------------------------ 6. Twilight Citadel

void paint_citadel(const Gfx& g, const Theme& th, Rng& r) {
    flagstones(r, 72, 72, th.ground, darken(th.dark, 0.35f), 0.16f);
    for (float x : {0.0f, 640.0f})
        DrawRectangleGradientH(static_cast<int>(x), 0, 80, VIRTUAL_H, x > 0 ? rgba(0, 0, 0, 0) : rgba(8, 4, 22, 200),
                               x > 0 ? rgba(8, 4, 22, 200) : rgba(0, 0, 0, 0));
    // Processional carpet.
    box(244, 0, 232, H, rgba(24, 14, 42));
    box(250, 0, 220, H, rgba(196, 160, 84));
    box(258, 0, 204, H, rgba(92, 40, 132));
    box(282, 0, 156, H, rgba(72, 30, 108));
    for (float y = 20; y < H; y += 72) {
        DrawPoly({360, y}, 4, 30, 0, rgba(196, 160, 84));
        DrawPoly({360, y}, 4, 24, 0, rgba(110, 54, 156));
        DrawPoly({360, y}, 4, 9, 0, rgba(236, 206, 130));
        for (float x : {270.0f, 450.0f}) DrawPoly({x, y + 36}, 4, 7, 0, rgba(236, 206, 130));
    }
    // The great seal inlaid in the floor.
    Vec2 c{360, 540};
    disc(g, c, 196, rgba(16, 10, 34));
    for (float q : {188.0f, 150.0f, 86.0f}) {
        ring(g, c, q * 1.04f, rgba(200, 166, 96));
        DrawRing(c.to_raylib(), q - 4, q, 0, 360, 64, rgba(200, 166, 96));
    }
    for (int k = 0; k < 8; ++k) {
        Vec2 a = c + polar(fi(k) * TAU / 8, 150), b = c + polar(fi(k + 3) * TAU / 8, 150);
        line(a, b, 3, rgba(156, 112, 230));
    }
    for (int k = 0; k < 16; ++k) {
        Vec2 p = c + polar(fi(k) * TAU / 16, 169);
        DrawPoly(p.to_raylib(), k % 2 ? 3 : 4, 8, fi(k) * 22.5f, rgba(214, 180, 255));
    }
    // Moonlight thrown through stained glass.
    static const std::array<Color, 4> glass{rgba(255, 110, 170), rgba(110, 170, 255), rgba(255, 210, 110),
                                            rgba(130, 240, 210)};
    for (int side = 0; side < 2; ++side) {
        for (int w = 0; w < 3; ++w) {
            float x = side ? 560.0f : 78.0f, y = 240 + fi(w) * 330, s = side ? -1.0f : 1.0f;
            for (int i = 0; i < 4; ++i)
                for (int j = 0; j < 2; ++j) {
                    Vec2 p{x + fi(j) * 40 + s * fi(i) * 12, y + fi(i) * 34};
                    quad(p, p + Vec2{37, 0}, p + Vec2{37 + s * 11, 31}, p + Vec2{s * 11, 31},
                         with_alpha(glass[static_cast<size_t>((i + j * 2 + w) % 4)], 0.24f));
                }
        }
    }
    for (float y : {330.0f, 620.0f, 910.0f, 1220.0f})
        for (float x : {46.0f, 674.0f}) column(g, {x, y}, 44, 164, rgba(128, 112, 176), false);
    for (float y : {460.0f, 760.0f, 1050.0f}) {
        for (float x : {206.0f, 514.0f}) {
            ellipse(g, {x, y + 4}, 20, 7, rgba(0, 0, 0, 110));
            box(x - 3, y - 54, 6, 56, rgba(150, 120, 66));
            box(x - 20, y - 56, 40, 5, rgba(206, 168, 92));
            for (int k = -1; k <= 1; ++k) candle(g, {x + fi(k) * 16, y - 54}, 15);
        }
    }
    for (int k = 0; k < 6; ++k)
        crystal_cluster(g, r, {k % 2 ? r.uniform(590, 650) : r.uniform(76, 132), 400 + fi(k) * 145}, 40,
                        rgba(186, 120, 255));
}

void live_citadel(const Gfx& g, float t) {
    Vec2 c{360, 540};
    for (int k = 0; k < 6; ++k) {
        Vec2 a = c + polar(t * 0.25f + fi(k) * TAU / 6, 120), b = c + polar(t * 0.25f + fi(k + 2) * TAU / 6, 120);
        line(a, b, 2, rgba(224, 190, 255, 140));
    }
    BeginBlendMode(BLEND_ADDITIVE);
    glow(g, c, 210 + 14 * std::sin(t * 1.6f), rgba(150, 90, 255, 78));
    for (int k = 0; k < 12; ++k) {
        float a = -t * 0.4f + fi(k) * TAU / 12;
        glow(g, c + polar(a, 169), 15, rgba(220, 170, 255, static_cast<int>(120 + 110 * std::sin(t * 3 + fi(k)))));
    }
    for (int k = 0; k < 9; ++k) {
        Vec2 p{120 + fi((k * 137) % 480), 200 + fi(k) * 84 + std::sin(t * 1.1f + fi(k)) * 13};
        candle_flame(g, p, t + fi(k), rgba(255, 196, 110));
    }
    EndBlendMode();
    for (int k = 0; k < 9; ++k) {
        Vec2 p{120 + fi((k * 137) % 480), 200 + fi(k) * 84 + std::sin(t * 1.1f + fi(k)) * 13};
        box(p.x - 3, p.y + 7, 6, 17, rgba(238, 226, 200));
    }
    for (float y : {460.0f, 760.0f, 1050.0f})
        for (float x : {206.0f, 514.0f})
            for (int k = -1; k <= 1; ++k) candle_flame(g, {x + fi(k) * 16, y - 75}, t, rgba(255, 180, 90));
}

// ------------------------------------------------------------------ 7. Blood-Moon Woods

float wood_path(float y) {
    return 360 + std::sin(y * 0.0095f + 3) * 70 + std::sin(y * 0.023f) * 16;
}

void gnarled(const Gfx& g, Rng& r, Vec2 p, float s, float dir, Color bark) {
    ellipse(g, p + Vec2{0, 4}, s * 0.4f, s * 0.12f, rgba(0, 0, 0, 120));
    struct Seg {
        Vec2 a;
        float ang, len, w;
        int depth;
    };
    std::vector<Seg> todo{{p, -PI / 2 + dir * 0.18f, s * 0.42f, s * 0.17f, 0}}, all;
    while (!todo.empty()) {
        Seg q = todo.back();
        todo.pop_back();
        all.push_back(q);
        if (q.depth >= 4) continue;
        Vec2 e = q.a + polar(q.ang, q.len);
        for (float side : {-1.0f, 1.0f})
            todo.push_back({e, q.ang + side * r.uniform(0.32f, 0.75f) + dir * 0.12f, q.len * r.uniform(0.6f, 0.8f),
                            q.w * 0.6f, q.depth + 1});
    }
    for (int pass = 0; pass < 2; ++pass)
        for (const auto& q : all) {
            Color c = pass == 0 ? darken(bark, 0.75f) : bark;
            float w = q.w + (pass == 0 ? 4 : 0);
            line(q.a, q.a + polar(q.ang, q.len), w, c);
            disc(g, q.a, w * 0.5f, c);
        }
    for (float k : {-1.0f, 0.2f, 1.0f}) line(p + Vec2{0, -4}, p + Vec2{k * s * 0.3f, 8}, s * 0.07f, bark);
    disc(g, p + Vec2{dir * s * 0.03f, -s * 0.22f}, s * 0.05f, rgba(20, 8, 12));
}

void paint_bloodwoods(const Gfx& g, const Theme& th, Rng& r) {
    ClearBackground(darken(th.ground, 0.12f));
    mottling(g, th, r, 90, 0.8f);
    for (int i = 0; i < 700; ++i) {
        Vec2 p{r.uniform(0, W), r.uniform(0, H)};
        float a = r.uniform(0, TAU);
        line(p, p + polar(a, r.uniform(4, 9)), 4,
             r.chance(0.5f)   ? rgba(126, 44, 34, 190)
             : r.chance(0.5f) ? rgba(92, 58, 34, 190)
                              : rgba(56, 40, 36, 190));
    }
    ribbon(wood_path, 66, rgba(48, 30, 30));
    ribbon(wood_path, 56, rgba(88, 62, 52));
    for (float s : {-24.0f, 24.0f}) ribbon([s](float y) { return wood_path(y) + s; }, 7, rgba(60, 40, 36));
    // Mirror pool that holds the moon.
    Vec2 m{560, 470};
    ellipse(g, m, 124, 74, rgba(24, 14, 20));
    ellipse(g, m, 114, 65, rgba(58, 18, 32));
    disc(g, m + Vec2{8, 2}, 47, rgba(255, 96, 82));
    disc(g, m + Vec2{8, 2}, 42, rgba(255, 146, 116));
    for (Vec2 q : {Vec2{-10, -12}, Vec2{18, 8}, Vec2{-6, 18}}) disc(g, m + q, 8, rgba(226, 98, 84));
    for (int k = 0; k < 14; ++k)
        rock(g, r, m + Vec2{std::cos(fi(k) * 0.45f) * 124, std::sin(fi(k) * 0.45f) * 72}, r.uniform(8, 15),
             rgba(92, 76, 80));
    // Hunter's gallows camp on the near bank.
    Vec2 a{160, 610};
    line(a, a + Vec2{0, -116}, 13, rgba(30, 18, 18));
    line(a, a + Vec2{0, -116}, 8, rgba(96, 66, 50));
    line(a + Vec2{-8, -112}, a + Vec2{72, -112}, 12, rgba(30, 18, 18));
    line(a + Vec2{-8, -112}, a + Vec2{72, -112}, 7, rgba(96, 66, 50));
    line(a + Vec2{4, -84}, a + Vec2{30, -110}, 6, rgba(96, 66, 50));
    line(a + Vec2{62, -110}, a + Vec2{62, -66}, 3, rgba(190, 160, 120));
    box(a.x + 47, a.y - 68, 30, 36, rgba(30, 22, 24));
    for (int k = 0; k < 4; ++k)
        line(a + Vec2{49 + fi(k) * 8.7f, -66}, a + Vec2{49 + fi(k) * 8.7f, -34}, 2.5f, rgba(136, 130, 136));
    for (Vec2 p : {Vec2{244, 800}, Vec2{276, 770}, Vec2{208, 782}}) {
        box(p.x - 13, p.y - 34, 26, 36, rgba(28, 22, 28));
        disc(g, p + Vec2{0, -34}, 13, rgba(28, 22, 28));
        box(p.x - 10, p.y - 34, 20, 34, rgba(118, 108, 116));
        disc(g, p + Vec2{0, -34}, 10, rgba(118, 108, 116));
        line(p + Vec2{0, -38}, p + Vec2{0, -16}, 3, rgba(66, 58, 68));
        line(p + Vec2{-6, -30}, p + Vec2{6, -30}, 3, rgba(66, 58, 68));
    }
    for (int k = 0; k < 9; ++k) {
        bool left = k % 2 == 0;
        gnarled(g, r, {left ? r.uniform(6, 78) : r.uniform(642, 714), 270 + fi(k) * 116}, r.uniform(140, 200),
                left ? 1.0f : -1.0f, rgba(76, 48, 50));
    }
}

void live_bloodwoods(const Gfx& g, float t) {
    Vec2 m{560, 470};
    for (int k = 0; k < 3; ++k) {
        float ph = loop(t * 0.22f + fi(k) / 3);
        DrawEllipseLines(static_cast<int>(m.x), static_cast<int>(m.y), 14 + ph * 92, 8 + ph * 52,
                         rgba(255, 180, 160, static_cast<int>(120 * (1 - ph))));
    }
    BeginBlendMode(BLEND_ADDITIVE);
    glow(g, m, 190 + 12 * std::sin(t), rgba(255, 50, 50, 70));
    glow(g, {360, 60}, 420, rgba(255, 30, 40, 40));
    EndBlendMode();
    // Things watching from the treeline.
    for (int k = 0; k < 10; ++k) {
        float open = std::sin(t * 0.7f + fi(k) * 2.4f);
        if (open < 0.1f) continue;
        float blink = std::fmod(t + fi(k) * 0.77f, 3.1f) < 0.12f ? 0.1f : 1.0f;
        Vec2 p{k % 2 ? 690 - fi(k % 3) * 24 : 26 + fi(k % 3) * 24, 180 + fi(k) * 82};
        for (float s : {-7.0f, 7.0f}) {
            glow(g, p + Vec2{s, 0}, 13, rgba(255, 60, 40, static_cast<int>(160 * open)));
            ellipse(g, p + Vec2{s, 0}, 3.6f, 3.2f * blink, rgba(255, 210, 90, static_cast<int>(255 * open)));
        }
    }
    for (int k = 0; k < 5; ++k) {
        float u = loop(t * 0.11f + fi(k) * 0.23f);
        Vec2 p{u * (W + 160) - 80, 200 + fi(k) * 130 + std::sin(u * 14 + fi(k)) * 44};
        float f = std::sin(t * 15 + fi(k)) * 9;
        for (float s : {-1.0f, 1.0f}) tri(p, p + Vec2{s * 9, -f - 3}, p + Vec2{s * 21, f * 0.6f}, rgba(18, 8, 14, 210));
        disc(g, p, 4.5f, rgba(18, 8, 14, 220));
    }
    for (int k = 0; k < 5; ++k)
        ellipse(g, {std::fmod(fi(k) * 190 + t * 26, W + 460) - 230, 260 + fi(k) * 165}, 210, 24, rgba(190, 70, 76, 30));
}

// ------------------------------------------------------------------ 8. Pharaoh's Crypt

void sphinx(const Gfx& g, Vec2 p, float d) {
    Color s = rgba(212, 170, 104), k = rgba(74, 50, 30);
    ellipse(g, p + Vec2{0, 38}, 78, 18, rgba(0, 0, 0, 90));
    box(p.x - 68, p.y + 18, 136, 24, k);
    box(p.x - 65, p.y + 20, 130, 19, darken(s, 0.25f));
    ellipse(g, p + Vec2{-d * 22, 4}, 47, 27, k);
    ellipse(g, p + Vec2{-d * 22, 3}, 43, 23, s);
    box(p.x + (d > 0 ? 0.0f : -62.0f), p.y + 8, 62, 15, k);
    box(p.x + (d > 0 ? 0.0f : -60.0f), p.y + 10, 60, 11, brighten(s, 0.1f));
    Vec2 h = p + Vec2{d * 22, -30};
    tri(h + Vec2{-34, 32}, h + Vec2{34, 32}, h + Vec2{0, -40}, k);
    tri(h + Vec2{-29, 29}, h + Vec2{29, 29}, h + Vec2{0, -33}, rgba(54, 96, 168));
    for (int i = 0; i < 4; ++i)
        line(h + Vec2{-12 - fi(i) * 5, -6 + fi(i) * 10}, h + Vec2{12 + fi(i) * 5, -6 + fi(i) * 10}, 4,
             rgba(240, 200, 90));
    ellipse(g, h + Vec2{0, 2}, 16, 20, brighten(s, 0.12f));
    for (float e : {-6.0f, 6.0f}) ellipse(g, h + Vec2{e, 0}, 3, 2, k);
}

void paint_crypt(const Gfx& g, const Theme& th, Rng& r) {
    flagstones(r, 90, 60, th.ground, darken(th.dark, 0.3f), 0.14f);
    for (float x : {0.0f, 628.0f}) {
        box(x, 0, 92, H, rgba(92, 62, 36));
        box(x + 6, 0, 80, H, rgba(206, 164, 98));
        for (float y = 20; y < H; y += 58) {
            // Painted glyphs, different on every course.
            Vec2 c{x + 46, y + 20};
            Color ink = r.chance(0.5f) ? rgba(42, 84, 140) : rgba(150, 52, 36);
            switch (r.range(0, 5)) {
            case 0:
                ellipse(g, c, 22, 10, ink);
                ellipse(g, c, 17, 6, rgba(244, 226, 180));
                disc(g, c, 6, ink);
                line(c + Vec2{4, 9}, c + Vec2{16, 20}, 3, ink);
                break;
            case 1:
                DrawRing({c.x, c.y - 8}, 6, 10, 0, 360, 20, ink);
                box(c.x - 3, c.y, 6, 22, ink);
                box(c.x - 14, c.y + 3, 28, 6, ink);
                break;
            case 2:
                for (int i = 0; i < 3; ++i)
                    for (int j = 0; j < 5; ++j)
                        line(c + Vec2{-25 + fi(j) * 10, fi(i) * 9 + (j % 2 ? 4.0f : -4.0f) - 8},
                             c + Vec2{-15 + fi(j) * 10, fi(i) * 9 + (j % 2 ? -4.0f : 4.0f) - 8}, 3, ink);
                break;
            case 3:
                tri(c + Vec2{-20, 16}, c + Vec2{20, 16}, c + Vec2{0, -16}, ink);
                tri(c + Vec2{-10, 12}, c + Vec2{10, 12}, c + Vec2{0, -5}, rgba(240, 200, 90));
                break;
            case 4:
                disc(g, c + Vec2{0, -4}, 9, ink);
                ellipse(g, c + Vec2{0, 10}, 13, 9, ink);
                for (float s : {-1.0f, 1.0f})
                    for (int i = 0; i < 3; ++i)
                        line(c + Vec2{s * 9, 4 + fi(i) * 6}, c + Vec2{s * 21, fi(i) * 9}, 2.5f, ink);
                break;
            default:
                ellipse(g, c + Vec2{-4, 4}, 17, 8, ink);
                line(c + Vec2{10, 0}, c + Vec2{17, -14}, 5, ink);
                tri(c + Vec2{16, -16}, c + Vec2{27, -11}, c + Vec2{16, -9}, ink);
                line(c + Vec2{-2, 10}, c + Vec2{-2, 20}, 3, ink);
                break;
            }
        }
    }
    // Sun disc mosaic.
    Vec2 c{360, 560};
    disc(g, c, 170, rgba(80, 52, 32));
    disc(g, c, 163, rgba(40, 80, 140));
    for (int k = 0; k < 24; ++k) {
        Vec2 d = polar(fi(k) * TAU / 24, 1), n{-d.y, d.x};
        tri(c + d * 70 + n * 9, c + d * 70 - n * 9, c + d * (k % 2 ? 156.0f : 126.0f),
            k % 2 ? rgba(240, 194, 84) : rgba(206, 92, 52));
    }
    disc(g, c, 76, rgba(80, 52, 32));
    disc(g, c, 70, rgba(248, 206, 96));
    ellipse(g, c, 46, 21, rgba(80, 52, 32));
    ellipse(g, c, 41, 16, rgba(250, 240, 214));
    disc(g, c, 14, rgba(40, 80, 140));
    disc(g, c, 6, rgba(20, 20, 30));
    for (float y : {290.0f, 800.0f, 1200.0f}) {
        sphinx(g, {172, y}, 1);
        sphinx(g, {548, y}, -1);
    }
    for (Vec2 p : {Vec2{160, 520}, Vec2{562, 600}}) {
        box(p.x - 30, p.y - 60, 60, 122, rgba(60, 40, 26));
        box(p.x - 26, p.y - 56, 52, 114, rgba(226, 180, 78));
        for (int k = 0; k < 6; ++k)
            box(p.x - 26, p.y - 8 + fi(k) * 11, 52, 5, k % 2 ? rgba(44, 90, 156) : rgba(170, 60, 44));
        ellipse(g, p + Vec2{0, -34}, 15, 17, rgba(252, 222, 150));
        for (float s : {-5.0f, 5.0f}) ellipse(g, p + Vec2{s, -36}, 3, 2, rgba(40, 28, 24));
    }
    for (Vec2 p : {Vec2{250, 960}, Vec2{478, 330}, Vec2{140, 1080}, Vec2{590, 990}}) {
        for (int k = 0; k < 36; ++k) {
            float u = r.unit();
            ellipse(g, p + Vec2{r.uniform(-36, 36) * (1 - u * 0.75f), 10 - u * 32}, 6, 4,
                    r.chance(0.3f) ? rgba(255, 238, 150) : rgba(226, 170, 50));
        }
        DrawPoly((p + Vec2{-8, -16}).to_raylib(), 4, 6, 0, rgba(220, 50, 70));
        DrawPoly((p + Vec2{13, -5}).to_raylib(), 4, 5, 0, rgba(60, 200, 160));
    }
}

void live_crypt(const Gfx& g, float t) {
    // A column of scarabs marching round the mosaic.
    for (int k = 0; k < 16; ++k) {
        float a = t * 0.28f + fi(k) * 0.16f;
        Vec2 p = Vec2{360, 560} + polar(a, 186), d = polar(a + PI * 0.5f, 1), n{-d.y, d.x};
        for (int j = -1; j <= 1; ++j)
            line(p + d * (fi(j) * 4) - n * 8, p + d * (fi(j) * 4 + std::sin(t * 20 + fi(j)) * 2) + n * 8, 1.5f,
                 rgba(20, 18, 26));
        disc(g, p, 5.5f, rgba(26, 80, 96));
        disc(g, p + d * 5, 3.4f, rgba(20, 26, 36));
        disc(g, p - n * 2, 1.8f, rgba(130, 230, 230));
    }
    BeginBlendMode(BLEND_ADDITIVE);
    for (Vec2 p : {Vec2{250, 946}, Vec2{478, 316}, Vec2{140, 1066}, Vec2{590, 976}, Vec2{360, 560}}) {
        float k = std::max(0.0f, std::sin(t * 2 + p.x));
        glow(g, p, 60, rgba(255, 200, 80, static_cast<int>(40 + 60 * k)));
        line(p - Vec2{16 * k, 0}, p + Vec2{16 * k, 0}, 2.5f, rgba(255, 250, 210));
        line(p - Vec2{0, 16 * k}, p + Vec2{0, 16 * k}, 2.5f, rgba(255, 250, 210));
    }
    // Shafts of daylight through the broken roof.
    for (int k = 0; k < 3; ++k) {
        float x = 190 + fi(k) * 170 + std::sin(t * 0.2f + fi(k)) * 16;
        quad({x, 90}, {x + 44, 90}, {x + 150, 960}, {x + 34, 960}, rgba(255, 226, 150, 20));
        for (int j = 0; j < 5; ++j) {
            float u = loop(t * 0.05f + fi(j) * 0.2f + fi(k) * 0.07f);
            disc(g, {x + 30 + u * 90 + std::sin(t + fi(j)) * 10, 940 - u * 800}, 2.2f, rgba(255, 240, 190, 170));
        }
    }
    EndBlendMode();
}

// ------------------------------------------------------------------ 9. Inferno Abyss

void paint_inferno(const Gfx& g, const Theme& th, Rng& r) {
    ClearBackground(rgba(150, 34, 14));
    for (int i = 0; i < 150; ++i) {
        Vec2 p{r.uniform(-20, W + 20), r.uniform(0, H)};
        glow(g, p, r.uniform(40, 120), r.chance(0.5f) ? rgba(255, 130, 30, 130) : rgba(90, 14, 10, 170));
    }
    for (int i = 0; i < 70; ++i) {
        Vec2 p{r.uniform(0, W), r.uniform(0, H)};
        ellipse(g, p, r.uniform(16, 46), r.uniform(6, 15), rgba(60, 16, 14, 200));
    }
    // Broken causeway: slabs hanging over the lava sea with gaps between.
    float y = -30;
    int n = 0;
    while (y < H) {
        float h = r.uniform(118, 168), sway = std::sin(fi(n) * 1.3f) * 44;
        std::vector<Vec2> top;
        int seg = 7;
        for (int i = 0; i <= seg; ++i) top.push_back({360 + sway - 236 + fi(i) * 472 / fi(seg), y + r.uniform(-9, 9)});
        for (int i = seg; i >= 0; --i)
            top.push_back({360 + sway - 236 + fi(i) * 472 / fi(seg) + r.uniform(-8, 8), y + h - 24 + r.uniform(-9, 9)});
        std::vector<Vec2> side = top;
        for (auto& p : side) p.y += 22;
        fan(side, rgba(28, 12, 14));
        fan(top, darken(th.ground, 0.05f));
        outline(top, 4, rgba(24, 12, 14));
        for (int i = 0; i < 24; ++i) {
            Vec2 p{360 + sway + r.uniform(-214, 214), y + r.uniform(14, h - 38)};
            ellipse(g, p, r.uniform(8, 32), r.uniform(4, 12),
                    r.chance(0.5f) ? with_alpha(th.light, 0.4f) : with_alpha(th.dark, 0.6f));
        }
        for (int i = 0; i < 3; ++i)
            crack(r, {360 + sway + r.uniform(-180, 180), y + h * 0.4f}, 4, 26, 4, rgba(26, 8, 8), rgba(255, 120, 36));
        y += h;
        ++n;
    }
    // Chains running down to anchors.
    for (float x : {92.0f, 628.0f}) {
        for (float cy = 90; cy < H; cy += 27) {
            float cx = x + std::sin(cy * 0.01f) * 16;
            bool face = static_cast<int>(cy / 27) % 2;
            DrawEllipse(static_cast<int>(cx), static_cast<int>(cy), face ? 13.0f : 7.0f, 19, rgba(20, 14, 18));
            DrawEllipse(static_cast<int>(cx), static_cast<int>(cy), face ? 10.0f : 4.5f, 16, rgba(108, 92, 98));
            if (face) DrawEllipse(static_cast<int>(cx), static_cast<int>(cy), 5, 9, rgba(80, 22, 14));
        }
    }
    for (Vec2 p : {Vec2{40, 330}, Vec2{684, 460}, Vec2{36, 720}, Vec2{690, 860}, Vec2{40, 1130}}) {
        // Demon idols half sunk in fire.
        float s = 44;
        skull(g, p, s, rgba(120, 84, 80));
        for (float k : {-1.0f, 1.0f}) {
            tri(p + Vec2{k * s * 0.5f, -s * 0.7f}, p + Vec2{k * s * 0.95f, -s * 0.3f},
                p + Vec2{k * s * 1.35f, -s * 1.5f}, rgba(74, 48, 50));
            glow(g, p + Vec2{k * s * 0.38f, s * 0.1f}, s * 0.6f, rgba(255, 130, 30, 220));
            disc(g, p + Vec2{k * s * 0.38f, s * 0.1f}, s * 0.14f, rgba(255, 224, 120));
        }
    }
}

void live_inferno(const Gfx& g, float t) {
    BeginBlendMode(BLEND_ADDITIVE);
    for (int k = 0; k < 22; ++k) {
        bool left = k % 2 == 0;
        Vec2 p{left ? 30 + fi(k % 5) * 16 : 690 - fi(k % 5) * 16, std::fmod(fi(k) * 97 - t * 30 + 4000, H)};
        glow(g, p, 64 + 16 * std::sin(t * 2 + fi(k)), rgba(255, 96, 20, 90));
    }
    for (int k = 0; k < 8; ++k) {
        // Fire geysers climb the edges in turn.
        float ph = loop(t * 0.3f + fi(k) * 0.125f);
        if (ph > 0.45f) continue;
        float h = std::sin(ph / 0.45f * PI) * 150;
        Vec2 b{k % 2 ? 668.0f : 52.0f, 280 + fi(k) * 96};
        for (int j = 0; j < 7; ++j) {
            float u = fi(j) / 6;
            glow(g, b + Vec2{std::sin(t * 12 + fi(j)) * 8 * u, -h * u}, 34 * (1 - u * 0.6f),
                 j < 3 ? rgba(255, 220, 110, 190) : rgba(255, 90, 24, 170));
        }
    }
    for (int k = 0; k < 40; ++k) {
        float u = loop(t * (0.1f + 0.01f * fi(k % 6)) + fi(k) * 0.173f);
        disc(g, {std::fmod(fi(k) * 131, W) + std::sin(t + fi(k)) * 24, H - u * H}, 2.6f,
             rgba(255, 170, 70, static_cast<int>(230 * (1 - u))));
    }
    EndBlendMode();
}

// ------------------------------------------------------------------ 10. Eclipse Throne

void paint_eclipse(const Gfx& g, const Theme& th, Rng& r) {
    ClearBackground(darken(th.dark, 0.25f));
    Vec2 c{360, 600};
    // Everything radiates from the eclipse: black and violet marble cut in rings and wedges.
    for (int ringi = 9; ringi >= 0; --ringi) {
        float ro = 130 + fi(ringi) * 78;
        int n = 16 + ringi * 4;
        for (int k = 0; k < n; ++k) {
            float a0 = fi(k) * 360 / fi(n) + fi(ringi) * 7;
            Color base = (k + ringi) % 2 ? th.ground : darken(th.ground, 0.38f);
            DrawCircleSector(c.to_raylib(), ro, a0, a0 + 360 / fi(n), 6, r.chance(0.2f) ? brighten(base, 0.07f) : base);
        }
        DrawRing(c.to_raylib(), ro - 3, ro, 0, 360, 72, ringi % 3 == 0 ? rgba(206, 166, 74) : rgba(24, 14, 44));
    }
    for (int k = 0; k < 20; ++k) {
        Vec2 d = polar(fi(k) * TAU / 20, 1), n{-d.y, d.x};
        float len = k % 2 ? 236.0f : 330.0f;
        tri(c + d * 128 + n * 15, c + d * 128 - n * 15, c + d * len, rgba(60, 40, 20));
        tri(c + d * 128 + n * 11, c + d * 128 - n * 11, c + d * (len - 8), rgba(236, 192, 84));
        tri(c + d * 128 + n * 11, c + d * 128, c + d * (len - 8), rgba(178, 130, 48));
    }
    disc(g, c, 138, rgba(255, 220, 120));
    disc(g, c, 126, rgba(14, 8, 28));
    // The throne on its dais.
    Vec2 t{360, 236};
    for (int k = 3; k >= 0; --k) {
        ellipse(g, t + Vec2{0, 44 + fi(k) * 9}, 108 + fi(k) * 26, 26 + fi(k) * 9, rgba(20, 12, 36));
        ellipse(g, t + Vec2{0, 40 + fi(k) * 9}, 106 + fi(k) * 26, 25 + fi(k) * 9,
                k % 2 ? rgba(84, 60, 130) : rgba(110, 82, 160));
    }
    for (int k = -3; k <= 3; ++k) {
        float h = 124 - std::abs(fi(k)) * 19;
        tri(t + Vec2{fi(k) * 19 - 12, 10}, t + Vec2{fi(k) * 19 + 12, 10}, t + Vec2{fi(k) * 26, -h}, rgba(40, 26, 16));
        tri(t + Vec2{fi(k) * 19 - 8, 8}, t + Vec2{fi(k) * 19 + 8, 8}, t + Vec2{fi(k) * 26, -h + 9}, rgba(228, 182, 78));
    }
    box(t.x - 44, t.y - 36, 88, 80, rgba(30, 18, 52));
    box(t.x - 36, t.y - 30, 72, 48, rgba(140, 36, 74));
    box(t.x - 42, t.y + 16, 84, 24, rgba(172, 52, 92));
    for (float s : {-1.0f, 1.0f}) {
        box(t.x + s * 50 - 10, t.y - 4, 20, 48, rgba(196, 150, 62));
        disc(g, t + Vec2{s * 50, -8}, 13, rgba(240, 204, 104));
    }
    disc(g, t + Vec2{0, -46}, 15, rgba(255, 220, 120));
    disc(g, t + Vec2{0, -46}, 11, rgba(16, 8, 30));
    for (float y : {430.0f, 700.0f, 970.0f, 1230.0f})
        for (float x : {54.0f, 666.0f}) {
            column(g, {x, y}, 40, 178, rgba(74, 56, 116), false);
            DrawPoly({x, y - 200}, 4, 15, 0, rgba(240, 200, 96));
        }
}

void live_eclipse(const Gfx& g, float t) {
    Vec2 c{360, 600};
    BeginBlendMode(BLEND_ADDITIVE);
    glow(g, c, 260 + 14 * std::sin(t * 1.4f), rgba(255, 170, 60, 66));
    for (int k = 0; k < 28; ++k) {
        float a = fi(k) * TAU / 28 + t * 0.12f;
        float len = 26 + 18 * std::sin(t * 2.4f + fi(k) * 1.7f);
        Vec2 d = polar(a, 1);
        line(c + d * 130, c + d * (130 + len), 9, rgba(255, 190, 80, 110));
        line(c + d * 130, c + d * (130 + len * 0.6f), 4, rgba(255, 246, 200, 190));
    }
    for (int k = 0; k < 26; ++k) {
        float u = loop(t * 0.07f + fi(k) * 0.0385f);
        Vec2 p = c + polar(fi(k) * 2.4f + u * 3, 380 * (1 - u) + 130);
        glow(g, p, 11, rgba(255, 210, 110, static_cast<int>(210 * std::sin(u * PI))));
    }
    glow(g, {360, 190}, 58 + 6 * std::sin(t * 2), rgba(255, 180, 70, 120));
    EndBlendMode();
    // The shadow that never sits still inside the disc.
    for (int k = 0; k < 5; ++k) glow(g, c + polar(t * 0.7f + fi(k) * 1.26f, 58), 54, rgba(90, 40, 170, 90));
}

// ------------------------------------------------------------------ 11. Coral Trench

void fan_coral(const Gfx& g, Rng& r, Vec2 p, float s, Color c) {
    ellipse(g, p + Vec2{0, 2}, s * 0.4f, s * 0.12f, rgba(0, 14, 24, 110));
    for (int pass = 0; pass < 2; ++pass) {
        Rng q{r.state};
        for (int k = -4; k <= 4; ++k) {
            Vec2 a = p;
            float ang = -PI / 2 + fi(k) * 0.24f;
            for (int j = 0; j < 4; ++j) {
                Vec2 b = a + polar(ang + q.uniform(-0.16f, 0.16f), s * 0.27f);
                float w = s * (0.1f - 0.018f * fi(j)) + (pass == 0 ? 4 : 0);
                line(a, b, w, pass == 0 ? darken(c, 0.7f) : c);
                disc(g, b, w * 0.62f, pass == 0 ? darken(c, 0.7f) : (j == 3 ? brighten(c, 0.45f) : c));
                a = b;
            }
        }
    }
    r.next_u32();
}

void brain_coral(const Gfx& g, Vec2 p, float s, Color c) {
    ellipse(g, p + Vec2{4, s * 0.5f}, s * 1.1f, s * 0.36f, rgba(0, 14, 24, 110));
    ellipse(g, p, s + 3, s * 0.8f + 3, darken(c, 0.7f));
    ellipse(g, p, s, s * 0.8f, c);
    for (int k = 0; k < 5; ++k)
        for (int j = 0; j < 9; ++j) {
            float x0 = -0.8f + fi(j) * 0.18f, y = -0.5f + fi(k) * 0.26f;
            Vec2 a{x0, y + 0.07f * std::sin(fi(j) * 2.1f + fi(k))},
                b{x0 + 0.18f, y + 0.07f * std::sin(fi(j + 1) * 2.1f + fi(k))};
            if (a.x * a.x + a.y * a.y * 1.6f > 0.72f || b.x * b.x + b.y * b.y * 1.6f > 0.72f) continue;
            line(p + a * s, p + b * s, s * 0.08f, darken(c, 0.35f));
        }
    ellipse(g, p + Vec2{-s * 0.3f, -s * 0.36f}, s * 0.34f, s * 0.16f, with_alpha(WHITE, 0.3f));
}

void paint_coral(const Gfx& g, const Theme& th, Rng& r) {
    ClearBackground(th.ground);
    mottling(g, th, r, 100, 0.8f);
    // Sandy channel between reefs.
    auto ch = [](float y) { return 360 + std::sin(y * 0.0063f + 0.8f) * 60; };
    ribbon(ch, 168, mix(th.ground, rgba(190, 180, 130), 0.28f));
    ribbon(ch, 140, mix(th.ground, rgba(214, 202, 150), 0.42f));
    for (float y = 40; y < H; y += 24)
        for (float x = -120; x < 120; x += 26)
            line({ch(y) + x, y + std::sin(x * 0.06f + y) * 6}, {ch(y) + x + 24, y + std::sin((x + 24) * 0.06f + y) * 6},
                 3, with_alpha(th.dark, 0.22f));
    // Galleon broken on the reef.
    Vec2 s{572, 520};
    fan({s + Vec2{-90, -60}, s + Vec2{98, -96}, s + Vec2{122, 10}, s + Vec2{66, 92}, s + Vec2{-48, 74}},
        rgba(28, 24, 28));
    fan({s + Vec2{-82, -54}, s + Vec2{92, -88}, s + Vec2{114, 8}, s + Vec2{62, 84}, s + Vec2{-42, 68}},
        rgba(112, 82, 62));
    for (int k = 0; k < 6; ++k)
        line(s + Vec2{-78 + fi(k) * 8, -44 + fi(k) * 21}, s + Vec2{98 - fi(k) * 4, -72 + fi(k) * 27}, 4,
             rgba(70, 50, 42));
    fan({s + Vec2{-18, -20}, s + Vec2{34, -34}, s + Vec2{48, 14}, s + Vec2{4, 32}}, rgba(14, 26, 38));
    for (int k = 0; k < 4; ++k)
        line(s + Vec2{-14 + fi(k) * 17, -26 - fi(k) * 3}, s + Vec2{2 + fi(k) * 15, 31 - fi(k) * 5}, 6,
             rgba(96, 70, 54));
    line(s + Vec2{30, -10}, s + Vec2{-124, -134}, 15, rgba(28, 24, 28));
    line(s + Vec2{30, -10}, s + Vec2{-124, -134}, 10, rgba(134, 100, 74));
    quad(s + Vec2{-100, -114}, s + Vec2{-40, -66}, s + Vec2{-84, -12}, s + Vec2{-146, -66}, rgba(208, 200, 180, 210));
    disc(g, s + Vec2{-94, -62}, 13, rgba(60, 60, 70, 200));
    static const std::array<Color, 5> reef{rgba(255, 106, 126), rgba(255, 168, 80), rgba(190, 110, 230),
                                           rgba(90, 220, 170), rgba(255, 214, 110)};
    for (int k = 0; k < 24; ++k) {
        bool left = k % 2 == 0;
        Vec2 p{left ? r.uniform(16, 172) : r.uniform(560, 706), 200 + fi(k) * 45};
        if (!left && std::abs(p.y - 520) < 110) continue;
        Color c = reef[static_cast<size_t>(k % 5)];
        if (k % 3 == 0)
            brain_coral(g, p, r.uniform(24, 42), c);
        else
            fan_coral(g, r, p, r.uniform(50, 84), c);
    }
    for (Vec2 p : {Vec2{300, 420}, Vec2{430, 820}, Vec2{260, 880}, Vec2{390, 250}, Vec2{330, 1180}}) {
        for (int pass = 0; pass < 2; ++pass)
            for (int k = 0; k < 5; ++k) {
                Vec2 d = polar(fi(k) * TAU / 5 - 0.4f, 1), n{-d.y, d.x};
                float o = pass == 0 ? 3.0f : 0.0f;
                tri(p + n * (7 + o), p - n * (7 + o), p + d * (22 + o * 1.6f),
                    pass == 0 ? rgba(110, 40, 26) : rgba(248, 134, 76));
            }
        disc(g, p, 4, rgba(255, 190, 130));
    }
    Vec2 ch2{470, 660};
    box(ch2.x - 25, ch2.y - 16, 50, 34, rgba(38, 24, 20));
    box(ch2.x - 22, ch2.y - 13, 44, 28, rgba(146, 92, 50));
    box(ch2.x - 4, ch2.y - 13, 8, 28, rgba(240, 200, 90));
    for (int k = 0; k < 9; ++k) disc(g, ch2 + Vec2{r.uniform(-34, 34), r.uniform(14, 26)}, 4, rgba(255, 214, 90));
}

void live_coral(const Gfx& g, float t) {
    // Kelp forests along the reef.
    for (int k = 0; k < 12; ++k) {
        Vec2 a{k % 2 ? 694 - fi(k % 3) * 19 : 26 + fi(k % 3) * 19, 300 + fi(k) * 66};
        for (int j = 0; j < 7; ++j) {
            Vec2 b = a + Vec2{std::sin(t * 1.3f + fi(j) * 0.7f + fi(k)) * 9, -20};
            line(a, b, 8 - fi(j) * 0.7f, rgba(38, 116, 76, 235));
            float s = j % 2 ? 1.0f : -1.0f;
            tri(a, b, b + Vec2{s * 15, 5}, rgba(66, 156, 92, 225));
            a = b;
        }
    }
    static const std::array<Color, 3> school{rgba(255, 196, 70), rgba(120, 220, 255), rgba(255, 120, 150)};
    for (int s = 0; s < 3; ++s) {
        float dir = s % 2 ? -1.0f : 1.0f;
        float u = loop(t * (0.055f + 0.014f * fi(s)) + fi(s) * 0.37f);
        Vec2 lead{dir > 0 ? u * (W + 300) - 150 : W + 150 - u * (W + 300), 300 + fi(s) * 230 + std::sin(u * 12) * 40};
        for (int k = 0; k < 9; ++k) {
            Vec2 p = lead + Vec2{-dir * fi(k % 3) * 28 - dir * fi(k / 3) * 13,
                                 fi(k / 3 - 1) * 24 + std::sin(t * 3 + fi(k)) * 4};
            float tail = std::sin(t * 14 + fi(k)) * 5;
            tri(p - Vec2{dir * 8, 0}, p + Vec2{-dir * 18, -7 + tail}, p + Vec2{-dir * 18, 7 + tail},
                darken(school[static_cast<size_t>(s)], 0.25f));
            ellipse(g, p, 11, 6, school[static_cast<size_t>(s)]);
            disc(g, p + Vec2{dir * 6, -1}, 1.8f, rgba(16, 20, 30));
        }
    }
    BeginBlendMode(BLEND_ADDITIVE);
    // Caustic net rippling over the sand.
    for (int i = 0; i < 9; ++i)
        for (int j = 0; j < 7; ++j) {
            auto node = [&](int a, int b) {
                return Vec2{fi(b) * 120 + std::sin(t * 0.8f + fi(a * 3 + b)) * 28,
                            110 + fi(a) * 112 + std::cos(t * 0.7f + fi(a + b * 2)) * 24};
            };
            Vec2 p = node(i, j);
            line(p, node(i, j + 1), 4, rgba(110, 240, 230, 30));
            line(p, node(i + 1, j), 4, rgba(110, 240, 230, 30));
        }
    for (int k = 0; k < 4; ++k) {
        float x = 100 + fi(k) * 160 + std::sin(t * 0.3f + fi(k)) * 40;
        quad({x, 90}, {x + 60, 90}, {x + 10, 980}, {x - 110, 980}, rgba(130, 240, 240, 13));
    }
    EndBlendMode();
}

// ------------------------------------------------------------------ 12. Ironwork Foundry

void paint_foundry(const Gfx& g, const Theme& th, Rng& r) {
    ClearBackground(th.ground);
    for (float y = 0; y < H; y += 80)
        for (float x = 0; x < W; x += 90) {
            Color c =
                r.chance(0.5f) ? darken(th.ground, r.uniform(0, 0.16f)) : brighten(th.ground, r.uniform(0, 0.09f));
            box(x, y, 90, 80, darken(th.dark, 0.45f));
            box(x + 2, y + 2, 86, 76, c);
            if (r.chance(0.3f))
                for (int i = 0; i < 6; ++i)
                    for (int j = 0; j < 5; ++j)
                        line({x + 12 + fi(i) * 13, y + 12 + fi(j) * 14}, {x + 18 + fi(i) * 13, y + 7 + fi(j) * 14},
                             2.5f, brighten(c, 0.13f));
            for (Vec2 q : {Vec2{8, 8}, Vec2{82, 8}, Vec2{8, 72}, Vec2{82, 72}}) {
                disc(g, Vec2{x, y} + q, 3.4f, darken(c, 0.45f));
                disc(g, Vec2{x - 0.7f, y - 0.7f} + q, 2, brighten(c, 0.35f));
            }
        }
    // Ore rail down the middle.
    for (float y = 0; y < H; y += 30) {
        box(316, y, 88, 12, rgba(40, 28, 24));
        box(318, y + 1, 84, 8, rgba(110, 78, 54));
    }
    for (float x : {330.0f, 384.0f}) {
        box(x - 2, 0, 11, H, rgba(24, 22, 26));
        box(x, 0, 6, H, rgba(150, 152, 164));
        box(x, 0, 2, H, rgba(212, 214, 224));
    }
    // Pipework either side.
    for (float s : {0.0f, 1.0f}) {
        for (int k = 0; k < 3; ++k) {
            float x = s > 0 ? 706 - fi(k) * 24 : 14 + fi(k) * 24;
            Color c = k == 0 ? rgba(176, 110, 62) : k == 1 ? rgba(112, 118, 132) : rgba(160, 62, 48);
            box(x - 11, 0, 22, H, darken(c, 0.72f));
            box(x - 8, 0, 16, H, c);
            box(x - 5, 0, 4, H, brighten(c, 0.35f));
            for (float y = 60 + fi(k) * 46; y < H; y += 190) {
                box(x - 14, y, 28, 14, darken(c, 0.72f));
                box(x - 12, y + 2, 24, 10, brighten(c, 0.1f));
            }
        }
    }
    // Crucible pit with a glowing pour channel.
    Vec2 c{566, 420};
    disc(g, c, 92, rgba(20, 16, 18));
    disc(g, c, 84, rgba(88, 82, 86));
    disc(g, c, 70, rgba(30, 20, 20));
    disc(g, c, 63, rgba(236, 96, 26));
    disc(g, c, 48, rgba(255, 172, 56));
    disc(g, c, 26, rgba(255, 232, 150));
    for (int k = 0; k < 12; ++k) disc(g, c + polar(fi(k) * TAU / 12, 77), 4.5f, rgba(196, 190, 190));
    for (Vec2 p : {Vec2{150, 720}, Vec2{560, 820}, Vec2{160, 330}}) {
        box(p.x - 48, p.y - 30, 96, 60, rgba(22, 18, 20));
        for (int k = 0; k < 7; ++k) {
            box(p.x - 43 + fi(k) * 12.6f, p.y - 25, 7.6f, 50, rgba(236, 92, 26));
            box(p.x - 36 + fi(k) * 12.6f, p.y - 27, 5.5f, 54, rgba(78, 74, 80));
        }
    }
    // Stacked ingots and an anvil.
    for (Vec2 p : {Vec2{236, 560}, Vec2{474, 640}, Vec2{228, 960}})
        for (int row = 0; row < 3; ++row)
            for (int k = 0; k < 3 - row; ++k) {
                Vec2 q = p + Vec2{fi(k) * 30 + fi(row) * 15 - 30, -fi(row) * 14};
                quad(q + Vec2{-15, 8}, q + Vec2{15, 8}, q + Vec2{11, -6}, q + Vec2{-11, -6}, rgba(60, 34, 14));
                quad(q + Vec2{-13, 6}, q + Vec2{13, 6}, q + Vec2{9, -4}, q + Vec2{-9, -4}, rgba(238, 170, 70));
                line(q + Vec2{-8, -3}, q + Vec2{8, -3}, 2.5f, rgba(255, 228, 150));
            }
}

void live_foundry(const Gfx& g, float t) {
    struct G {
        Vec2 p;
        float r;
        int n;
        float s;
        Color c;
    };
    for (const G& q :
         {G{{132, 520}, 56, 12, 0.6f, rgba(176, 122, 62)}, G{{207, 578}, 34, 8, -0.95f, rgba(136, 140, 152)},
          G{{596, 640}, 62, 14, -0.5f, rgba(136, 140, 152)}, G{{520, 712}, 38, 9, 0.8f, rgba(176, 122, 62)},
          G{{140, 880}, 48, 11, -0.7f, rgba(176, 122, 62)}})
        gear(g, q.p, q.r, q.n, t * q.s, q.c);
    float y = std::fmod(t * 95, H + 260) - 130;
    ellipse(g, {362, y + 42}, 44, 12, rgba(0, 0, 0, 110));
    quad({320, y - 34}, {402, y - 34}, {394, y + 36}, {328, y + 36}, rgba(24, 20, 24));
    quad({325, y - 29}, {397, y - 29}, {390, y + 31}, {332, y + 31}, rgba(98, 84, 82));
    for (int k = 0; k < 9; ++k)
        disc(g, {334 + fi(k % 3) * 27, y - 23 + fi(k / 3) * 13}, 12, k % 2 ? rgba(255, 146, 44) : rgba(196, 66, 26));
    BeginBlendMode(BLEND_ADDITIVE);
    glow(g, {361, y - 10}, 74, rgba(255, 130, 40, 110));
    glow(g, {566, 420}, 128 + 9 * std::sin(t * 5), rgba(255, 120, 36, 120));
    for (Vec2 p : {Vec2{150, 720}, Vec2{560, 820}, Vec2{160, 330}})
        glow(g, p, 82 + 9 * std::sin(t * 3 + p.x), rgba(255, 100, 30, 86));
    // Weld showers.
    for (int k = 0; k < 24; ++k) {
        float ph = loop(t * 1.1f + fi(k) * 0.0417f);
        Vec2 o = k % 2 ? Vec2{560, 676} : Vec2{172, 548};
        disc(g, o + Vec2{std::sin(fi(k) * 9.1f) * 70 * ph, -60 * ph + 150 * ph * ph}, 2.6f,
             rgba(255, 220, 130, static_cast<int>(255 * (1 - ph))));
    }
    EndBlendMode();
    for (int k = 0; k < 4; ++k) {
        float cyc = std::fmod(t + fi(k) * 1.4f, 5.6f);
        if (cyc > 1.6f) continue;
        Vec2 o{k % 2 ? 654.0f : 66.0f, 270 + fi(k) * 190};
        for (int j = 0; j < 7; ++j) {
            float u = cyc / 1.6f * (0.4f + fi(j) * 0.1f);
            disc(g, o + Vec2{(k % 2 ? -1.0f : 1.0f) * u * 130, -u * 26 + std::sin(fi(j) + t * 6) * 6}, 9 + u * 26,
                 rgba(226, 226, 232, static_cast<int>(110 * (1 - cyc / 1.6f))));
        }
    }
}

// ------------------------------------------------------------------ 13. Bone Catacombs

void paint_catacombs(const Gfx& g, const Theme& th, Rng& r) {
    ClearBackground(darken(th.dark, 0.3f));
    // Uneven cobbled crypt floor.
    for (float y = 0; y < H + 20; y += 34) {
        for (float x = -10; x < W + 20;) {
            float w = r.uniform(34, 70);
            Color c = mix(th.ground, r.chance(0.5f) ? th.light : th.dark, r.uniform(0, 0.45f));
            DrawRectangleRounded({x + 2, y + 2, w - 4, 30}, 0.45f, 5, darken(c, 0.4f));
            DrawRectangleRounded({x + 3, y + 2, w - 7, 25}, 0.45f, 5, c);
            x += w;
        }
    }
    // Walls stacked from skulls.
    for (float side : {0.0f, 1.0f})
        for (int row = 0; row < 34; ++row)
            for (int k = 0; k < 3; ++k) {
                float x = 12 + fi(k) * 26 + (row % 2 ? 11.0f : 0.0f);
                skull(g, {side > 0 ? W - x : x, 20 + fi(row) * 38}, 12.5f,
                      mix(rgba(206, 196, 176), rgba(120, 110, 118), fi(k) * 0.32f + r.uniform(0, 0.2f)));
            }
    for (float x : {84.0f, 636.0f})
        DrawRectangleGradientH(static_cast<int>(x - 30), 0, 60, VIRTUAL_H,
                               x < 360 ? rgba(10, 6, 16, 190) : rgba(0, 0, 0, 0),
                               x < 360 ? rgba(0, 0, 0, 0) : rgba(10, 6, 16, 190));
    // Open graves.
    int n = 0;
    for (Vec2 p : {Vec2{180, 300}, Vec2{540, 390}, Vec2{188, 660}, Vec2{536, 740}, Vec2{210, 1010}, Vec2{520, 1120}}) {
        box(p.x - 38, p.y - 62, 76, 124, rgba(20, 14, 24));
        box(p.x - 34, p.y - 58, 68, 116, rgba(126, 116, 128));
        box(p.x - 26, p.y - 50, 52, 100, rgba(14, 8, 18));
        if (n % 2 == 0) {
            skull(g, p + Vec2{0, -30}, 13, rgba(222, 214, 190));
            ribcage(g, p + Vec2{0, 14}, 24, 4, rgba(212, 204, 180));
        } else {
            quad(p + Vec2{-16, -56}, p + Vec2{52, -40}, p + Vec2{38, 66}, p + Vec2{-30, 52}, rgba(20, 14, 24));
            quad(p + Vec2{-12, -51}, p + Vec2{47, -37}, p + Vec2{34, 60}, p + Vec2{-25, 48}, rgba(146, 136, 148));
            line(p + Vec2{12, -32}, p + Vec2{4, 34}, 7, rgba(100, 90, 104));
            line(p + Vec2{-10, -12}, p + Vec2{27, -4}, 7, rgba(100, 90, 104));
        }
        ++n;
    }
    // The arch of a buried giant spans the path.
    ribcage(g, {360, 540}, 150, 5, rgba(178, 168, 152));
    for (int k = 0; k < 26; ++k) {
        Vec2 p{r.uniform(120, 600), r.uniform(140, 1240)};
        Vec2 d = polar(r.uniform(0, TAU), r.uniform(9, 17));
        bone(g, p - d, p + d, 4.5f, rgba(196, 186, 164));
    }
    for (Vec2 p : {Vec2{118, 440}, Vec2{604, 560}, Vec2{116, 840}, Vec2{602, 900}, Vec2{250, 480}, Vec2{468, 630}})
        for (int k = 0; k < 5; ++k) candle(g, p + Vec2{fi(k - 2) * 11, fi((k * 3) % 4) * 4}, 14 + fi((k * 5) % 4) * 6);
}

void live_catacombs(const Gfx& g, float t) {
    for (Vec2 p : {Vec2{118, 440}, Vec2{604, 560}, Vec2{116, 840}, Vec2{602, 900}, Vec2{250, 480}, Vec2{468, 630}})
        for (int k = 0; k < 5; ++k)
            candle_flame(g, p + Vec2{fi(k - 2) * 11, fi((k * 3) % 4) * 4 - 21 - fi((k * 5) % 4) * 6}, t + fi(k),
                         k % 2 ? rgba(120, 255, 200) : rgba(180, 255, 226));
    // Restless shades drifting out of the graves.
    for (int k = 0; k < 6; ++k) {
        float u = loop(t * 0.09f + fi(k) / 6);
        Vec2 o{k % 2 ? 540.0f : 180.0f, 330 + fi(k) * 120};
        Vec2 p = o + Vec2{std::sin(t * 1.1f + fi(k)) * 26, -u * 170};
        int a = static_cast<int>(120 * std::sin(u * PI));
        glow(g, p, 44, rgba(110, 250, 200, a / 2));
        disc(g, p, 16, rgba(200, 255, 236, a));
        for (int j = 0; j < 4; ++j)
            ellipse(g, p + Vec2{std::sin(t * 4 + fi(j)) * 4, 11 + fi(j) * 9}, 14 - fi(j) * 3, 9,
                    rgba(170, 250, 224, a * (4 - j) / 5));
        for (float s : {-5.0f, 5.0f}) disc(g, p + Vec2{s, -1}, 3, rgba(14, 40, 40, std::min(255, a * 2)));
    }
}

// ------------------------------------------------------------------ 14. Shattered Glacier

void paint_shattered(const Gfx& g, const Theme& th, Rng& r) {
    ClearBackground(rgba(14, 40, 78));
    for (int i = 0; i < 60; ++i)
        glow(g, {r.uniform(0, W), r.uniform(0, H)}, r.uniform(50, 140),
             r.chance(0.5f) ? rgba(24, 74, 126, 150) : rgba(6, 20, 48, 170));
    // Jigsaw of floes: jittered grid cells pulled in from their neighbours.
    constexpr int NX = 5, NY = 9;
    std::array<std::array<Vec2, NX + 1>, NY + 1> v;
    for (int j = 0; j <= NY; ++j)
        for (int i = 0; i <= NX; ++i)
            v[static_cast<size_t>(j)][static_cast<size_t>(i)] = {fi(i) * W / NX + r.uniform(-34, 34),
                                                                 fi(j) * H / NY + r.uniform(-34, 34)};
    for (size_t j = 0; j < NY; ++j)
        for (size_t i = 0; i < NX; ++i) {
            std::array<Vec2, 4> q{v[j][i], v[j][i + 1], v[j + 1][i + 1], v[j + 1][i]};
            Vec2 mid = (q[0] + q[1] + q[2] + q[3]) * 0.25f;
            std::vector<Vec2> top;
            for (size_t k = 0; k < 4; ++k) {
                Vec2 a = q[k], b = q[(k + 1) % 4];
                top.push_back(mid + (a - mid) * 0.88f);
                top.push_back(mid + ((a + b) * 0.5f - mid) * r.uniform(0.84f, 0.96f));
            }
            std::vector<Vec2> side = top;
            for (auto& p : side) p.y += 17;
            fan(side, rgba(70, 130, 184));
            outline(side, 3, rgba(20, 60, 108));
            fan(top, mix(th.ground, th.light, r.uniform(0.1f, 0.8f)));
            outline(top, 3, rgba(250, 254, 255));
            for (int k = 0; k < 3; ++k) {
                Vec2 p = mid + Vec2{r.uniform(-42, 42), r.uniform(-42, 42)};
                ellipse(g, p, r.uniform(16, 44), r.uniform(5, 12), rgba(255, 255, 255, 130));
            }
            if (r.chance(0.45f)) crack(r, mid, 4, 26, 3, rgba(96, 156, 204, 200), rgba(0, 0, 0, 0));
        }
    // A mammoth, flash-frozen mid-step inside a block of ice.
    Vec2 m{560, 620};
    ellipse(g, m + Vec2{0, 74}, 118, 22, rgba(20, 60, 110, 120));
    Color fur = rgba(120, 82, 66), dk = rgba(54, 34, 34);
    for (float x : {-46.0f, -14.0f, 30.0f, 58.0f}) box(m.x + x - 11, m.y + 20, 24, 52, dk);
    ellipse(g, m + Vec2{8, 0}, 76, 48, dk);
    ellipse(g, m + Vec2{8, -2}, 71, 43, fur);
    disc(g, m + Vec2{-58, -26}, 37, dk);
    disc(g, m + Vec2{-58, -26}, 32, brighten(fur, 0.08f));
    ellipse(g, m + Vec2{-34, -22}, 15, 22, dk);
    for (int k = 0; k < 8; ++k)
        disc(g, m + Vec2{-82 - std::sin(fi(k) * 0.35f) * 13, -14 + fi(k) * 11}, 11 - fi(k) * 0.8f, fur);
    for (int k = 0; k < 9; ++k)
        disc(g, m + Vec2{-66 - fi(k) * 6.6f, 2 + std::sin(fi(k) * 0.36f) * 21 - fi(k) * 2}, 6 - fi(k) * 0.45f,
             rgba(248, 240, 214));
    disc(g, m + Vec2{-66, -32}, 3.4f, BLACK);
    fan({m + Vec2{-132, 78}, m + Vec2{104, 84}, m + Vec2{118, -50}, m + Vec2{44, -98}, m + Vec2{-94, -92},
         m + Vec2{-140, -26}},
        rgba(150, 226, 255, 96));
    outline({m + Vec2{-132, 78}, m + Vec2{104, 84}, m + Vec2{118, -50}, m + Vec2{44, -98}, m + Vec2{-94, -92},
             m + Vec2{-140, -26}},
            4, rgba(236, 252, 255, 230));
    line(m + Vec2{-108, 30}, m + Vec2{-54, -74}, 9, rgba(255, 255, 255, 120));
    line(m + Vec2{60, 60}, m + Vec2{96, -30}, 7, rgba(255, 255, 255, 100));
    // Upthrust pressure blades.
    for (Vec2 p : {Vec2{84, 330}, Vec2{140, 560}, Vec2{70, 800}, Vec2{640, 330}, Vec2{632, 900}, Vec2{180, 960},
                   Vec2{90, 1160}, Vec2{610, 1190}}) {
        for (int k = -1; k <= 1; ++k) {
            float h = r.uniform(80, 150) * (k == 0 ? 1.0f : 0.66f);
            Vec2 b = p + Vec2{fi(k) * 27, 0}, tip = b + Vec2{fi(k) * 22 + 12, -h};
            quad(b + Vec2{-21, 4}, b + Vec2{23, 4}, tip + Vec2{11, 5}, tip + Vec2{-7, -4}, rgba(30, 84, 140));
            quad(b + Vec2{-18, 1}, b + Vec2{3, 1}, tip + Vec2{1, 1}, tip + Vec2{-5, -1}, rgba(224, 246, 255));
            quad(b + Vec2{3, 1}, b + Vec2{20, 1}, tip + Vec2{8, 5}, tip + Vec2{1, 1}, rgba(112, 184, 232));
        }
    }
}

void live_shattered(const Gfx& g, float t) {
    // Whiteout gusts rake across, thick then clear.
    float gust = 0.35f + 0.65f * wave(t * 0.6f);
    for (int k = 0; k < 60; ++k) {
        float sp = 520 + fi(k % 7) * 70;
        float x = std::fmod(fi(k) * 113 + t * sp, W + 300) - 150;
        float y = std::fmod(fi(k) * 71 + t * sp * 0.24f, 900.0f) + 90;
        float len = 40 + fi(k % 5) * 18;
        line({x, y}, {x + len, y + len * 0.24f}, 2 + fi(k % 3),
             rgba(255, 255, 255, static_cast<int>((60 + fi(k % 4) * 26) * gust)));
    }
    for (int k = 0; k < 3; ++k)
        glow(g, {std::fmod(fi(k) * 330 + t * 150, W + 600) - 300, 260 + fi(k) * 260}, 260,
             rgba(240, 250, 255, static_cast<int>(56 * gust)));
    // Meltwater glitter in the leads.
    for (int k = 0; k < 12; ++k)
        water_glint({fi((k * 191) % 700), 170 + fi(k) * 72}, 9, t * 2.2f + fi(k) * 1.1f, rgba(150, 230, 255));
}

// ------------------------------------------------------------------ 15. Clockwork Citadel

constexpr Vec2 CLOCK{360, 560};

void paint_clockwork(const Gfx& g, const Theme& th, Rng& r) {
    ClearBackground(darken(th.ground, 0.1f));
    // Brass parquet on the diagonal.
    for (float y = -40; y < H + 60; y += 46)
        for (float x = -40; x < W + 60; x += 92) {
            float o = (static_cast<int>((y + 40) / 46) % 2) ? 46.0f : 0.0f;
            Vec2 c{x + o, y};
            Color a = mix(th.ground, rgba(150, 104, 62), r.uniform(0.05f, 0.3f));
            quad(c + Vec2{-46, 0}, c + Vec2{0, -46}, c + Vec2{46, 0}, c + Vec2{0, 46}, darken(th.dark, 0.4f));
            quad(c + Vec2{-43, 0}, c + Vec2{0, -43}, c + Vec2{0, 43}, c + Vec2{-43, 0}, a);
            quad(c + Vec2{43, 0}, c + Vec2{0, 43}, c + Vec2{0, -43}, c + Vec2{43, 0}, darken(a, 0.22f));
            disc(g, c, 4, rgba(206, 156, 84));
        }
    // The clock face is a window onto the movement below.
    disc(g, CLOCK, 262, rgba(26, 18, 20));
    disc(g, CLOCK, 254, rgba(206, 150, 74));
    disc(g, CLOCK, 238, rgba(116, 74, 40));
    disc(g, CLOCK, 232, rgba(28, 24, 34));
    for (int k = 0; k < 60; ++k) {
        Vec2 d = polar(fi(k) * TAU / 60, 1);
        line(CLOCK + d * 230, CLOCK + d * (k % 5 ? 220.0f : 206.0f), k % 5 ? 2.5f : 6.0f, rgba(236, 190, 104));
    }
    static constexpr std::array<const char*, 12> num{"XII", "I",   "II",   "III", "IV", "V",
                                                     "VI",  "VII", "VIII", "IX",  "X",  "XI"};
    for (size_t k = 0; k < 12; ++k)
        text(g, num[k], CLOCK + polar(static_cast<float>(k) * TAU / 12 - PI / 2, 182), 34, rgba(250, 214, 140),
             Align::Center, false);
    // Counterweight towers.
    for (float x : {52.0f, 668.0f})
        for (float y : {330.0f, 760.0f, 1180.0f}) {
            box(x - 44, y - 122, 88, 166, rgba(22, 18, 22));
            box(x - 39, y - 117, 78, 156, rgba(104, 84, 82));
            box(x - 27, y - 104, 54, 118, rgba(20, 16, 24));
            box(x - 39, y - 117, 78, 11, rgba(222, 170, 92));
            box(x - 39, y + 24, 78, 13, rgba(222, 170, 92));
            for (Vec2 q : {Vec2{-33, -96}, Vec2{33, -96}, Vec2{-33, 14}, Vec2{33, 14}})
                disc(g, Vec2{x, y} + q, 4, rgba(240, 196, 120));
        }
    for (Vec2 p : {Vec2{200, 920}, Vec2{520, 210}, Vec2{196, 236}, Vec2{530, 930}, Vec2{360, 1210}})
        gear(g, p, 30, 9, p.x, rgba(126, 92, 60));
}

void live_clockwork(const Gfx& g, float t) {
    gear(g, CLOCK + Vec2{-72, 44}, 74, 16, t * 0.35f, rgba(92, 70, 58));
    gear(g, CLOCK + Vec2{56, 74}, 50, 11, -t * 0.52f, rgba(110, 82, 60));
    gear(g, CLOCK + Vec2{54, -58}, 66, 14, t * 0.4f, rgba(78, 72, 88));
    gear(g, CLOCK + Vec2{-64, -72}, 42, 10, -t * 0.62f, rgba(120, 88, 56));
    // Hands tick with a little recoil.
    float beat = std::floor(t) + std::min(1.0f, loop(t) * 7);
    auto hand = [&](float a, float len, float w, Color c) {
        Vec2 d = polar(a - PI / 2, 1), n{-d.y, d.x};
        quad(CLOCK - d * 26 + n * w, CLOCK - d * 26 - n * w, CLOCK + d * (len * 0.8f) - n * w,
             CLOCK + d * (len * 0.8f) + n * w, rgba(20, 14, 16));
        tri(CLOCK + d * (len * 0.76f) + n * (w * 2.6f), CLOCK + d * (len * 0.76f) - n * (w * 2.6f),
            CLOCK + d * (len + 8), rgba(20, 14, 16));
        line(CLOCK - d * 23, CLOCK + d * (len * 0.8f), w * 1.3f, c);
        tri(CLOCK + d * (len * 0.78f) + n * (w * 1.9f), CLOCK + d * (len * 0.78f) - n * (w * 1.9f), CLOCK + d * len, c);
    };
    hand(t * 0.02f + 1.1f, 122, 7, rgba(240, 192, 104));
    hand(t * 0.24f, 176, 5, rgba(255, 220, 140));
    hand(beat * TAU / 60, 196, 2.2f, rgba(255, 92, 56));
    disc(g, CLOCK, 15, rgba(20, 14, 16));
    disc(g, CLOCK, 11, rgba(255, 214, 128));
    for (float x : {52.0f, 668.0f})
        for (float y : {330.0f, 760.0f, 1180.0f}) {
            float a = std::sin(t * 2.4f + (x > 360 ? PI : 0.0f)) * 0.3f;
            Vec2 o{x, y - 102}, e = o + Vec2{std::sin(a) * 88, std::cos(a) * 88};
            line(o, e, 5, rgba(210, 160, 88));
            disc(g, e, 17, rgba(40, 26, 20));
            disc(g, e, 14, rgba(246, 196, 104));
            disc(g, e - Vec2{4, 4}, 4.5f, rgba(255, 244, 210));
        }
    BeginBlendMode(BLEND_ADDITIVE);
    glow(g, CLOCK, 250, rgba(255, 130, 50, static_cast<int>(30 + 26 * (1 - std::min(1.0f, loop(t) * 3)))));
    EndBlendMode();
}

// ------------------------------------------------------------------ 16. Abyssal Maelstrom

constexpr Vec2 EDDY{360, 520};

void paint_maelstrom(const Gfx& g, const Theme& th, Rng& r) {
    ClearBackground(th.ground);
    mottling(g, th, r, 60, 0.7f);
    // Spiral arms winding into the drain.
    for (int arm = 0; arm < 7; ++arm)
        for (int k = 0; k < 130; ++k) {
            float u = fi(k) / 130;
            float d = 620 * (1 - u) + 40;
            float a = fi(arm) * TAU / 7 + u * u * 8.4f;
            Vec2 p = EDDY + Vec2{std::cos(a) * d, std::sin(a) * d * 0.88f};
            disc(g, p, 34 * (1 - u) + 6, with_alpha(arm % 2 ? th.light : th.dark, 0.34f));
        }
    for (float q : {150.0f, 118.0f, 86.0f, 56.0f}) ellipse(g, EDDY, q, q * 0.88f, rgba(4, 14, 32, 110));
    ellipse(g, EDDY, 40, 35, rgba(1, 4, 12));
    // Wreckage caught in the pull.
    for (int k = 0; k < 13; ++k) {
        float a = fi(k) * 1.33f + 0.4f, d = 230 + fi((k * 37) % 170);
        Vec2 p = EDDY + Vec2{std::cos(a) * d, std::sin(a) * d * 1.2f}, dir = polar(a + PI * 0.5f, 1), n{-dir.y, dir.x};
        if (k % 4 == 0) {
            quad(p - dir * 42 - n * 17, p + dir * 42 - n * 13, p + dir * 50 + n * 11, p - dir * 36 + n * 19,
                 rgba(18, 18, 26));
            quad(p - dir * 38 - n * 13, p + dir * 38 - n * 9, p + dir * 45 + n * 8, p - dir * 33 + n * 15,
                 rgba(118, 88, 70));
            for (int j = -2; j <= 2; ++j)
                line(p + dir * (fi(j) * 16) - n * 11, p + dir * (fi(j) * 16) + n * 11, 3, rgba(70, 50, 44));
        } else if (k % 4 == 1) {
            ellipse(g, p, 18, 14, rgba(18, 18, 26));
            ellipse(g, p, 15, 11, rgba(150, 104, 66));
            line(p - Vec2{4, 11}, p + Vec2{-4, 11}, 3, rgba(70, 60, 60));
            line(p - Vec2{-5, 11}, p + Vec2{5, 11}, 3, rgba(70, 60, 60));
        } else {
            line(p - dir * 28, p + dir * 28, 12, rgba(18, 18, 26));
            line(p - dir * 26, p + dir * 26, 7, rgba(128, 96, 72));
        }
    }
    for (Vec2 p : {Vec2{48, 260}, Vec2{668, 320}, Vec2{40, 560}, Vec2{684, 680}, Vec2{62, 880}, Vec2{652, 960},
                   Vec2{70, 1180}, Vec2{650, 1200}}) {
        // Fangs of black reef.
        for (int k = -2; k <= 2; ++k) {
            float h = r.uniform(70, 128) * (1 - 0.18f * std::abs(fi(k)));
            Vec2 b = p + Vec2{fi(k) * 19, 0};
            tri(b + Vec2{-17, 5}, b + Vec2{17, 5}, b + Vec2{fi(k) * 9, -h - 5}, rgba(4, 12, 24));
            tri(b + Vec2{-13, 1}, b + Vec2{2, 1}, b + Vec2{fi(k) * 9, -h}, rgba(78, 116, 140));
            tri(b + Vec2{2, 1}, b + Vec2{13, 1}, b + Vec2{fi(k) * 9, -h}, rgba(34, 58, 82));
        }
        ellipse(g, p + Vec2{0, 5}, 50, 10, rgba(190, 236, 246, 120));
    }
}

void live_maelstrom(const Gfx& g, float t) {
    for (int arm = 0; arm < 5; ++arm)
        for (int k = 0; k < 34; ++k) {
            float u = loop(fi(k) / 34 + t * 0.05f);
            float d = 480 * (1 - u) + 42, a = fi(arm) * TAU / 5 + u * u * 8 + t * 0.5f;
            Vec2 p = EDDY + Vec2{std::cos(a) * d, std::sin(a) * d * 0.88f};
            float s = (1 - u) * 13 + 3;
            ellipse(g, p, s * 1.7f, s * 0.6f, rgba(196, 240, 250, static_cast<int>(94 * std::sin(u * PI))));
        }
    for (int k = 0; k < 4; ++k) {
        float ph = loop(t * 0.4f + fi(k) * 0.25f);
        DrawEllipseLines(static_cast<int>(EDDY.x), static_cast<int>(EDDY.y), 160 * (1 - ph) + 38, 140 * (1 - ph) + 33,
                         rgba(170, 236, 255, static_cast<int>(190 * ph)));
    }
    // Lures blinking in the deep, and the storm above.
    for (int k = 0; k < 5; ++k) {
        Vec2 p{k % 2 ? 600 - fi(k) * 12 : 110 + fi(k) * 14, 330 + fi(k) * 140 + std::sin(t + fi(k)) * 16};
        glow(g, p, 30 + 9 * std::sin(t * 3 + fi(k)), rgba(90, 240, 255, 120));
        disc(g, p, 4, rgba(226, 255, 255));
    }
    float storm = std::fmod(t, 5.3f);
    if (storm < 0.34f) {
        float a = 1 - storm / 0.34f;
        BeginBlendMode(BLEND_ADDITIVE);
        DrawRectangle(0, 0, VIRTUAL_W, VIRTUAL_H, rgba(120, 170, 255, static_cast<int>(48 * a)));
        Rng r{static_cast<uint64_t>(t / 5.3f) * 977 + 3};
        Vec2 p{r.uniform(90, 630), 80};
        for (int k = 0; k < 9; ++k) {
            Vec2 q = p + Vec2{r.uniform(-46, 46), r.uniform(36, 66)};
            line(p, q, 9, rgba(120, 170, 255, static_cast<int>(120 * a)));
            line(p, q, 3, rgba(255, 255, 255, static_cast<int>(255 * a)));
            p = q;
        }
        EndBlendMode();
    }
}

// ------------------------------------------------------------------ 17. Plague Sanctum

void paint_sanctum(const Gfx& g, const Theme& th, Rng& r) {
    // Cathedral nave: chequered floor losing the fight with the growth.
    int row = 0;
    for (float y = 0; y < H; y += 60, ++row)
        for (int k = 0; k < 12; ++k) {
            Color c = (row + k) % 2 ? rgba(104, 116, 96) : rgba(52, 62, 56);
            c = r.chance(0.35f) ? mix(c, th.ground, r.uniform(0.2f, 0.7f)) : c;
            box(fi(k) * 60, y, 60, 60, rgba(24, 32, 28));
            box(fi(k) * 60 + 1.5f, y + 1.5f, 57, 57, c);
        }
    for (int i = 0; i < 18; ++i)
        crack(r, {r.uniform(60, 660), r.uniform(120, 1240)}, 4, 34, 3.5f, rgba(20, 28, 22, 220), rgba(0, 0, 0, 0));
    // Rose window light laid across the aisle.
    Vec2 w{360, 470};
    static const std::array<Color, 3> glass{rgba(170, 255, 80), rgba(120, 220, 160), rgba(240, 230, 90)};
    for (int k = 0; k < 12; ++k) {
        float a = fi(k) * 30;
        DrawRing(w.to_raylib(), 74, 142, a + 2, a + 28, 10, with_alpha(glass[static_cast<size_t>(k % 3)], 0.26f));
        DrawRing(w.to_raylib(), 24, 68, a + 17, a + 43, 10, with_alpha(glass[static_cast<size_t>((k + 1) % 3)], 0.24f));
    }
    disc(g, w, 20, rgba(230, 255, 170, 90));
    // Pews, thrown about.
    for (int k = 0; k < 10; ++k) {
        Vec2 p{k % 2 ? 536.0f : 184.0f, 300 + fi(k / 2) * 150 + r.uniform(-12, 12)};
        float a = r.uniform(-0.26f, 0.26f);
        Vec2 d = polar(a, 1), n{-d.y, d.x};
        quad(p - d * 66 - n * 17, p + d * 66 - n * 17, p + d * 66 + n * 17, p - d * 66 + n * 17, rgba(26, 20, 18));
        quad(p - d * 63 - n * 14, p + d * 63 - n * 14, p + d * 63 - n * 4, p - d * 63 - n * 4, rgba(132, 92, 60));
        quad(p - d * 63 - n * 1, p + d * 63 - n * 1, p + d * 63 + n * 14, p - d * 63 + n * 14, rgba(100, 68, 46));
    }
    for (float y : {260.0f, 480.0f, 710.0f, 950.0f, 1210.0f})
        for (float x : {42.0f, 678.0f}) column(g, {x, y}, 42, 150, rgba(116, 128, 110), r.chance(0.5f));
    // Creeping blight: veined mats and pustules.
    for (int i = 0; i < 9; ++i) {
        Vec2 p{i % 2 ? r.uniform(560, 700) : r.uniform(20, 160), 200 + fi(i) * 118};
        for (int k = 0; k < 9; ++k) {
            Vec2 q = p;
            float a = fi(k) * TAU / 9;
            for (int j = 0; j < 5; ++j) {
                Vec2 e = q + polar(a + r.uniform(-0.5f, 0.5f), 20);
                line(q, e, 8 - fi(j), rgba(54, 92, 34));
                line(q, e, 3, rgba(140, 200, 60));
                q = e;
            }
        }
        ellipse(g, p, 47, 31, rgba(28, 46, 22));
        ellipse(g, p, 42, 26, rgba(88, 132, 44));
        for (int k = 0; k < 6; ++k) {
            Vec2 q = p + Vec2{r.uniform(-27, 27), r.uniform(-15, 15)};
            float s = r.uniform(6, 13);
            disc(g, q, s + 2, rgba(40, 60, 20));
            disc(g, q, s, rgba(206, 244, 90));
            disc(g, q - Vec2{s * 0.3f, s * 0.3f}, s * 0.3f, rgba(250, 255, 220));
        }
    }
    // Toppled altar.
    Vec2 a{360, 210};
    box(a.x - 94, a.y - 22, 188, 60, rgba(24, 28, 24));
    box(a.x - 89, a.y - 18, 178, 20, rgba(168, 178, 154));
    box(a.x - 80, a.y + 2, 160, 32, rgba(118, 128, 108));
    box(a.x - 6, a.y - 76, 12, 58, rgba(206, 182, 92));
    box(a.x - 23, a.y - 60, 46, 11, rgba(206, 182, 92));
}

void live_sanctum(const Gfx& g, float t) {
    BeginBlendMode(BLEND_ADDITIVE);
    for (int k = 0; k < 4; ++k) {
        float x = 250 + fi(k) * 56 + std::sin(t * 0.25f + fi(k)) * 13;
        quad({x, 90}, {x + 32, 90}, {x + 84, 820}, {x - 34, 820}, rgba(180, 255, 110, 17));
    }
    for (int i = 0; i < 9; ++i) {
        Vec2 p{i % 2 ? 630.0f : 90.0f, 200 + fi(i) * 118};
        glow(g, p, 66 + 20 * std::sin(t * 2.2f + fi(i) * 1.3f), rgba(180, 255, 70, 76));
    }
    EndBlendMode();
    for (int k = 0; k < 10; ++k) {
        // Drips stretch from above and splash.
        float cyc = std::fmod(t + fi(k) * 0.83f, 3.4f);
        float x = 90 + fi((k * 173) % 540), y = 230 + fi(k) * 76;
        if (cyc < 0.7f) {
            line({x, y - 110 + cyc * 157 - 13}, {x, y - 110 + cyc * 157}, 5, rgba(190, 250, 80, 230));
        } else if (cyc < 1.3f) {
            float u = (cyc - 0.7f) / 0.6f;
            ellipse(g, {x, y}, 7 + u * 21, 3 + u * 8, rgba(170, 240, 70, static_cast<int>(190 * (1 - u))));
        }
    }
    for (int k = 0; k < 14; ++k) {
        float u = loop(t * 0.12f + fi(k) * 0.0714f);
        disc(g, {80 + fi((k * 97) % 560) + std::sin(t + fi(k)) * 18, 960 - u * 740}, 4 + 3 * std::sin(u * PI),
             rgba(206, 255, 120, static_cast<int>(130 * std::sin(u * PI))));
    }
}

// ------------------------------------------------------------------ 18. Soul Citadel

void paint_soulcitadel(const Gfx& g, const Theme& th, Rng& r) {
    // Two rivers of the dead with a processional bridge between them.
    ClearBackground(rgba(10, 34, 44));
    for (int i = 0; i < 70; ++i)
        glow(g, {r.uniform(0, W), r.uniform(0, H)}, r.uniform(40, 120),
             r.chance(0.5f) ? rgba(40, 130, 120, 90) : rgba(6, 14, 30, 170));
    box(142, 0, 436, H, rgba(8, 6, 16));
    for (float y = 0; y < H; y += 44) {
        float o = static_cast<int>(y / 44) % 2 ? 0.0f : 34.0f;
        for (float x = 150 - o; x < 570; x += 68) {
            float l = std::max(152.0f, x), rr = std::min(568.0f, x + 66);
            if (rr - l < 4) continue;
            Color c = mix(th.ground, r.chance(0.5f) ? th.light : th.dark, r.uniform(0, 0.4f));
            box(l, y + 1, rr - l, 41, c);
            box(l, y + 1, rr - l, 3, brighten(c, 0.16f));
        }
    }
    box(334, 0, 52, H, rgba(26, 18, 40));
    box(338, 0, 44, H, rgba(56, 38, 82));
    for (float y = 30; y < H; y += 88) {
        DrawPoly({360, y}, 4, 17, 0, rgba(140, 236, 200));
        DrawPoly({360, y}, 4, 12, 0, rgba(36, 24, 56));
        disc(g, {360, y}, 4, rgba(200, 255, 232));
    }
    // Gothic balustrade: pointed arches, posts and lantern plinths.
    for (float x : {150.0f, 570.0f}) {
        for (float y = 20; y < H; y += 60) {
            box(x - 9, y - 6, 18, 62, rgba(12, 8, 22));
            box(x - 6, y - 3, 12, 56, rgba(120, 104, 148));
            box(x - 6, y - 3, 4, 56, rgba(170, 154, 200));
        }
        for (float y = 110; y < H; y += 240) {
            box(x - 21, y - 14, 42, 46, rgba(12, 8, 22));
            box(x - 17, y - 10, 34, 38, rgba(140, 122, 170));
            tri({x - 19, y - 12}, {x + 19, y - 12}, {x, y - 72}, rgba(12, 8, 22));
            tri({x - 14, y - 14}, {x + 14, y - 14}, {x, y - 63}, rgba(92, 76, 122));
        }
    }
    // Ruined spires standing in the rivers.
    for (Vec2 p : {Vec2{62, 380}, Vec2{658, 300}, Vec2{58, 700}, Vec2{662, 640}, Vec2{64, 1010}, Vec2{656, 980},
                   Vec2{70, 1240}}) {
        ellipse(g, p + Vec2{0, 6}, 47, 13, rgba(150, 246, 220, 70));
        box(p.x - 29, p.y - 130, 58, 136, rgba(10, 6, 20));
        box(p.x - 25, p.y - 126, 50, 130, rgba(84, 68, 112));
        box(p.x - 25, p.y - 126, 13, 130, rgba(118, 100, 150));
        tri(p + Vec2{-37, -124}, p + Vec2{37, -124}, p + Vec2{0, -218}, rgba(10, 6, 20));
        tri(p + Vec2{-30, -128}, p + Vec2{30, -128}, p + Vec2{0, -206}, rgba(62, 46, 92));
        box(p.x - 9, p.y - 92, 18, 32, rgba(150, 255, 214));
        tri(p + Vec2{-9, -92}, p + Vec2{9, -92}, p + Vec2{0, -110}, rgba(150, 255, 214));
        box(p.x - 1.5f, p.y - 108, 3, 48, rgba(30, 20, 46));
    }
}

void live_soulcitadel(const Gfx& g, float t) {
    BeginBlendMode(BLEND_ADDITIVE);
    // Faces carried up both rivers.
    for (int k = 0; k < 26; ++k) {
        bool left = k % 2 == 0;
        float u = loop(t * (0.05f + 0.008f * fi(k % 4)) + fi(k) * 0.0385f);
        Vec2 p{(left ? 74.0f : 646.0f) + std::sin(u * 14 + fi(k)) * 44, H - u * (H - 60)};
        int a = static_cast<int>(170 * std::sin(u * PI));
        for (int j = 0; j < 5; ++j)
            glow(g, p + Vec2{std::sin(u * 14 + fi(k) - fi(j) * 0.3f) * 6, fi(j) * 13}, 20 - fi(j) * 3,
                 rgba(110, 250, 206, a * (5 - j) / 7));
        disc(g, p, 7, rgba(200, 255, 236, a));
    }
    for (float x : {150.0f, 570.0f})
        for (float y = 110; y < H; y += 240) candle_flame(g, {x, y + 6}, t, rgba(130, 255, 214));
    for (Vec2 p : {Vec2{62, 304}, Vec2{658, 224}, Vec2{58, 624}, Vec2{662, 564}, Vec2{64, 934}, Vec2{656, 904}})
        glow(g, p, 38 + 5 * std::sin(t * 4 + p.x), rgba(120, 255, 206, 110));
    EndBlendMode();
    for (int k = 0; k < 5; ++k)
        ellipse(g, {360 + std::sin(t * 0.3f + fi(k) * 1.4f) * 210, 230 + fi(k) * 165}, 170, 18,
                rgba(140, 240, 210, 18));
}

// ------------------------------------------------------------------ 19. Starfall Bastion

void galaxy(const Gfx& g, Rng& r, int stars, Color a, Color b) {
    for (int i = 0; i < 46; ++i)
        glow(g, {r.uniform(0, W), r.uniform(0, H)}, r.uniform(80, 210),
             with_alpha(r.chance(0.5f) ? a : b, r.uniform(0.18f, 0.42f)));
    for (int i = 0; i < stars; ++i) {
        Vec2 p{r.uniform(0, W), r.uniform(0, H)};
        disc(g, p, r.uniform(0.8f, 2.4f),
             i % 5 == 0   ? rgba(255, 224, 150)
             : i % 3 == 0 ? rgba(170, 200, 255)
                          : rgba(236, 236, 255));
    }
}

void paint_starfall(const Gfx& g, const Theme& th, Rng& r) {
    ClearBackground(rgba(12, 10, 34));
    galaxy(g, r, 420, rgba(90, 50, 170), rgba(34, 70, 160));
    // Hex landing plates of a broken orbital station.
    constexpr float S = 62;
    int row = 0;
    for (float y = 30; y < H + S; y += S * 1.5f, ++row)
        for (float x = (row % 2 ? S * 0.866f : 0) - 4; x < W + S; x += S * 1.732f) {
            float edge = std::abs(x - 360) / 360;
            if (r.chance(edge * edge * 0.9f + 0.04f)) continue;
            Color c = mix(th.stone, th.ground, r.uniform(0.35f, 0.75f));
            DrawPoly({x, y + 11}, 6, S - 3, 30, rgba(20, 14, 46));
            DrawPoly({x, y}, 6, S - 3, 30, darken(c, 0.5f));
            DrawPoly({x, y}, 6, S - 7, 30, c);
            DrawPolyLinesEx({x, y}, 6, S - 17, 30, 2, with_alpha(th.accent, 0.42f));
            int kind = r.range(0, 5);
            if (kind == 0) {
                DrawPoly({x, y}, 6, 21, 30, rgba(26, 20, 56));
                DrawPoly({x, y}, 6, 15, 30, th.accent);
            } else if (kind == 1) {
                for (int k = -1; k <= 1; ++k) box(x - 25, y + fi(k) * 12 - 3, 50, 5, darken(c, 0.32f));
            } else if (kind == 2) {
                text(g, TextFormat("%02d", r.range(1, 48)), {x, y}, 25, with_alpha(WHITE, 0.24f), Align::Center, false);
            }
        }
    // Fresh impact craters, still hot.
    for (Vec2 p : {Vec2{200, 380}, Vec2{500, 560}, Vec2{250, 780}, Vec2{470, 900}}) {
        disc(g, p, 49, rgba(22, 14, 40));
        disc(g, p, 41, rgba(70, 40, 92));
        disc(g, p, 30, rgba(196, 70, 110));
        disc(g, p, 17, rgba(255, 190, 130));
        for (int k = 0; k < 9; ++k)
            crack(r, p + polar(fi(k) * TAU / 9, 41), 2, 20, 4, rgba(22, 14, 40), rgba(255, 120, 170, 200));
        rock(g, r, p + Vec2{4, -4}, 15, rgba(120, 90, 120));
    }
    // Downed satellite.
    Vec2 s{604, 300};
    for (float k : {-1.0f, 1.0f}) {
        Vec2 a = s + Vec2{k * 27, -k * 11}, b = s + Vec2{k * 104, -k * 43}, n{0.38f * k, 0.92f * k};
        quad(a - n * 24, b - n * 24, b + n * 24, a + n * 24, rgba(14, 12, 34));
        quad(a - n * 20, b - n * 20, b + n * 20, a + n * 20, rgba(48, 88, 184));
        for (int j = 1; j < 5; ++j)
            line(a + (b - a) * (fi(j) / 5) - n * 20, a + (b - a) * (fi(j) / 5) + n * 20, 2, rgba(150, 190, 255));
        line(a, b, 2, rgba(150, 190, 255));
    }
    DrawPoly(s.to_raylib(), 8, 31, 10, rgba(14, 12, 34));
    DrawPoly(s.to_raylib(), 8, 27, 10, rgba(206, 206, 226));
    DrawPoly(s.to_raylib(), 8, 15, 10, rgba(226, 176, 86));
}

void live_starfall(const Gfx& g, float t) {
    BeginBlendMode(BLEND_ADDITIVE);
    for (int k = 0; k < 5; ++k) {
        float u = std::fmod(t * 0.55f + fi(k) * 0.61f, 3.0f);
        if (u > 1) continue;
        float x0 = 180 + fi(static_cast<int>(t * 0.55f + fi(k) * 0.61f) * 137 % 560);
        Vec2 p{x0 + 170 - u * 420, 60 + u * 560};
        Vec2 d = Vec2{0.6f, -0.8f};
        int a = static_cast<int>(255 * std::sin(u * PI));
        line(p, p + d * 130, 7, rgba(170, 120, 255, a / 3));
        line(p, p + d * 78, 3, rgba(255, 240, 220, a));
        glow(g, p, 22, rgba(255, 210, 240, a));
    }
    for (Vec2 p : {Vec2{200, 380}, Vec2{500, 560}, Vec2{250, 780}, Vec2{470, 900}})
        glow(g, p, 64 + 11 * std::sin(t * 2.4f + p.x), rgba(255, 90, 160, 96));
    for (int k = 0; k < 26; ++k) {
        float b = std::max(0.0f, std::sin(t * 1.8f + fi(k) * 2.1f));
        Vec2 p{fi((k * 263) % 720), 110 + fi((k * 181) % 860)};
        line(p - Vec2{7 * b, 0}, p + Vec2{7 * b, 0}, 1.6f, WHITE);
        line(p - Vec2{0, 7 * b}, p + Vec2{0, 7 * b}, 1.6f, WHITE);
    }
    EndBlendMode();
    disc(g, {604, 300}, 5, std::sin(t * 7) > 0 ? rgba(255, 70, 70) : rgba(80, 20, 30));
}

// ------------------------------------------------------------------ 20. The Singularity

constexpr Vec2 HOLE{360, 500};

void paint_singularity(const Gfx& g, const Theme& th, Rng& r) {
    ClearBackground(rgba(8, 4, 20));
    galaxy(g, r, 360, rgba(120, 34, 150), rgba(40, 24, 120));
    // The world is coming apart: shards of every ground, smaller and steeper toward the hole.
    for (int ringi = 7; ringi >= 1; --ringi) {
        int n = 7 + ringi * 3;
        for (int k = 0; k < n; ++k) {
            float d = 120 + fi(ringi) * 86, a = fi(k) * TAU / fi(n) + fi(ringi) * 0.55f + r.uniform(-0.08f, 0.08f);
            Vec2 c = HOLE + Vec2{std::cos(a) * d, std::sin(a) * d * 1.04f};
            if (c.x < -60 || c.x > W + 60 || c.y < 0 || c.y > H + 60) continue;
            float s = 16 + fi(ringi) * 7.2f;
            std::vector<Vec2> pts;
            int m = r.range(5, 7);
            for (int j = 0; j < m; ++j) pts.push_back(c + polar(fi(j) * TAU / fi(m) + a, s * r.uniform(0.72f, 1.12f)));
            std::vector<Vec2> under = pts;
            for (auto& p : under) p = p + (HOLE - c).normalized() * -9 + Vec2{0, 9};
            Color col = mix(th.ground, r.chance(0.5f) ? th.stone : th.light, r.uniform(0.2f, 0.7f));
            fan(under, rgba(14, 6, 30));
            fan(pts, col);
            outline(pts, 2.5f, brighten(col, 0.25f));
            if (r.chance(0.4f)) crack(r, c, 3, s * 0.5f, 3, rgba(20, 8, 40), th.accent);
            if (r.chance(0.16f)) column(g, c + Vec2{0, 8}, s * 0.36f, s * 1.2f, th.stone, true);
        }
    }
    for (float q : {168.0f, 140.0f, 116.0f}) disc(g, HOLE, q, rgba(4, 0, 12, 120));
}

void live_singularity(const Gfx& g, float t) {
    BeginBlendMode(BLEND_ADDITIVE);
    // Accretion disc, seen edge-on in front and lensed over the top.
    for (int k = 0; k < 110; ++k) {
        float a = fi(k) * TAU / 110 + t * 0.9f;
        float w = 0.55f + 0.45f * std::sin(a * 3 - t * 2);
        Vec2 p = HOLE + Vec2{std::cos(a) * (178 + 13 * std::sin(fi(k) * 1.7f)), std::sin(a) * 52};
        glow(g, p, 25,
             k % 3 ? rgba(255, 140, 60, static_cast<int>(110 * w)) : rgba(255, 226, 170, static_cast<int>(130 * w)));
        Vec2 q = HOLE + polar(a, 98 + 5 * std::sin(fi(k)));
        glow(g, q, 16, rgba(236, 130, 255, static_cast<int>(100 * w)));
    }
    EndBlendMode();
    disc(g, HOLE, 90, rgba(0, 0, 0));
    DrawRing(HOLE.to_raylib(), 89, 93, 0, 360, 64, rgba(255, 236, 200));
    BeginBlendMode(BLEND_ADDITIVE);
    for (int k = 0; k < 56; ++k) {
        float a = fi(k) * PI / 56;
        Vec2 p = HOLE + Vec2{std::cos(a) * 180, std::sin(a) * 50};
        glow(g, p, 22, rgba(255, 176, 90, static_cast<int>(70 + 46 * std::sin(a * 5 + t * 4))));
    }
    // Matter falling in.
    for (int k = 0; k < 54; ++k) {
        float u = loop(t * 0.14f + fi(k) * 0.0185f);
        float d = 560 * (1 - u) + 92, a = fi(k) * 2.4f + u * u * 6.5f;
        Vec2 p = HOLE + polar(a, d), q = HOLE + polar(a - 0.07f - 0.1f * u, d + 9);
        line(q, p, 3.5f * (1 - u * 0.5f),
             k % 2 ? rgba(255, 210, 130, static_cast<int>(210 * u)) : rgba(226, 140, 255, static_cast<int>(210 * u)));
    }
    EndBlendMode();
    for (int k = 0; k < 9; ++k) {
        float a = t * 0.16f + fi(k) * TAU / 9, d = 250 + 24 * std::sin(t * 0.6f + fi(k));
        Vec2 p = HOLE + polar(a, d);
        DrawPoly((p + Vec2{4, 6}).to_raylib(), 5, 15 + fi(k % 3) * 5, t * 24 + fi(k) * 40, rgba(8, 2, 20));
        DrawPoly(p.to_raylib(), 5, 15 + fi(k % 3) * 5, t * 24 + fi(k) * 40, rgba(120, 88, 170));
        DrawPoly((p - Vec2{3, 3}).to_raylib(), 5, 8 + fi(k % 3) * 3, t * 24 + fi(k) * 40, rgba(172, 138, 220));
    }
}

} // namespace

int stage_layout(const Theme& th) {
    if (th.key >= 1 && th.key <= 20) return th.key;
    static constexpr int by_biome[BIOME_COUNT][2] = {{1, 7},  {2, 8},   {3, 14},  {4, 9},   {5, 17},
                                                     {6, 10}, {11, 16}, {12, 15}, {13, 18}, {19, 20}};
    return by_biome[std::clamp(th.biome, 0, BIOME_COUNT - 1)][std::abs(th.key / 3) % 2];
}

void paint_stage(const Gfx& g, const Theme& th) {
    using Paint = void (*)(const Gfx&, const Theme&, Rng&);
    static constexpr std::array<Paint, 20> P{paint_outpost,   paint_dunes,       paint_glacier,    paint_caldera,
                                             paint_hollow,    paint_citadel,     paint_bloodwoods, paint_crypt,
                                             paint_inferno,   paint_eclipse,     paint_coral,      paint_foundry,
                                             paint_catacombs, paint_shattered,   paint_clockwork,  paint_maelstrom,
                                             paint_sanctum,   paint_soulcitadel, paint_starfall,   paint_singularity};
    Rng r{static_cast<uint64_t>(th.key) * 977u + 13u};
    P[static_cast<size_t>(stage_layout(th) - 1)](g, th, r);
    // One light wash pulls the scenery back a step so the horde stays the loudest thing on screen.
    DrawRectangle(0, 0, VIRTUAL_W, VIRTUAL_H, with_alpha(darken(th.ground, 0.35f), 0.2f));
}

void animate_stage(const Gfx& g, const Theme& th, float time) {
    using Live = void (*)(const Gfx&, float);
    static constexpr std::array<Live, 20> L{
        live_outpost,   live_dunes,     live_glacier, live_caldera,     live_hollow,   live_citadel,    live_bloodwoods,
        live_crypt,     live_inferno,   live_eclipse, live_coral,       live_foundry,  live_catacombs,  live_shattered,
        live_clockwork, live_maelstrom, live_sanctum, live_soulcitadel, live_starfall, live_singularity};
    L[static_cast<size_t>(stage_layout(th) - 1)](g, time);
}

} // namespace ls
