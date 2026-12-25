#include "core/ui_kit.hpp"
#include "core/game.hpp"
#include "core/sprite_cache.hpp"
#include "game/pen.hpp"
#include <array>
#include <rlgl.h>
#include <tuple>

namespace ls::ui {

namespace {

float fi(int i) {
    return static_cast<float>(i);
}
Vec2 polar(float a, float d) {
    return {std::cos(a) * d, std::sin(a) * d};
}

constexpr float FADE = 1.0f;

void soft_ring(Vec2 c, float r0, float r1, float a0, float a1, Color col) {
    int n = std::max(6, static_cast<int>(std::abs(a1 - a0) / 9.0f));
    Color out = with_alpha(col, 0.0f);
    for (int k = 0; k < n; ++k) {
        Vec2 u = polar((a0 + (a1 - a0) * fi(k) / fi(n)) * DEG2RAD, 1),
             v = polar((a0 + (a1 - a0) * fi(k + 1) / fi(n)) * DEG2RAD, 1);
        quad4({c + u * r0, c + v * r0, c + v * r1, c + u * r1}, {col, col, col, col});
        quad4({c + u * r1, c + v * r1, c + v * (r1 + FADE), c + u * (r1 + FADE)}, {col, col, out, out});
        if (r0 > FADE) quad4({c + u * r0, c + v * r0, c + v * (r0 - FADE), c + u * (r0 - FADE)}, {col, col, out, out});
    }
}

void cut_plate(Rectangle r, float c, Color col) {
    if (r.width <= 0.0f || r.height <= 0.0f) return;
    c = std::min({c, r.width * 0.5f, r.height * 0.5f});
    DrawRectangleRec({r.x + c, r.y, r.width - 2 * c, r.height}, col);
    DrawRectangleRec({r.x, r.y + c, c, r.height - 2 * c}, col);
    DrawRectangleRec({r.x + r.width - c, r.y + c, c, r.height - 2 * c}, col);
    Vec2 mid{r.x + r.width * 0.5f, r.y + r.height * 0.5f};
    for (float sx : {-1.0f, 1.0f})
        for (float sy : {-1.0f, 1.0f}) {
            Vec2 corner = mid + Vec2{sx * r.width * 0.5f, sy * r.height * 0.5f};
            Vec2 a = corner - Vec2{sx * c, 0}, b = corner - Vec2{0, sy * c};
            fill_tri(a, b, corner - Vec2{sx * c, sy * c}, col);
            fade_edge(a, b, mid, col);
        }
}

// A vertical wash that respects the cut corners: `from` at the top edge, `to` at the bottom,
// covering y0..y1 of the plate.
void cut_wash(Rectangle r, float cut, float y0, float y1, Color from, Color to) {
    cut = std::min({cut, r.width * 0.5f, r.height * 0.5f});
    auto side = [&](float y) { return std::max({0.0f, cut - y, y - (r.height - cut)}); };
    std::array<float, 4> ys{y0, std::clamp(cut, y0, y1), std::clamp(r.height - cut, y0, y1), y1};
    for (size_t k = 0; k + 1 < ys.size(); ++k) {
        float a = ys[k], b = ys[k + 1];
        if (b - a < 0.01f) continue;
        Color ca = mix(from, to, (a - y0) / (y1 - y0)), cb = mix(from, to, (b - y0) / (y1 - y0));
        quad4({Vec2{r.x + side(a), r.y + a}, Vec2{r.x + r.width - side(a), r.y + a},
               Vec2{r.x + r.width - side(b), r.y + b}, Vec2{r.x + side(b), r.y + b}},
              {ca, ca, cb, cb});
    }
}

Rectangle inset(Rectangle r, float d) {
    return {r.x + d, r.y + d, r.width - 2 * d, r.height - 2 * d};
}

// A bar whose ends come to a point `tip` beyond its width, washed top to bottom.
void spear(Vec2 c, float w, float h, float tip, Color top, Color low) {
    float x = w * 0.5f, y = h * 0.5f;
    Color mid = mix(top, low, 0.5f);
    Vec2 tl = c + Vec2{-x, -y}, tr = c + Vec2{x, -y}, r = c + Vec2{x + tip, 0}, br = c + Vec2{x, y},
         bl = c + Vec2{-x, y}, l = c + Vec2{-x - tip, 0};
    quad4({tl, tr, r, l}, {top, top, mid, mid});
    quad4({l, r, br, bl}, {mid, mid, low, low});
    fade_edge(tl, tr, c, top);
    fade_edge(bl, br, c, low);
    for (auto [p, q, col] :
         {std::tuple{tl, l, top}, std::tuple{tr, r, top}, std::tuple{bl, l, low}, std::tuple{br, r, low}})
        fade_edge(p, q, c, col);
}

void stud(Vec2 c, float r, Color gem) {
    auto lozenge = [&](float k, Color col) {
        fill_quad(c + Vec2{0, -k}, c + Vec2{k, 0}, c + Vec2{0, k}, c + Vec2{-k, 0}, col);
    };
    lozenge(r + 3, INK);
    lozenge(r, BRASS);
    lozenge(r * 0.66f, INK);
    lozenge(r * 0.52f, gem);
    fill_poly(std::array<Vec2, 3>{{c + Vec2{0, -r * 0.52f}, c + Vec2{r * 0.52f, 0}, c + Vec2{-r * 0.52f, 0}}},
              brighten(gem, 0.4f));
}

void star5(Vec2 c, float r, Color col) {
    for (int k = 0; k < 5; ++k) {
        float a = -PI / 2 + fi(k) * 2 * PI / 5;
        Vec2 tip = c + polar(a, r), l = c + polar(a - PI / 5, r * 0.45f), rr = c + polar(a + PI / 5, r * 0.45f);
        fill_tri(c, l, tip, col);
        fill_tri(c, tip, rr, col);
        fade_edge(l, tip, c, col);
        fade_edge(tip, rr, c, col);
    }
}

// Paints an icon in one of three passes: its ink silhouette, the shaded underside, the face.
struct Brush {
    enum class Pass : uint8_t { Ink, Under, Face };
    const Gfx& g;
    Pass pass;
    float grow{0.0f}; // how far the ink pass swells every shape; the union of them is the outline

