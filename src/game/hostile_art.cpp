#include "game/hostile_art.hpp"
#include "core/ui_kit.hpp"
#include "game/emblem.hpp"

namespace ls {

using namespace emblem;

void draw_hostile_mark(const Gfx& g, const HostileShot& s, float time) {
    if (s.delay > 0.0f) return;
    float u = s.progress();
    if (u < 0.25f) return;
    float k = (u - 0.25f) / 0.75f, rx = s.half();
    Vec2 at{s.land_x, SQUAD_Y + 10.0f};
    Color c = mix(hostile_def(s.kind).glow, Color{255, 60, 40, 255}, 0.55f);
    float blink = u > 0.72f ? 0.6f + 0.4f * std::sin(time * 36.0f) : 1.0f;
    ellipse(g, at, rx, rx * 0.42f, with_alpha(c, (0.14f + 0.3f * k) * blink));
    // Closes on the centre as the shot comes down.
    for (int q = 0; q < 4; ++q) {
        float a = static_cast<float>(q) * PI / 2 + PI / 4, out = rx * (1.9f - 0.9f * k);
        Vec2 d{std::cos(a), std::sin(a) * 0.42f};
        line(at + d * out, at + d * (out - 9.0f), 3.5f, with_alpha(brighten(c, 0.4f), 0.35f + 0.65f * k));
    }
}

void draw_hostile(const Gfx& g, const HostileShot& s, float time) {
    if (s.delay > 0.0f) return;
    const auto& def = hostile_def(s.kind);
    float r = def.size * std::min(1.0f, 0.45f + s.t * 3.0f), t = time;
    Vec2 c = s.pos;
    Vec2 d = (s.at(std::min(1.0f, s.progress() + 0.02f)) - s.at(s.progress())).normalized();
    if (d.length_sq() < 0.5f) d = {0, 1};
    Vec2 n{-d.y, d.x};
    Ink ink{g, ui::INK, std::max(1.8f, r * 0.13f)};
    auto at = [&](float along, float side) { return c + d * (along * r) + n * (side * r); };

    // Every shot drags its own light, so none is lost against the horde.
    for (int k = 4; k >= 1; --k)
        glow(g, c - d * (r * 0.62f * static_cast<float>(k)), r * (1.5f - 0.2f * static_cast<float>(k)),
             with_alpha(def.glow, 0.42f - 0.07f * static_cast<float>(k)));
    glow(g, c, r * 2.0f, with_alpha(def.glow, 0.7f));

    switch (s.kind) {
    case HostileKind::Venom: {
        ink.spike(at(-0.2f, 0), at(-1.9f, 0), r * 0.62f, Color{126, 190, 40, 255});
        ink.blob(c, r * 0.86f, r * 0.86f, Color{164, 226, 58, 255});
        disc(g, at(0.1f, 0.24f), r * 0.6f, Color{112, 176, 36, 255});
        disc(g, at(0.12f, -0.1f), r * 0.55f, Color{186, 240, 84, 255});
        for (int k = 0; k < 3; ++k)
            ink.blob(at(-1.2f - 0.45f * static_cast<float>(k), 0.5f * std::sin(t * 9 + static_cast<float>(k) * 2)),
                     r * 0.15f, r * 0.15f, Color{196, 246, 96, 255});
        disc(g, c + Vec2{-r * 0.3f, -r * 0.34f}, r * 0.17f, WHITE);
        break;
    }
    case HostileKind::Fireball:
        for (float q : {-0.55f, 0.55f})
            ink.spike(at(0, q), at(-1.7f + 0.3f * std::sin(t * 21 + q * 5), q * 1.3f), r * 0.32f,
                      Color{226, 62, 30, 255});
        ink.spike(at(0, 0), at(-2.3f + 0.3f * std::sin(t * 17), 0), r * 0.62f, Color{255, 112, 36, 255});
        ink.blob(c, r * 0.88f, r * 0.88f, Color{255, 112, 36, 255});
        fill_tri(at(0, 0.5f), at(0, -0.5f), at(-1.4f, 0), Color{255, 206, 90, 255});
        disc(g, at(0.08f, 0), r * 0.6f, Color{255, 206, 90, 255});
        disc(g, at(0.2f, 0), r * 0.32f, Color{255, 252, 222, 255});
        break;
    case HostileKind::IceShard:
        for (float q : {-1.0f, 1.0f})
            ink.spike(at(-0.5f, q * 0.3f), at(-1.3f, q * 0.95f), r * 0.2f, Color{96, 178, 232, 255});
        ink.plate(at(1.5f, 0), at(-0.1f, 0.62f), at(-1.3f, 0), at(-0.1f, -0.62f), Color{136, 220, 255, 255});
        fill_tri(at(1.5f, 0), at(-0.1f, -0.62f), at(-1.3f, 0), Color{206, 246, 255, 255});
        line(at(1.1f, -0.06f), at(-0.8f, -0.06f), r * 0.1f, WHITE);
        break;
    case HostileKind::Skull: {
        for (float q : {-0.5f, 0.0f, 0.5f})
            ink.spike(at(-0.3f, q), at(-1.7f - 0.3f * std::sin(t * 13 + q * 6), q * 1.3f), r * 0.3f,
                      Color{54, 190, 150, 255});
        ink.blob(c + Vec2{0, -r * 0.1f}, r * 0.84f, r * 0.78f, Color{238, 236, 216, 255});
        float chew = 0.1f + 0.1f * std::abs(std::sin(t * 9));
        ink.slab(c.x - r * 0.42f, c.y + r * (0.46f + chew), r * 0.84f, r * 0.34f, 0.4f, Color{216, 212, 188, 255});
        for (float q : {-1.0f, 1.0f}) {
            disc(g, c + Vec2{q * r * 0.34f, -r * 0.1f}, r * 0.25f, ink.line_col);
            glow(g, c + Vec2{q * r * 0.34f, -r * 0.1f}, r * 0.5f, Color{90, 255, 200, 230});
            disc(g, c + Vec2{q * r * 0.34f, -r * 0.1f}, r * 0.12f, Color{180, 255, 230, 255});
        }
        fill_tri(c + Vec2{-r * 0.1f, r * 0.3f}, c + Vec2{r * 0.1f, r * 0.3f}, c + Vec2{0, r * 0.1f}, ink.line_col);
        break;
    }
    case HostileKind::Boulder: {
        float a = t * 3.2f;
        std::array<Vec2, 8> rim{}, big{};
        for (int k = 0; k < 8; ++k) {
            float q = a + static_cast<float>(k) * PI / 4, w = r * (k % 3 == 0 ? 1.06f : k % 3 == 1 ? 0.92f : 1.0f);
            rim[static_cast<size_t>(k)] = c + polar(q, w);
            big[static_cast<size_t>(k)] = c + polar(q, w + ink.w);
        }
        fill_poly(big, ink.line_col);
        fill_poly(rim, Color{146, 128, 110, 255});
        fill_poly(std::array{rim[4], rim[5], rim[6], rim[7], c + polar(a + 5.5f, r * 0.2f)}, Color{184, 166, 144, 255});
        fill_poly(std::array{rim[0], rim[1], rim[2], c + polar(a + 0.8f, r * 0.25f)}, Color{104, 90, 80, 255});
        for (float q : {0.6f, 2.7f, 4.4f}) disc(g, c + polar(a + q, r * 0.52f), r * 0.11f, Color{84, 72, 66, 255});
        break;
    }
    case HostileKind::Axe: {
        float a = t * 15.0f;
        Vec2 u = polar(a, r), v{-u.y, u.x};
        ink.stick(c - u * 1.05f, c + u * 0.9f, r * 0.17f, Color{140, 90, 54, 255});
        for (float q : {-1.0f, 1.0f}) {
            ink.plate(c + u * 0.36f, c + u * 0.2f + v * (q * 0.86f), c + u * 1.12f + v * (q * 0.86f), c + u * 0.92f,
                      Color{190, 198, 218, 255});
            line(c + u * 0.2f + v * (q * 0.86f), c + u * 1.12f + v * (q * 0.86f), r * 0.13f, WHITE);
        }
        break;
    }
    case HostileKind::Spear:
        ink.stick(at(-2.1f, 0), at(0.7f, 0), r * 0.2f, Color{164, 112, 62, 255});
        for (float q : {-1.0f, 1.0f}) ink.spike(at(-1.7f, 0), at(-2.5f, q * 0.62f), r * 0.17f, Color{210, 60, 52, 255});
        ink.spike(at(0.6f, 0), at(2.0f, 0), r * 0.44f, Color{255, 220, 122, 255});
        line(at(0.7f, 0), at(1.7f, 0), r * 0.1f, WHITE);
        break;
    case HostileKind::Orb: {
        float p = 1.0f + 0.08f * std::sin(t * 14);
        for (int k = 0; k < 3; ++k) {
            Vec2 q = c + polar(t * 5 + static_cast<float>(k) * 2.094f, r * 1.28f);
            ink.blob(q, r * 0.17f, r * 0.17f, Color{240, 200, 255, 255});
        }
        ink.blob(c, r * 0.92f * p, r * 0.92f * p, Color{134, 62, 214, 255});
        disc(g, c, r * 0.68f, Color{182, 100, 255, 255});
        disc(g, c + polar(t * 4, r * 0.12f), r * 0.42f, Color{236, 190, 255, 255});
        disc(g, c + polar(t * 4, r * 0.12f), r * 0.2f, WHITE);
        break;
    }
    case HostileKind::Blade: {
        // A crescent thrown edge-first.
        float a = t * 18.0f;
        std::array<Vec2, 23> p{};
        std::array<float, 23> w{}, inked{};
        for (size_t k = 0; k < p.size(); ++k) {
            float u = static_cast<float>(k) / 22.0f;
            p[k] = c + polar(a + (u - 0.5f) * 3.5f, r * 0.92f);
            w[k] = r * 0.72f * std::sin(u * PI) + 1.0f;
            inked[k] = w[k] + ink.w * 2;
        }
        band(p, inked, ink.line_col);
        band(p, w, Color{184, 124, 250, 255});
        for (float& q : w) q *= 0.36f;
        band(p, w, Color{250, 236, 255, 255});
        break;
    }
    case HostileKind::Rocket:
        glow(g, at(-1.5f, 0), r * (1.0f + 0.25f * std::sin(t * 40)), Color{255, 170, 60, 240});
        for (float q : {-1.0f, 1.0f})
            ink.spike(at(-0.6f, q * 0.3f), at(-1.35f, q * 0.95f), r * 0.26f, Color{206, 52, 48, 255});
        ink.stick(at(-0.8f, 0), at(0.7f, 0), r * 0.74f, Color{86, 92, 112, 255});
        ink.spike(at(0.8f, 0), at(1.8f, 0), r * 0.4f, Color{236, 66, 54, 255});
        line(at(-0.7f, -0.2f), at(0.7f, -0.2f), r * 0.14f, Color{176, 184, 206, 255});
        disc(g, at(0.25f, 0), r * 0.17f, Color{255, 226, 110, 255});
        break;
    case HostileKind::Web:
        for (int pass = 0; pass < 2; ++pass) {
            Color col = pass ? Color{244, 246, 255, 255} : ink.line_col;
            float w = pass ? 2.4f : 2.4f + ink.w * 2;
            for (int k = 0; k < 8; ++k) {
                Vec2 a = polar(t * 2 + static_cast<float>(k) * PI / 4, r),
                     b = polar(t * 2 + static_cast<float>(k + 1) * PI / 4, r);
                taper(g, c, c + a, w, w, col);
                for (float q : {0.5f, 0.92f}) taper(g, c + a * q, c + b * q, w * 0.8f, w * 0.8f, col);
            }
        }
        break;
    case HostileKind::Star:
        for (int k = 0; k < 4; ++k)
            ink.spike(c, c + polar(t * 7 + static_cast<float>(k) * PI / 2, r * 1.45f), r * 0.34f,
                      Color{255, 206, 84, 255});
        ink.blob(c, r * 0.5f, r * 0.5f, Color{255, 236, 160, 255});
        for (int k = 0; k < 4; ++k)
            fill_tri(c + polar(t * 7 + static_cast<float>(k) * PI / 2 + 1.2f, r * 0.3f),
                     c + polar(t * 7 + static_cast<float>(k) * PI / 2 - 1.2f, r * 0.3f),
                     c + polar(t * 7 + static_cast<float>(k) * PI / 2, r * 1.2f), Color{255, 236, 160, 255});
        disc(g, c, r * 0.24f, WHITE);
        break;
    case HostileKind::Count:
        break;
    }
    if (s.max_hp > 0.0f) {
        // Only what can be shot down wears a health arc.
        float k = std::clamp(s.hp / s.max_hp, 0.0f, 1.0f);
        DrawRing(c.to_raylib(), r + 7, r + 12, 0, 360, 32, Color{12, 10, 20, 170});
        DrawRing(c.to_raylib(), r + 8, r + 11, -90, -90 + 360 * k, 32, Color{255, 236, 150, 255});
    }
    if (s.hit_flash > 0.0f) glow(g, c, r * 1.7f, Color{255, 255, 255, 210});
}

} // namespace ls
