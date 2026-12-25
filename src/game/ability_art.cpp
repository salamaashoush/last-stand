#include "game/ability_art.hpp"
#include "game/pen.hpp"
#include "game/sim.hpp"

namespace ls {

namespace {

float fi(int i) {
    return static_cast<float>(i);
}
unsigned char byte(float v) {
    return static_cast<unsigned char>(std::clamp(v, 0.0f, 255.0f));
}

void saw(const Gfx& g, Vec2 p, float r, float time, bool golden) {
    Color steel = golden ? Color{255, 204, 84, 255} : Color{196, 204, 222, 255};
    Color ink{26, 24, 34, 255};
    float rot = time * 15.0f;
    ellipse(g, p + Vec2{0, r * 1.1f}, r * 0.9f, r * 0.26f, Color{0, 0, 0, 90});
    for (int k = 0; k < 5; ++k) {
        float a = rot - 0.5f - fi(k) * 0.16f;
        glow(g, p + Vec2{std::cos(a), std::sin(a)} * r, r * 0.5f,
             with_alpha(golden ? Color{255, 190, 60, 255} : Color{150, 200, 255, 255}, 0.4f - fi(k) * 0.07f));
    }
    constexpr int TEETH = 12;
    for (int pass = 0; pass < 2; ++pass)
        for (int k = 0; k < TEETH; ++k) {
            float a = rot + fi(k) * 2 * PI / TEETH, o = pass == 0 ? 3.0f : 0.0f;
            Vec2 d{std::cos(a), std::sin(a)}, n{-d.y, d.x}, l{std::cos(a + 0.42f), std::sin(a + 0.42f)};
            fill_tri(p + d * (r * 0.72f) - n * (r * 0.2f + o), p + d * (r * 0.72f) + n * (r * 0.2f + o),
                     p + l * (r * 1.12f + o), pass == 0 ? ink : steel);
        }
    disc(g, p, r * 0.8f + 2, ink);
    disc(g, p, r * 0.8f, steel);
    disc(g, p, r * 0.62f, darken(steel, 0.22f));
    for (int k = 0; k < 3; ++k) {
        float a = rot + fi(k) * 2.094f;
        line(p + Vec2{std::cos(a), std::sin(a)} * (r * 0.2f),
             p + Vec2{std::cos(a + 0.7f), std::sin(a + 0.7f)} * (r * 0.58f), r * 0.09f, brighten(steel, 0.4f));
    }
    // The drone that carries it.
    disc(g, p, r * 0.32f, ink);
    disc(g, p, r * 0.26f, Color{70, 74, 96, 255});
    glow(g, p, r * 0.5f, golden ? Color{255, 120, 40, 200} : Color{80, 220, 255, 200});
    disc(g, p, r * 0.1f, WHITE);
}

void wolf(const Gfx& g, const Wolf& w, float time) {
    float s = w.alpha ? 1.4f : 1.05f;
    float fade = std::min(1.0f, w.life / 0.6f);
    Color body = w.alpha ? Color{255, 206, 92, 255} : Color{132, 196, 255, 255};
    Color core = w.alpha ? Color{255, 248, 206, 255} : Color{226, 246, 255, 255};
    Color ink = w.alpha ? Color{120, 66, 14, 255} : Color{28, 62, 120, 255};
    Vec2 d = w.vel.length() > 20.0f ? w.vel.normalized() : Vec2{0, -1};
    Vec2 n{-d.y, d.x};
    auto at = [&](float f, float side) { return w.pos + d * (f * s) + n * (side * s); };
    glow(g, w.pos, 46 * s, with_alpha(body, 0.45f * fade));
    for (int k = 1; k <= 4; ++k)
        ellipse(g, at(-18.0f - fi(k) * 11.0f, std::sin(time * 11.0f + fi(k)) * 5.0f), (11 - fi(k) * 2) * s,
                (8 - fi(k)) * s, with_alpha(body, (0.42f - fi(k) * 0.08f) * fade));
    for (int k = 0; k < 4; ++k) {
        bool front = k < 2;
        float side = k % 2 ? 1.0f : -1.0f;
        float swing = std::sin(w.gait + (front ? 0.0f : 2.4f) + (k % 2 ? 0.6f : 0.0f)) * 11.0f;
        line(at(front ? 11.0f : -11.0f, side * 6.0f), at((front ? 15.0f : -13.0f) + swing, side * 9.0f), 7 * s,
             with_alpha(ink, fade));
        line(at(front ? 11.0f : -11.0f, side * 6.0f), at((front ? 15.0f : -13.0f) + swing, side * 9.0f), 4 * s,
             with_alpha(body, fade));
    }
    Vec2 t = at(-17, 0), e = at(-38, std::sin(w.gait * 0.6f) * 9.0f);
    line(t, e, 11 * s, with_alpha(ink, fade));
    line(t, e, 7 * s, with_alpha(body, fade));
    for (int pass = 0; pass < 2; ++pass) {
        float o = pass == 0 ? 2.2f : 0.0f;
        Color c = with_alpha(pass == 0 ? ink : body, fade);
        for (int k = 0; k < 6; ++k) disc(g, at(-16.0f + fi(k) * 5.6f, 0), (8.6f + (k > 2 ? 1.6f : 0.0f)) * s + o, c);
        disc(g, at(22, 0), 9.6f * s + o, c);
        fill_tri(at(26, -6.5f - o), at(26, 6.5f + o), at(42 + o, 0), c);
        for (float q : {-1.0f, 1.0f}) fill_tri(at(23, q * (3 - o)), at(17, q * (10 + o)), at(9 - o, q * (13 + o)), c);
    }
    line(at(-14, 0), at(15, 0), 5 * s, with_alpha(core, 0.8f * fade));
    for (float q : {-1.0f, 1.0f}) {
        glow(g, at(27, q * 4), 8 * s, with_alpha(core, fade));
        disc(g, at(27, q * 4), 1.9f * s, with_alpha(WHITE, fade));
    }
}

} // namespace

void draw_abilities_ground(const Gfx& g, const Run& run, float time) {
    const auto& a = run.abil;
    bool doom = run.stats.level_of(CardId::Doomfield) > 0;
    bool hole = run.stats.level_of(CardId::BlackHole) > 0;
    for (const auto& m : a.mines) {
        float drop = m.arm > 0.0f ? m.arm / 0.6f : 0.0f;
        Vec2 p = m.pos + Vec2{0, -90.0f * drop * drop};
        bool lit = std::sin(time * 7.0f + m.seed) > 0.2f;
        Color c = doom ? Color{180, 66, 60, 255} : Color{96, 102, 86, 255};
        ellipse(g, m.pos + Vec2{0, 6}, 17, 7, Color{0, 0, 0, 100});
        for (int k = 0; k < 6; ++k) {
            float ang = fi(k) * PI / 3 + m.seed;
            disc(g, p + Vec2{std::cos(ang) * 15.0f, std::sin(ang) * 11.0f}, 4.2f, Color{26, 24, 30, 255});
            disc(g, p + Vec2{std::cos(ang) * 15.0f, std::sin(ang) * 11.0f - 0.6f}, 2.8f, Color{176, 180, 190, 255});
        }
        ellipse(g, p, 14, 11, Color{26, 24, 30, 255});
        ellipse(g, p + Vec2{0, -1}, 12, 9, c);
        ellipse(g, p + Vec2{-3, -4}, 5, 2.6f, with_alpha(WHITE, 0.35f));
        if (lit) glow(g, p, 24, Color{255, 60, 40, 170});
        disc(g, p, 3.4f, lit ? Color{255, 110, 80, 255} : Color{90, 24, 24, 255});
    }
    for (const auto& w : a.wells) {
        float open = std::min(1.0f, w.t * 4.0f) * std::min(1.0f, (2.6f - w.t) * 5.0f);
        glow(g, w.pos, w.radius * 1.1f * open, Color{70, 20, 130, 170});
        for (int arm = 0; arm < 5; ++arm)
            for (int k = 0; k < 14; ++k) {
                float u = fi(k) / 14.0f;
                float ang = fi(arm) * 1.2566f - time * 5.0f + u * 3.2f;
                float r = w.radius * open * (1.0f - u * 0.86f);
                Vec2 p = w.pos + Vec2{std::cos(ang) * r, std::sin(ang) * r * 0.78f};
                disc(g, p, 7.0f * (1 - u) + 1.5f,
                     with_alpha(hole ? mix(Color{255, 120, 60, 255}, Color{255, 230, 170, 255}, u)
                                     : mix(Color{120, 60, 240, 255}, Color{220, 180, 255, 255}, u),
                                0.75f * open));
            }
        disc(g, w.pos, w.radius * 0.24f * open, Color{6, 0, 16, 255});
        ring(g, w.pos, w.radius * 0.26f * open, hole ? Color{255, 210, 140, 255} : Color{200, 150, 255, 255});
    }
    for (const auto& r : a.rocks) {
        if (r.t < 0.0f) continue;
        float k = r.t / 0.75f;
        ellipse(g, r.target, r.radius * (0.3f + 0.5f * k), r.radius * (0.2f + 0.34f * k),
                Color{0, 0, 0, byte(120 * k)});
        ellipse(g, r.target, r.radius * 0.8f * k, r.radius * 0.54f * k, Color{255, 90, 30, 60});
    }
}

void draw_abilities_air(const Gfx& g, const Run& run, float time) {
    const auto& a = run.abil;
    bool star = run.stats.level_of(CardId::WinterStar) > 0;
    for (const auto& w : a.wolves) wolf(g, w, time);
    int saws = saw_count(run);
    for (int k = 0; k < saws; ++k)
        saw(g, saw_position(run, k), 38.0f + 4.0f * static_cast<float>(run.stats.level_of(CardId::SawDrone)), time,
            saws > 1);
    for (const auto& o : a.orbs) {
        float s = (star ? 33.0f : 25.0f) * std::min(1.0f, (5.2f - o.life) * 4.0f);
        ellipse(g, o.pos + Vec2{0, 42}, s, s * 0.3f, Color{0, 40, 90, 80});
        glow(g, o.pos, s * 3.0f, Color{90, 210, 255, 130});
        for (int k = 0; k < (star ? 8 : 6); ++k) {
            float ang = o.spin * 0.8f + fi(k) * 2 * PI / (star ? 8.0f : 6.0f);
            Vec2 d{std::cos(ang), std::sin(ang)}, n{-d.y, d.x};
            fill_tri(o.pos + d * (s * 0.5f) + n * (s * 0.34f), o.pos + d * (s * 0.5f) - n * (s * 0.34f),
                     o.pos + d * (s * 1.75f), Color{40, 110, 180, 255});
            fill_tri(o.pos + d * (s * 0.5f) + n * (s * 0.24f), o.pos + d * (s * 0.5f) - n * (s * 0.24f),
                     o.pos + d * (s * 1.6f), k % 2 ? Color{150, 230, 255, 255} : Color{224, 250, 255, 255});
        }
        disc(g, o.pos, s * 0.86f + 2, Color{30, 90, 160, 255});
        disc(g, o.pos, s * 0.86f, Color{110, 210, 250, 255});
        disc(g, o.pos + Vec2{-s * 0.22f, -s * 0.26f}, s * 0.4f, Color{236, 252, 255, 255});
    }
    for (const auto& r : a.rocks) {
        if (r.t < 0.0f) continue;
        float k = std::clamp(r.t / 0.75f, 0.0f, 1.0f);
        float h = 1.0f - k * k;
        Vec2 p = r.target + Vec2{h * 210.0f, -h * 620.0f};
        Vec2 back = Vec2{0.32f, -0.95f};
        Vec2 side{-back.y, back.x};
        float s = r.radius * 0.36f;
        for (int q = 0; q < 6; ++q)
            glow(g, p + back * (s * (0.9f + fi(q) * 0.95f)) + side * (std::sin(time * 30.0f + fi(q) * 2) * s * 0.3f),
                 s * (1.7f - 0.2f * fi(q)), Color{255, byte(150 - fi(q) * 20), 40, byte(190 - fi(q) * 27)});
        fill_tri(p + side * s, p - side * s, p + back * (s * 5.0f), Color{255, 130, 40, 190});
        fill_tri(p + side * (s * 0.6f), p - side * (s * 0.6f), p + back * (s * 3.2f), Color{255, 226, 120, 220});
        DrawPoly(p.to_raylib(), 7, s + 3, time * 260, Color{40, 18, 14, 255});
        DrawPoly(p.to_raylib(), 7, s, time * 260, Color{120, 62, 44, 255});
        DrawPoly((p - Vec2{s * 0.2f, s * 0.2f}).to_raylib(), 6, s * 0.5f, time * 260, Color{255, 150, 60, 255});
    }
}

} // namespace ls