    Color tone(Color c) const {
        if (pass == Pass::Ink) return with_alpha(INK, static_cast<float>(c.a) / 255.0f);
        return pass == Pass::Under ? darken(c, 0.42f) : c;
    }
    // Swells with round joins: mitred ones spur wherever two shapes of an icon share a corner.
    void swollen(std::span<const Vec2> p, Color col) const {
        Color c = tone(col);
        fill_poly(p, c);
        if (grow <= 0.0f) return;
        for (size_t k = 0; k < p.size(); ++k) {
            ls::line(p[k], p[(k + 1) % p.size()], grow * 2, c);
            ls::disc(g, p[k], grow, c);
        }
    }
    void disc(Vec2 p, float r, Color c) const { ls::disc(g, p, r + grow, tone(c)); }
    void ellipse(Vec2 p, float rx, float ry, Color c) const { ls::ellipse(g, p, rx + grow, ry + grow, tone(c)); }
    void tri(Vec2 a, Vec2 b, Vec2 c, Color col) const { swollen(std::array{a, b, c}, col); }
    void quad(Vec2 a, Vec2 b, Vec2 c, Vec2 d, Color col) const { swollen(std::array{a, b, c, d}, col); }
    void line(Vec2 a, Vec2 b, float w, Color c) const {
        Vec2 d = (b - a).normalized(), n{-d.y * w * 0.5f, d.x * w * 0.5f};
        quad(a + n, b + n, b - n, a - n, c);
    }
    void ring(Vec2 c, float r0, float r1, float a0, float a1, Color col) const {
        // Swelling an open arc also lengthens it, so its ends keep their outline.
        float extra = a1 - a0 >= 360.0f ? 0.0f : grow / ((r0 + r1) * 0.5f) * RAD2DEG;
        soft_ring(c, std::max(0.0f, r0 - grow), r1 + grow, a0 - extra, a1 + extra, tone(col));
    }
    void dome(Vec2 c, float r, Color col) const {
        std::array<Vec2, 17> p{};
        for (int k = 0; k < 17; ++k) p[static_cast<size_t>(k)] = c + polar(PI + PI * fi(k) / 16, r);
        swollen(p, col);
    }
    void poly(Vec2 c, int n, float r, float turn, Color col) const {
        std::array<Vec2, 12> p{};
        for (int k = 0; k < n; ++k) p[static_cast<size_t>(k)] = c + polar(turn * DEG2RAD + fi(k) * 2 * PI / fi(n), r);
        swollen(std::span(p).first(static_cast<size_t>(n)), col);
    }
    void star(Vec2 c, float r, Color col) const {
        star5(c, r, tone(col));
        if (grow <= 0.0f) return;
        std::array<Vec2, 10> p{};
        for (int k = 0; k < 10; ++k)
            p[static_cast<size_t>(k)] = c + polar(-PI / 2 + fi(k) * PI / 5, k % 2 ? r * 0.45f : r);
        for (size_t k = 0; k < p.size(); ++k) {
            ls::line(p[k], p[(k + 1) % p.size()], grow * 2, tone(col));
            ls::disc(g, p[k], grow, tone(col));
        }
    }
    void box(Rectangle r, float round, Color col) const {
        float k = std::min(r.width, r.height) * 0.5f * std::min(round, 1.0f) + grow;
        r = inset(r, -grow);
        Color c = tone(col);
        DrawRectangleRec({r.x + k, r.y, r.width - 2 * k, r.height}, c);
        DrawRectangleRec({r.x, r.y + k, r.width, r.height - 2 * k}, c);
        if (k < 0.5f) return;
        for (float x : {r.x + k, r.x + r.width - k})
            for (float y : {r.y + k, r.y + r.height - k}) ls::disc(g, {x, y}, k, c);
    }
};

void paint_icon(const Brush& b, Icon i, Vec2 c, float r, Color t, float time) {
    Color d = with_alpha(darken(t, 0.55f), 1.0f);
    auto P = [&](float x, float y) { return c + Vec2{x * r, y * r}; };
    auto L = [&](float x0, float y0, float x1, float y1, float w, Color col) {
        b.line(P(x0, y0), P(x1, y1), w * r, col);
    };
    auto T = [&](float x0, float y0, float x1, float y1, float x2, float y2, Color col) {
        b.tri(P(x0, y0), P(x1, y1), P(x2, y2), col);
    };
    auto B = [&](float x, float y, float w, float h, float round, Color col) {
        b.box({c.x + x * r, c.y + y * r, w * r, h * r}, round, col);
    };
    switch (i) {
    case Icon::None:
        break;
    case Icon::Sword:
        for (float s : {-1.0f, 1.0f}) {
            L(-s * 0.62f, 0.62f, s * 0.5f, -0.56f, 0.24f, t);
            T(s * 0.42f, -0.68f, s * 0.64f, -0.46f, s * 0.86f, -0.92f, t);
            L(-s * 0.72f, 0.24f, -s * 0.26f, 0.7f, 0.17f, d);
            b.disc(P(-s * 0.76f, 0.78f), r * 0.14f, t);
        }
        break;
    case Icon::Shield: {
        // Two halves that meet on a ridge, the left one catching the light.
        std::array<Vec2, 5> rim{P(0, -0.92f), P(0.78f, -0.64f), P(0.72f, 0.14f), P(0.42f, 0.6f), P(0, 0.92f)};
        for (size_t k = 0; k + 1 < rim.size(); ++k) {
            Vec2 q = rim[k], w = rim[k + 1];
            b.tri(P(0, 0), q, w, darken(t, 0.2f));
            b.tri(P(0, 0), {2 * c.x - q.x, q.y}, {2 * c.x - w.x, w.y}, t);
        }
        L(0, -0.5f, 0, 0.42f, 0.2f, d);
        L(-0.36f, -0.16f, 0.36f, -0.16f, 0.2f, d);
        break;
    }
    case Icon::Tree:
        L(0, 0.92f, 0, -0.5f, 0.2f, d);
        for (auto [x, y] : {std::array{-0.6f, 0.12f}, std::array{0.6f, 0.12f}}) L(0, y + 0.44f, x, y, 0.15f, d);
        for (auto [x, y, q] :
             {std::array{-0.6f, 0.08f, 0.27f}, std::array{0.6f, 0.08f, 0.27f}, std::array{-0.4f, -0.44f, 0.3f},
              std::array{0.4f, -0.44f, 0.3f}, std::array{0.0f, -0.68f, 0.32f}})
            b.disc(P(x, y), r * q, t);
        break;
    case Icon::Hero:
        // Caped hero: wide shoulders, a mask, and a star on the chest.
        b.quad(P(-0.5f, 0.1f), P(0.5f, 0.1f), P(0.96f, 0.9f), P(-0.96f, 0.9f), Color{222, 66, 58, 255});
        b.dome(P(0, 0.9f), r * 0.68f, t);
        b.star(P(0, 0.62f), r * 0.24f, d);
        b.disc(P(0, -0.38f), r * 0.5f, t);
        B(-0.48f, -0.54f, 0.96f, 0.28f, 0.9f, d);
        for (float q : {-0.2f, 0.2f}) b.disc(P(q, -0.4f), r * 0.09f, WHITE);
        break;
    case Icon::Map:
        b.quad(P(-0.9f, -0.6f), P(-0.3f, -0.8f), P(-0.3f, 0.62f), P(-0.9f, 0.82f), t);
        b.quad(P(-0.3f, -0.8f), P(0.3f, -0.6f), P(0.3f, 0.82f), P(-0.3f, 0.62f), brighten(t, 0.25f));
        b.quad(P(0.3f, -0.6f), P(0.9f, -0.8f), P(0.9f, 0.62f), P(0.3f, 0.82f), t);
        L(-0.62f, 0.4f, -0.1f, 0.02f, 0.11f, d);
        L(-0.1f, 0.02f, 0.44f, 0.14f, 0.11f, d);
        L(0.36f, -0.4f, 0.72f, -0.1f, 0.13f, Color{220, 60, 50, 255});
        L(0.72f, -0.4f, 0.36f, -0.1f, 0.13f, Color{220, 60, 50, 255});
        break;
    case Icon::Squad:
        for (float s : {-1.0f, 1.0f, 0.0f}) {
            float k = s == 0.0f ? 1.0f : 0.78f, y = s == 0.0f ? 0.14f : -0.1f;
            Color col = s == 0.0f ? t : d;
            b.disc(P(s * 0.56f, y - 0.42f * k), r * 0.34f * k, col);
            b.dome(P(s * 0.56f, y + 0.7f * k), r * 0.56f * k, col);
            b.dome(P(s * 0.56f, y - 0.44f * k), r * 0.42f * k, brighten(col, 0.24f));
        }
        break;
    case Icon::Relic:
        b.poly(c, 6, r * 0.94f, 30, t);
        b.poly(c, 6, r * 0.68f, 30, d);
        b.quad(P(0, -0.46f), P(0.32f, 0), P(0, 0.46f), P(-0.32f, 0), brighten(t, 0.35f));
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
        for (int k = 0; k < 8; ++k) b.line(c, c + polar(fi(k) * PI / 4, r * 0.95f), r * 0.32f, t);
        b.disc(c, r * 0.7f, t);
        b.disc(c, r * 0.3f, d);
        break;
    case Icon::Sound:
    case Icon::SoundOff:
        B(-0.86f, -0.28f, 0.5f, 0.56f, 0.1f, t);
        b.quad(P(-0.5f, -0.28f), P(0.02f, -0.74f), P(0.02f, 0.74f), P(-0.5f, 0.28f), t);
        if (i == Icon::Sound) {
            for (float q : {0.44f, 0.76f}) b.ring(P(-0.02f, 0), (q - 0.13f) * r, q * r, -46, 46, t);
        } else {
            L(0.28f, -0.3f, 0.84f, 0.3f, 0.17f, Color{235, 80, 70, 255});
            L(0.84f, -0.3f, 0.28f, 0.3f, 0.17f, Color{235, 80, 70, 255});
        }
        break;
    case Icon::Note:
    case Icon::NoteOff:
        L(-0.3f, 0.52f, -0.3f, -0.62f, 0.15f, t);
        L(0.56f, 0.34f, 0.56f, -0.8f, 0.15f, t);
        b.quad(P(-0.37f, -0.72f), P(0.63f, -0.94f), P(0.63f, -0.6f), P(-0.37f, -0.38f), t);
        b.ellipse(P(-0.5f, 0.56f), r * 0.29f, r * 0.22f, t);
        b.ellipse(P(0.36f, 0.38f), r * 0.29f, r * 0.22f, t);
        if (i == Icon::NoteOff) L(-0.84f, 0.84f, 0.84f, -0.84f, 0.17f, Color{235, 80, 70, 255});
        break;
    case Icon::Skull:
        b.disc(P(0, -0.16f), r * 0.76f, t);
        B(-0.42f, 0.32f, 0.84f, 0.52f, 0.24f, t);
        for (float s : {-1.0f, 1.0f}) b.disc(P(s * 0.3f, -0.08f), r * 0.22f, d);
        T(-0.1f, 0.3f, 0.1f, 0.3f, 0, 0.08f, d);
        for (int k = -1; k <= 1; ++k) L(fi(k) * 0.2f, 0.5f, fi(k) * 0.2f, 0.82f, 0.07f, d);
        break;
    case Icon::Star:
        b.star(P(0, 0.06f), r, t);
        b.star(P(0, 0.06f), r * 0.6f, brighten(t, 0.4f));
        break;
    case Icon::Gem:
        b.quad(P(-0.9f, -0.22f), P(-0.46f, -0.76f), P(-0.3f, -0.76f), P(-0.36f, -0.22f), t);
        b.quad(P(-0.36f, -0.22f), P(-0.3f, -0.76f), P(0.3f, -0.76f), P(0.36f, -0.22f), brighten(t, 0.55f));
        b.quad(P(0.36f, -0.22f), P(0.3f, -0.76f), P(0.46f, -0.76f), P(0.9f, -0.22f), darken(t, 0.12f));
        T(-0.9f, -0.22f, -0.36f, -0.22f, 0, 0.9f, darken(t, 0.16f));
        T(-0.36f, -0.22f, 0.36f, -0.22f, 0, 0.9f, brighten(t, 0.25f));
        T(0.36f, -0.22f, 0.9f, -0.22f, 0, 0.9f, darken(t, 0.36f));
        break;
    case Icon::Coin:
        b.disc(c, r * 0.92f, Color{150, 96, 20, 255});
        b.disc(c, r * 0.78f, Color{255, 204, 62, 255});
        b.disc(c, r * 0.56f, Color{226, 158, 36, 255});
        b.star(P(0, 0.04f), r * 0.44f, Color{255, 240, 170, 255});
        break;
    case Icon::Hammer:
        L(-0.7f, 0.86f, 0.26f, -0.26f, 0.22f, Color{186, 122, 66, 255});
        b.quad(P(-0.34f, -0.48f), P(0.2f, -0.98f), P(0.94f, -0.18f), P(0.4f, 0.32f), t);
        b.quad(P(-0.34f, -0.48f), P(0.2f, -0.98f), P(0.36f, -0.81f), P(-0.18f, -0.31f), d);
        b.quad(P(0.24f, 0.15f), P(0.78f, -0.35f), P(0.94f, -0.18f), P(0.4f, 0.32f), d);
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
    case Icon::Retry: {
        b.ring(c, r * 0.5f, r * 0.8f, 20, 300, t);
        Vec2 at = c + polar(300 * DEG2RAD, r * 0.65f), out = polar(300 * DEG2RAD, r * 0.46f),
             on = polar(30 * DEG2RAD, r * 0.62f);
        b.tri(at + out, at - out, at + on, t);
        break;
    }
    case Icon::Lock:
        b.ring(P(0, -0.22f), r * 0.32f, r * 0.52f, 180, 360, t);
        for (float s : {-1.0f, 1.0f}) L(s * 0.42f, -0.24f, s * 0.42f, 0.06f, 0.2f, t);
        B(-0.68f, 0, 1.36f, 0.88f, 0.2f, t);
        b.disc(P(0, 0.36f), r * 0.15f, d);
        L(0, 0.4f, 0, 0.64f, 0.12f, d);
        break;
    case Icon::Crown:
        T(-0.88f, 0.42f, 0.06f, 0.42f, -0.84f, -0.56f, t);
        T(-0.06f, 0.42f, 0.88f, 0.42f, 0.84f, -0.56f, t);
        T(-0.6f, 0.42f, 0.6f, 0.42f, 0, -0.84f, t);
        B(-0.88f, 0.36f, 1.76f, 0.36f, 0.2f, brighten(t, 0.2f));
        for (float x : {-0.84f, 0.0f, 0.84f}) b.disc(P(x, x == 0.0f ? -0.84f : -0.56f), r * 0.13f, brighten(t, 0.45f));
        break;
    case Icon::Flame: {
        float w = std::sin(time * 9.0f) * 0.08f;
        Color core{255, 232, 130, 255};
        b.quad(P(-0.58f, 0.22f), P(0.58f, 0.22f), P(0.36f, -0.32f), P(0.1f + w, -1.0f), t);
        b.tri(P(-0.6f, 0.36f), P(0.1f, 0.2f), P(-0.5f - w, -0.52f), t);
        b.tri(P(-0.58f, 0.22f), P(0.36f, -0.2f), P(0.1f + w, -1.0f), t);
        b.disc(P(0, 0.34f), r * 0.6f, t);
        T(-0.27f, 0.42f, 0.27f, 0.42f, w, -0.3f, core);
        b.disc(P(0, 0.48f), r * 0.29f, core);
        break;
    }
    case Icon::Infinity:
        for (float s : {-1.0f, 1.0f}) b.ring(P(s * 0.5f, 0), r * 0.3f, r * 0.5f, 0, 360, t);
        break;
    case Icon::Calendar:
        B(-0.76f, -0.64f, 1.52f, 1.44f, 0.16f, t);
        B(-0.76f, -0.64f, 1.52f, 0.46f, 0.2f, Color{214, 62, 58, 255});
        for (float x : {-0.38f, 0.38f}) L(x, -0.9f, x, -0.42f, 0.16f, d);
        b.star(P(0, 0.34f), r * 0.4f, d);
        break;
    case Icon::Bullet:
        for (int k = -1; k <= 1; ++k) {
            float x = fi(k) * 0.52f, y = k == 0 ? -0.12f : 0.12f;
            B(x - 0.19f, y - 0.2f, 0.38f, 0.94f, 0.14f, d);
            b.disc(P(x, y - 0.24f), r * 0.2f, t);
            T(x - 0.2f, y - 0.24f, x + 0.2f, y - 0.24f, x, y - 0.78f, t);
        }
        break;
    case Icon::Target:
        b.ring(c, r * 0.54f, r * 0.72f, 0, 360, t);
        for (int k = 0; k < 4; ++k)
            b.line(c + polar(fi(k) * PI / 2, r * 0.36f), c + polar(fi(k) * PI / 2, r * 0.98f), r * 0.16f, t);
        b.disc(c, r * 0.15f, t);
        break;
    case Icon::Clock:
        b.disc(c, r * 0.88f, t);
        b.disc(c, r * 0.68f, d);
        L(0, 0, 0, -0.46f, 0.14f, t);
        L(0, 0, 0.32f, 0.16f, 0.14f, t);
        break;
    case Icon::Heart:
        for (float s : {-1.0f, 1.0f}) b.disc(P(s * 0.38f, -0.24f), r * 0.46f, t);
        T(-0.79f, 0.0f, 0.79f, 0.0f, 0, 0.84f, t);
        b.disc(P(-0.4f, -0.34f), r * 0.14f, brighten(t, 0.6f));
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
        b.disc(P(-0.22f, 0.54f), r * 0.15f, t);
        break;
    case Icon::Dice:
        b.quad(P(0, -0.92f), P(0.84f, -0.44f), P(0, 0.04f), P(-0.84f, -0.44f), brighten(t, 0.3f));
        b.quad(P(-0.84f, -0.4f), P(0, 0.08f), P(0, 0.96f), P(-0.84f, 0.48f), t);
        b.quad(P(0.84f, -0.4f), P(0, 0.08f), P(0, 0.96f), P(0.84f, 0.48f), darken(t, 0.25f));
        b.disc(P(0, -0.44f), r * 0.13f, d);
        for (float k : {-0.18f, 0.22f}) b.disc(P(-0.42f + k * 0.8f, 0.28f + k), r * 0.1f, d);
        for (float k : {-1.0f, 0.0f, 1.0f}) b.disc(P(0.42f + k * 0.2f, 0.26f - k * 0.26f), r * 0.09f, d);
        break;
    case Icon::Line:
        for (int k = -1; k <= 1; ++k) {
            b.disc(P(fi(k) * 0.62f, -0.28f), r * 0.24f, t);
            b.disc(P(fi(k) * 0.62f, 0.38f), r * 0.24f, d);
        }
        break;
    case Icon::Wedge:
        b.disc(P(0, -0.62f), r * 0.24f, t);
        for (float s : {-1.0f, 1.0f}) {
            b.disc(P(s * 0.38f, 0), r * 0.24f, t);
            b.disc(P(s * 0.76f, 0.62f), r * 0.24f, d);
        }
        b.disc(P(0, 0.58f), r * 0.24f, d);
        break;
    case Icon::Guard:
        for (int k = -1; k <= 1; ++k) b.dome(P(fi(k) * 0.58f, -0.02f), r * 0.27f, t);
        for (int row = 0; row < 2; ++row)
            for (int k = 0; k < 3 - row; ++k)
                B(-0.94f + fi(k) * 0.64f + fi(row) * 0.32f, 0.46f - fi(row) * 0.4f, 0.6f, 0.36f, 0.6f,
                  row ? brighten(d, 0.12f) : d);
        break;
    case Icon::Flag:
        L(-0.52f, 0.92f, -0.52f, -0.9f, 0.16f, d);
        for (int k = 0; k < 4; ++k) {
            float x0 = -0.44f + fi(k) * 0.32f, y0 = std::sin(time * 5 + fi(k)) * 0.06f,
                  y1 = std::sin(time * 5 + fi(k + 1)) * 0.06f;
            b.quad(P(x0, -0.84f + y0), P(x0 + 0.33f, -0.84f + y1), P(x0 + 0.33f, 0.02f + y1), P(x0, 0.02f + y0), t);
        }
        break;
    case Icon::Seal:
        for (int k = 0; k < 12; ++k) b.disc(c + polar(fi(k) * PI / 6, r * 0.74f), r * 0.24f, d);
        b.disc(c, r * 0.8f, t);
        b.disc(c, r * 0.58f, d);
        L(-0.24f, 0.28f, 0.24f, -0.34f, 0.16f, brighten(t, 0.4f));
        L(0.24f, 0.28f, -0.24f, -0.34f, 0.16f, brighten(t, 0.4f));
        break;
    case Icon::Turret:
        L(-0.06f, 0.1f, 0.72f, -0.56f, 0.34f, t);
        L(0.52f, -0.62f, 0.86f, -0.24f, 0.24f, d);
        b.dome(P(-0.14f, 0.44f), r * 0.6f, t);
        b.disc(P(-0.14f, 0.14f), r * 0.17f, d);
        b.quad(P(-0.72f, 0.4f), P(0.44f, 0.4f), P(0.66f, 0.86f), P(-0.94f, 0.86f), d);
        break;
    case Icon::Close:
        L(-0.6f, -0.6f, 0.6f, 0.6f, 0.34f, t);
        L(0.6f, -0.6f, -0.6f, 0.6f, 0.34f, t);
        break;
    }
}

} // namespace

namespace {
void ink_icon(const Gfx& g, Icon i, Vec2 c, float r, Color t, float time) {
    // Faint icons stay a single wash; stacking passes would show through.
    if (t.a > 150) {
        Brush ink{g, Brush::Pass::Ink, std::clamp(r * 0.15f, 1.3f, 5.0f)};
        paint_icon(ink, i, c, r, t, time);
        paint_icon(ink, i, c + Vec2{0, r * 0.1f}, r, t, time);
        paint_icon({g, Brush::Pass::Under}, i, c + Vec2{0, r * 0.1f}, r, t, time);
    }
    paint_icon({g, Brush::Pass::Face}, i, c, r, t, time);
}
} // namespace

void icon(const Gfx& g, Icon i, Vec2 c, float r, Color t, float time) {
    if (i == Icon::None) return;
    if (r <= 40.0f) {
        // Icons that throb share one painting, a size step up from what is asked for.
        float size = std::ceil(r / 4.0f) * 4.0f;
        int frame = i == Icon::Flame || i == Icon::Flag ? static_cast<int>(time * 10.0f) % 12 : 0;
        const auto* s =
            sprites().get(sprite_key(1, i, key_color(t), size, frame), size * 1.34f, [&g, i, size, t, frame](Vec2 at) {
                ink_icon(g, i, at, size, t, static_cast<float>(frame) * 0.1f);
                return SpriteCache::Mark{};
            });
        if (s) {
            sprites().stamp(*s, c, r / size);
            return;
        }
    }
    ink_icon(g, i, c, r, t, time);
}

void plate(const Gfx& g, Rectangle r, Color fill, Color rim, float cut, bool rivets) {
    cut_plate({r.x + 2, r.y + 9, r.width, r.height}, cut, Color{0, 0, 0, 120});
    cut_plate(r, cut, INK);
    cut_plate(inset(r, 3), cut - 1, darken(rim, 0.42f));
    cut_plate({r.x + 3, r.y + 3, r.width - 6, r.height - 9}, cut - 1, rim);
    cut_plate(inset(r, 7), cut - 3, INK);
    Rectangle in = inset(r, 9);
    cut_plate(in, cut - 4, fill);
    // Light from above, shade below.
    cut_wash(in, cut - 4, 0, in.height * 0.5f, with_alpha(WHITE, 0.1f), with_alpha(WHITE, 0.0f));
    cut_wash(in, cut - 4, in.height * 0.55f, in.height, with_alpha(BLACK, 0.0f), with_alpha(BLACK, 0.27f));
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

// The nameplate: enamel in a brass mount, a stud at each point. Without ends it is the band
// that crosses a card, held between two brass wires.
void ribbon(const Gfx& g, Vec2 c, float w, float h, Color cloth, std::string_view label, float size, bool ends) {
    if (w < 8.0f || h < 8.0f) return;
    Color top = brighten(cloth, 0.2f), low = darken(cloth, 0.34f);
    if (!ends) {
        float x = c.x - w * 0.5f, y = c.y - h * 0.5f, wire = std::max(1.5f, h * 0.06f);
        DrawRectangleRec({x, y - wire * 2, w, h + wire * 4}, INK);
        DrawRectangleRec({x, y - wire, w, wire}, BRASS_HI);
        DrawRectangleRec({x, y + h, w, wire}, BRASS);
        DrawRectangleGradientEx({x, y + wire, w, h - wire * 2}, top, low, low, top);
        text_fit(g, label, {c.x, c.y + 1}, size, w - 20, WHITE);
        return;
    }
    float tip = h * 0.36f, rim = std::clamp(h * 0.075f, 3.0f, 6.0f);
    spear(c + Vec2{0, h * 0.12f}, w, h + rim, tip + rim, Color{0, 0, 0, 120}, Color{0, 0, 0, 120});
    spear(c, w + 4, h + 4, tip + 4, INK, INK);
    spear(c, w, h, tip, BRASS_HI, BRASS_LO);
    spear(c, w - rim, h - rim * 2, tip - rim * 0.4f, INK, INK);
    spear(c, w - rim * 1.7f, h - rim * 2 - 4, tip - rim * 0.8f, top, low);
    // A thin inner line, as if engraved, keeps wide plates from looking empty.
    float ix = w * 0.5f - rim * 2, iy = h * 0.5f - rim * 2 - 3;
    if (h > 40.0f) {
        for (float s : {-1.0f, 1.0f})
            line({c.x - ix, c.y + s * iy}, {c.x + ix, c.y + s * iy}, 1.5f, with_alpha(BRASS_HI, 0.4f));
    }
    for (float s : {-1.0f, 1.0f})
        stud({c.x + s * (w * 0.5f + tip), c.y}, std::clamp(h * 0.19f, 6.0f, 14.0f), brighten(cloth, 0.3f));
    text_fit(g, label, {c.x, c.y + 1}, size, w - 16, WHITE);
}

void gauge(const Gfx&, Rectangle r, float k, Color fill, float ghost) {
    k = std::clamp(k, 0.0f, 1.0f);
    float cut = std::min(8.0f, r.height * 0.42f);
    cut_plate({r.x - 4, r.y - 4, r.width + 8, r.height + 8}, cut + 3, INK);
    cut_plate({r.x - 2.5f, r.y - 2.5f, r.width + 5, r.height + 5}, cut + 2, darken(BRASS, 0.35f));
    cut_plate(r, cut, Color{18, 14, 26, 255});
    // The fill is cut like its groove, so it never pokes out at either end.
    Rectangle in = inset(r, 2);
    float ic = std::max(1.0f, cut - 1);
    auto fill_to = [&](float w, float y0, float y1, Color c) {
        // Rows only differ within the cut corners; the middle goes down in one piece.
        for (float y = y0; y < y1;) {
            float side = std::max({0.0f, ic - y, y + 1.0f - (in.height - ic)});
            float h = side > 0.0f ? std::min(1.0f, y1 - y) : std::min(y1, std::floor(in.height - ic)) - y;
            h = std::max(h, std::min(1.0f, y1 - y));
            float x1 = std::min(w, in.width - side);
            if (x1 > side) DrawRectangleRec({in.x + side, in.y + y, x1 - side, h}, c);
            y += h;
        }
    };
    if (ghost > k) fill_to(in.width * std::min(1.0f, ghost), 0, in.height, Color{178, 164, 146, 255});
    if (k <= 0.0f) return;
    float w = std::max(4.0f, in.width * k), h = in.height;
    float hi = std::round(h * 0.36f), lo = std::round(h * 0.76f);
    fill_to(w, 0, hi, brighten(fill, 0.42f));
    fill_to(w, hi, lo, fill);
    fill_to(w, lo, h, darken(fill, 0.28f));
    if (k < 0.995f && w > ic + 4) DrawRectangleRec({in.x + w - 3, in.y + 1, 3, h - 2}, brighten(fill, 0.75f));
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

void chip_row(const Gfx& g, Vec2 c, std::span<const ChipSpec> chips, float size, float gap) {
    float total = -gap;
    for (const auto& s : chips) total += chip_width(g, s.value, size) + gap;
    float x = c.x - total * 0.5f;
    for (const auto& s : chips) {
        chip(g, {x, c.y}, s.i, s.value, s.tint, size);
        x += chip_width(g, s.value, size) + gap;
    }
}

void text_left(const Gfx& g, std::string_view s, Vec2 p, float size, float max_width, Color c, bool outline) {
    float w = text_width(g, s, size);
    if (w > max_width) size *= max_width / w;
    text(g, s, p, size, c, Align::Left, outline);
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
    // Hints keep to the left; the right shoulder belongs to alert badges.
    key_hint(game, {c.x - r * 0.74f, c.y - r * 0.8f}, key);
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
    Rectangle in = inset(b, 7);
    cut_wash(in, cut - 3, 0, in.height * 0.5f, with_alpha(WHITE, 0.3f), with_alpha(WHITE, 0.08f));
    cut_wash(in, cut - 3, in.height * 0.72f, in.height, with_alpha(BLACK, 0.0f), with_alpha(BLACK, 0.16f));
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
