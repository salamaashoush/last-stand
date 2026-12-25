#include "game/boss_art.hpp"
#include "core/gfx.hpp"
#include <algorithm>
#include <cmath>

namespace ls {

namespace {

void tri(Vec2 a, Vec2 b, Vec2 c, Color col) {
    float cross = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    if (cross > 0) std::swap(b, c);
    DrawTriangle(a.to_raylib(), b.to_raylib(), c.to_raylib(), col);
}

// Shared palette and brushes. Every part paints its own outline before its fill, so bodies are
// built back to front and still read as one inked character.
struct Pen {
    const Gfx& g;
    Color body, shade, rim, ink, eye, accent;
    float r, ow, t;

    void blob(Vec2 p, float rx, float ry, Color c) const {
        ellipse(g, p, rx + ow, ry + ow, ink);
        ellipse(g, p, rx, ry, c);
    }
    void lit(Vec2 p, float rx, float ry, Color c) const {
        blob(p, rx, ry, c);
        ellipse(g, p + Vec2{0, ry * 0.42f}, rx * 0.86f, ry * 0.5f, with_alpha(shade, 0.4f));
        glow(g, p + Vec2{-rx * 0.28f, -ry * 0.45f}, std::min(rx, ry) * 0.85f, with_alpha(rim, 0.55f));
    }
    void limb(Vec2 a, Vec2 b, float wa, float wb, Color c) const {
        constexpr int N = 9;
        for (int pass = 0; pass < 2; ++pass) {
            for (int i = 0; i <= N; ++i) {
                float k = static_cast<float>(i) / N;
                disc(g, a + (b - a) * k, (wa + (wb - wa) * k) * 0.5f + (pass == 0 ? ow : 0.0f), pass == 0 ? ink : c);
            }
        }
    }
    void spike(Vec2 base, Vec2 tip, float w, Color c) const {
        Vec2 d = (tip - base).normalized();
        Vec2 n{-d.y, d.x};
        tri(base + n * (w + ow), base - n * (w + ow), tip + d * (ow * 1.6f), ink);
        tri(base + n * w, base - n * w, tip, c);
    }
    void slab(Rectangle q, float round, Color c) const {
        DrawRectangleRounded({q.x - ow, q.y - ow, q.width + ow * 2, q.height + ow * 2}, round, 6, ink);
        DrawRectangleRounded(q, round, 6, c);
    }
    void glare(Vec2 p, float s, float slant) const {
        glow(g, p, s * 3.4f, with_alpha(eye, 0.7f));
        tri(p + Vec2{-s * 1.3f, -s * 0.5f - slant * s}, p + Vec2{s * 1.3f, -s * 0.5f + slant * s},
            p + Vec2{0, s * 0.95f}, Color{18, 6, 10, 255});
        tri(p + Vec2{-s, -s * 0.32f - slant * s * 0.8f}, p + Vec2{s, -s * 0.32f + slant * s * 0.8f},
            p + Vec2{0, s * 0.7f}, eye);
        disc(g, p + Vec2{0, s * 0.02f}, s * 0.24f, Color{255, 252, 230, 255});
    }
    void eyes(Vec2 p, float gap, float s) const {
        glare(p + Vec2{-gap, 0}, s, -0.5f);
        glare(p + Vec2{gap, 0}, s, 0.5f);
    }
    void maw(Vec2 m, float w, float h, int teeth) const {
        Color bone{236, 226, 200, 255};
        blob(m, w, h, Color{44, 6, 14, 255});
        ellipse(g, m + Vec2{0, h * 0.3f}, w * 0.6f, h * 0.45f, with_alpha(eye, 0.4f));
        for (int k = 0; k < teeth; ++k) {
            float u = (static_cast<float>(k) + 0.5f) / static_cast<float>(teeth) * 2.0f - 1.0f;
            float edge = std::sqrt(std::max(0.0f, 1.0f - u * u));
            float tw = w / static_cast<float>(teeth) * 0.8f;
            tri({m.x + u * w - tw, m.y - h * edge}, {m.x + u * w + tw, m.y - h * edge},
                {m.x + u * w, m.y - h * edge + h * 0.85f}, bone);
            tri({m.x + u * w - tw * 0.8f, m.y + h * edge}, {m.x + u * w + tw * 0.8f, m.y + h * edge},
                {m.x + u * w, m.y + h * edge - h * 0.65f}, bone);
        }
    }
};

void serpent(const Pen& p, Vec2 c) {
    float r = p.r;
    // A coil rising out of the ground, head looming forward.
    for (int k = 0; k < 3; ++k) {
        float s = static_cast<float>(k);
        ellipse(p.g, c + Vec2{(s - 1.0f) * r * 0.7f, r * 0.98f}, r * 0.55f, r * 0.2f, Color{0, 0, 0, 90});
    }
    constexpr int SEG = 13;
    for (int i = 0; i < SEG; ++i) {
        float k = static_cast<float>(i) / (SEG - 1);
        float w = std::sin(p.t * 1.8f + k * 5.2f);
        Vec2 q = c + Vec2{w * r * 0.75f * (1.0f - k * 0.75f), r * (0.95f - 1.25f * k)};
        float s = r * (0.34f + 0.26f * k);
        if (i % 2 == 0) {
            p.spike(q + Vec2{-s * 0.8f, 0}, q + Vec2{-s * 1.55f, -s * 0.35f}, s * 0.22f, p.accent);
            p.spike(q + Vec2{s * 0.8f, 0}, q + Vec2{s * 1.55f, -s * 0.35f}, s * 0.22f, p.accent);
        }
        p.blob(q, s, s * 0.72f, i % 2 ? p.body : darken(p.body, 0.14f));
        ellipse(p.g, q + Vec2{0, s * 0.22f}, s * 0.55f, s * 0.34f, with_alpha(brighten(p.body, 0.35f), 0.7f));
    }
    Vec2 h = c + Vec2{std::sin(p.t * 1.8f + 5.2f) * r * 0.19f, -r * 0.42f};
    for (float s : {-1.0f, 1.0f}) {
        for (int k = 0; k < 3; ++k) {
            float a = 0.5f + 0.42f * static_cast<float>(k);
            Vec2 d{s * std::sin(a), -std::cos(a)};
            p.spike(h + Vec2{d.x * r * 0.55f, d.y * r * 0.45f}, h + d * (r * (1.18f - 0.1f * static_cast<float>(k))),
                    r * 0.15f, k == 1 ? p.accent : p.shade);
        }
    }
    p.lit(h, r * 0.74f, r * 0.56f, p.body);
    p.eyes(h + Vec2{0, -r * 0.14f}, r * 0.34f, r * 0.15f);
    p.maw(h + Vec2{0, r * 0.3f}, r * 0.46f, r * (0.2f + 0.05f * std::sin(p.t * 5.0f)), 6);
}

void golem(const Pen& p, Vec2 c) {
    float r = p.r;
    float sway = std::sin(p.t * 2.0f) * r * 0.05f;
    auto rock = [&](Vec2 q, float s, int sides, float rot, Color col) {
        DrawPoly(q.to_raylib(), sides, s + p.ow, rot, p.ink);
        DrawPoly(q.to_raylib(), sides, s, rot, col);
        DrawPoly((q + Vec2{-s * 0.16f, -s * 0.2f}).to_raylib(), sides, s * 0.62f, rot, with_alpha(p.rim, 0.55f));
    };
    for (float s : {-1.0f, 1.0f}) {
        rock(c + Vec2{s * r * 0.42f, r * 0.82f}, r * 0.3f, 6, 15, p.shade);
        rock(c + Vec2{s * r * 1.12f, r * 0.02f + s * sway}, r * 0.34f, 6, 20, darken(p.body, 0.15f));
        rock(c + Vec2{s * r * 1.22f, r * 0.62f - s * sway}, r * 0.44f, 7, 10 + s * 14, p.body);
        for (int k = 0; k < 3; ++k) {
            float x = s * r * (0.5f + 0.26f * static_cast<float>(k));
            p.spike(c + Vec2{x, -r * (0.6f - 0.16f * static_cast<float>(k))},
                    c + Vec2{x * 1.28f, -r * (1.42f - 0.32f * static_cast<float>(k))},
                    r * (0.18f - 0.03f * static_cast<float>(k)), k % 2 ? brighten(p.accent, 0.3f) : p.accent);
        }
    }
    rock(c + Vec2{0, r * 0.06f}, r * 0.98f, 8, 22.5f, p.body);
    float pulse = 0.6f + 0.4f * std::sin(p.t * 3.0f);
    glow(p.g, c + Vec2{0, r * 0.42f}, r * 0.75f, with_alpha(p.accent, 0.6f * pulse));
    DrawPoly((c + Vec2{0, r * 0.44f}).to_raylib(), 4, r * 0.25f + p.ow * 0.6f, 0, p.ink);
    DrawPoly((c + Vec2{0, r * 0.44f}).to_raylib(), 4, r * 0.25f, 0, brighten(p.accent, 0.35f));
    line(c + Vec2{-r * 0.62f, r * 0.1f}, c + Vec2{-r * 0.24f, r * 0.36f}, r * 0.05f, p.accent);
    line(c + Vec2{r * 0.62f, r * 0.14f}, c + Vec2{r * 0.24f, r * 0.4f}, r * 0.05f, p.accent);
    rock(c + Vec2{0, -r * 0.5f}, r * 0.46f, 6, 0, brighten(p.body, 0.06f));
    p.eyes(c + Vec2{0, -r * 0.5f}, r * 0.19f, r * 0.12f);
}

void demon(const Pen& p, Vec2 c) {
    float r = p.r;
    float flap = std::sin(p.t * 3.0f) * r * 0.14f;
    for (float s : {-1.0f, 1.0f}) {
        Vec2 root = c + Vec2{s * r * 0.4f, -r * 0.35f};
        Vec2 top = c + Vec2{s * r * 1.35f, -r * 1.2f + flap};
        Vec2 tip = c + Vec2{s * r * 1.95f, -r * 0.35f + flap};
        Vec2 mid = c + Vec2{s * r * 1.35f, r * 0.3f + flap * 0.5f};
        Vec2 low = c + Vec2{s * r * 0.7f, r * 0.5f};
        Color skin = mix(p.shade, p.accent, 0.16f);
        for (int pass = 0; pass < 2; ++pass) {
            Color col = pass == 0 ? p.ink : skin;
            float k = pass == 0 ? p.ow * 1.6f : 0.0f;
            tri(root, top + Vec2{s * k, -k}, tip + Vec2{s * k, 0}, col);
            tri(root, tip + Vec2{s * k, k * 0.3f}, mid + Vec2{s * k, k}, col);
            tri(root, mid + Vec2{0, k}, low + Vec2{0, k}, col);
        }
        line(root, top, r * 0.1f, p.body);
        line(top, tip, r * 0.06f, p.body);
        line(root, tip, r * 0.05f, p.body);
        line(root, mid, r * 0.05f, p.body);
    }
    for (float s : {-1.0f, 1.0f}) {
        p.limb(c + Vec2{s * r * 0.3f, r * 0.6f}, c + Vec2{s * r * 0.42f, r * 0.98f}, r * 0.34f, r * 0.28f, p.shade);
        p.limb(c + Vec2{s * r * 0.62f, -r * 0.05f}, c + Vec2{s * r * 0.98f, r * 0.52f}, r * 0.36f, r * 0.28f, p.body);
        for (int k = -1; k <= 1; ++k) {
            Vec2 h = c + Vec2{s * r * 0.98f + static_cast<float>(k) * r * 0.12f, r * 0.62f};
            p.spike(h, h + Vec2{0, r * 0.24f}, r * 0.05f, Color{240, 230, 205, 255});
        }
    }
    p.lit(c + Vec2{0, r * 0.2f}, r * 0.72f, r * 0.7f, p.body);
    for (int k = 0; k < 3; ++k) {
        line(c + Vec2{-r * 0.26f, r * (0.3f + 0.17f * static_cast<float>(k))},
             c + Vec2{r * 0.26f, r * (0.3f + 0.17f * static_cast<float>(k))}, r * 0.045f, with_alpha(p.accent, 0.8f));
    }
    // Mane of fire behind the skull.
    for (int k = -3; k <= 3; ++k) {
        float f = static_cast<float>(k);
        float h = r * (0.95f - std::abs(f) * 0.12f + 0.12f * std::sin(p.t * 9.0f + f * 1.7f));
        Vec2 b = c + Vec2{f * r * 0.15f, -r * 0.62f};
        tri(b + Vec2{-r * 0.17f, 0}, b + Vec2{r * 0.17f, 0}, b + Vec2{f * r * 0.08f, -h}, Color{255, 96, 34, 235});
        tri(b + Vec2{-r * 0.1f, 0}, b + Vec2{r * 0.1f, 0}, b + Vec2{f * r * 0.06f, -h * 0.62f},
            Color{255, 212, 90, 245});
    }
    glow(p.g, c + Vec2{0, -r * 0.95f}, r * 1.0f, Color{255, 120, 40, 110});
    for (float s : {-1.0f, 1.0f}) {
        p.limb(c + Vec2{s * r * 0.36f, -r * 0.72f}, c + Vec2{s * r * 0.82f, -r * 0.92f}, r * 0.22f, r * 0.17f, p.shade);
        p.limb(c + Vec2{s * r * 0.82f, -r * 0.92f}, c + Vec2{s * r * 0.86f, -r * 1.36f}, r * 0.17f, r * 0.04f, p.shade);
    }
    p.lit(c + Vec2{0, -r * 0.48f}, r * 0.5f, r * 0.44f, brighten(p.body, 0.05f));
    p.eyes(c + Vec2{0, -r * 0.56f}, r * 0.21f, r * 0.13f);
    p.maw(c + Vec2{0, -r * 0.25f}, r * 0.3f, r * 0.12f, 5);
}

void toad(const Pen& p, Vec2 c) {
    float r = p.r;
    float puff = 0.5f + 0.5f * std::sin(p.t * 2.2f);
    for (float s : {-1.0f, 1.0f}) {
        p.lit(c + Vec2{s * r * 1.02f, r * 0.55f}, r * 0.44f, r * 0.42f, darken(p.body, 0.12f));
        p.limb(c + Vec2{s * r * 0.75f, r * 0.62f}, c + Vec2{s * r * 1.08f, r * 0.98f}, r * 0.3f, r * 0.24f, p.shade);
    }
    p.lit(c + Vec2{0, r * 0.22f}, r * 1.12f, r * 0.78f, p.body);
    ellipse(p.g, c + Vec2{0, r * 0.58f}, r * (0.68f + 0.12f * puff), r * (0.34f + 0.08f * puff),
            brighten(mix(p.body, p.accent, 0.35f), 0.25f));
    static constexpr float WX[] = {-0.74f, -0.4f, 0.12f, 0.52f, 0.82f, -0.1f};
    static constexpr float WY[] = {-0.02f, -0.34f, -0.42f, -0.28f, 0.08f, -0.24f};
    for (int k = 0; k < 6; ++k) {
        float s = r * (0.1f + 0.03f * std::sin(p.t * 3.0f + static_cast<float>(k) * 1.9f)) * (k % 2 ? 1.25f : 1.0f);
        Vec2 q = c + Vec2{WX[k] * r, WY[k] * r};
        glow(p.g, q, s * 2.4f, with_alpha(p.accent, 0.55f));
        p.blob(q, s, s, mix(p.accent, Color{255, 255, 210, 255}, 0.25f));
    }
    p.maw(c + Vec2{0, r * 0.2f}, r * 0.8f, r * (0.13f + 0.06f * puff), 9);
    for (float s : {-1.0f, 1.0f}) {
        Vec2 e = c + Vec2{s * r * 0.46f, -r * 0.62f};
        p.lit(e, r * 0.31f, r * 0.29f, p.body);
        disc(p.g, e, r * 0.21f, p.eye);
        ellipse(p.g, e, r * 0.17f, r * 0.06f, Color{12, 14, 8, 255});
        disc(p.g, e + Vec2{-r * 0.07f, -r * 0.09f}, r * 0.05f, WHITE);
    }
}

void eyeball(const Pen& p, Vec2 c, bool devourer) {
    float r = p.r;
    int n = devourer ? 10 : 8;
    for (int k = 0; k < n; ++k) {
        float a = static_cast<float>(k) / static_cast<float>(n) * 2.0f * PI + p.t * (devourer ? 0.35f : 0.12f);
        Vec2 d{std::cos(a), std::sin(a)};
        Vec2 n2{-d.y, d.x};
        float wig = std::sin(p.t * 3.2f + static_cast<float>(k) * 1.3f) * r * 0.2f;
        if (devourer) {
            p.spike(c + d * (r * 0.8f), c + d * (r * (k % 2 ? 1.62f : 1.32f)), r * 0.17f, k % 2 ? p.accent : p.shade);
        } else {
            Vec2 m = c + d * (r * 1.12f) + n2 * wig;
            Vec2 e = c + d * (r * 1.5f) - n2 * (wig * 0.8f);
            p.limb(c + d * (r * 0.75f), m, r * 0.24f, r * 0.17f, p.body);
            p.limb(m, e, r * 0.17f, r * 0.1f, p.body);
            p.blob(e, r * 0.13f, r * 0.13f, WHITE);
            disc(p.g, e, r * 0.07f, p.eye);
        }
    }
    p.lit(c, r * 0.98f, r * 0.95f, p.body);
    if (devourer) {
        // A ring of teeth around a hole full of stars.
        disc(p.g, c, r * 0.72f, p.ink);
        for (int k = 0; k < 14; ++k) {
            float a = static_cast<float>(k) / 14.0f * 2.0f * PI - p.t * 0.6f;
            Vec2 d{std::cos(a), std::sin(a)};
            Vec2 n2{-d.y, d.x};
            float in = 0.46f + 0.05f * std::sin(p.t * 5.0f + static_cast<float>(k));
            tri(c + d * (r * 0.74f) + n2 * (r * 0.13f), c + d * (r * 0.74f) - n2 * (r * 0.13f), c + d * (r * in),
                Color{240, 230, 215, 255});
        }
        disc(p.g, c, r * 0.44f, Color{16, 6, 34, 255});
        for (int k = 0; k < 12; ++k) {
            float a = p.t * (1.2f + 0.1f * static_cast<float>(k)) + static_cast<float>(k) * 2.4f;
            float d = r * 0.4f * std::fmod(static_cast<float>(k) * 0.37f + 1.0f - std::fmod(p.t * 0.2f, 1.0f), 1.0f);
            glow(p.g, c + Vec2{std::cos(a), std::sin(a)} * d, r * 0.09f, k % 3 ? p.accent : Color{255, 235, 160, 255});
        }
        glow(p.g, c, r * 0.36f, with_alpha(p.eye, 0.9f));
        disc(p.g, c, r * 0.1f, WHITE);
        return;
    }
    Vec2 look{std::sin(p.t * 1.1f) * r * 0.14f, r * 0.08f + std::cos(p.t * 0.8f) * r * 0.06f};
    disc(p.g, c, r * 0.76f, p.ink);
    disc(p.g, c, r * 0.71f, Color{240, 234, 240, 255});
    for (int k = 0; k < 9; ++k) {
        float a = static_cast<float>(k) * 0.7f;
        Vec2 d{std::cos(a), std::sin(a)};
        line(c + d * (r * 0.68f), c + d * (r * 0.42f) + Vec2{-d.y, d.x} * (r * 0.06f), r * 0.025f,
             Color{210, 70, 100, 170});
    }
    glow(p.g, c + look, r * 0.75f, with_alpha(p.eye, 0.55f));
    disc(p.g, c + look, r * 0.42f, darken(p.eye, 0.5f));
    disc(p.g, c + look, r * 0.37f, p.eye);
    ellipse(p.g, c + look, r * 0.12f, r * 0.31f, Color{12, 4, 20, 255});
    disc(p.g, c + look + Vec2{-r * 0.15f, -r * 0.17f}, r * 0.09f, WHITE);
    // Heavy lid gives it a mood.
    float lid = r * (0.2f + 0.05f * std::sin(p.t * 0.9f));
    DrawCircleSector(c.to_raylib(), r * 0.78f, -152, -28, 24, p.shade);
    line(c + Vec2{-r * 0.68f, -r * 0.4f}, c + Vec2{0, -lid}, r * 0.1f, p.ink);
    line(c + Vec2{r * 0.68f, -r * 0.4f}, c + Vec2{0, -lid}, r * 0.1f, p.ink);
}

void stalker(const Pen& p, Vec2 c) {
    float r = p.r;
    float beat = std::sin(p.t * 5.0f);
    for (float s : {-1.0f, 1.0f}) {
        Vec2 sh = c + Vec2{s * r * 0.35f, -r * 0.1f};
        Vec2 wrist = c + Vec2{s * r * 1.15f, -r * (0.85f + 0.25f * beat)};
        Vec2 pts[4] = {c + Vec2{s * r * 2.0f, -r * (0.2f + 0.3f * beat)}, c + Vec2{s * r * 1.6f, r * 0.42f},
                       c + Vec2{s * r * 1.02f, r * 0.62f}, c + Vec2{s * r * 0.45f, r * 0.7f}};
        Color web = darken(p.body, 0.35f);
        for (int pass = 0; pass < 2; ++pass) {
            Color col = pass == 0 ? p.ink : web;
            float k = pass == 0 ? p.ow * 1.5f : 0.0f;
            for (int i = 0; i < 3; ++i) {
                Vec2 a = pts[i] + Vec2{s * k, k};
                Vec2 b = pts[i + 1] + Vec2{s * k * 0.4f, k};
                Vec2 dip = (a + b) * 0.5f + Vec2{0, -r * 0.2f};
                tri(wrist + Vec2{0, -k}, a, dip, col);
                tri(wrist + Vec2{0, -k}, dip, b, col);
            }
            tri(wrist + Vec2{0, -k}, pts[3], sh, col);
        }
        for (const auto& q : pts) line(wrist, q, r * 0.05f, p.body);
        line(sh, wrist, r * 0.13f, p.body);
        p.spike(wrist, wrist + Vec2{s * r * 0.06f, -r * 0.3f}, r * 0.05f, Color{240, 226, 210, 255});
        p.spike(c + Vec2{s * r * 0.22f, r * 0.75f}, c + Vec2{s * r * 0.3f, r * 1.12f}, r * 0.11f, p.shade);
    }
    p.lit(c + Vec2{0, r * 0.22f}, r * 0.48f, r * 0.66f, p.body);
    ellipse(p.g, c + Vec2{0, r * 0.36f}, r * 0.28f, r * 0.38f, with_alpha(p.accent, 0.4f));
    for (float s : {-1.0f, 1.0f})
        p.spike(c + Vec2{s * r * 0.32f, -r * 0.65f}, c + Vec2{s * r * 0.56f, -r * 1.38f}, r * 0.17f, p.body);
    p.lit(c + Vec2{0, -r * 0.45f}, r * 0.52f, r * 0.44f, brighten(p.body, 0.05f));
    p.eyes(c + Vec2{0, -r * 0.52f}, r * 0.22f, r * 0.15f);
    p.maw(c + Vec2{0, -r * 0.22f}, r * 0.25f, r * 0.11f, 4);
}

void pharaoh(const Pen& p, Vec2 c) {
    float r = p.r;
    Color gold{244, 196, 72, 255};
    Color lapis{38, 78, 160, 255};
    Color wrap{222, 204, 162, 255};
    float hov = std::sin(p.t * 1.8f) * r * 0.04f;
    c = c + Vec2{0, hov};
    // Staves crossed behind.
    for (float s : {-1.0f, 1.0f}) {
        Vec2 top = c + Vec2{s * r * 1.28f, -r * 0.95f};
        line(c + Vec2{-s * r * 0.15f, r * 0.8f}, top, r * 0.13f + p.ow, p.ink);
        line(c + Vec2{-s * r * 0.15f, r * 0.8f}, top, r * 0.11f, gold);
        p.blob(top, r * 0.17f, r * 0.17f, p.accent);
        glow(p.g, top, r * 0.5f, with_alpha(p.accent, 0.6f));
    }
    p.lit(c + Vec2{0, r * 0.4f}, r * 0.76f, r * 0.72f, wrap);
    for (int k = 0; k < 6; ++k) {
        float y = r * (0.02f + 0.17f * static_cast<float>(k));
        float w = r * 0.7f * std::sqrt(std::max(0.05f, 1.0f - std::pow((y - r * 0.4f) / (r * 0.75f), 2.0f)));
        line(c + Vec2{-w, y + r * 0.05f}, c + Vec2{w, y - r * 0.05f}, r * 0.03f, Color{150, 126, 84, 255});
    }
    for (float s : {-1.0f, 1.0f})
        p.limb(c + Vec2{s * r * 0.72f, r * 0.08f}, c + Vec2{-s * r * 0.14f, r * 0.42f}, r * 0.27f, r * 0.23f, wrap);
    p.slab({c.x - r * 0.52f, c.y - r * 0.12f, r * 1.04f, r * 0.24f}, 0.4f, gold);
    for (int k = 0; k < 6; ++k)
        DrawRectangleRec({c.x - r * 0.46f + static_cast<float>(k) * r * 0.16f, c.y - r * 0.1f, r * 0.07f, r * 0.2f},
                         lapis);
    // Nemes headdress.
    Vec2 h = c + Vec2{0, -r * 0.55f};
    for (int pass = 0; pass < 2; ++pass) {
        float k = pass == 0 ? p.ow * 1.4f : 0.0f;
        Color col = pass == 0 ? p.ink : gold;
        tri(h + Vec2{-r * 0.45f, -r * 0.5f - k}, h + Vec2{r * 0.45f, -r * 0.5f - k},
            h + Vec2{r * 0.92f + k, r * 0.55f + k}, col);
        tri(h + Vec2{-r * 0.45f, -r * 0.5f - k}, h + Vec2{r * 0.92f + k, r * 0.55f + k},
            h + Vec2{-r * 0.92f - k, r * 0.55f + k}, col);
    }
    for (int k = 0; k < 4; ++k) {
        float u = 0.2f + 0.24f * static_cast<float>(k);
        for (float s : {-1.0f, 1.0f}) {
            Vec2 a = h + Vec2{s * (r * 0.45f + r * 0.47f * u), -r * 0.5f + r * 1.05f * u};
            line(a, a + Vec2{-s * r * 0.36f, r * 0.02f}, r * 0.09f, lapis);
        }
    }
    p.blob(h + Vec2{0, -r * 0.02f}, r * 0.42f, r * 0.5f, Color{196, 160, 96, 255});
    DrawRectangleRec({h.x - r * 0.4f, h.y - r * 0.42f, r * 0.8f, r * 0.13f}, gold);
    p.eyes(h + Vec2{0, -r * 0.06f}, r * 0.18f, r * 0.115f);
    line(h + Vec2{-r * 0.14f, r * 0.26f}, h + Vec2{r * 0.14f, r * 0.26f}, r * 0.05f, p.ink);
    p.spike(h + Vec2{0, r * 0.46f}, h + Vec2{0, r * 0.8f}, r * 0.08f, lapis);
    p.spike(h + Vec2{0, -r * 0.44f}, h + Vec2{0, -r * 0.88f}, r * 0.1f, p.accent);
}

void kraken(const Pen& p, Vec2 c) {
    float r = p.r;
    for (int k = 0; k < 8; ++k) {
        float f = static_cast<float>(k) - 3.5f;
        float s = f < 0 ? -1.0f : 1.0f;
        float ph = p.t * 2.4f + static_cast<float>(k) * 0.9f;
        Vec2 a = c + Vec2{f * r * 0.2f, r * 0.3f};
        Vec2 b = c + Vec2{f * r * 0.42f, r * (0.72f + 0.08f * std::sin(ph))};
        Vec2 d = b + Vec2{s * r * (0.32f + 0.12f * std::sin(ph + 0.8f)), r * 0.2f * std::cos(ph)};
        Vec2 e = d + Vec2{s * r * 0.12f, -r * (0.3f + 0.12f * std::sin(ph + 1.6f))};
        Color col = k % 2 ? p.body : darken(p.body, 0.16f);
        p.limb(a, b, r * 0.34f, r * 0.26f, col);
        p.limb(b, d, r * 0.26f, r * 0.17f, col);
        p.limb(d, e, r * 0.17f, r * 0.07f, col);
        for (int q = 0; q < 3; ++q)
            disc(p.g, b + (d - b) * (static_cast<float>(q) / 2.4f) + Vec2{0, r * 0.05f}, r * 0.045f,
                 with_alpha(p.accent, 0.9f));
    }
    p.spike(c + Vec2{-r * 0.42f, -r * 0.72f}, c + Vec2{-r * 0.92f, -r * 1.12f}, r * 0.24f, darken(p.body, 0.1f));
    p.spike(c + Vec2{r * 0.42f, -r * 0.72f}, c + Vec2{r * 0.92f, -r * 1.12f}, r * 0.24f, darken(p.body, 0.1f));
    p.lit(c + Vec2{0, -r * 0.4f}, r * 0.74f, r * 0.9f, p.body);
    for (int k = 0; k < 7; ++k) {
        float a = static_cast<float>(k) * 0.9f + 0.4f;
        glow(p.g, c + Vec2{std::cos(a) * r * 0.45f, -r * 0.75f + std::sin(a) * r * 0.32f},
             r * (0.13f + 0.04f * std::sin(p.t * 4.0f + a)), with_alpha(p.accent, 0.85f));
    }
    p.eyes(c + Vec2{0, -r * 0.1f}, r * 0.36f, r * 0.19f);
    p.spike(c + Vec2{0, r * 0.2f}, c + Vec2{0, r * 0.52f}, r * 0.16f, Color{230, 208, 150, 255});
}

void mech(const Pen& p, Vec2 c) {
    float r = p.r;
    Color steel{112, 118, 134, 255};
    Color dark{62, 66, 80, 255};
    float stomp = std::sin(p.t * 4.0f) * r * 0.05f;
    for (float s : {-1.0f, 1.0f}) {
        p.slab({c.x + s * r * 0.45f - r * 0.2f, c.y + r * 0.5f + s * stomp, r * 0.4f, r * 0.44f}, 0.2f, dark);
        p.slab({c.x + s * r * 0.5f - r * 0.32f, c.y + r * 0.86f + s * stomp, r * 0.64f, r * 0.2f}, 0.4f, steel);
        // Exhaust stacks.
        p.slab({c.x + s * r * 0.55f - r * 0.11f, c.y - r * 1.12f, r * 0.22f, r * 0.55f}, 0.2f, dark);
        glow(p.g, c + Vec2{s * r * 0.55f, -r * 1.16f}, r * (0.34f + 0.08f * std::sin(p.t * 11.0f + s)),
             Color{255, 140, 50, 220});
        // Cannon arms.
        p.limb(c + Vec2{s * r * 0.8f, -r * 0.2f}, c + Vec2{s * r * 1.2f, r * 0.12f}, r * 0.4f, r * 0.36f, steel);
        p.slab({c.x + s * r * 1.24f - r * 0.22f, c.y + r * 0.02f, r * 0.44f, r * 0.74f}, 0.25f, dark);
        disc(p.g, c + Vec2{s * r * 1.24f, r * 0.76f}, r * 0.19f, p.ink);
        glow(p.g, c + Vec2{s * r * 1.24f, r * 0.76f}, r * 0.34f, with_alpha(p.accent, 0.8f));
        disc(p.g, c + Vec2{s * r * 1.24f, r * 0.76f}, r * 0.1f, brighten(p.accent, 0.4f));
    }
    p.slab({c.x - r * 0.86f, c.y - r * 0.62f, r * 1.72f, r * 1.26f}, 0.28f, p.body);
    DrawRectangleRounded({c.x - r * 0.78f, c.y - r * 0.56f, r * 1.56f, r * 0.34f}, 0.4f, 6, with_alpha(p.rim, 0.45f));
    for (float s : {-1.0f, 1.0f})
        for (float y : {-0.48f, 0.5f}) disc(p.g, c + Vec2{s * r * 0.7f, y * r}, r * 0.055f, p.ink);
    // Reactor.
    Vec2 q = c + Vec2{0, r * 0.26f};
    glow(p.g, q, r * 0.95f, with_alpha(p.accent, 0.55f + 0.2f * std::sin(p.t * 5.0f)));
    p.blob(q, r * 0.34f, r * 0.34f, dark);
    DrawPoly(q.to_raylib(), 8, r * 0.27f, p.t * 80.0f, p.accent);
    disc(p.g, q, r * 0.13f, Color{255, 246, 214, 255});
    // Visor head.
    p.slab({c.x - r * 0.42f, c.y - r * 0.98f, r * 0.84f, r * 0.5f}, 0.35f, steel);
    DrawRectangleRounded({c.x - r * 0.35f, c.y - r * 0.84f, r * 0.7f, r * 0.2f}, 0.6f, 6, Color{18, 14, 22, 255});
    float sx = std::sin(p.t * 2.4f) * r * 0.22f;
    glow(p.g, c + Vec2{sx, -r * 0.74f}, r * 0.4f, with_alpha(p.eye, 0.95f));
    DrawRectangleRounded({c.x + sx - r * 0.12f, c.y - r * 0.8f, r * 0.24f, r * 0.12f}, 0.8f, 6, brighten(p.eye, 0.4f));
    line(c + Vec2{r * 0.3f, -r * 0.98f}, c + Vec2{r * 0.4f, -r * 1.3f}, r * 0.05f, p.ink);
    disc(p.g, c + Vec2{r * 0.4f, -r * 1.3f}, r * 0.07f, std::sin(p.t * 8.0f) > 0 ? Color{255, 80, 60, 255} : dark);
}

void robe(const Pen& p, Vec2 c, Color cloth, float w) {
    float r = p.r;
    constexpr int HEM = 7;
    for (int pass = 0; pass < 2; ++pass) {
        float k = pass == 0 ? p.ow * 1.3f : 0.0f;
        Color col = pass == 0 ? p.ink : cloth;
        Vec2 prev{};
        for (int i = 0; i <= HEM; ++i) {
            float u = static_cast<float>(i) / HEM * 2.0f - 1.0f;
            float drop = (i % 2 ? 1.02f : 0.8f) + 0.06f * std::sin(p.t * 3.0f + static_cast<float>(i));
            Vec2 q = c + Vec2{u * (r * w + k), r * drop + k};
            if (i > 0) tri(c + Vec2{0, -r * 0.7f - k}, prev, q, col);
            prev = q;
        }
    }
    for (int i = 1; i < 6; ++i) {
        float u = static_cast<float>(i) / 6.0f * 2.0f - 1.0f;
        line(c + Vec2{u * r * 0.25f, -r * 0.1f}, c + Vec2{u * r * w * 0.82f, r * 0.76f}, r * 0.03f,
             with_alpha(p.ink, 0.5f));
    }
}

void lich(const Pen& p, Vec2 c) {
    float r = p.r;
    Color bone{232, 226, 204, 255};
    c = c + Vec2{0, std::sin(p.t * 1.9f) * r * 0.07f};
    robe(p, c, darken(p.body, 0.15f), 0.98f);
    for (float s : {-1.0f, 1.0f}) {
        Vec2 hand = c + Vec2{s * r * 1.12f, r * 0.12f + std::sin(p.t * 2.5f + s) * r * 0.1f};
        p.limb(c + Vec2{s * r * 0.36f, -r * 0.22f}, hand, r * 0.42f, r * 0.24f, p.body);
        glow(p.g, hand + Vec2{0, -r * 0.2f}, r * 0.6f, with_alpha(p.accent, 0.75f));
        for (int k = -1; k <= 1; ++k)
            line(hand, hand + Vec2{static_cast<float>(k) * r * 0.1f, -r * 0.24f}, r * 0.06f, bone);
        disc(p.g, hand + Vec2{0, -r * 0.34f}, r * 0.1f, brighten(p.accent, 0.4f));
    }
    // Hood and skull.
    Vec2 h = c + Vec2{0, -r * 0.62f};
    p.spike(h + Vec2{0, -r * 0.2f}, h + Vec2{r * 0.1f, -r * 0.95f}, r * 0.42f, p.body);
    p.lit(h, r * 0.56f, r * 0.55f, p.body);
    ellipse(p.g, h + Vec2{0, r * 0.08f}, r * 0.42f, r * 0.44f, Color{14, 10, 24, 255});
    p.blob(h + Vec2{0, r * 0.02f}, r * 0.31f, r * 0.29f, bone);
    p.slab({h.x - r * 0.17f, h.y + r * 0.2f, r * 0.34f, r * 0.19f}, 0.4f, bone);
    for (int k = -1; k <= 1; ++k)
        line(h + Vec2{static_cast<float>(k) * r * 0.09f, r * 0.24f},
             h + Vec2{static_cast<float>(k) * r * 0.09f, r * 0.38f}, r * 0.03f, p.ink);
    for (float s : {-1.0f, 1.0f}) {
        disc(p.g, h + Vec2{s * r * 0.13f, r * 0.02f}, r * 0.095f, Color{14, 10, 24, 255});
        glow(p.g, h + Vec2{s * r * 0.13f, r * 0.02f}, r * 0.3f, with_alpha(p.eye, 0.95f));
        disc(p.g, h + Vec2{s * r * 0.13f, r * 0.02f}, r * 0.045f, WHITE);
    }
    for (int k = 0; k < 3; ++k) {
        float a = p.t * 1.7f + static_cast<float>(k) * 2.094f;
        Vec2 q = c + Vec2{std::cos(a) * r * 1.35f, -r * 0.25f + std::sin(a) * r * 0.4f};
        glow(p.g, q, r * 0.36f, with_alpha(p.accent, 0.6f));
        p.blob(q, r * 0.12f, r * 0.13f, bone);
        disc(p.g, q + Vec2{-r * 0.04f, 0}, r * 0.03f, p.ink);
        disc(p.g, q + Vec2{r * 0.05f, 0}, r * 0.03f, p.ink);
    }
}

void spider(const Pen& p, Vec2 c) {
    float r = p.r;
    for (float s : {-1.0f, 1.0f}) {
        for (int k = 0; k < 4; ++k) {
            float f = static_cast<float>(k);
            float lift = std::max(0.0f, std::sin(p.t * 5.0f + f * 1.6f + s)) * r * 0.16f;
            Vec2 a = c + Vec2{s * r * 0.45f, r * (0.2f - 0.14f * f)};
            Vec2 knee = c + Vec2{s * r * (1.2f + 0.1f * f), -r * (0.1f + 0.3f * f) - lift};
            Vec2 foot = c + Vec2{s * r * (1.45f + 0.16f * (1.5f - std::abs(f - 1.5f))), r * (1.0f - 0.42f * f) - lift};
            p.limb(a, knee, r * 0.2f, r * 0.14f, p.shade);
            p.limb(knee, foot, r * 0.14f, r * 0.05f, p.body);
            disc(p.g, knee, r * 0.06f, p.accent);
        }
    }
    float throb = 1.0f + 0.04f * std::sin(p.t * 3.0f);
    p.lit(c + Vec2{0, -r * 0.5f}, r * 0.86f * throb, r * 0.8f * throb, p.body);
    for (int k = 0; k < 5; ++k) {
        float f = static_cast<float>(k) - 2.0f;
        Vec2 q = c + Vec2{f * r * 0.29f, -r * (0.68f - 0.07f * f * f)};
        glow(p.g, q, r * 0.3f, with_alpha(p.accent, 0.55f));
        p.blob(q, r * 0.12f, r * 0.15f, mix(p.accent, WHITE, 0.25f));
    }
    p.lit(c + Vec2{0, r * 0.32f}, r * 0.56f, r * 0.46f, brighten(p.body, 0.04f));
    p.eyes(c + Vec2{0, r * 0.2f}, r * 0.22f, r * 0.13f);
    for (float s : {-1.0f, 1.0f}) {
        glow(p.g, c + Vec2{s * r * 0.4f, r * 0.08f}, r * 0.2f, p.eye);
        disc(p.g, c + Vec2{s * r * 0.4f, r * 0.08f}, r * 0.065f, p.eye);
        disc(p.g, c + Vec2{s * r * 0.12f, -r * 0.02f}, r * 0.055f, p.eye);
        p.spike(c + Vec2{s * r * 0.18f, r * 0.56f}, c + Vec2{s * r * 0.08f, r * 0.95f}, r * 0.1f,
                Color{238, 228, 200, 255});
    }
}

void sovereign(const Pen& p, Vec2 c) {
    float r = p.r;
    Color gold{255, 214, 92, 255};
    c = c + Vec2{0, std::sin(p.t * 1.5f) * r * 0.06f};
    // Eclipse behind the throne-robe.
    Vec2 sun = c + Vec2{0, -r * 0.55f};
    glow(p.g, sun, r * 2.0f, with_alpha(gold, 0.5f));
    for (int k = 0; k < 16; ++k) {
        float a = static_cast<float>(k) / 16.0f * 2.0f * PI + p.t * 0.25f;
        Vec2 d{std::cos(a), std::sin(a)};
        Vec2 n{-d.y, d.x};
        float len = r * (k % 2 ? 1.62f : 1.4f);
        tri(sun + d * (r * 1.08f) + n * (r * 0.1f), sun + d * (r * 1.08f) - n * (r * 0.1f), sun + d * len,
            with_alpha(gold, 0.9f));
    }
    disc(p.g, sun, r * 1.12f, gold);
    disc(p.g, sun, r * 1.02f, Color{20, 10, 38, 255});
    robe(p, c, p.body, 1.12f);
    tri(c + Vec2{-r * 0.2f, -r * 0.3f}, c + Vec2{r * 0.2f, -r * 0.3f}, c + Vec2{0, r * 0.92f}, darken(p.accent, 0.25f));
    for (float s : {-1.0f, 1.0f}) {
        for (int k = 0; k < 3; ++k)
            p.spike(
                c + Vec2{s * r * (0.5f + 0.13f * static_cast<float>(k)), -r * 0.2f},
                c + Vec2{s * r * (0.85f + 0.3f * static_cast<float>(k)), -r * (0.72f - 0.2f * static_cast<float>(k))},
                r * 0.13f, gold);
        p.lit(c + Vec2{s * r * 0.56f, -r * 0.12f}, r * 0.34f, r * 0.26f, darken(p.body, 0.1f));
        Vec2 hand = c + Vec2{s * r * 1.15f, r * 0.34f + std::sin(p.t * 2.0f + s) * r * 0.08f};
        p.limb(c + Vec2{s * r * 0.66f, -r * 0.02f}, hand, r * 0.3f, r * 0.2f, p.body);
        glow(p.g, hand, r * 0.62f, with_alpha(s < 0 ? p.eye : p.accent, 0.8f));
        disc(p.g, hand, r * 0.13f, WHITE);
    }
    Vec2 h = c + Vec2{0, -r * 0.58f};
    p.lit(h, r * 0.42f, r * 0.46f, brighten(p.body, 0.1f));
    ellipse(p.g, h + Vec2{0, r * 0.06f}, r * 0.33f, r * 0.34f, Color{16, 8, 30, 255});
    p.eyes(h + Vec2{0, r * 0.06f}, r * 0.16f, r * 0.12f);
    p.glare(h + Vec2{0, -r * 0.2f}, r * 0.09f, 0.0f);
    for (int k = -2; k <= 2; ++k) {
        float f = static_cast<float>(k);
        p.spike(h + Vec2{f * r * 0.16f, -r * 0.36f}, h + Vec2{f * r * 0.25f, -r * (0.92f - 0.1f * std::abs(f))},
                r * 0.09f, gold);
    }
    p.slab({h.x - r * 0.4f, h.y - r * 0.44f, r * 0.8f, r * 0.13f}, 0.5f, gold);
    for (int k = 0; k < 4; ++k) {
        float a = p.t * 1.3f + static_cast<float>(k) * PI * 0.5f;
        Vec2 q = c + Vec2{std::cos(a) * r * 1.5f, std::sin(a) * r * 0.42f};
        DrawPoly(q.to_raylib(), 4, r * 0.15f, a * RAD2DEG, p.ink);
        DrawPoly(q.to_raylib(), 4, r * 0.11f, a * RAD2DEG, p.accent);
    }
}

void knight(const Pen& p, Vec2 c) {
    float r = p.r;
    Color iron{64, 56, 66, 255}, hot{255, 140, 44, 255};
    float heave = std::sin(p.t * 2.0f) * r * 0.05f;
    // Molten hammer resting over one shoulder.
    Vec2 hh = c + Vec2{r * 1.12f, -r * 1.0f + heave};
    p.limb(c + Vec2{r * 0.52f, r * 0.62f}, hh, r * 0.15f, r * 0.13f, Color{110, 72, 50, 255});
    for (float s : {-1.0f, 1.0f}) {
        p.limb(c + Vec2{s * r * 0.34f, r * 0.5f}, c + Vec2{s * r * 0.42f, r * 0.95f}, r * 0.4f, r * 0.36f, iron);
        p.limb(c + Vec2{s * r * 0.72f, -r * 0.2f}, c + Vec2{s * r * 0.92f, r * 0.34f}, r * 0.36f, r * 0.32f, iron);
        p.blob(c + Vec2{s * r * 0.92f, r * 0.4f}, r * 0.21f, r * 0.2f, p.body);
    }
    p.slab({c.x - r * 0.68f, c.y - r * 0.36f, r * 1.36f, r * 1.02f}, 0.35f, iron);
    for (int k = 0; k < 3; ++k) {
        float y = c.y - r * 0.12f + static_cast<float>(k) * r * 0.24f;
        line({c.x - r * 0.42f, y}, {c.x, y + r * 0.1f}, r * 0.06f, hot);
        line({c.x + r * 0.42f, y}, {c.x, y + r * 0.1f}, r * 0.06f, hot);
    }
    glow(p.g, c + Vec2{0, r * 0.16f}, r * 0.8f,
         Color{255, 110, 30, static_cast<unsigned char>(130 + 40 * std::sin(p.t * 5.0f))});
    for (float s : {-1.0f, 1.0f}) {
        p.blob(c + Vec2{s * r * 0.76f, -r * 0.3f}, r * 0.36f, r * 0.28f, p.body);
        for (int k = 0; k < 3; ++k)
            p.spike(
                c + Vec2{s * r * (0.58f + 0.17f * static_cast<float>(k)), -r * 0.5f},
                c + Vec2{s * r * (0.64f + 0.24f * static_cast<float>(k)), -r * (0.92f - 0.1f * static_cast<float>(k))},
                r * 0.08f, iron);
    }
    Vec2 h = c + Vec2{0, -r * 0.6f};
    p.slab({h.x - r * 0.33f, h.y - r * 0.38f, r * 0.66f, r * 0.72f}, 0.35f, iron);
    for (float s : {-1.0f, 1.0f}) {
        p.limb(h + Vec2{s * r * 0.3f, -r * 0.24f}, h + Vec2{s * r * 0.62f, -r * 0.44f}, r * 0.17f, r * 0.12f, p.shade);
        p.limb(h + Vec2{s * r * 0.62f, -r * 0.44f}, h + Vec2{s * r * 0.56f, -r * 0.86f}, r * 0.12f, r * 0.03f, p.shade);
    }
    glow(p.g, h, r * 0.6f, with_alpha(p.eye, 0.75f));
    line(h + Vec2{-r * 0.24f, -r * 0.1f}, h + Vec2{r * 0.24f, -r * 0.1f}, r * 0.1f, p.eye);
    for (int k = -1; k <= 1; ++k)
        line(h + Vec2{static_cast<float>(k) * r * 0.13f, r * 0.06f},
             h + Vec2{static_cast<float>(k) * r * 0.13f, r * 0.26f}, r * 0.05f, hot);
    line(h + Vec2{-r * 0.24f, -r * 0.1f}, h + Vec2{r * 0.24f, -r * 0.1f}, r * 0.03f, WHITE);
    glow(p.g, hh, r * 1.0f, Color{255, 120, 30, 170});
    p.slab({hh.x - r * 0.46f, hh.y - r * 0.26f, r * 0.92f, r * 0.52f}, 0.2f, Color{186, 58, 28, 255});
    DrawRectangleRounded({hh.x - r * 0.38f, hh.y - r * 0.18f, r * 0.76f, r * 0.34f}, 0.3f, 4, hot);
    DrawRectangleRounded({hh.x - r * 0.28f, hh.y - r * 0.12f, r * 0.56f, r * 0.14f}, 0.5f, 4,
                         Color{255, 234, 150, 255});
    p.blob(c + Vec2{r * 0.82f, -r * 0.1f}, r * 0.17f, r * 0.16f, p.body);
}

void mammoth(const Pen& p, Vec2 c) {
    float r = p.r;
    Color ivory{246, 240, 218, 255};
    Color fur = mix(p.body, Color{236, 244, 255, 255}, 0.3f);
    float sway = std::sin(p.t * 2.2f);
    for (float s : {-1.0f, 1.0f}) {
        p.limb(c + Vec2{s * r * 0.62f, r * 0.3f}, c + Vec2{s * r * 0.68f, r * 0.94f + s * sway * r * 0.03f}, r * 0.44f,
               r * 0.42f, p.shade);
        for (int k = -1; k <= 1; ++k)
            disc(p.g, c + Vec2{s * r * 0.68f + static_cast<float>(k) * r * 0.13f, r * 1.06f}, r * 0.07f, ivory);
    }
    p.lit(c + Vec2{0, -r * 0.16f}, r * 1.06f, r * 0.92f, fur);
    // Shaggy skirt of ice-clotted hair.
    for (int k = 0; k < 13; ++k) {
        float u = static_cast<float>(k) / 12.0f * 2.0f - 1.0f;
        p.spike(
            c + Vec2{u * r * 0.94f, r * 0.22f},
            c + Vec2{u * r * 1.0f + sway * r * 0.03f, r * (0.72f + (k % 2 ? 0.1f : 0.0f)) - std::abs(u) * r * 0.12f},
            r * 0.11f,
            k % 3 == 0 ? Color{186, 232, 255, 255}
            : k % 2    ? fur
                       : p.body);
    }
    for (float s : {-1.0f, 1.0f}) {
        p.lit(c + Vec2{s * r * 0.92f, -r * 0.1f}, r * 0.3f, r * (0.42f + 0.03f * sway), p.body);
        ellipse(p.g, c + Vec2{s * r * 0.92f, -r * 0.04f}, r * 0.17f, r * 0.28f, Color{196, 140, 150, 255});
    }
    p.lit(c + Vec2{0, -r * 0.42f}, r * 0.62f, r * 0.62f, fur);
    for (int k = -3; k <= 3; ++k)
        p.spike(c + Vec2{static_cast<float>(k) * r * 0.13f, -r * 0.88f},
                c + Vec2{static_cast<float>(k) * r * 0.2f, -r * (1.42f - 0.1f * std::abs(static_cast<float>(k)))},
                r * 0.1f, k % 2 ? Color{150, 222, 255, 255} : Color{222, 246, 255, 255});
    Vec2 a = c + Vec2{0, -r * 0.2f};
    for (int k = 0; k < 9; ++k) {
        float u = static_cast<float>(k) / 8.0f;
        Vec2 q = c + Vec2{std::sin(p.t * 1.9f + u * 3.0f) * r * 0.24f * u, -r * 0.2f + u * r * 1.06f};
        p.blob(q, r * (0.21f - 0.1f * u), r * 0.13f, k % 2 ? p.body : fur);
        a = q;
    }
    for (float s : {-1.0f, 1.0f}) {
        constexpr int N = 11;
        for (int pass = 0; pass < 2; ++pass)
            for (int k = 0; k <= N; ++k) {
                float u = static_cast<float>(k) / N;
                Vec2 q =
                    c + Vec2{s * r * (0.3f + 0.72f * std::sin(u * 2.3f)), r * (0.0f + 0.86f * u - 0.72f * u * u * u)};
                disc(p.g, q, r * (0.13f - 0.09f * u) + (pass == 0 ? p.ow : 0.0f), pass == 0 ? p.ink : ivory);
            }
    }
    p.eyes(c + Vec2{0, -r * 0.5f}, r * 0.27f, r * 0.11f);
}

void crawler(const Pen& p, Vec2 c) {
    float r = p.r;
    Color steel{126, 128, 148, 255}, dark{52, 50, 66, 255}, brass{226, 170, 84, 255};
    // Eight-legged siege engine carrying one enormous lens.
    for (float s : {-1.0f, 1.0f})
        for (int k = 0; k < 4; ++k) {
            float f = static_cast<float>(k);
            float lift = std::max(0.0f, std::sin(p.t * 4.0f + f * 1.57f + (s > 0 ? PI : 0.0f))) * r * 0.14f;
            Vec2 hip = c + Vec2{s * r * 0.5f, r * (0.32f - 0.2f * f)};
            Vec2 knee = c + Vec2{s * r * (1.12f + 0.08f * f), r * (0.02f - 0.26f * f) - lift};
            Vec2 foot =
                c + Vec2{s * r * (1.38f + 0.1f * (f == 1 || f == 2 ? 1.0f : 0.0f)), r * (0.98f - 0.4f * f) - lift};
            p.limb(hip, knee, r * 0.17f, r * 0.15f, dark);
            p.limb(knee, foot, r * 0.13f, r * 0.04f, steel);
            p.blob(knee, r * 0.11f, r * 0.11f, brass);
        }
    for (int k = 0; k < 8; ++k) {
        float a = static_cast<float>(k) * PI / 4 + p.t * 0.4f;
        Vec2 d{std::cos(a), std::sin(a)};
        p.spike(c + d * (r * 0.74f), c + d * (r * 1.02f), r * 0.14f, brass);
    }
    p.lit(c, r * 0.82f, r * 0.8f, p.body);
    DrawRing(c.to_raylib(), r * 0.6f, r * 0.68f, 0, 360, 40, dark);
    for (int k = 0; k < 12; ++k) {
        float a = static_cast<float>(k) * PI / 6 - p.t * 0.8f;
        disc(p.g, c + Vec2{std::cos(a), std::sin(a)} * (r * 0.64f), r * 0.045f, k % 3 ? steel : p.accent);
    }
    disc(p.g, c, r * 0.54f, p.ink);
    disc(p.g, c, r * 0.49f, dark);
    // Iris blades tighten and open.
    float open = 0.26f + 0.08f * std::sin(p.t * 1.7f);
    for (int k = 0; k < 6; ++k) {
        float a = static_cast<float>(k) * PI / 3 + open * 2.0f;
        Vec2 d{std::cos(a), std::sin(a)}, e{std::cos(a + 1.05f), std::sin(a + 1.05f)};
        tri(c + d * (r * 0.47f), c + e * (r * 0.47f), c + e * (r * open), k % 2 ? steel : darken(steel, 0.25f));
    }
    glow(p.g, c, r * 0.8f, with_alpha(p.eye, 0.85f));
    disc(p.g, c, r * open * 0.86f, p.eye);
    disc(p.g, c, r * open * 0.4f, WHITE);
    p.slab({c.x - r * 0.3f, c.y - r * 1.06f, r * 0.6f, r * 0.3f}, 0.4f, steel);
    for (float s : {-1.0f, 0.0f, 1.0f}) {
        glow(p.g, c + Vec2{s * r * 0.17f, -r * 0.91f}, r * 0.16f, p.eye);
        disc(p.g, c + Vec2{s * r * 0.17f, -r * 0.91f}, r * 0.05f, p.eye);
    }
}

void angler(const Pen& p, Vec2 c) {
    float r = p.r;
    float swim = std::sin(p.t * 2.6f);
    // Tail and fins sit behind a head that is mostly jaw.
    Vec2 tail = c + Vec2{swim * r * 0.22f, -r * 1.08f};
    for (float s : {-1.0f, 1.0f})
        p.spike(tail + Vec2{0, r * 0.12f}, tail + Vec2{s * r * 0.52f + swim * r * 0.14f, -r * 0.4f}, r * 0.2f, p.shade);
    p.limb(c + Vec2{0, -r * 0.5f}, tail, r * 0.7f, r * 0.26f, p.body);
    for (float s : {-1.0f, 1.0f})
        for (int k = 0; k < 4; ++k) {
            float a = 0.1f + static_cast<float>(k) * 0.34f + swim * 0.1f * s;
            p.spike(c + Vec2{s * r * 0.72f, -r * 0.1f},
                    c + Vec2{s * r * (0.72f + 0.82f * std::cos(a)), -r * 0.1f - r * 0.74f * std::sin(a) + r * 0.3f},
                    r * 0.12f, k % 2 ? p.accent : p.shade);
        }
    p.lit(c + Vec2{0, -r * 0.04f}, r * 0.98f, r * 0.84f, p.body);
    for (int k = 0; k < 7; ++k) {
        float a = static_cast<float>(k) * 0.9f;
        glow(p.g, c + Vec2{std::cos(a) * r * 0.7f, -r * 0.36f + std::sin(a) * r * 0.24f},
             r * (0.1f + 0.03f * std::sin(p.t * 5.0f + a)), with_alpha(p.accent, 0.9f));
    }
    // Underbite.
    float gape = r * (0.34f + 0.06f * std::sin(p.t * 2.0f));
    Vec2 m = c + Vec2{0, r * 0.34f};
    p.blob(m, r * 0.8f, gape, Color{30, 4, 24, 255});
    ellipse(p.g, m + Vec2{0, gape * 0.25f}, r * 0.5f, gape * 0.5f, Color{150, 40, 74, 255});
    for (int k = 0; k < 9; ++k) {
        float u = (static_cast<float>(k) + 0.5f) / 9.0f * 2.0f - 1.0f;
        float e = std::sqrt(1.0f - u * u);
        float len = (k % 2 ? 0.44f : 0.3f) * r;
        p.spike({m.x + u * r * 0.76f, m.y - gape * e}, {m.x + u * r * 0.7f, m.y - gape * e + len}, r * 0.05f,
                Color{226, 246, 240, 255});
        p.spike({m.x + u * r * 0.76f, m.y + gape * e}, {m.x + u * r * 0.72f, m.y + gape * e - len * 1.15f}, r * 0.055f,
                Color{226, 246, 240, 255});
    }
    for (float s : {-1.0f, 1.0f}) {
        Vec2 e = c + Vec2{s * r * 0.46f, -r * 0.3f};
        p.blob(e, r * 0.18f, r * 0.18f, Color{232, 250, 246, 255});
        disc(p.g, e, r * 0.07f, p.ink);
        line(e + Vec2{-s * r * 0.24f, -r * 0.08f}, e + Vec2{s * r * 0.2f, -r * 0.22f}, r * 0.09f, p.ink);
    }
    // The lure everything swims toward.
    Vec2 a = c + Vec2{0, -r * 0.7f}, lure = c + Vec2{swim * r * 0.24f, -r * 0.08f};
    Vec2 k1 = c + Vec2{swim * r * 0.1f - r * 0.3f, -r * 1.3f};
    Vec2 pr = a;
    for (int k = 1; k <= 10; ++k) {
        float u = static_cast<float>(k) / 10.0f;
        Vec2 q = a * ((1 - u) * (1 - u)) + k1 * (2 * u * (1 - u)) + lure * (u * u);
        line(pr, q, r * 0.09f, p.ink);
        line(pr, q, r * 0.045f, p.rim);
        pr = q;
    }
    glow(p.g, lure, r * (0.9f + 0.12f * std::sin(p.t * 6.0f)), Color{255, 240, 150, 200});
    p.blob(lure, r * 0.15f, r * 0.15f, Color{255, 246, 180, 255});
}

void reaper(const Pen& p, Vec2 c) {
    float r = p.r;
    Color bone{230, 236, 226, 255}, steel{206, 226, 232, 255};
    c = c + Vec2{0, std::sin(p.t * 1.7f) * r * 0.08f};
    float beat = std::sin(p.t * 2.1f) * 0.12f;
    // Six bare wing-blades, bone and pale feather.
    for (float s : {-1.0f, 1.0f})
        for (int k = 0; k < 5; ++k) {
            float a = -1.15f + static_cast<float>(k) * 0.42f - beat * (1.0f + static_cast<float>(k) * 0.3f);
            Vec2 d{s * std::cos(a), std::sin(a)};
            Vec2 root = c + Vec2{s * r * 0.24f, -r * 0.32f};
            Vec2 tip = root + d * (r * (1.66f - 0.17f * static_cast<float>(k)));
            p.spike(root + d * (r * 0.3f), tip, r * 0.17f, k % 2 ? mix(p.body, p.accent, 0.35f) : p.shade);
            line(root, root + d * (r * (1.1f - 0.1f * static_cast<float>(k))), r * 0.05f, bone);
        }
    robe(p, c, p.body, 0.74f);
    for (int k = 0; k < 3; ++k)
        for (float s : {-1.0f, 1.0f})
            line(c + Vec2{0, -r * 0.08f + static_cast<float>(k) * r * 0.15f},
                 c + Vec2{s * r * (0.3f - 0.04f * static_cast<float>(k)),
                          -r * 0.14f + static_cast<float>(k) * r * 0.16f},
                 r * 0.06f, bone);
    // Scythe held across the body, edge alight.
    float tilt = std::sin(p.t * 1.3f) * 0.08f;
    Vec2 dir{std::cos(-0.95f + tilt), std::sin(-0.95f + tilt)};
    Vec2 low = c - dir * (r * 1.05f) + Vec2{0, r * 0.2f}, top = c + dir * (r * 1.45f) + Vec2{0, r * 0.2f};
    p.limb(low, top, r * 0.1f, r * 0.1f, Color{84, 66, 78, 255});
    constexpr int N = 12;
    Vec2 back{-dir.y, dir.x};
    for (int pass = 0; pass < 3; ++pass) {
        Vec2 pr = top;
        for (int k = 1; k <= N; ++k) {
            float u = static_cast<float>(k) / N;
            Vec2 q = top - back * (r * 1.5f * u) + dir * (r * 0.42f * std::sin(u * 2.7f)) - dir * (r * 0.62f * u * u);
            float w = r * 0.27f * (1.0f - u * 0.94f);
            if (pass == 0) line(pr, q, w + p.ow * 2, p.ink);
            if (pass == 1) line(pr, q, w, steel);
            if (pass == 2) {
                line(pr, q, w * 0.3f, WHITE);
                if (k % 3 == 0) glow(p.g, q, r * 0.32f, with_alpha(p.accent, 0.6f));
            }
            pr = q;
        }
    }
    for (float u : {-0.42f, 0.32f}) p.blob(c + dir * (r * u) + Vec2{0, r * 0.2f}, r * 0.12f, r * 0.11f, bone);
    Vec2 h = c + Vec2{0, -r * 0.62f};
    p.spike(h + Vec2{0, -r * 0.08f}, h + Vec2{0, -r * 0.74f}, r * 0.4f, p.body);
    p.lit(h, r * 0.45f, r * 0.42f, p.body);
    ellipse(p.g, h + Vec2{0, r * 0.07f}, r * 0.34f, r * 0.33f, Color{8, 4, 18, 255});
    p.eyes(h + Vec2{0, r * 0.05f}, r * 0.14f, r * 0.11f);
    DrawRing({h.x, h.y - r * 0.62f}, r * 0.34f, r * 0.4f, 0, 360, 36, p.accent);
    glow(p.g, h + Vec2{0, -r * 0.62f}, r * 0.6f, with_alpha(p.accent, 0.5f));
}

void clockwork(const Pen& p, Vec2 c) {
    float r = p.r;
    Color gold{255, 212, 96, 255}, night{26, 14, 52, 255};
    c = c + Vec2{0, std::sin(p.t * 1.2f) * r * 0.05f};
    // Orrery rings turning at odds with one another.
    for (int k = 0; k < 3; ++k) {
        float rr = r * (1.62f - 0.17f * static_cast<float>(k));
        float a = p.t * (k % 2 ? -26.0f : 18.0f) + static_cast<float>(k) * 60.0f;
        DrawRing(c.to_raylib(), rr - r * 0.05f, rr + r * 0.02f, a, a + 250, 48, p.ink);
        DrawRing(c.to_raylib(), rr - r * 0.035f, rr, a + 2, a + 248, 48, k == 1 ? p.accent : gold);
        Vec2 q = c + Vec2{std::cos(a * DEG2RAD), std::sin(a * DEG2RAD)} * rr;
        glow(p.g, q, r * 0.36f, with_alpha(p.accent, 0.8f));
        p.blob(q, r * 0.1f, r * 0.1f,
               k == 0   ? Color{140, 220, 255, 255}
               : k == 1 ? Color{255, 140, 110, 255}
                        : Color{210, 150, 255, 255});
    }
    // Shoulders and gauntlets of void-steel, no legs: the body ends in falling sand.
    for (int k = 0; k < 26; ++k) {
        float u = std::fmod(p.t * 0.55f + static_cast<float>(k) * 0.0385f, 1.0f);
        disc(p.g,
             c + Vec2{std::sin(static_cast<float>(k) * 7.3f) * r * 0.36f * (1.0f - u * 0.6f), r * (0.5f + 0.66f * u)},
             r * 0.05f, with_alpha(gold, 1.0f - u));
    }
    p.spike(c + Vec2{0, r * 0.32f}, c + Vec2{0, r * 1.12f}, r * 0.5f, p.shade);
    for (float s : {-1.0f, 1.0f}) {
        Vec2 hand = c + Vec2{s * r * 1.16f, r * 0.4f + std::sin(p.t * 1.8f + s) * r * 0.1f};
        p.limb(c + Vec2{s * r * 0.6f, -r * 0.16f}, hand, r * 0.36f, r * 0.26f, p.body);
        p.blob(hand, r * 0.23f, r * 0.22f, night);
        for (int k = -1; k <= 1; ++k)
            p.spike(hand + Vec2{static_cast<float>(k) * r * 0.13f, r * 0.1f},
                    hand + Vec2{static_cast<float>(k) * r * 0.2f, r * 0.44f}, r * 0.06f, gold);
    }
    // The face of the clock is its chest.
    disc(p.g, c, r * 0.8f, p.ink);
    disc(p.g, c, r * 0.74f, gold);
    disc(p.g, c, r * 0.65f, night);
    for (int k = 0; k < 14; ++k)
        disc(p.g,
             c + Vec2{std::sin(static_cast<float>(k) * 5.1f) * r * 0.52f,
                      std::cos(static_cast<float>(k) * 3.7f) * r * 0.5f},
             r * 0.018f, WHITE);
    for (int k = 0; k < 12; ++k) {
        Vec2 d{std::cos(static_cast<float>(k) * PI / 6), std::sin(static_cast<float>(k) * PI / 6)};
        line(c + d * (r * 0.5f), c + d * (r * 0.61f), r * (k % 3 ? 0.035f : 0.07f), gold);
    }
    auto hand = [&](float a, float len, float w, Color col) {
        Vec2 d{std::sin(a), -std::cos(a)};
        p.spike(c - d * (r * 0.1f), c + d * (r * len), r * w, col);
    };
    hand(-p.t * 0.7f, 0.36f, 0.07f, gold);
    hand(-p.t * 4.2f, 0.52f, 0.05f, p.accent);
    glow(p.g, c, r * 0.4f, with_alpha(p.eye, 0.7f));
    disc(p.g, c, r * 0.08f, WHITE);
    for (float s : {-1.0f, 1.0f}) {
        p.lit(c + Vec2{s * r * 0.74f, -r * 0.36f}, r * 0.34f, r * 0.27f, p.body);
        p.spike(c + Vec2{s * r * 0.8f, -r * 0.54f}, c + Vec2{s * r * 1.06f, -r * 1.06f}, r * 0.12f, gold);
        p.spike(c + Vec2{s * r * 0.98f, -r * 0.42f}, c + Vec2{s * r * 1.4f, -r * 0.7f}, r * 0.1f, gold);
    }
    Vec2 h = c + Vec2{0, -r * 0.92f};
    p.lit(h, r * 0.36f, r * 0.38f, night);
    p.eyes(h + Vec2{0, r * 0.06f}, r * 0.15f, r * 0.11f);
    // Hourglass crown.
    for (int k = -2; k <= 2; ++k)
        p.spike(h + Vec2{static_cast<float>(k) * r * 0.14f, -r * 0.26f},
                h + Vec2{static_cast<float>(k) * r * 0.23f, -r * (0.7f + (k == 0 ? 0.22f : 0.0f))}, r * 0.08f, gold);
    Vec2 g = h + Vec2{0, -r * 0.46f};
    tri(g + Vec2{-r * 0.12f, -r * 0.17f}, g + Vec2{r * 0.12f, -r * 0.17f}, g, p.accent);
    tri(g + Vec2{-r * 0.12f, r * 0.17f}, g + Vec2{r * 0.12f, r * 0.17f}, g, WHITE);
}

} // namespace

bool draw_boss_body(const Gfx& g, const BossGenome& gen, Vec2 p, float r, float anim, bool enraged, float time,
                    bool phase2) {
    if (gen.shape == BossBody::Brute) return false;
    Color base = enraged  ? mix(gen.body, Color{200, 30, 20, 255}, 0.32f + 0.12f * std::sin(time * 10.0f))
                 : phase2 ? mix(gen.body, gen.accent, 0.15f + 0.08f * std::sin(time * 6.0f))
                          : gen.body;
    Pen pen{g,
            brighten(base, 0.06f),
            darken(base, 0.42f),
            brighten(base, 0.34f),
            darken(base, 0.84f),
            enraged ? Color{255, 74, 40, 255} : gen.accent,
            gen.accent,
            r,
            std::max(2.0f, r * 0.05f),
            time + anim * 0.15f};
    glow(g, p + Vec2{0, r * 0.4f}, r * 2.2f, Color{0, 0, 0, 110});
    glow(g, p, r * 2.1f, with_alpha(pen.eye, enraged ? 0.42f : 0.24f));
    ellipse(g, p + Vec2{0, r * 1.0f}, r * 1.15f, r * 0.3f, Color{0, 0, 0, 110});
    switch (gen.shape) {
    case BossBody::Serpent:
        serpent(pen, p);
        break;
    case BossBody::Golem:
        golem(pen, p);
        break;
    case BossBody::Demon:
        demon(pen, p);
        break;
    case BossBody::Toad:
        toad(pen, p);
        break;
    case BossBody::Eye:
        eyeball(pen, p, false);
        break;
    case BossBody::Devourer:
        eyeball(pen, p, true);
        break;
    case BossBody::Stalker:
        stalker(pen, p);
        break;
    case BossBody::Pharaoh:
        pharaoh(pen, p);
        break;
    case BossBody::Kraken:
        kraken(pen, p);
        break;
    case BossBody::Mech:
        mech(pen, p);
        break;
    case BossBody::Lich:
        lich(pen, p);
        break;
    case BossBody::Spider:
        spider(pen, p);
        break;
    case BossBody::Sovereign:
        sovereign(pen, p);
        break;
    case BossBody::Knight:
        knight(pen, p);
        break;
    case BossBody::Mammoth:
        mammoth(pen, p);
        break;
    case BossBody::Crawler:
        crawler(pen, p);
        break;
    case BossBody::Angler:
        angler(pen, p);
        break;
    case BossBody::Reaper:
        reaper(pen, p);
        break;
    case BossBody::Clockwork:
        clockwork(pen, p);
        break;
    case BossBody::Brute:
    case BossBody::Count:
        break;
    }
    return true;
}

} // namespace ls
