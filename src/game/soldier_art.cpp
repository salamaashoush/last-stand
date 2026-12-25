#include "game/soldier_art.hpp"
#include "game/formation.hpp"
#include "game/pen.hpp"

namespace ls {

namespace {

constexpr Color GUNMETAL{70, 74, 88, 255};
constexpr Color BLUED{40, 42, 54, 255};
constexpr Color BRASS{232, 186, 84, 255};
constexpr Color SKIN{236, 188, 146, 255};
constexpr Color LEATHER{112, 76, 50, 255};

float fi(int i) {
    return static_cast<float>(i);
}

} // namespace

void draw_trooper(const Gfx& g, Vec2 p, float recoil, UnitType u, float scale, float time, int biome, int level) {
    const auto& def = unit_def(u);
    static const Color stage_cloth[BIOME_COUNT] = {
        {96, 116, 64, 255}, {206, 178, 128, 255}, {226, 234, 246, 255}, {74, 66, 70, 255},  {74, 108, 72, 255},
        {98, 80, 150, 255}, {52, 132, 146, 255},  {128, 106, 86, 255},  {86, 74, 110, 255}, {76, 62, 134, 255},
    };
    Color uni = biome >= 0 && biome < BIOME_COUNT ? mix(def.uniform, stage_cloth[biome], 0.22f) : def.uniform;
    Color dark = darken(uni, 0.34f);
    Color trim = level >= 8 ? Color{120, 236, 255, 255} : level >= 5 ? Color{255, 208, 76, 255} : brighten(uni, 0.3f);
    Ink ink{g, Color{22, 20, 30, 255}, std::max(1.0f, scale * 1.0f)};
    float s = scale;
    auto at = [&](float x, float y) { return p + Vec2{x * s, y * s}; };
    float kick = recoil * 3.0f;
    Vec2 grip = at(6.5f, -2.0f + kick);
    float len = gun_length(static_cast<int>(u));
    auto gun = [&](float x, float y) { return grip + Vec2{x * s, y * s}; };

    if (level >= 8) glow(g, at(0, 1), 21 * s, Color{120, 236, 255, 110});
    ellipse(g, at(0, 11), 11 * s, 4 * s, Color{0, 0, 0, 90});
    bool bulky = u == UnitType::Gunner || u == UnitType::Flamer || u == UnitType::Grenadier;
    float w = bulky ? 8.2f : u == UnitType::Sniper ? 5.8f : 6.8f;
    for (float d : {-1.0f, 1.0f}) {
        ink.stick(at(d * 3.0f, 6), at(d * 3.5f, 9.5f), 4.2f * s, dark);
        ellipse(g, at(d * 3.6f, 10.4f), 2.8f * s, 1.8f * s, Color{44, 38, 40, 255});
    }

    // Arms go under the pack and over the gun stock.
    Vec2 fore = gun(0, -len * 0.42f);
    ink.stick(at(-w + 0.6f, 0), fore + Vec2{-0.6f * s, 0}, 3.4f * s, uni);
    ink.stick(at(w - 0.6f, 0), grip, 3.4f * s, uni);

    switch (u) {
    case UnitType::Rifleman:
        ink.slab(gun(-1.5f, 0).x, gun(0, -len).y, 3.0f * s, (len + 4) * s, 0.3f, BLUED);
        ink.slab(gun(-2.4f, 0).x, gun(0, -8.5f).y, 4.8f * s, 6.5f * s, 0.3f, LEATHER);
        ink.slab(gun(1.4f, 0).x, gun(0, -7.5f).y, 3.4f * s, 3.4f * s, 0.2f, GUNMETAL);
        DrawRectangleRec({gun(-0.7f, 0).x, gun(0, -len).y, 1.4f * s, 2.2f * s}, trim);
        break;
    case UnitType::Gunner: {
        ink.slab(gun(-4.8f, 0).x, gun(0, -8).y, 9.6f * s, 11 * s, 0.3f, GUNMETAL);
        for (int k = 0; k < 4; ++k) {
            float a = time * (recoil > 0.05f ? 26.0f : 3.0f) + fi(k) * PI * 0.5f;
            float x = std::cos(a) * 3.2f;
            Color c = std::sin(a) > 0 ? Color{138, 144, 164, 255} : BLUED;
            ink.slab(gun(x - 1.0f, 0).x, gun(0, -len).y, 2.0f * s, (len - 7) * s, 0.2f, c);
        }
        ink.slab(gun(-4.4f, 0).x, gun(0, -len + 2).y, 8.8f * s, 2.2f * s, 0.4f, BLUED);
        for (int k = 0; k < 5; ++k)
            ink.slab(gun(4.4f + fi(k) * 1.5f, 0).x, gun(0, -3 + fi(k) * 1.9f).y, 2.4f * s, 1.3f * s, 0.3f, BRASS);
        if (recoil > 0.2f) glow(g, gun(0, -len + 3), 8 * s * recoil, Color{255, 110, 50, 170});
        break;
    }
    case UnitType::Shotgunner:
        for (float d : {-1.25f, 1.25f})
            ink.slab(gun(d - 1.15f, 0).x, gun(0, -len).y, 2.3f * s, (len - 1) * s, 0.2f, GUNMETAL);
        ink.slab(gun(-3.1f, 0).x, gun(0, -9.5f + recoil * 2).y, 6.2f * s, 4.4f * s, 0.4f, Color{158, 98, 54, 255});
        ink.slab(gun(-2.6f, 0).x, gun(0, -2).y, 5.2f * s, 6 * s, 0.4f, Color{128, 78, 44, 255});
        break;
    case UnitType::Sniper:
        ink.slab(gun(-1.0f, 0).x, gun(0, -len).y, 2.0f * s, (len + 5) * s, 0.3f, BLUED);
        for (float d : {-1.0f, 1.0f})
            line(gun(d * 0.8f, -len + 6), gun(d * 1.6f, -9), 1.0f * s,
                 Color{120, 230, 255, static_cast<unsigned char>(110 + 145 * recoil)});
        ink.slab(gun(-2.5f, 0).x, gun(0, -len).y, 5 * s, 2.6f * s, 0.3f, GUNMETAL);
        ink.slab(gun(-1.9f, 0).x, gun(0, -14).y, 3.8f * s, 8 * s, 0.5f, GUNMETAL);
        disc(g, gun(0, -13), 1.5f * s, Color{130, 226, 255, 255});
        break;
    case UnitType::Grenadier:
        ink.slab(gun(-3.0f, 0).x, gun(0, -len).y, 6 * s, (len + 2) * s, 0.3f, Color{88, 98, 62, 255});
        disc(g, gun(0, -len), 3.1f * s, ink.line_col);
        disc(g, gun(0, -len), 2.1f * s, Color{16, 14, 20, 255});
        disc(g, gun(0, -5), 5.4f * s, ink.line_col);
        disc(g, gun(0, -5), 4.5f * s, GUNMETAL);
        for (int k = 0; k < 6; ++k)
            disc(g, gun(std::cos(fi(k) * 1.047f + recoil) * 2.8f, -5 + std::sin(fi(k) * 1.047f + recoil) * 2.8f),
                 1.0f * s, BRASS);
        break;
    case UnitType::Flamer: {
        ink.slab(gun(-1.7f, 0).x, gun(0, -len + 2).y, 3.4f * s, len * s, 0.3f, Color{176, 88, 44, 255});
        ink.plate(gun(-1.6f, -len + 3), gun(1.6f, -len + 3), gun(2.8f, -len), gun(-2.8f, -len), GUNMETAL);
        ink.stick(gun(0, 0), at(3.4f, 6), 1.6f * s, Color{50, 46, 52, 255});
        float k = 0.7f + 0.3f * std::sin(time * 25.0f + p.x);
        glow(g, gun(0, -len - 1), 6 * s * k, Color{255, 150, 50, 230});
        ellipse(g, gun(0, -len - 2), 1.3f * s, 2.6f * s * k, Color{120, 200, 255, 255});
        break;
    }
    case UnitType::Cryo: {
        ink.slab(gun(-2.0f, 0).x, gun(0, -len + 4).y, 4 * s, len * s, 0.3f, Color{222, 236, 246, 255});
        for (float d : {-1.0f, 1.0f})
            ink.spike(gun(d * 1.6f, -len + 5), gun(d * 3.4f, -len - 1), 1.1f * s, Color{120, 210, 246, 255});
        DrawRectangleRounded({gun(-1.0f, 0).x, gun(0, -len + 6).y, 2 * s, 8 * s}, 0.5f, 4, Color{96, 220, 255, 255});
        ink.spike(gun(0, -len + 5), gun(0, -len), 1.5f * s, Color{196, 246, 255, 255});
        glow(g, gun(0, -len + 2), 7 * s, Color{120, 226, 255, 150});
        break;
    }
    case UnitType::Volt: {
        ink.slab(gun(-1.4f, 0).x, gun(0, -7).y, 2.8f * s, 10 * s, 0.3f, Color{78, 62, 128, 255});
        for (float d : {-1.0f, 1.0f})
            ink.joint(gun(d * 1.2f, -6), gun(d * 3.4f, -10), gun(d * 2.2f, -len), 1.5f * s, Color{212, 176, 92, 255});
        float zap = std::sin(time * 47.0f + p.x);
        line(gun(-2.2f, -len), gun(zap * 1.4f, -len + 2.5f), 1.1f * s, Color{226, 200, 255, 255});
        line(gun(zap * 1.4f, -len + 2.5f), gun(2.2f, -len), 1.1f * s, Color{226, 200, 255, 255});
        glow(g, gun(0, -len + 1), (6 + 2 * zap) * s, Color{184, 124, 255, 210});
        break;
    }
    case UnitType::Count:
        break;
    }

    ink.slab(at(-w, 0).x, at(0, -2.5f).y, w * 2 * s, 10 * s, 0.5f, uni);
    DrawRectangleRounded({at(-w + 1, 0).x, at(0, -2).y, (w * 2 - 2) * s, 2.4f * s}, 0.8f, 4, with_alpha(WHITE, 0.16f));
    DrawRectangleRec({at(-w, 0).x, at(0, 5).y, w * 2 * s, 1.6f * s}, LEATHER);
    for (float d : {-1.0f, 1.0f}) {
        ink.blob(at(d * (w - 0.4f), -0.8f), 2.9f * s, 2.4f * s, level >= 5 ? trim : dark);
        ink.blob(d < 0 ? fore : grip, 1.8f * s, 1.8f * s, SKIN);
    }

    Vec2 h = at(-0.6f, -6.2f);
    switch (u) {
    case UnitType::Rifleman:
        // Radio pack and a scrim-net helmet.
        ink.slab(at(-4, 0).x, at(0, -0.8f).y, 8 * s, 7 * s, 0.25f, Color{92, 104, 66, 255});
        DrawRectangleRec({at(-2.8f, 0).x, at(0, 0.6f).y, 3 * s, 2 * s}, Color{30, 34, 30, 255});
        disc(g, at(2, 1.6f), 0.9f * s,
             std::sin(time * 5.0f + p.x) > 0 ? Color{255, 90, 70, 255} : Color{90, 30, 30, 255});
        line(at(-3.4f, -0.5f), at(-5.4f, -13), 0.9f * s, BLUED);
        ink.blob(h, 5.2f * s, 5 * s, def.helmet);
        for (int k = -1; k <= 1; ++k)
            line(h + Vec2{fi(k) * 2.4f * s, -3.8f * s}, h + Vec2{fi(k) * 2.8f * s, 3.4f * s}, 0.7f * s,
                 darken(def.helmet, 0.35f));
        line(h + Vec2{-4.8f * s, 0.6f * s}, h + Vec2{4.8f * s, 0.6f * s}, 1.4f * s, trim);
        break;
    case UnitType::Gunner:
        // Ammo drum on the back, ear defenders.
        disc(g, at(0, 2.4f), 5.6f * s, ink.line_col);
        disc(g, at(0, 2.4f), 4.8f * s, Color{74, 86, 112, 255});
        for (int k = 0; k < 7; ++k)
            disc(g, at(std::cos(fi(k) * 0.9f + time) * 3.2f, 2.4f + std::sin(fi(k) * 0.9f + time) * 3.2f), 0.9f * s,
                 BRASS);
        ink.blob(h, 4.6f * s, 4.5f * s, SKIN);
        ellipse(g, h + Vec2{0, -1.0f * s}, 4.6f * s, 3.7f * s, Color{52, 40, 36, 255});
        line(h + Vec2{-4.4f * s, -1.6f * s}, h + Vec2{4.4f * s, -1.6f * s}, 1.6f * s, Color{214, 62, 54, 255});
        for (float d : {-1.0f, 1.0f}) ink.blob(h + Vec2{d * 4.8f * s, 0.4f * s}, 1.5f * s, 2.3f * s, def.uniform);
        fill_tri(h + Vec2{-4.2f * s, -1.6f * s}, h + Vec2{-7.8f * s, 0}, h + Vec2{-6.6f * s, 2.6f * s},
                 Color{214, 62, 54, 255});
        break;
    case UnitType::Shotgunner:
        // Shell bandolier and a wide-brimmed hat.
        for (int k = 0; k < 6; ++k)
            ink.slab(at(-5.4f + fi(k) * 2.0f, 0).x, at(0, -1 + fi(k) * 0.9f).y, 1.4f * s, 2.8f * s, 0.3f,
                     k % 2 ? Color{214, 60, 48, 255} : BRASS);
        ink.blob(h + Vec2{0, 0.8f * s}, 8.2f * s, 3.7f * s, def.helmet);
        ink.blob(h + Vec2{0, -1.2f * s}, 4.4f * s, 3.8f * s, brighten(def.helmet, 0.12f));
        line(h + Vec2{-4.2f * s, 0.7f * s}, h + Vec2{4.2f * s, 0.7f * s}, 1.4f * s, trim);
        line(h + Vec2{0, -4 * s}, h + Vec2{0, -1.4f * s}, 1.0f * s, darken(def.helmet, 0.3f));
        break;
    case UnitType::Sniper:
        // Ghillie hood that never quite holds still.
        for (int k = 0; k < 11; ++k) {
            float x = -6 + fi(k) * 1.2f;
            line(at(x, -1 + 0.3f * std::abs(x)),
                 at(x + std::sin(time * 2.0f + fi(k)) * 0.8f, 7.6f - 0.3f * std::abs(x)), 1.5f * s,
                 k % 3 == 0   ? Color{108, 120, 78, 255}
                 : k % 3 == 1 ? Color{76, 88, 62, 255}
                              : Color{134, 126, 88, 255});
        }
        ink.spike(h + Vec2{0, 1 * s}, h + Vec2{-0.6f * s, -7 * s}, 4.6f * s, Color{82, 94, 66, 255});
        ink.blob(h, 4.7f * s, 4.4f * s, Color{92, 104, 72, 255});
        for (int k = -2; k <= 2; ++k)
            line(h + Vec2{fi(k) * 1.8f * s, -2.6f * s}, h + Vec2{fi(k) * 2.4f * s, 2.8f * s}, 1.1f * s,
                 k % 2 ? Color{134, 126, 88, 255} : Color{70, 82, 58, 255});
        break;
    case UnitType::Grenadier:
        // Rack of spare rounds, blast helmet with a ridge.
        ink.slab(at(-5.4f, 0).x, at(0, -0.6f).y, 10.8f * s, 6.4f * s, 0.2f, Color{76, 82, 50, 255});
        for (int k = 0; k < 4; ++k) {
            ink.blob(at(-3.9f + fi(k) * 2.6f, 2.8f), 1.15f * s, 2.4f * s, Color{120, 146, 74, 255});
            disc(g, at(-3.9f + fi(k) * 2.6f, 0.9f), 0.9f * s, Color{255, 160, 60, 255});
        }
        ink.blob(h, 5.6f * s, 5.1f * s, def.helmet);
        ink.slab(h.x - 1.1f * s, h.y - 5.6f * s, 2.2f * s, 8 * s, 0.5f, trim);
        ellipse(g, h + Vec2{0, 3.6f * s}, 5 * s, 1.6f * s, darken(def.helmet, 0.35f));
        break;
    case UnitType::Flamer:
        // Twin fuel tanks with a pressure gauge, sealed hood.
        for (float d : {-1.0f, 1.0f}) {
            ink.slab(at(d * 3.0f - 2.4f, 0).x, at(0, -2).y, 4.8f * s, 9.4f * s, 0.8f, Color{216, 74, 46, 255});
            DrawRectangleRec({at(d * 3.0f - 2.4f, 0).x, at(0, 1.4f).y, 4.8f * s, 1.5f * s}, Color{255, 206, 70, 255});
            DrawRectangleRounded({at(d * 3.0f - 1.6f, 0).x, at(0, -1).y, 1.1f * s, 6.6f * s}, 0.8f, 4,
                                 Color{255, 255, 255, 90});
        }
        ink.blob(at(0, -1), 1.7f * s, 1.7f * s, Color{240, 240, 230, 255});
        line(at(0, -1), at(std::sin(time * 3.0f) * 1.2f, -2), 0.6f * s, Color{220, 40, 40, 255});
        ink.blob(h, 5 * s, 4.9f * s, Color{232, 128, 56, 255});
        DrawRectangleRounded({h.x - 3.4f * s, h.y - 4.2f * s, 6.8f * s, 2.6f * s}, 0.8f, 4, Color{60, 50, 52, 255});
        ellipse(g, h + Vec2{0, 2.6f * s}, 3.2f * s, 1.1f * s, Color{180, 88, 36, 255});
        break;
    case UnitType::Cryo:
        // Fur-lined parka over a coolant cell.
        ink.slab(at(-3.4f, 0).x, at(0, -1.4f).y, 6.8f * s, 8.4f * s, 0.6f, Color{220, 232, 242, 255});
        DrawRectangleRounded({at(-2.1f, 0).x, at(0, 0).y, 4.2f * s, 5.6f * s}, 0.6f, 4, Color{70, 196, 244, 255});
        for (int k = 0; k < 3; ++k)
            disc(g, at(-1 + fi(k), 5 - std::fmod(time * 3 + fi(k) * 1.7f, 4.6f)), 0.6f * s, WHITE);
        for (int k = 0; k < 9; ++k)
            disc(g, h + Vec2{std::cos(fi(k) * 0.698f), std::sin(fi(k) * 0.698f)} * (4.9f * s), 2.0f * s, ink.line_col);
        for (int k = 0; k < 9; ++k)
            disc(g, h + Vec2{std::cos(fi(k) * 0.698f), std::sin(fi(k) * 0.698f)} * (4.7f * s), 1.7f * s,
                 Color{246, 242, 232, 255});
        disc(g, h, 4.3f * s, def.uniform);
        disc(g, h + Vec2{-1.2f * s, -1.4f * s}, 1.6f * s, Color{255, 255, 255, 80});
        break;
    case UnitType::Volt: {
        // Coil pack throwing live arcs between its towers.
        ink.slab(at(-5, 0).x, at(0, -0.4f).y, 10 * s, 6.6f * s, 0.3f, Color{64, 48, 110, 255});
        for (float d : {-1.0f, 1.0f}) {
            for (int k = 0; k < 3; ++k)
                ink.slab(at(d * 5.4f - 1.5f, 0).x, at(0, -2 - fi(k) * 2.1f).y, 3 * s, 1.4f * s, 0.6f, BRASS);
            glow(g, at(d * 5.4f, -7.6f), 4.4f * s, Color{196, 140, 255, 230});
            disc(g, at(d * 5.4f, -7.6f), 1.3f * s, WHITE);
        }
        Vec2 a = at(-5.4f, -7.6f);
        for (int k = 1; k <= 4; ++k) {
            Vec2 q =
                at(-5.4f + fi(k) * 2.7f, -8.6f + (k == 4 ? 1.0f : 2.2f * std::sin(time * 39.0f + fi(k) * 2.4f + p.x)));
            line(a, q, 0.9f * s, Color{222, 194, 255, 235});
            a = q;
        }
        ink.blob(h, 4.7f * s, 4.6f * s, def.helmet);
        line(h + Vec2{0, -4.2f * s}, h + Vec2{0, 3.6f * s}, 1.6f * s, Color{190, 140, 255, 255});
        for (float d : {-1.0f, 1.0f})
            line(h + Vec2{d * 3.6f * s, -1.4f * s}, h + Vec2{d * 1.4f * s, 1.6f * s}, 0.9f * s,
                 Color{190, 140, 255, 255});
        break;
    }
    case UnitType::Count:
        break;
    }
}

void draw_muzzle(const Gfx& g, Vec2 tip, UnitType u, float recoil, float scale, float time) {
    float k = recoil, s = scale;
    auto petal = [&](float a, float len, float w, Color c) {
        Vec2 d{std::sin(a), -std::cos(a)}, n{-d.y, d.x};
        fill_tri(tip + n * (w * s), tip - n * (w * s), tip + d * (len * s), with_alpha(c, k));
    };
    switch (u) {
    case UnitType::Gunner: {
        float j = std::sin(time * 90.0f + tip.x) * 0.3f;
        for (int q = 0; q < 4; ++q) petal(j + fi(q) * 1.57f + 0.4f, 7 * k, 1.8f, Color{255, 170, 60, 255});
        petal(j * 0.3f, 14 * k, 2.4f, Color{255, 226, 130, 255});
        glow(g, tip, 9 * s * k, Color{255, 150, 50, 210});
        break;
    }
    case UnitType::Shotgunner:
        for (int q = -3; q <= 3; ++q)
            petal(fi(q) * 0.24f, (20 - std::abs(fi(q)) * 2.6f) * k, 2.6f,
                  q % 2 ? Color{255, 120, 40, 255} : Color{255, 214, 110, 255});
        glow(g, tip + Vec2{0, -6 * s}, 21 * s * k, Color{255, 150, 60, 230});
        disc(g, tip, 3.4f * s * k, WHITE);
        break;
    case UnitType::Sniper:
        petal(0, 34 * k, 2.2f, Color{190, 244, 255, 255});
        for (float d : {-1.0f, 1.0f}) petal(d * 1.4f, 13 * k, 1.8f, Color{130, 226, 255, 255});
        ring(g, tip + Vec2{0, -8 * s}, (5 + 12 * (1 - k)) * s, with_alpha(Color{160, 236, 255, 255}, k));
        glow(g, tip, 15 * s * k, Color{120, 220, 255, 230});
        break;
    case UnitType::Grenadier:
        ring(g, tip, (4 + 10 * (1 - k)) * s, with_alpha(Color{240, 236, 220, 255}, k));
        glow(g, tip, 10 * s * k, Color{255, 190, 90, 200});
        break;
    case UnitType::Cryo:
        for (int q = 0; q < 6; ++q) petal(fi(q) * 1.047f + time, 9 * k, 1.1f, Color{186, 244, 255, 255});
        glow(g, tip, 12 * s * k, Color{120, 230, 255, 220});
        break;
    case UnitType::Volt:
        for (int q = -1; q <= 1; ++q) {
            Vec2 a = tip;
            for (int j = 1; j <= 3; ++j) {
                Vec2 e = tip +
                         Vec2{(fi(q) * 3 * fi(j) + 3 * std::sin(time * 70.0f + fi(j * 3 + q))) * s, -fi(j) * 5 * s * k};
                line(a, e, 1.5f * s, with_alpha(Color{216, 180, 255, 255}, k));
                a = e;
            }
        }
        glow(g, tip, 13 * s * k, Color{184, 124, 255, 230});
        break;
    case UnitType::Flamer:
        break;
    default:
        petal(0, 15 * k, 2.2f, Color{255, 232, 140, 255});
        for (float d : {-1.0f, 1.0f}) petal(d * 0.95f, 8 * k, 1.6f, Color{255, 190, 80, 255});
        glow(g, tip, 10 * s * k, Color{255, 206, 100, 210});
        break;
    }
}

void draw_round(const Gfx& g, const Bullet& b, float time) {
    Vec2 d = b.vel.normalized(), n{-d.y, d.x};
    if (b.flame) {
        // A rolling tongue: white-hot at the nozzle, sooty red where it dies.
        float k = 1.0f - b.life / unit_def(UnitType::Flamer).life;
        float sz = 9.0f + 27.0f * k, a = 1.0f - k * 0.8f;
        float lick = std::sin(time * 24.0f + b.pos.x * 0.2f + b.pos.y * 0.05f);
        for (int q = 0; q < 3; ++q) {
            Vec2 o = n * (lick * sz * 0.34f * (fi(q) - 1.0f)) - d * (fi(q) * sz * 0.42f);
            glow(g, b.pos + o, sz * (1.35f - 0.22f * fi(q)),
                 Color{255, static_cast<unsigned char>(130 - 80 * k), 26, static_cast<unsigned char>(140 * a)});
        }
        fill_tri(b.pos + n * sz * 0.4f, b.pos - n * sz * 0.4f, b.pos + d * sz * 1.2f + n * (lick * sz * 0.3f),
                 Color{255, 170, 50, static_cast<unsigned char>(130 * a)});
        glow(g, b.pos, sz * 0.62f, Color{255, 238, 160, static_cast<unsigned char>(230 * a * (1 - k * 0.6f))});
        return;
    }
    if (b.cryo) {
        // A spinning icicle shedding flakes.
        for (int q = 1; q <= 4; ++q) {
            Vec2 f = b.pos - d * (fi(q) * 12.0f) + n * (std::sin(time * 14.0f + fi(q) * 1.9f + b.pos.y * 0.04f) * 5.0f);
            float r = 3.4f - fi(q) * 0.5f;
            line(f - Vec2{r, 0}, f + Vec2{r, 0}, 1.3f, Color{210, 248, 255, 200});
            line(f - Vec2{0, r}, f + Vec2{0, r}, 1.3f, Color{210, 248, 255, 200});
        }
        glow(g, b.pos - d * 8.0f, 20, Color{90, 210, 255, 150});
        fill_quad(b.pos + d * 15.0f, b.pos + n * 5.0f, b.pos - d * 15.0f, b.pos - n * 5.0f, Color{120, 220, 255, 255});
        fill_tri(b.pos + d * 15.0f, b.pos + n * 1.5f, b.pos - d * 15.0f, Color{240, 254, 255, 255});
        return;
    }
    if (b.volt) {
        // Ball lightning dragging a forked tail.
        Vec2 a = b.pos;
        for (int q = 1; q <= 4; ++q) {
            Vec2 e = b.pos - d * (fi(q) * 10.0f) + n * (std::sin(time * 61.0f + fi(q) * 2.6f + b.pos.y) * 7.5f);
            taper(g, a, e, 4.6f - fi(q) * 0.7f, 3.9f - fi(q) * 0.7f, Color{160, 96, 255, 190});
            taper(g, a, e, 1.5f, 1.5f, WHITE);
            a = e;
        }
        glow(g, b.pos, 23, Color{176, 116, 255, 225});
        for (int q = 0; q < 3; ++q) {
            float r = time * 30.0f + fi(q) * 2.094f;
            line(b.pos, b.pos + Vec2{std::cos(r), std::sin(r)} * 10.0f, 1.6f, Color{230, 212, 255, 255});
        }
        disc(g, b.pos, 4.6f, WHITE);
        return;
    }
    if (b.shard) {
        fill_quad(b.pos + d * 10.0f, b.pos + n * 3.0f, b.pos - d * 7.0f, b.pos - n * 3.0f, Color{170, 232, 255, 255});
        glow(g, b.pos, 11, Color{120, 220, 255, 150});
        return;
    }
    if (b.phantom) {
        for (int q = 0; q < 4; ++q)
            glow(g, b.pos - d * (fi(q) * 9.0f) + n * (std::sin(time * 20.0f + fi(q)) * 3.0f), 11.0f - fi(q) * 2.0f,
                 Color{190, 130, 255, static_cast<unsigned char>(220 - q * 48)});
        fill_quad(b.pos + d * 9.0f, b.pos + n * 4.0f, b.pos - d * 6.0f, b.pos - n * 4.0f, Color{236, 214, 255, 255});
        return;
    }
    Color core = b.supercharged ? Color{206, 150, 255, 255}
                 : b.crit       ? Color{255, 120, 50, 255}
                                : unit_def(b.unit).tracer;
    switch (b.unit) {
    case UnitType::Gunner: {
        // Hot stubby darts, thick as hail.
        line(b.pos - d * 17.0f, b.pos, 5.0f, with_alpha(core, 0.6f));
        line(b.pos - d * 8.0f, b.pos + d * 3.0f, 2.6f, Color{255, 240, 200, 255});
        glow(g, b.pos, 8, with_alpha(core, 0.8f));
        break;
    }
    case UnitType::Shotgunner: {
        // Loose buckshot tumbling around its line of flight.
        for (int q = 0; q < 3; ++q) {
            float a = time * 18.0f + fi(q) * 2.094f + b.pos.x;
            Vec2 o = n * (std::cos(a) * 5.0f) + d * (std::sin(a) * 4.0f);
            line(b.pos + o - d * 9.0f, b.pos + o, 2.2f, with_alpha(core, 0.5f));
            disc(g, b.pos + o, 2.7f, Color{255, 222, 170, 255});
        }
        glow(g, b.pos, 14, with_alpha(core, 0.55f));
        break;
    }
    case UnitType::Sniper: {
        // Rail slug: a lance of light wound with a helix.
        line(b.pos - d * 130.0f, b.pos, 2.2f, Color{120, 220, 255, 100});
        line(b.pos - d * 84.0f, b.pos, 5.0f, with_alpha(Color{130, 226, 255, 255}, 0.5f));
        line(b.pos - d * 64.0f, b.pos + d * 8.0f, 2.2f, WHITE);
        for (int q = 0; q < 9; ++q) {
            float u = fi(q) * 12.0f;
            float a = u * 0.13f - time * 40.0f;
            disc(g, b.pos - d * u + n * (std::sin(a) * 6.5f), 2.1f * (1 - fi(q) / 11), Color{170, 240, 255, 235});
            disc(g, b.pos - d * u - n * (std::sin(a) * 6.5f), 2.1f * (1 - fi(q) / 11), Color{110, 200, 255, 235});
        }
        glow(g, b.pos, 16, Color{160, 236, 255, 230});
        break;
    }
    default:
        // Rifle: a brass-jacketed slug at the tip of a clean tracer.
        fill_tri(b.pos + n * 2.6f, b.pos - n * 2.6f, b.pos - d * 36.0f, with_alpha(core, 0.55f));
        fill_tri(b.pos + n * 2.6f, b.pos - n * 2.6f, b.pos + d * 9.0f, Color{255, 236, 170, 255});
        line(b.pos - d * 14.0f, b.pos + d * 3.0f, 2.0f, WHITE);
        glow(g, b.pos, b.armor_pierce ? 13.0f : 9.0f, with_alpha(core, 0.8f));
        break;
    }
    if (b.armor_pierce && b.unit != UnitType::Sniper) {
        for (float e : {-1.0f, 1.0f})
            line(b.pos + d * 10.0f, b.pos + n * (e * 6.0f) - d * 2.0f, 2.0f, Color{255, 250, 200, 235});
    }
    if (b.crit) {
        // A turning spark at the tip.
        float r = 9.0f + 2.0f * std::sin(time * 40.0f);
        for (int k = 0; k < 2; ++k) {
            float a = time * 9.0f + b.pos.y * 0.02f + fi(k) * PI * 0.5f;
            Vec2 u{std::cos(a) * r, std::sin(a) * r}, v{-u.y * 0.17f, u.x * 0.17f};
            fill_quad(b.pos + u, b.pos + v, b.pos - u, b.pos - v, Color{255, 220, 130, 240});
        }
    }
}

} // namespace ls
