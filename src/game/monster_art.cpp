#include "game/monster_art.hpp"
#include "game/pen.hpp"
#include <array>

namespace ls {

namespace {

constexpr Color BONE{238, 228, 202, 255};
constexpr Color STEEL{150, 158, 176, 255};
constexpr Color DARK{38, 34, 44, 255};

float fi(int i) {
    return static_cast<float>(i);
}

// Everything a creature painter needs, with shorthand for its palette and stride.
struct Beast {
    const Gfx& g;
    const MonsterPose& m;
    Ink ink;
    float r, t, step;
    Color body, shade, light;

    Vec2 at(float x, float y) const { return m.at + Vec2{x * r, y * r}; }
    void shadow(float rx) const { ellipse(g, at(0.06f, 0.95f), r * rx, r * 0.28f, Color{0, 0, 0, 90}); }
    void pupil(Vec2 p, float s, Color white, float px = 0.0f, float py = 0.25f) const {
        disc(g, p, s + ink.w * 0.8f, ink.line_col);
        disc(g, p, s, white);
        disc(g, p + Vec2{px * s, py * s}, s * 0.48f, Color{20, 10, 16, 255});
    }
    void ember(Vec2 p, float s, Color c) const {
        glow(g, p, s * 3.0f, with_alpha(c, 0.75f));
        disc(g, p, s, c);
        disc(g, p, s * 0.45f, WHITE);
    }
    void grin(Vec2 p, float w, float h, int teeth, Color gum = Color{58, 12, 22, 255}) const {
        ink.blob(p, w, h, gum);
        for (int k = 0; k < teeth; ++k) {
            float x = p.x - w + (fi(k) + 0.5f) * 2.0f * w / fi(teeth);
            float tw = w / fi(teeth) * 0.8f;
            fill_tri({x - tw, p.y - h * 0.9f}, {x + tw, p.y - h * 0.9f}, {x, p.y + h * 0.35f}, BONE);
        }
    }
    void sheen(Vec2 p, float s) const { glow(g, p, s, with_alpha(light, 0.6f)); }
};

// A shambling villager: torn shirt, one arm always reaching.
MonsterHead walker(const Beast& b) {
    static constexpr std::array<Color, 5> shirts{Color{176, 74, 66, 255}, Color{74, 104, 160, 255},
                                                 Color{196, 156, 72, 255}, Color{118, 86, 140, 255},
                                                 Color{92, 98, 108, 255}};
    static constexpr std::array<Color, 3> trousers{Color{62, 66, 92, 255}, Color{84, 64, 50, 255},
                                                   Color{52, 56, 60, 255}};
    Color shirt = shirts[static_cast<size_t>(b.m.variant % 5)];
    Color pants = trousers[static_cast<size_t>(b.m.variant % 3)];
    b.shadow(0.8f);
    float s = b.step;
    b.ink.stick(b.at(-0.24f, 0.42f), b.at(-0.28f, 0.88f + s * 0.07f), b.r * 0.26f, pants);
    b.ink.stick(b.at(0.24f, 0.42f), b.at(0.3f, 0.88f - s * 0.07f), b.r * 0.26f, darken(pants, 0.15f));
    // Trailing arm hangs, leading arm claws forward.
    float d = b.m.variant % 2 ? 1.0f : -1.0f;
    b.ink.joint(b.at(-d * 0.5f, 0.0f), b.at(-d * 0.74f, 0.3f), b.at(-d * 0.62f, 0.6f + s * 0.05f), b.r * 0.2f, b.body);
    b.ink.slab(b.m.at.x - b.r * 0.5f, b.m.at.y - b.r * 0.2f, b.r, b.r * 0.76f, 0.4f, shirt);
    for (int k = 0; k < 3; ++k)
        fill_tri(b.at(-0.42f + fi(k) * 0.32f, 0.57f), b.at(-0.14f + fi(k) * 0.32f, 0.57f),
                 b.at(-0.28f + fi(k) * 0.32f, 0.4f), pants);
    fill_tri(b.at(d * 0.08f, 0.06f), b.at(d * 0.38f, 0.16f), b.at(d * 0.14f, 0.4f), b.shade);
    line(b.at(d * 0.12f, 0.2f), b.at(d * 0.3f, 0.2f), b.r * 0.05f, BONE);
    b.ink.joint(b.at(d * 0.5f, 0.02f), b.at(d * 0.78f, 0.24f), b.at(d * 0.66f, 0.66f - s * 0.08f), b.r * 0.22f, b.body);
    for (int k = -1; k <= 1; ++k)
        line(b.at(d * 0.66f, 0.66f - s * 0.08f), b.at(d * 0.66f + fi(k) * 0.12f, 0.86f - s * 0.08f), b.r * 0.07f,
             b.body);
    Vec2 h = b.at(d * 0.06f + s * 0.03f, -0.46f);
    b.ink.blob(h, b.r * 0.5f, b.r * 0.46f, b.body);
    b.sheen(h + Vec2{-b.r * 0.14f, -b.r * 0.2f}, b.r * 0.4f);
    if (b.m.variant % 3 == 0) {
        // Skull cracked open.
        b.ink.blob(h + Vec2{b.r * 0.12f, -b.r * 0.38f}, b.r * 0.26f, b.r * 0.14f, Color{236, 138, 150, 255});
        line(h + Vec2{b.r * 0.12f, -b.r * 0.48f}, h + Vec2{b.r * 0.12f, -b.r * 0.28f}, b.r * 0.04f,
             Color{176, 74, 96, 255});
    } else {
        for (int k = -2; k <= 2; ++k)
            line(h + Vec2{fi(k) * b.r * 0.12f, -b.r * 0.38f},
                 h + Vec2{fi(k) * b.r * 0.17f, -b.r * (0.56f - 0.04f * std::abs(fi(k)))}, b.r * 0.08f,
                 b.m.variant % 2 ? Color{66, 46, 40, 255} : Color{40, 40, 48, 255});
    }
    b.pupil(h + Vec2{-b.r * 0.2f, -b.r * 0.04f}, b.r * 0.15f, Color{250, 246, 206, 255}, 0.2f);
    b.pupil(h + Vec2{b.r * 0.22f, 0.0f}, b.r * 0.1f, Color{250, 246, 206, 255}, -0.2f);
    b.grin(h + Vec2{0, b.r * 0.26f}, b.r * 0.22f, b.r * 0.1f, 4);
    return {h, b.r * 0.52f};
}

// A skinless hound galloping on four legs.
MonsterHead runner(const Beast& b) {
    b.shadow(0.85f);
    float a = b.m.frozen ? 0.0f : b.m.anim * 17.0f;
    for (int k = 0; k < 4; ++k) {
        float side = k % 2 ? 1.0f : -1.0f;
        bool back = k < 2;
        float sw = std::sin(a + (back ? 0.0f : 2.2f) + (k % 2 ? 0.5f : 0.0f));
        Vec2 hip = b.at(side * 0.38f, back ? -0.42f : 0.22f);
        b.ink.joint(hip, hip + Vec2{side * b.r * 0.34f, b.r * (0.06f + sw * 0.16f)},
                    hip + Vec2{side * b.r * 0.3f, b.r * (0.4f + sw * 0.26f)}, b.r * 0.17f, back ? b.shade : b.body);
    }
    Vec2 tail = b.at(0, -0.72f);
    b.ink.joint(tail, tail + Vec2{std::sin(a * 0.5f) * b.r * 0.3f, -b.r * 0.3f},
                tail + Vec2{std::sin(a * 0.5f + 0.8f) * b.r * 0.5f, -b.r * 0.54f}, b.r * 0.1f, b.shade);
    b.ink.blob(b.at(0, -0.42f), b.r * 0.42f, b.r * 0.42f, b.body);
    b.ink.blob(b.at(0, 0.06f), b.r * 0.48f, b.r * 0.5f, b.body);
    for (int k = 0; k < 4; ++k) {
        float y = -0.6f + fi(k) * 0.22f;
        b.ink.spike(b.at(0, y + 0.08f), b.at(0, y - 0.18f), b.r * 0.1f, BONE);
        for (float s : {-1.0f, 1.0f})
            line(b.at(s * 0.1f, y + 0.12f), b.at(s * 0.36f, y + 0.18f), b.r * 0.05f, darken(b.body, 0.3f));
    }
    Vec2 h = b.at(std::sin(a * 0.5f) * 0.04f, 0.5f);
    for (float s : {-1.0f, 1.0f})
        b.ink.spike(h + Vec2{s * b.r * 0.26f, -b.r * 0.12f}, h + Vec2{s * b.r * 0.62f, -b.r * 0.5f}, b.r * 0.13f,
                    b.body);
    b.ink.blob(h, b.r * 0.38f, b.r * 0.34f, b.light);
    b.ink.blob(h + Vec2{0, b.r * 0.28f}, b.r * 0.24f, b.r * 0.22f, b.body);
    b.grin(h + Vec2{0, b.r * 0.34f}, b.r * 0.22f, b.r * (0.12f + 0.05f * std::sin(a * 0.5f)), 5);
    for (float s : {-1.0f, 1.0f})
        b.ember(h + Vec2{s * b.r * 0.18f, -b.r * 0.04f}, b.r * 0.09f, Color{255, 226, 80, 255});
    return {h, b.r * 0.4f};
}

// A knuckle-dragging gorilla in a broken chain collar.
MonsterHead brute(const Beast& b) {
    b.shadow(1.05f);
    float s = b.step;
    for (float d : {-1.0f, 1.0f})
        b.ink.stick(b.at(d * 0.32f, 0.5f), b.at(d * 0.38f, 0.86f + d * s * 0.05f), b.r * 0.34f, b.shade);
    b.ink.blob(b.at(0, 0.1f), b.r * 0.66f, b.r * 0.66f, b.body);
    ellipse(b.g, b.at(0, 0.26f), b.r * 0.42f, b.r * 0.42f, mix(b.body, BONE, 0.42f));
    line(b.at(0, 0.0f), b.at(0, 0.56f), b.r * 0.04f, b.shade);
    for (int k = 0; k < 2; ++k)
        line(b.at(-0.24f, 0.2f + fi(k) * 0.18f), b.at(0.24f, 0.2f + fi(k) * 0.18f), b.r * 0.04f, b.shade);
    for (float d : {-1.0f, 1.0f}) {
        Vec2 sh = b.at(d * 0.68f, -0.3f), el = b.at(d * 1.02f, 0.2f), fist = b.at(d * 0.86f, 0.72f - d * s * 0.09f);
        b.ink.joint(sh, el, fist, b.r * 0.4f, b.body);
        b.ink.blob(sh, b.r * 0.4f, b.r * 0.36f, b.body);
        b.sheen(sh + Vec2{-b.r * 0.08f, -b.r * 0.16f}, b.r * 0.36f);
        b.ink.blob(fist, b.r * 0.29f, b.r * 0.24f, b.shade);
        for (int k = -1; k <= 1; ++k) disc(b.g, fist + Vec2{fi(k) * b.r * 0.15f, b.r * 0.12f}, b.r * 0.075f, b.body);
        line(el + Vec2{-b.r * 0.2f, b.r * 0.16f}, el + Vec2{b.r * 0.16f, b.r * 0.2f}, b.r * 0.12f, DARK);
    }
    // A slave chain across the chest.
    for (int k = 0; k < 7; ++k) {
        float a = 0.35f + fi(k) * 0.41f;
        Vec2 link = b.at(std::cos(a) * 0.46f, -0.3f + std::sin(a) * 0.24f);
        disc(b.g, link, b.r * 0.085f + b.ink.w * 0.6f, b.ink.line_col);
        disc(b.g, link, b.r * 0.085f, k % 2 ? STEEL : darken(STEEL, 0.3f));
    }
    Vec2 h = b.at(0, -0.52f);
    b.ink.spike(h + Vec2{0, -b.r * 0.14f}, h + Vec2{0, -b.r * 0.6f}, b.r * 0.24f, b.shade);
    b.ink.blob(h, b.r * 0.38f, b.r * 0.36f, b.body);
    ellipse(b.g, h + Vec2{0, b.r * 0.12f}, b.r * 0.29f, b.r * 0.21f, mix(b.body, BONE, 0.42f));
    line(h + Vec2{-b.r * 0.32f, -b.r * 0.12f}, h + Vec2{0, -b.r * 0.03f}, b.r * 0.12f, b.ink.line_col);
    line(h + Vec2{b.r * 0.32f, -b.r * 0.12f}, h + Vec2{0, -b.r * 0.03f}, b.r * 0.12f, b.ink.line_col);
    for (float d : {-1.0f, 1.0f}) b.ember(h + Vec2{d * b.r * 0.15f, b.r * 0.0f}, b.r * 0.06f, Color{255, 190, 70, 255});
    b.grin(h + Vec2{0, b.r * 0.22f}, b.r * 0.21f, b.r * 0.08f, 4);
    for (float d : {-1.0f, 1.0f})
        b.ink.spike(h + Vec2{d * b.r * 0.18f, b.r * 0.26f}, h + Vec2{d * b.r * 0.26f, -b.r * 0.06f}, b.r * 0.06f, BONE);
    return {h, b.r * 0.4f};
}

// A bloated bladder of blast-gas waddling on tiny legs.
MonsterHead exploder(const Beast& b) {
    b.shadow(0.9f);
    float puff = 1.0f + 0.07f * std::sin(b.m.anim * 8.0f);
    glow(b.g, b.at(0, 0), b.r * 1.9f * puff, Color{230, 255, 90, 90});
    for (float d : {-1.0f, 1.0f}) {
        b.ink.stick(b.at(d * 0.3f, 0.68f), b.at(d * 0.38f, 0.94f + d * b.step * 0.05f), b.r * 0.2f, b.shade);
        b.ink.stick(b.at(d * 0.86f, 0.0f), b.at(d * 1.12f, -0.2f + d * b.step * 0.1f), b.r * 0.16f, b.body);
    }
    b.ink.blob(b.at(0, 0.04f), b.r * 0.9f * puff, b.r * 0.84f * puff, b.body);
    // Hot gas showing through stretched skin.
    glow(b.g, b.at(0, 0.18f), b.r * 0.9f,
         Color{255, 226, 90, static_cast<unsigned char>(150 + 80 * std::sin(b.m.anim * 8.0f))});
    for (int k = 0; k < 6; ++k) {
        float a = fi(k) * 1.05f + 0.4f;
        Vec2 p = b.at(std::cos(a) * 0.3f, 0.08f + std::sin(a) * 0.3f),
             q = b.at(std::cos(a + 0.24f) * 0.76f, 0.04f + std::sin(a + 0.24f) * 0.7f);
        line(p, q, b.r * 0.06f, darken(b.body, 0.42f));
    }
    for (Vec2 q : {Vec2{-0.52f, -0.28f}, Vec2{0.5f, 0.32f}, Vec2{-0.36f, 0.5f}, Vec2{0.58f, -0.24f}}) {
        b.ink.blob(b.at(q.x, q.y), b.r * 0.13f, b.r * 0.12f, Color{255, 246, 150, 255});
    }
    // Stitched valve on top, spitting sparks.
    b.ink.slab(b.m.at.x - b.r * 0.14f, b.m.at.y - b.r * 1.06f, b.r * 0.28f, b.r * 0.26f, 0.3f, STEEL);
    b.ember(b.at(std::sin(b.t * 30.0f) * 0.05f, -1.16f), b.r * (0.09f + 0.03f * std::sin(b.t * 26.0f)),
            Color{255, 170, 60, 255});
    b.pupil(b.at(-0.26f, -0.22f), b.r * 0.18f, WHITE, 0.3f, 0.1f);
    b.pupil(b.at(0.24f, -0.26f), b.r * 0.14f, WHITE, -0.3f, 0.1f);
    b.grin(b.at(0, 0.16f), b.r * 0.4f, b.r * 0.11f, 7);
    return {b.at(0, -0.3f), b.r * 0.7f};
}

// A frilled lizard that rears up to spit.
MonsterHead spitter(const Beast& b) {
    b.shadow(0.85f);
    float gulp = 0.5f + 0.5f * std::sin(b.m.anim * 4.0f);
    b.ink.joint(b.at(0.3f, 0.6f), b.at(0.84f, 0.76f), b.at(1.02f, 0.36f + 0.08f * std::sin(b.m.anim * 3.0f)),
                b.r * 0.2f, b.shade);
    for (float d : {-1.0f, 1.0f}) {
        b.ink.joint(b.at(d * 0.36f, 0.4f), b.at(d * 0.68f, 0.56f), b.at(d * 0.56f, 0.9f + d * b.step * 0.05f),
                    b.r * 0.22f, b.body);
    }
    b.ink.blob(b.at(0, 0.44f), b.r * 0.5f, b.r * 0.46f, b.body);
    b.ink.stick(b.at(0, 0.34f), b.at(0, -0.2f), b.r * 0.44f, b.body);
    // Acid sac swelling in the throat.
    b.ink.blob(b.at(0, 0.14f), b.r * (0.24f + 0.1f * gulp), b.r * (0.26f + 0.08f * gulp), Color{190, 255, 110, 255});
    glow(b.g, b.at(0, 0.14f), b.r * 0.7f, Color{190, 255, 100, 110});
    Vec2 h = b.at(0, -0.44f);
    float open = 0.85f + 0.15f * gulp;
    for (int k = -3; k <= 3; ++k) {
        float a = -PI * 0.5f + fi(k) * 0.42f;
        Vec2 tip = h + Vec2{std::cos(a) * b.r * 1.0f * open, std::sin(a) * b.r * 0.72f * open};
        b.ink.spike(h, tip, b.r * 0.25f, k % 2 ? Color{255, 130, 90, 255} : Color{250, 190, 90, 255});
    }
    b.ink.blob(h, b.r * 0.42f, b.r * 0.36f, b.light);
    b.ink.blob(h + Vec2{0, b.r * 0.24f}, b.r * 0.3f, b.r * 0.17f, b.body);
    ellipse(b.g, h + Vec2{0, b.r * 0.28f}, b.r * 0.17f, b.r * (0.05f + 0.08f * gulp), Color{180, 255, 90, 255});
    for (float d : {-1.0f, 1.0f}) {
        Vec2 e = h + Vec2{d * b.r * 0.28f, -b.r * 0.14f};
        b.ink.blob(e, b.r * 0.15f, b.r * 0.15f, Color{246, 236, 110, 255});
        DrawRectangleRec({e.x - b.r * 0.03f, e.y - b.r * 0.12f, b.r * 0.06f, b.r * 0.24f}, Color{20, 10, 16, 255});
    }
    return {h, b.r * 0.44f};
}

// A plumed legionary; its tower shield is drawn separately while it lasts.
MonsterHead shielder(const Beast& b) {
    b.shadow(0.85f);
    Color bronze{206, 156, 84, 255};
    for (float d : {-1.0f, 1.0f}) {
        b.ink.stick(b.at(d * 0.24f, 0.5f), b.at(d * 0.26f, 0.9f + d * b.step * 0.05f), b.r * 0.24f, b.body);
        line(b.at(d * 0.26f, 0.66f), b.at(d * 0.26f, 0.88f), b.r * 0.2f, bronze);
    }
    b.ink.stick(b.at(0.62f, 0.1f), b.at(0.78f, 0.44f), b.r * 0.2f, b.body);
    line(b.at(0.8f, 0.72f), b.at(0.8f, -1.12f), b.r * 0.12f, b.ink.line_col);
    line(b.at(0.8f, 0.72f), b.at(0.8f, -1.12f), b.r * 0.06f, Color{140, 100, 64, 255});
    b.ink.spike(b.at(0.8f, -1.06f), b.at(0.8f, -1.52f), b.r * 0.11f, STEEL);
    b.ink.plate(b.at(-0.56f, -0.18f), b.at(0.56f, -0.18f), b.at(0.42f, 0.5f), b.at(-0.42f, 0.5f), bronze);
    ellipse(b.g, b.at(0, 0.06f), b.r * 0.34f, b.r * 0.12f, brighten(bronze, 0.3f));
    for (int k = -2; k <= 2; ++k)
        DrawRectangleRec(
            {b.m.at.x + fi(k) * b.r * 0.18f - b.r * 0.07f, b.m.at.y + b.r * 0.44f, b.r * 0.14f, b.r * 0.24f},
            k % 2 ? Color{150, 48, 44, 255} : Color{186, 62, 54, 255});
    for (float d : {-1.0f, 1.0f}) b.ink.blob(b.at(d * 0.58f, -0.14f), b.r * 0.24f, b.r * 0.18f, bronze);
    Vec2 h = b.at(0, -0.5f);
    for (int k = -3; k <= 3; ++k)
        b.ink.spike(h + Vec2{fi(k) * b.r * 0.1f, -b.r * 0.32f},
                    h + Vec2{fi(k) * b.r * 0.17f + b.step * b.r * 0.04f, -b.r * (0.8f - 0.05f * std::abs(fi(k)))},
                    b.r * 0.08f, Color{208, 58, 54, 255});
    b.ink.blob(h, b.r * 0.4f, b.r * 0.42f, bronze);
    DrawRectangleRounded({h.x - b.r * 0.3f, h.y - b.r * 0.1f, b.r * 0.6f, b.r * 0.16f}, 0.5f, 4, DARK);
    DrawRectangleRec({h.x - b.r * 0.06f, h.y - b.r * 0.1f, b.r * 0.12f, b.r * 0.46f}, DARK);
    for (float d : {-1.0f, 1.0f})
        b.ember(h + Vec2{d * b.r * 0.16f, -b.r * 0.02f}, b.r * 0.05f, Color{255, 90, 60, 255});
    return {h, b.r * 0.42f};
}

// Three monsters sharing one skin of slime.
MonsterHead splitter(const Beast& b) {
    b.shadow(1.0f);
    float w = b.m.anim * 4.0f;
    Color gel = with_alpha(b.body, 0.86f);
    std::array<Vec2, 3> lobe{b.at(-0.46f + 0.05f * std::sin(w), 0.26f), b.at(0.46f + 0.05f * std::cos(w), 0.28f),
                             b.at(0, -0.36f + 0.06f * std::sin(w * 0.8f))};
    for (auto q : lobe) ellipse(b.g, q, b.r * 0.6f + b.ink.w, b.r * 0.56f + b.ink.w, b.ink.line_col);
    ellipse(b.g, b.at(0, 0.68f), b.r * 0.92f + b.ink.w, b.r * 0.24f + b.ink.w, b.ink.line_col);
    ellipse(b.g, b.at(0, 0.68f), b.r * 0.92f, b.r * 0.24f, b.shade);
    for (auto q : lobe) ellipse(b.g, q, b.r * 0.6f, b.r * 0.56f, gel);
    for (size_t k = 0; k < 3; ++k) {
        Vec2 q = lobe[k];
        disc(b.g, q + Vec2{0, b.r * 0.04f}, b.r * 0.34f, with_alpha(b.shade, 0.75f));
        glow(b.g, q + Vec2{-b.r * 0.2f, -b.r * 0.26f}, b.r * 0.28f, Color{255, 255, 255, 150});
        float look = std::sin(w * 0.4f + static_cast<float>(k)) * 0.35f;
        b.pupil(q + Vec2{-b.r * 0.12f, -b.r * 0.04f}, b.r * 0.11f, Color{255, 246, 200, 255}, look);
        b.pupil(q + Vec2{b.r * 0.14f, -b.r * 0.02f}, b.r * 0.09f, Color{255, 246, 200, 255}, look);
        ellipse(b.g, q + Vec2{0, b.r * 0.18f}, b.r * 0.12f, b.r * 0.06f, Color{58, 12, 22, 255});
    }
    line(b.at(0, -0.02f), b.at(0, 0.7f), b.r * 0.06f, with_alpha(b.ink.line_col, 0.7f));
    line(b.at(-0.3f, -0.14f), b.at(0.3f, -0.14f), b.r * 0.06f, with_alpha(b.ink.line_col, 0.5f));
    return {lobe[2], b.r * 0.55f};
}

// An antlered shaman with a leaf-hung staff.
MonsterHead healer(const Beast& b) {
    b.shadow(0.85f);
    float hov = std::sin(b.t * 3.0f + b.m.at.x) * 0.04f;
    Color leaf{96, 190, 92, 255}, bark{116, 82, 54, 255};
    glow(b.g, b.at(0, 0), b.r * 1.9f, Color{100, 250, 150, 76});
    for (int pass = 0; pass < 2; ++pass)
        for (int k = 0; k < 5; ++k) {
            float o = pass == 0 ? b.ink.w : 0.0f;
            float x = -0.56f + fi(k) * 0.28f;
            fill_tri(b.at(x - 0.22f, 0.3f) + Vec2{-o, 0}, b.at(x + 0.22f, 0.3f) + Vec2{o, 0},
                     b.at(x + std::sin(b.t * 3.0f + fi(k)) * 0.04f, 0.98f) + Vec2{0, o * 1.6f},
                     pass == 0 ? b.ink.line_col : (k % 2 ? b.body : b.shade));
        }
    b.ink.plate(b.at(-0.3f, -0.26f), b.at(0.3f, -0.26f), b.at(0.6f, 0.42f), b.at(-0.6f, 0.42f), b.body);
    for (int k = -2; k <= 2; ++k)
        ellipse(b.g, b.at(fi(k) * 0.2f, -0.06f + 0.04f * std::abs(fi(k))), b.r * 0.14f, b.r * 0.09f,
                k % 2 ? leaf : brighten(leaf, 0.25f));
    b.ink.stick(b.at(-0.42f, 0.0f), b.at(-0.72f, 0.26f), b.r * 0.17f, b.body);
    Vec2 h = b.at(0, -0.52f + hov);
    for (float d : {-1.0f, 1.0f}) {
        Vec2 a = h + Vec2{d * b.r * 0.2f, -b.r * 0.26f}, m = h + Vec2{d * b.r * 0.5f, -b.r * 0.62f},
             e = h + Vec2{d * b.r * 0.44f, -b.r * 1.02f};
        b.ink.joint(a, m, e, b.r * 0.09f, BONE);
        b.ink.stick(m, m + Vec2{d * b.r * 0.28f, -b.r * 0.2f}, b.r * 0.07f, BONE);
        ellipse(b.g, e, b.r * 0.09f, b.r * 0.06f, leaf);
    }
    // Deer-skull mask.
    b.ink.plate(h + Vec2{-b.r * 0.3f, -b.r * 0.26f}, h + Vec2{b.r * 0.3f, -b.r * 0.26f},
                h + Vec2{b.r * 0.13f, b.r * 0.42f}, h + Vec2{-b.r * 0.13f, b.r * 0.42f}, BONE);
    for (float d : {-1.0f, 1.0f}) {
        disc(b.g, h + Vec2{d * b.r * 0.15f, -b.r * 0.06f}, b.r * 0.1f, DARK);
        b.ember(h + Vec2{d * b.r * 0.15f, -b.r * 0.06f}, b.r * 0.05f, Color{120, 255, 160, 255});
    }
    Vec2 st = b.at(0.78f, -0.7f + hov * 2.0f);
    b.ink.stick(st + Vec2{0, b.r * 0.1f}, b.at(0.74f, 0.9f), b.r * 0.1f, bark);
    b.ink.stick(b.at(0.42f, 0.0f), b.at(0.74f, 0.14f), b.r * 0.17f, b.body);
    ring(b.g, st, b.r * 0.3f, bark);
    glow(b.g, st, b.r * 0.72f, Color{110, 255, 160, 200});
    disc(b.g, st, b.r * 0.15f, Color{200, 255, 220, 255});
    for (int k = 0; k < 3; ++k) {
        float a = b.t * 2.2f + fi(k) * 2.094f;
        ellipse(b.g, st + Vec2{std::cos(a) * b.r * 0.4f, std::sin(a) * b.r * 0.24f}, b.r * 0.1f, b.r * 0.06f, leaf);
    }
    return {h, b.r * 0.4f};
}

// A star-nosed mole with shovel claws.
MonsterHead burrower(const Beast& b) {
    b.shadow(0.95f);
    float dig = b.m.frozen ? 0.0f : b.m.anim * 11.0f;
    b.ink.blob(b.at(0, 0.0f), b.r * 0.7f, b.r * 0.78f, b.body);
    for (int k = 0; k < 7; ++k)
        line(b.at(-0.42f + fi(k) * 0.14f, -0.6f + 0.05f * std::abs(fi(k) - 3)), b.at(-0.48f + fi(k) * 0.16f, -0.34f),
             b.r * 0.06f, b.shade);
    ellipse(b.g, b.at(0, 0.34f), b.r * 0.46f, b.r * 0.38f, mix(b.body, BONE, 0.35f));
    for (float d : {-1.0f, 1.0f}) {
        Vec2 paw = b.at(d * 0.86f, 0.24f + 0.16f * std::sin(dig + d));
        b.ink.stick(b.at(d * 0.5f, 0.0f), paw, b.r * 0.3f, b.shade);
        for (int k = -1; k <= 2; ++k)
            b.ink.spike(paw + Vec2{(fi(k) - 0.5f) * b.r * 0.15f, b.r * 0.05f},
                        paw + Vec2{(fi(k) - 0.5f) * b.r * 0.24f + d * b.r * 0.05f, b.r * 0.52f}, b.r * 0.07f, BONE);
        b.ink.blob(paw, b.r * 0.27f, b.r * 0.2f, Color{236, 158, 150, 255});
        b.ink.blob(b.at(d * 0.26f, -0.16f), b.r * 0.15f, b.r * 0.15f, DARK);
        ring(b.g, b.at(d * 0.26f, -0.16f), b.r * 0.2f, Color{216, 170, 80, 255});
        glow(b.g, b.at(d * 0.26f, -0.16f), b.r * 0.24f, Color{255, 200, 90, 160});
    }
    line(b.at(-0.68f, -0.2f), b.at(0.68f, -0.2f), b.r * 0.06f, Color{90, 60, 40, 255});
    Vec2 n = b.at(0, 0.16f);
    for (int k = 0; k < 9; ++k) {
        float a = fi(k) * 0.698f + std::sin(b.t * 6.0f) * 0.15f;
        b.ink.stick(n, n + Vec2{std::cos(a), std::sin(a)} * (b.r * 0.26f), b.r * 0.07f, Color{255, 138, 158, 255});
    }
    disc(b.g, n, b.r * 0.13f, Color{255, 186, 196, 255});
    for (float d : {-1.0f, 1.0f})
        DrawRectangleRec({b.m.at.x + d * b.r * 0.07f - b.r * 0.06f, b.m.at.y + b.r * 0.46f, b.r * 0.12f, b.r * 0.2f},
                         BONE);
    return {b.at(0, -0.24f), b.r * 0.6f};
}

// Bare-chested, twin-axed, louder as it bleeds.
MonsterHead berserker(const Beast& b) {
    b.shadow(0.95f);
    float swing = b.m.frozen ? 0.0f : std::sin(b.m.anim * (9.0f + 9.0f * b.m.rage));
    for (float d : {-1.0f, 1.0f}) {
        b.ink.stick(b.at(d * 0.26f, 0.46f), b.at(d * 0.32f, 0.88f + d * b.step * 0.08f), b.r * 0.28f,
                    Color{104, 74, 52, 255});
        ellipse(b.g, b.at(d * 0.32f, 0.9f + d * b.step * 0.08f), b.r * 0.2f, b.r * 0.11f, Color{60, 42, 34, 255});
    }
    for (float d : {-1.0f, 1.0f}) {
        Vec2 hand = b.at(d * 0.92f, 0.04f - d * swing * 0.22f);
        Vec2 dir = Vec2{d * 0.35f, -1.0f + d * swing * 0.2f}.normalized(), n{-dir.y, dir.x};
        Vec2 head = hand + dir * (b.r * 0.66f);
        b.ink.stick(hand - dir * (b.r * 0.26f), head, b.r * 0.09f, Color{120, 84, 54, 255});
        for (float e : {-1.0f, 1.0f}) {
            b.ink.plate(head + dir * (b.r * 0.1f), head - dir * (b.r * 0.12f),
                        head - dir * (b.r * 0.32f) + n * (e * b.r * 0.38f),
                        head + dir * (b.r * 0.3f) + n * (e * b.r * 0.38f), STEEL);
            line(head - dir * (b.r * 0.3f) + n * (e * b.r * 0.38f), head + dir * (b.r * 0.28f) + n * (e * b.r * 0.38f),
                 b.r * 0.05f, WHITE);
        }
        b.ink.joint(b.at(d * 0.5f, -0.18f), b.at(d * 0.82f, 0.18f), hand, b.r * 0.25f, b.body);
    }
    b.ink.plate(b.at(-0.56f, -0.3f), b.at(0.56f, -0.3f), b.at(0.32f, 0.48f), b.at(-0.32f, 0.48f), b.body);
    line(b.at(0, -0.2f), b.at(0, 0.36f), b.r * 0.05f, b.shade);
    for (float d : {-1.0f, 1.0f}) {
        line(b.at(d * 0.06f, 0.0f), b.at(d * 0.38f, -0.06f), b.r * 0.05f, b.shade);
        line(b.at(d * 0.14f, -0.24f), b.at(d * 0.44f, 0.18f), b.r * 0.08f, Color{246, 240, 226, 235});
    }
    DrawRectangleRec({b.m.at.x - b.r * 0.36f, b.m.at.y + b.r * 0.4f, b.r * 0.72f, b.r * 0.14f}, Color{70, 48, 36, 255});
    disc(b.g, b.at(0, 0.47f), b.r * 0.1f, Color{230, 186, 84, 255});
    Vec2 h = b.at(0, -0.56f);
    for (int k = 0; k < 5; ++k)
        b.ink.spike(h + Vec2{(fi(k) - 2) * b.r * 0.08f, -b.r * 0.26f},
                    h + Vec2{(fi(k) - 2) * b.r * 0.14f, -b.r * (0.72f + 0.1f * (2 - std::abs(fi(k) - 2)))}, b.r * 0.08f,
                    k % 2 ? Color{255, 150, 50, 255} : Color{255, 92, 46, 255});
    b.ink.blob(h, b.r * 0.34f, b.r * 0.34f, b.light);
    DrawRectangleRec({h.x - b.r * 0.32f, h.y - b.r * 0.1f, b.r * 0.64f, b.r * 0.15f}, Color{246, 240, 226, 255});
    for (float d : {-1.0f, 1.0f})
        b.ember(h + Vec2{d * b.r * 0.14f, -b.r * 0.02f}, b.r * 0.07f, Color{255, 210, 60, 255});
    b.grin(h + Vec2{0, b.r * 0.19f}, b.r * 0.2f, b.r * (0.08f + 0.05f * b.m.rage), 5);
    return {h, b.r * 0.36f};
}

// The general: horned helm, cape, greatsword and the standard everyone follows.
MonsterHead warlord(const Beast& b) {
    b.shadow(1.05f);
    float wv = std::sin(b.t * 7.0f + b.m.at.x);
    Color cape{160, 34, 48, 255}, gold{240, 194, 84, 255}, iron{84, 86, 104, 255};
    Vec2 top = b.at(0.92f, -1.86f);
    b.ink.stick(b.at(0.92f, 0.7f), top, b.r * 0.1f, Color{120, 86, 56, 255});
    for (int pass = 0; pass < 2; ++pass)
        for (int k = 0; k < 4; ++k) {
            float o = pass == 0 ? b.ink.w : 0.0f;
            float x0 = fi(k) * 0.28f, x1 = x0 + 0.28f;
            float y0 = std::sin(b.t * 7.0f + fi(k) * 0.9f) * 0.07f * fi(k),
                  y1 = std::sin(b.t * 7.0f + fi(k + 1) * 0.9f) * 0.07f * fi(k + 1);
            float cut = k == 3 ? 0.2f : 0.0f;
            fill_quad(top + Vec2{x0 * b.r, y0 * b.r - o}, top + Vec2{x1 * b.r + o, (y1 + cut) * b.r - o},
                      top + Vec2{x1 * b.r + o, (y1 + 0.76f - cut) * b.r + o},
                      top + Vec2{x0 * b.r, (y0 + 0.76f) * b.r + o}, pass == 0 ? b.ink.line_col : cape);
        }
    disc(b.g, top + Vec2{b.r * 0.5f, b.r * (0.38f + 0.05f * wv)}, b.r * 0.2f, gold);
    disc(b.g, top + Vec2{b.r * 0.5f, b.r * (0.36f + 0.05f * wv)}, b.r * 0.13f, DARK);
    b.ink.plate(b.at(-0.46f, -0.3f), b.at(0.46f, -0.3f), b.at(0.8f + wv * 0.03f, 0.88f),
                b.at(-0.8f + wv * 0.03f, 0.88f), cape);
    for (float d : {-1.0f, 1.0f})
        b.ink.stick(b.at(d * 0.26f, 0.5f), b.at(d * 0.3f, 0.9f + d * b.step * 0.05f), b.r * 0.28f, iron);
    b.ink.plate(b.at(-0.58f, -0.28f), b.at(0.58f, -0.28f), b.at(0.38f, 0.5f), b.at(-0.38f, 0.5f), iron);
    fill_tri(b.at(-0.3f, -0.2f), b.at(0.3f, -0.2f), b.at(0, 0.34f), gold);
    fill_tri(b.at(-0.19f, -0.15f), b.at(0.19f, -0.15f), b.at(0, 0.2f), iron);
    Vec2 grip = b.at(-0.84f, 0.3f);
    b.ink.spike(grip + Vec2{0, -b.r * 0.1f}, grip + Vec2{-b.r * 0.12f, -b.r * 1.42f}, b.r * 0.13f,
                Color{204, 212, 230, 255});
    line(grip + Vec2{-b.r * 0.01f, -b.r * 0.2f}, grip + Vec2{-b.r * 0.1f, -b.r * 1.2f}, b.r * 0.04f, STEEL);
    b.ink.stick(grip + Vec2{-b.r * 0.24f, -b.r * 0.12f}, grip + Vec2{b.r * 0.22f, -b.r * 0.08f}, b.r * 0.1f, gold);
    b.ink.joint(b.at(-0.54f, -0.12f), b.at(-0.86f, 0.06f), grip, b.r * 0.24f, b.body);
    b.ink.joint(b.at(0.54f, -0.12f), b.at(0.84f, 0.1f), b.at(0.92f, -0.1f), b.r * 0.24f, b.body);
    for (float d : {-1.0f, 1.0f}) {
        b.ink.blob(b.at(d * 0.6f, -0.26f), b.r * 0.28f, b.r * 0.22f, iron);
        b.ink.spike(b.at(d * 0.68f, -0.4f), b.at(d * 0.84f, -0.78f), b.r * 0.09f, gold);
    }
    Vec2 h = b.at(0, -0.56f);
    for (float d : {-1.0f, 1.0f})
        b.ink.joint(h + Vec2{d * b.r * 0.28f, -b.r * 0.14f}, h + Vec2{d * b.r * 0.66f, -b.r * 0.22f},
                    h + Vec2{d * b.r * 0.72f, -b.r * 0.64f}, b.r * 0.14f, BONE);
    b.ink.blob(h, b.r * 0.36f, b.r * 0.38f, iron);
    ellipse(b.g, h + Vec2{0, b.r * 0.08f}, b.r * 0.25f, b.r * 0.24f, DARK);
    DrawRectangleRec({h.x - b.r * 0.05f, h.y - b.r * 0.34f, b.r * 0.1f, b.r * 0.48f}, gold);
    for (float d : {-1.0f, 1.0f})
        b.ember(h + Vec2{d * b.r * 0.13f, b.r * 0.03f}, b.r * 0.06f, Color{255, 180, 60, 255});
    return {h, b.r * 0.4f};
}

// A legless reaper made of smoke, scythes for hands.
MonsterHead phantom(const Beast& b) {
    float hov = std::sin(b.t * 4.0f + b.m.at.x) * 0.06f;
    ellipse(b.g, b.at(0, 0.98f), b.r * 0.5f, b.r * 0.16f, Color{0, 0, 0, 60});
    glow(b.g, b.at(0, 0), b.r * 1.9f, Color{160, 90, 255, 96});
    for (int k = 6; k >= 0; --k) {
        float u = fi(k) / 6.0f;
        Vec2 q = b.at(std::sin(b.t * 5.0f + u * 4.0f) * 0.26f * u, -0.05f + hov + u * 0.92f);
        ellipse(b.g, q, b.r * (0.5f - 0.4f * u), b.r * 0.24f,
                with_alpha(mix(b.shade, Color{70, 30, 130, 255}, u), 0.92f - u * 0.5f));
    }
    for (float d : {-1.0f, 1.0f}) {
        Vec2 hand = b.at(d * 0.84f, 0.1f + hov + 0.08f * std::sin(b.t * 5.0f + d));
        b.ink.joint(b.at(d * 0.34f, -0.18f + hov), b.at(d * 0.72f, -0.24f + hov), hand, b.r * 0.15f, b.body);
        std::array<Vec2, 7> q{};
        std::array<float, 7> w{}, inked{};
        for (size_t k = 0; k < q.size(); ++k) {
            float u = fi(static_cast<int>(k)) / 6.0f;
            q[k] = hand + Vec2{d * b.r * (0.3f * std::sin(u * 2.4f)), b.r * 0.72f * u};
            w[k] = b.r * 0.2f * (1.08f - u);
            inked[k] = w[k] + b.ink.w * 1.8f;
        }
        disc(b.g, hand, inked[0] * 0.5f, b.ink.line_col);
        band(q, inked, b.ink.line_col);
        disc(b.g, hand, w[0] * 0.5f, Color{216, 200, 255, 255});
        band(q, w, Color{216, 200, 255, 255});
    }
    Vec2 h = b.at(0, -0.4f + hov);
    b.ink.spike(h + Vec2{0, -b.r * 0.1f}, h + Vec2{b.r * 0.12f * std::sin(b.t * 3.0f), -b.r * 0.82f}, b.r * 0.4f,
                b.body);
    b.ink.blob(h, b.r * 0.46f, b.r * 0.42f, b.body);
    ellipse(b.g, h + Vec2{0, b.r * 0.06f}, b.r * 0.34f, b.r * 0.32f, Color{16, 6, 32, 255});
    for (float d : {-1.0f, 1.0f}) {
        Vec2 e = h + Vec2{d * b.r * 0.15f, b.r * 0.02f};
        glow(b.g, e, b.r * 0.36f, Color{220, 130, 255, 230});
        fill_tri(e + Vec2{-d * b.r * 0.12f, b.r * 0.03f}, e + Vec2{d * b.r * 0.14f, -b.r * 0.1f},
                 e + Vec2{d * b.r * 0.06f, b.r * 0.1f}, Color{250, 220, 255, 255});
    }
    return {h, b.r * 0.46f};
}

// A steam-driven war rhino: all armor, one horn.
MonsterHead juggernaut(const Beast& b) {
    b.shadow(1.15f);
    Color iron{104, 110, 128, 255}, brass{214, 164, 82, 255};
    float s = b.step;
    for (float d : {-1.0f, 1.0f})
        for (float y : {-0.34f, 0.52f}) {
            float lift = (y > 0 ? s : -s) * d * 0.06f;
            b.ink.slab(b.m.at.x + d * b.r * 0.72f - b.r * 0.2f, b.m.at.y + (y + lift) * b.r, b.r * 0.4f, b.r * 0.46f,
                       0.4f, darken(iron, 0.35f));
            for (int k = -1; k <= 1; ++k)
                disc(b.g, b.at(d * 0.72f + fi(k) * 0.12f, y + lift + 0.43f), b.r * 0.06f, brass);
        }
    for (float d : {-1.0f, 1.0f}) {
        b.ink.slab(b.m.at.x + d * b.r * 0.38f - b.r * 0.09f, b.m.at.y - b.r * 1.12f, b.r * 0.18f, b.r * 0.4f, 0.2f,
                   brass);
        float ph = std::fmod(b.t * 1.3f + d * 0.25f + 1.0f, 1.0f);
        disc(b.g, b.at(d * 0.38f, -1.16f - ph * 0.6f), b.r * (0.1f + 0.2f * ph),
             Color{190, 190, 200, static_cast<unsigned char>(150 * (1 - ph))});
    }
    b.ink.blob(b.at(0, -0.08f), b.r * 0.78f, b.r * 0.86f, b.body);
    for (int k = 0; k < 3; ++k) {
        float y = -0.62f + fi(k) * 0.32f, w = 0.62f + 0.1f * fi(k);
        b.ink.plate(b.at(-w, y), b.at(w, y), b.at(w + 0.06f, y + 0.26f), b.at(-w - 0.06f, y + 0.26f),
                    k % 2 ? iron : brighten(iron, 0.14f));
        line(b.at(-w + 0.06f, y + 0.05f), b.at(w - 0.06f, y + 0.05f), b.r * 0.045f, Color{216, 222, 236, 150});
        for (float d : {-1.0f, 1.0f}) disc(b.g, b.at(d * (w - 0.12f), y + 0.15f), b.r * 0.055f, brass);
    }
    glow(b.g, b.at(0, -0.12f), b.r * 0.5f, Color{255, 130, 40, 150});
    Vec2 h = b.at(0, 0.44f);
    for (float d : {-1.0f, 1.0f})
        b.ink.spike(h + Vec2{d * b.r * 0.34f, -b.r * 0.2f}, h + Vec2{d * b.r * 0.66f, -b.r * 0.5f}, b.r * 0.13f,
                    b.body);
    b.ink.plate(h + Vec2{-b.r * 0.48f, -b.r * 0.32f}, h + Vec2{b.r * 0.48f, -b.r * 0.32f},
                h + Vec2{b.r * 0.3f, b.r * 0.42f}, h + Vec2{-b.r * 0.3f, b.r * 0.42f}, iron);
    line(h + Vec2{-b.r * 0.38f, -b.r * 0.24f}, h + Vec2{b.r * 0.38f, -b.r * 0.24f}, b.r * 0.06f,
         Color{216, 222, 236, 190});
    for (float d : {-1.0f, 1.0f}) {
        DrawRectangleRec({h.x + d * b.r * 0.26f - b.r * 0.12f, h.y - b.r * 0.1f, b.r * 0.24f, b.r * 0.09f}, DARK);
        b.ember(h + Vec2{d * b.r * 0.26f, -b.r * 0.06f}, b.r * 0.05f, Color{255, 110, 50, 255});
    }
    b.ink.spike(h + Vec2{0, b.r * 0.1f}, h + Vec2{0, b.r * 0.92f}, b.r * 0.19f, BONE);
    line(h + Vec2{-b.r * 0.05f, b.r * 0.16f}, h + Vec2{-b.r * 0.01f, b.r * 0.7f}, b.r * 0.05f, WHITE);
    return {b.at(0, -0.4f), b.r * 0.7f};
}

// A hovering jammer drone with a scanning lens.
MonsterHead disruptor(const Beast& b) {
    float hov = std::sin(b.t * 3.4f + b.m.at.x) * 0.08f;
    ellipse(b.g, b.at(0, 1.0f), b.r * 0.62f, b.r * 0.18f, Color{0, 0, 0, 70});
    Color hull{196, 206, 222, 255}, dark{54, 62, 84, 255}, cy{90, 236, 255, 255};
    glow(b.g, b.at(0, 0.62f + hov), b.r * 0.8f, Color{90, 230, 255, 130});
    for (float d : {-1.0f, 1.0f}) {
        Vec2 e = b.at(d * 1.04f, -0.26f + hov);
        b.ink.joint(b.at(d * 0.5f, 0.0f + hov), b.at(d * 0.9f, 0.14f + hov), e, b.r * 0.14f, dark);
        for (float f : {-1.0f, 1.0f}) b.ink.stick(e, e + Vec2{f * b.r * 0.15f, -b.r * 0.32f}, b.r * 0.08f, hull);
        glow(b.g, e + Vec2{0, -b.r * 0.32f}, b.r * 0.46f, with_alpha(cy, 0.7f));
        Vec2 a = e + Vec2{-b.r * 0.15f, -b.r * 0.32f};
        for (int k = 1; k <= 3; ++k) {
            Vec2 q = e + Vec2{b.r * (-0.15f + 0.1f * fi(k)),
                              -b.r * (0.32f + 0.14f * std::sin(b.t * 41.0f + fi(k) * 2.0f + d))};
            line(a, q, b.r * 0.06f, WHITE);
            a = q;
        }
    }
    b.ink.plate(b.at(-0.36f, 0.3f + hov), b.at(0.36f, 0.3f + hov), b.at(0.16f, 0.7f + hov), b.at(-0.16f, 0.7f + hov),
                dark);
    b.ink.blob(b.at(0, -0.04f + hov), b.r * 0.62f, b.r * 0.56f, hull);
    ellipse(b.g, b.at(0, 0.2f + hov), b.r * 0.54f, b.r * 0.28f, Color{140, 150, 172, 255});
    line(b.at(-0.6f, 0.06f + hov), b.at(0.6f, 0.06f + hov), b.r * 0.12f, mix(b.body, cy, 0.3f));
    b.ink.stick(b.at(0.1f, -0.54f + hov), b.at(0.24f, -1.06f + hov), b.r * 0.07f, dark);
    b.ember(b.at(0.24f, -1.1f + hov), b.r * 0.08f,
            std::sin(b.t * 9.0f) > 0 ? Color{255, 80, 80, 255} : Color{120, 40, 50, 255});
    Vec2 e = b.at(0, -0.06f + hov);
    b.ink.blob(e, b.r * 0.32f, b.r * 0.32f, dark);
    ring(b.g, e, b.r * 0.3f, cy);
    b.ember(e + Vec2{std::sin(b.t * 2.6f) * b.r * 0.1f, 0}, b.r * 0.14f, cy);
    return {b.at(0, -0.2f + hov), b.r * 0.5f};
}

// A skeletal scholar reading the dead awake.
MonsterHead necromancer(const Beast& b) {
    b.shadow(0.85f);
    Color soul{120, 255, 204, 255}, robe{50, 42, 74, 255};
    float hov = std::sin(b.t * 2.6f + b.m.at.x) * 0.04f;
    glow(b.g, b.at(0, 0), b.r * 1.9f, with_alpha(soul, 0.32f));
    b.ink.plate(b.at(-0.28f, -0.28f), b.at(0.28f, -0.28f), b.at(0.66f, 0.96f), b.at(-0.66f, 0.96f), robe);
    fill_tri(b.at(-0.12f, -0.2f), b.at(0.12f, -0.2f), b.at(0, 0.9f), mix(robe, soul, 0.25f));
    for (int k = 0; k < 3; ++k) {
        line(b.at(-0.17f, 0.0f + fi(k) * 0.13f), b.at(0.17f, 0.0f + fi(k) * 0.13f), b.r * 0.06f, BONE);
    }
    for (float d : {-1.0f, 1.0f})
        b.ink.plate(b.at(d * 0.26f, -0.28f), b.at(d * 0.6f, -0.12f), b.at(d * 0.74f, 0.3f), b.at(d * 0.4f, 0.26f),
                    brighten(robe, 0.1f));
    // Open grimoire, pages lifting.
    Vec2 bk = b.at(-0.66f, 0.32f + hov);
    b.ink.plate(bk + Vec2{-b.r * 0.34f, -b.r * 0.08f}, bk, bk + Vec2{0, b.r * 0.3f},
                bk + Vec2{-b.r * 0.34f, b.r * 0.2f}, BONE);
    b.ink.plate(bk, bk + Vec2{b.r * 0.34f, -b.r * 0.08f}, bk + Vec2{b.r * 0.34f, b.r * 0.2f}, bk + Vec2{0, b.r * 0.3f},
                BONE);
    for (int k = 0; k < 3; ++k) {
        float ph = std::fmod(b.t * 0.7f + fi(k) / 3.0f, 1.0f);
        // Souls leaving the page.
        Vec2 q = bk + Vec2{std::sin(ph * 6 + fi(k)) * b.r * 0.2f, -ph * b.r * 0.9f};
        glow(b.g, q, b.r * 0.22f, with_alpha(soul, 0.8f * (1 - ph)));
        disc(b.g, q, b.r * 0.07f * (1.2f - ph), with_alpha(brighten(soul, 0.5f), 1 - ph));
    }
    Vec2 st = b.at(0.78f, -0.8f + hov);
    b.ink.stick(b.at(0.72f, 0.94f), st, b.r * 0.1f, Color{88, 70, 62, 255});
    b.ink.blob(st, b.r * 0.22f, b.r * 0.22f, BONE);
    for (float d : {-1.0f, 1.0f}) {
        b.ink.spike(st + Vec2{d * b.r * 0.16f, -b.r * 0.08f}, st + Vec2{d * b.r * 0.4f, -b.r * 0.42f}, b.r * 0.06f,
                    BONE);
        b.ember(st + Vec2{d * b.r * 0.08f, 0}, b.r * 0.05f, soul);
    }
    Vec2 h = b.at(0, -0.5f + hov);
    b.ink.spike(h + Vec2{0, -b.r * 0.12f}, h + Vec2{-b.r * 0.12f, -b.r * 0.72f}, b.r * 0.38f, robe);
    b.ink.blob(h, b.r * 0.42f, b.r * 0.38f, robe);
    b.ink.blob(h + Vec2{0, b.r * 0.06f}, b.r * 0.28f, b.r * 0.26f, BONE);
    DrawRectangleRec({h.x - b.r * 0.14f, h.y + b.r * 0.24f, b.r * 0.28f, b.r * 0.13f}, BONE);
    for (int k = -1; k <= 1; ++k)
        line(h + Vec2{fi(k) * b.r * 0.08f, b.r * 0.26f}, h + Vec2{fi(k) * b.r * 0.08f, b.r * 0.36f}, 1.2f, DARK);
    for (float d : {-1.0f, 1.0f}) {
        disc(b.g, h + Vec2{d * b.r * 0.12f, b.r * 0.04f}, b.r * 0.09f, DARK);
        b.ember(h + Vec2{d * b.r * 0.12f, b.r * 0.04f}, b.r * 0.045f, soul);
    }
    return {h, b.r * 0.42f};
}

// A gargoyle bat, wings ribbed and torn.
MonsterHead flyer(const Beast& b) {
    float flap = b.m.frozen ? 0.0f : std::sin(b.m.anim * 13.0f);
    ellipse(b.g, b.at(0, 2.0f), b.r * 0.6f, b.r * 0.2f, Color{0, 0, 0, 55});
    Color web = mix(b.body, Color{190, 70, 110, 255}, 0.35f);
    for (float d : {-1.0f, 1.0f}) {
        Vec2 root = b.at(d * 0.24f, -0.08f), wrist = b.at(d * 1.0f, -0.56f - flap * 0.42f);
        std::array<Vec2, 4> tip{b.at(d * 1.86f, -0.12f - flap * 0.7f), b.at(d * 1.42f, 0.4f - flap * 0.24f),
                                b.at(d * 0.9f, 0.54f), b.at(d * 0.38f, 0.42f)};
        for (int pass = 0; pass < 2; ++pass) {
            Color c = pass == 0 ? b.ink.line_col : web;
            float o = pass == 0 ? b.ink.w * 1.4f : 0.0f;
            for (size_t k = 0; k < 3; ++k) {
                Vec2 notch = (tip[k] + tip[k + 1]) * 0.5f + Vec2{0, -b.r * 0.2f};
                fill_tri(wrist + Vec2{0, -o}, tip[k] + Vec2{d * o, o}, notch + Vec2{0, o}, c);
                fill_tri(wrist + Vec2{0, -o}, notch + Vec2{0, o}, tip[k + 1] + Vec2{0, o}, c);
            }
            fill_tri(wrist + Vec2{0, -o}, tip[3] + Vec2{0, o}, root, c);
        }
        for (auto q : tip) line(wrist, q, b.r * 0.07f, b.shade);
        line(root, wrist, b.r * 0.14f, b.shade);
        b.ink.spike(wrist, wrist + Vec2{d * b.r * 0.06f, -b.r * 0.24f}, b.r * 0.05f, BONE);
    }
    b.ink.blob(b.at(0, 0.08f), b.r * 0.34f, b.r * 0.46f, b.body);
    ellipse(b.g, b.at(0, 0.2f), b.r * 0.2f, b.r * 0.28f, b.light);
    for (float d : {-1.0f, 1.0f}) {
        b.ink.spike(b.at(d * 0.2f, -0.44f), b.at(d * 0.42f, -1.0f), b.r * 0.15f, b.body);
        b.ink.spike(b.at(d * 0.12f, 0.46f), b.at(d * 0.16f, 0.72f), b.r * 0.05f, BONE);
    }
    Vec2 h = b.at(0, -0.34f);
    b.ink.blob(h, b.r * 0.36f, b.r * 0.32f, b.light);
    for (float d : {-1.0f, 1.0f})
        b.ember(h + Vec2{d * b.r * 0.15f, -b.r * 0.04f}, b.r * 0.085f, Color{255, 200, 70, 255});
    for (float d : {-1.0f, 1.0f})
        fill_tri(h + Vec2{d * b.r * 0.12f - b.r * 0.05f, b.r * 0.14f},
                 h + Vec2{d * b.r * 0.12f + b.r * 0.05f, b.r * 0.14f}, h + Vec2{d * b.r * 0.12f, b.r * 0.36f}, WHITE);
    return {h, b.r * 0.38f};
}

} // namespace

MonsterHead draw_creature(const Gfx& g, const MonsterPose& m) {
    float stride = m.type == EnemyType::Berserker ? 15.0f : 9.0f;
    float step = m.frozen ? 0.0f : std::sin(m.anim * stride);
    MonsterPose q = m;
    q.at.y -= std::abs(step) * m.r * 0.05f + m.hurt * m.r * 0.05f;
    Beast b{g,
            q,
            Ink{g, darken(m.body, 0.82f), std::max(1.5f, m.r * 0.06f)},
            m.r,
            m.time,
            step,
            brighten(m.body, 0.06f),
            darken(m.body, 0.34f),
            brighten(m.body, 0.24f)};
    switch (m.type) {
    case EnemyType::Walker:
        return walker(b);
    case EnemyType::Runner:
        return runner(b);
    case EnemyType::Brute:
        return brute(b);
    case EnemyType::Exploder:
        return exploder(b);
    case EnemyType::Spitter:
        return spitter(b);
    case EnemyType::Shielder:
        return shielder(b);
    case EnemyType::Splitter:
        return splitter(b);
    case EnemyType::Flyer:
        return flyer(b);
    case EnemyType::Healer:
        return healer(b);
    case EnemyType::Burrower:
        return burrower(b);
    case EnemyType::Berserker:
        return berserker(b);
    case EnemyType::Warlord:
        return warlord(b);
    case EnemyType::Phantom:
        return phantom(b);
    case EnemyType::Juggernaut:
        return juggernaut(b);
    case EnemyType::Disruptor:
        return disruptor(b);
    case EnemyType::Necromancer:
        return necromancer(b);
    case EnemyType::Barrel:
    case EnemyType::Boss:
    case EnemyType::Count:
        break;
    }
    return {m.at, m.r};
}

} // namespace ls
