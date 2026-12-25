#include "core/game.hpp"
#include "game/pen.hpp"
#include "game/render_parts.hpp"
#include <array>

namespace ls {

namespace {

float fi(int i) {
    return static_cast<float>(i);
}
Vec2 polar(float a, float d) {
    return {std::cos(a) * d, std::sin(a) * d};
}
unsigned char byte(float v) {
    return static_cast<unsigned char>(std::clamp(v, 0.0f, 255.0f));
}

// Flattened ring of light lying on the ground.
void ground_ring(const Gfx& g, Vec2 p, float rx, float ry, float w, Color c, int dashes, float spin) {
    int n = 40;
    for (int k = 0; k < n; ++k) {
        if (dashes > 0 && (k * dashes / n) % 2) continue;
        float a = fi(k) * 2 * PI / fi(n) + spin, b = fi(k + 1) * 2 * PI / fi(n) + spin;
        line(p + Vec2{std::cos(a) * rx, std::sin(a) * ry}, p + Vec2{std::cos(b) * rx, std::sin(b) * ry}, w, c);
    }
    (void)g;
}

void up_arrows(Vec2 p, float s, float t, Color c) {
    for (int k = 0; k < 2; ++k) {
        float ph = std::fmod(t * 0.9f + fi(k) * 0.5f, 1.0f);
        Vec2 q = p + Vec2{0, s * (0.7f - ph * 1.3f)};
        Color cc = with_alpha(c, std::sin(ph * PI));
        fill_quad(q + Vec2{-s * 0.5f, s * 0.3f}, q + Vec2{0, -s * 0.1f}, q + Vec2{0, s * 0.16f},
                  q + Vec2{-s * 0.5f, s * 0.56f}, cc);
        fill_quad(q + Vec2{s * 0.5f, s * 0.3f}, q + Vec2{0, -s * 0.1f}, q + Vec2{0, s * 0.16f},
                  q + Vec2{s * 0.5f, s * 0.56f}, cc);
    }
}

void belt(const Gfx& g, const StageZone& z, float t) {
    float half = std::min(155.0f, z.radius * 2.4f), w = z.radius * 0.82f;
    float top = z.pos.y - half, bot = z.pos.y + half;
    Color steel{104, 108, 124, 255}, ink{20, 18, 24, 255};
    DrawRectangleRec({z.pos.x - w - 9, top + 6, w * 2 + 18, bot - top}, Color{0, 0, 0, 90});
    DrawRectangleRec({z.pos.x - w - 9, top - 4, w * 2 + 18, bot - top + 8}, ink);
    DrawRectangleRec({z.pos.x - w, top, w * 2, bot - top}, Color{44, 44, 54, 255});
    constexpr float PITCH = 26.0f;
    float roll = std::fmod(t * 95.0f, PITCH);
    for (float y = top - PITCH + roll; y < bot; y += PITCH) {
        float a = std::max(y + 2, top), b = std::min(y + PITCH - 2, bot);
        if (b <= a) continue;
        DrawRectangleRec({z.pos.x - w + 2, a, w * 2 - 4, b - a}, Color{66, 66, 80, 255});
        DrawRectangleRec({z.pos.x - w + 2, a, w * 2 - 4, std::min(2.5f, b - a)}, Color{112, 114, 134, 255});
        float m = y + PITCH * 0.5f;
        if (m > top + 10 && m < bot - 10) {
            Color c{250, 178, 60, 215};
            fill_quad({z.pos.x - 15, m - 5}, {z.pos.x, m + 3}, {z.pos.x, m + 10}, {z.pos.x - 15, m + 2}, c);
            fill_quad({z.pos.x + 15, m - 5}, {z.pos.x, m + 3}, {z.pos.x, m + 10}, {z.pos.x + 15, m + 2}, c);
        }
    }
    for (float s : {-1.0f, 1.0f}) {
        DrawRectangleRec({z.pos.x + s * (w + 3) - 4, top - 2, 8, bot - top + 4}, steel);
        DrawRectangleRec({z.pos.x + s * (w + 3) - 4, top - 2, 2.5f, bot - top + 4}, Color{176, 182, 202, 255});
        for (float y = top + 16; y < bot; y += 34) disc(g, {z.pos.x + s * (w + 3), y}, 2.4f, ink);
    }
    for (float y : {top, bot}) {
        DrawRectangleRounded({z.pos.x - w - 13, y - 9, w * 2 + 26, 18}, 0.8f, 6, ink);
        DrawRectangleRounded({z.pos.x - w - 11, y - 7, w * 2 + 22, 14}, 0.8f, 6, Color{206, 150, 66, 255});
        DrawRectangleRounded({z.pos.x - w - 8, y - 5, w * 2 + 16, 4}, 0.8f, 6, Color{255, 220, 150, 255});
    }
}

} // namespace

void draw_stage_zones(Game& game, const Run& run) {
    const auto& g = game.gfx;
    for (const auto& z : run.zones) {
        if (!z.active) continue;
        float t = game.time + z.seed;
        Vec2 p = z.pos;
        float r = z.radius;
        Ink ink{g, Color{22, 18, 30, 255}, 2.0f};
        switch (z.kind) {
        case ZoneKind::IceSlick:
            ellipse(g, p + Vec2{0, 5}, r + 6, r * 0.62f + 6, Color{70, 130, 184, 130});
            ellipse(g, p, r + 3, r * 0.62f + 3, Color{240, 250, 255, 235});
            ellipse(g, p, r, r * 0.6f, Color{136, 206, 240, 255});
            ellipse(g, p + Vec2{-r * 0.14f, -r * 0.1f}, r * 0.74f, r * 0.38f, Color{180, 230, 250, 255});
            for (int k = 0; k < 3; ++k) {
                float x = -0.5f + fi(k) * 0.34f;
                line(p + Vec2{x * r, r * 0.2f}, p + Vec2{(x + 0.26f) * r, -r * 0.26f}, 5 - fi(k),
                     Color{255, 255, 255, 130});
            }
            break;
        case ZoneKind::LavaFissure: {
            Rng rr{static_cast<uint64_t>(z.seed * 97.0f) + 3u};
            for (int k = 0; k < 9; ++k) {
                Vec2 q = p + Vec2{std::cos(fi(k) * 0.698f) * r * 0.72f, std::sin(fi(k) * 0.698f) * r * 0.46f};
                float s = rr.uniform(10, 17);
                ellipse(g, q + Vec2{0, 3}, s + 2, s * 0.75f + 2, Color{16, 10, 14, 255});
                ellipse(g, q, s, s * 0.7f, Color{84, 66, 68, 255});
                ellipse(g, q + Vec2{-s * 0.2f, -s * 0.24f}, s * 0.55f, s * 0.3f, Color{124, 102, 100, 255});
            }
            ellipse(g, p, r * 0.62f, r * 0.38f, Color{120, 24, 10, 255});
            ellipse(g, p, r * 0.54f, r * 0.32f, Color{240, byte(84 + 90 * z.charge), 24, 255});
            ellipse(g, p, r * (0.3f + 0.14f * z.charge), r * (0.16f + 0.09f * z.charge), Color{255, 214, 96, 255});
            if (z.charge > 0.02f)
                ground_ring(g, p, r * 1.45f, r * 1.0f, 4, Color{255, 170, 60, byte(230 * z.charge)}, 16, t);
            break;
        }
        case ZoneKind::SporeCloud: {
            float fade = z.max_life > 0.0f ? std::min(1.0f, z.timer / 1.2f) : 1.0f;
            if (z.max_life < 0.0f) {
                float s = 1.0f + 0.05f * std::sin(t * 3.0f);
                ink.blob(p, r * 0.34f * s, r * 0.28f * s, Color{96, 142, 54, 255});
                for (int k = 0; k < 5; ++k)
                    ink.blob(p + Vec2{std::cos(fi(k) * 1.26f) * r * 0.2f, std::sin(fi(k) * 1.26f) * r * 0.14f},
                             r * 0.08f, r * 0.08f, Color{208, 246, 100, 255});
            }
            for (int k = 0; k < 9; ++k) {
                float a = t * 0.35f + fi(k) * 0.698f;
                float d = r * (0.5f + 0.3f * std::sin(t * 0.7f + fi(k) * 2.1f));
                glow(g, p + Vec2{std::cos(a) * d, std::sin(a) * d * 0.72f}, r * 0.5f,
                     Color{128, 200, 66, byte(76 * fade)});
            }
            break;
        }
        case ZoneKind::Leyline: {
            // A standing rune gate the squad's shots pass through.
            ground_ring(g, p, r, r * 0.52f, 5, Color{150, 96, 240, 220}, 0, 0);
            ground_ring(g, p, r * 0.8f, r * 0.41f, 3, Color{130, 226, 255, 220}, 18, t * 0.7f);
            for (int k = 0; k < 6; ++k) {
                float a = t * 0.45f + fi(k) * PI / 3;
                Vec2 q = p + Vec2{std::cos(a) * r * 0.92f, std::sin(a) * r * 0.48f};
                float h = 15 + 3 * std::sin(t * 3.0f + fi(k));
                fill_quad(q + Vec2{0, -h - 10}, q + Vec2{6, -h}, q + Vec2{0, -h + 13}, q + Vec2{-6, -h},
                          Color{34, 16, 66, 255});
                fill_quad(q + Vec2{0, -h - 7}, q + Vec2{4, -h}, q + Vec2{0, -h + 9}, q + Vec2{-4, -h},
                          Color{206, 160, 255, 255});
            }
            up_arrows(p, r * 0.36f, t, Color{226, 200, 255, 255});
            break;
        }
        case ZoneKind::Vortex: {
            float fade = std::min(1.0f, z.timer / 0.6f);
            disc(g, p, r * 0.7f, with_alpha(Color{14, 4, 30, 255}, 0.85f * fade));
            for (int arm = 0; arm < 4; ++arm) {
                std::array<Vec2, 20> q{};
                std::array<float, 20> w{};
                for (size_t k = 0; k < q.size(); ++k) {
                    float u = static_cast<float>(k) / 19.0f;
                    q[k] = p + polar(fi(arm) * PI * 0.5f - t * 4.0f + u * 3.4f, r * (1.0f - u * 0.86f));
                    w[k] = 2.0f + 17.0f * std::sin(u * PI) * (1.0f - u * 0.5f);
                }
                Color c = arm % 2 ? Color{190, 120, 255, 255} : Color{140, 70, 246, 255};
                band(q, w, with_alpha(c, 0.9f * fade));
            }
            disc(g, p, r * 0.12f, with_alpha(WHITE, 0.8f * fade));
            break;
        }
        case ZoneKind::TidePool: {
            for (int k = 0; k < 10; ++k) {
                float a = fi(k) * 0.628f;
                Vec2 q = p + Vec2{std::cos(a) * r * 0.94f, std::sin(a) * r * 0.62f};
                float s = 9 + fi((k * 5) % 4) * 2.4f;
                Color c = k % 3 == 0   ? Color{255, 126, 136, 255}
                          : k % 3 == 1 ? Color{250, 186, 98, 255}
                                       : Color{186, 120, 226, 255};
                ink.blob(q, s, s * 0.76f, c);
                disc(g, q + Vec2{-s * 0.2f, -s * 0.24f}, s * 0.34f, with_alpha(WHITE, 0.4f));
            }
            ellipse(g, p, r * 0.86f, r * 0.55f, Color{20, 104, 134, 255});
            ellipse(g, p, r * 0.76f, r * 0.46f, Color{44, 182, 196, 255});
            for (int k = 0; k < 2; ++k) {
                float ph = std::fmod(t * 0.6f + fi(k) * 0.5f, 1.0f);
                ground_ring(g, p, r * 0.74f * ph, r * 0.45f * ph, 3, Color{210, 255, 250, byte(220 * (1 - ph))}, 0, 0);
            }
            Vec2 a = p + Vec2{-r * 0.5f, 0};
            for (int k = 1; k <= 6; ++k) {
                Vec2 q = p + Vec2{-r * 0.5f + fi(k) * r / 6, std::sin(t * 31.0f + fi(k) * 2.3f) * 13};
                line(a, q, 2.5f, Color{240, 255, 200, byte(120 + 120 * std::sin(t * 9.0f))});
                a = q;
            }
            break;
        }
        case ZoneKind::ConveyorLane:
            belt(g, z, t);
            break;
        case ZoneKind::ForgePad:
            // A brazier grate: shots flying over it catch fire.
            ellipse(g, p + Vec2{0, 7}, r * 0.86f, r * 0.5f, Color{0, 0, 0, 110});
            ellipse(g, p, r * 0.84f + 3, r * 0.47f + 3, Color{22, 16, 20, 255});
            ellipse(g, p, r * 0.84f, r * 0.47f, Color{122, 116, 126, 255});
            ellipse(g, p, r * 0.7f, r * 0.37f, Color{200, 62, 18, 255});
            ellipse(g, p, r * 0.52f, r * 0.26f, Color{255, 164, 54, 255});
            for (int k = -3; k <= 3; ++k) {
                float x = fi(k) * r * 0.19f, h = std::sqrt(std::max(0.0f, 1 - (x * x) / (r * r * 0.49f))) * r * 0.36f;
                line(p + Vec2{x, -h}, p + Vec2{x, h}, 5, Color{44, 36, 42, 255});
            }
            for (int k = 0; k < 7; ++k) {
                float ph = std::fmod(t * 1.2f + fi(k) * 0.143f, 1.0f);
                Vec2 q = p + Vec2{std::sin(fi(k) * 4.1f) * r * 0.5f, -ph * 54};
                float s = (1 - ph) * 15;
                fill_tri(q + Vec2{-s * 0.5f, 0}, q + Vec2{s * 0.5f, 0}, q + Vec2{0, -s * 1.7f},
                         Color{255, byte(210 - 130 * ph), 50, byte(210 * (1 - ph))});
            }
            break;
        case ZoneKind::SoulAltar: {
            bool dead = z.respawn_t > 0.0f;
            Color soul{124, 255, 208, 255};
            if (!dead) ground_ring(g, p, r, r * 0.8f, 3, with_alpha(soul, 0.6f), 28, t * 0.25f);
            Color stone = z.hit_flash > 0.0f ? WHITE : Color{104, 96, 126, 255};
            ellipse(g, p + Vec2{0, 19}, 38, 13, Color{0, 0, 0, 120});
            ink.slab(p.x - 31, p.y + 5, 62, 13, 0.2f, darken(stone, 0.3f));
            ink.slab(p.x - 22, p.y - 13, 44, 20, 0.1f, stone);
            ink.slab(p.x - 28, p.y - 21, 56, 10, 0.3f, brighten(stone, 0.16f));
            for (float s : {-1.0f, 1.0f}) disc(g, p + Vec2{s * 11, -3}, 4, dead ? Color{40, 36, 52, 255} : soul);
            if (dead) {
                // Rubble reassembles as the timer runs down.
                float k = 1.0f - std::clamp(z.respawn_t / 16.0f, 0.0f, 1.0f);
                for (int j = 0; j < 5; ++j)
                    ink.blob(p + Vec2{fi(j - 2) * 15 * (1.4f - k * 0.7f), -28 + (1 - k) * 28}, 6, 5,
                             darken(stone, 0.2f));
                bar({p.x - 26, p.y - 46, 52, 6}, k, with_alpha(soul, 0.7f), Color{0, 0, 0, 150});
            } else {
                float bob = std::sin(t * 2.6f) * 4;
                Vec2 q = p + Vec2{0, -44 + bob};
                glow(g, q, 46, with_alpha(soul, 0.6f));
                fill_quad(q + Vec2{0, -20}, q + Vec2{13, 0}, q + Vec2{0, 20}, q + Vec2{-13, 0}, ink.line_col);
                fill_quad(q + Vec2{0, -17}, q + Vec2{10, 0}, q + Vec2{0, 17}, q + Vec2{-10, 0}, soul);
                fill_tri(q + Vec2{0, -17}, q + Vec2{-10, 0}, q, WHITE);
                if (z.max_hp > 0.0f && z.hp < z.max_hp)
                    bar({p.x - 28, p.y - 76, 56, 7}, z.hp / z.max_hp, soul, Color{0, 0, 0, 165});
            }
            break;
        }
        case ZoneKind::ChronoWell: {
            // A sunken clock: hands crawl while everything over it slows.
            ellipse(g, p, r + 3, r * 0.62f + 3, Color{14, 30, 62, 235});
            ellipse(g, p, r, r * 0.62f, Color{40, 110, 170, 120});
            for (int k = 0; k < 12; ++k) {
                float a = fi(k) * PI / 6;
                Vec2 d{std::cos(a), std::sin(a) * 0.62f};
                line(p + d * (r * 0.82f), p + d * (r * 0.95f), k % 3 ? 2.5f : 5.0f, Color{176, 240, 255, 255});
            }
            for (int k = 0; k < 3; ++k) {
                float ph = 1.0f - std::fmod(t * 0.35f + fi(k) / 3, 1.0f);
                ground_ring(g, p, r * 0.78f * ph, r * 0.48f * ph, 3, Color{130, 226, 255, byte(200 * (1 - ph))}, 0, 0);
            }
            for (auto [sp, len, w] : {std::array{0.5f, 0.66f, 4.0f}, std::array{0.07f, 0.42f, 6.0f}}) {
                float a = t * sp;
                line(p, p + Vec2{std::cos(a) * r * len, std::sin(a) * r * len * 0.62f}, w, WHITE);
            }
            disc(g, p, 5, WHITE);
            break;
        }
        case ZoneKind::RiftPortal: {
            float w = r * 0.62f, h = r * 1.05f;
            ellipse(g, p + Vec2{0, h * 0.9f}, w * 1.1f, 11, Color{0, 0, 0, 110});
            // Two tongues of light chase each other round the rim.
            ellipse(g, p, w * 1.12f, h * 1.07f, Color{92, 26, 140, 255});
            for (int arm = 0; arm < 2; ++arm) {
                std::array<Vec2, 18> q{};
                std::array<float, 18> wide{};
                for (size_t k = 0; k < q.size(); ++k) {
                    float u = static_cast<float>(k) / static_cast<float>(q.size() - 1);
                    float a = t * 1.8f + fi(arm) * PI + u * 2.9f;
                    q[k] = p + Vec2{std::cos(a) * w * 1.04f, std::sin(a) * h * 1.01f};
                    wide[k] = 1.0f + 13.0f * u;
                }
                band(q, wide, arm ? Color{255, 206, 110, 255} : Color{236, 110, 255, 255});
                disc(g, q.back(), wide.back() * 0.5f, arm ? Color{255, 206, 110, 255} : Color{236, 110, 255, 255});
            }
            ellipse(g, p, w * 0.95f, h * 0.95f, Color{18, 4, 40, 255});
            for (int k = 0; k < 14; ++k) {
                float u = std::fmod(t * 0.5f + fi(k) / 14, 1.0f), a = fi(k) * 2.4f + u * 4;
                disc(g, p + Vec2{std::cos(a) * w * 0.86f * (1 - u), std::sin(a) * h * 0.86f * (1 - u)},
                     3.4f * (1 - u) + 1, k % 3 ? Color{230, 150, 255, 255} : WHITE);
            }
            break;
        }
        case ZoneKind::NapalmPool: {
            float fade = std::min(1.0f, z.timer);
            ellipse(g, p, r, r * 0.6f, with_alpha(Color{60, 16, 20, 255}, 0.6f * fade));
            for (int k = 0; k < 11; ++k) {
                float a = fi(k) * 2.4f, d = r * std::sqrt(fi(k) / 11.0f) * 0.88f;
                Vec2 q = p + Vec2{std::cos(a) * d, std::sin(a) * d * 0.6f};
                float s = (13 + 5 * std::sin(t * 13 + fi(k) * 2)) * fade;
                float lean = std::sin(t * 9 + fi(k)) * 4;
                for (auto [z, col] :
                     {std::pair{1.0f, Color{255, 92, 44, 235}}, std::pair{0.58f, Color{255, 222, 120, 250}}}) {
                    disc(g, q, s * 0.5f * z, col);
                    fill_tri(q + Vec2{-s * 0.5f * z, -s * 0.06f}, q + Vec2{s * 0.5f * z, -s * 0.06f},
                             q + Vec2{lean * z, -s * 1.7f * z}, col);
                }
            }
            break;
        }
        }
    }
    BeginBlendMode(BLEND_ADDITIVE);
    for (const auto& z : run.zones) {
        if (!z.active) continue;
        float pulse = 0.75f + 0.25f * std::sin((game.time + z.seed) * 3.4f);
        auto halo = [&](Color c, float k) { glow(g, z.pos, z.radius * k, with_alpha(c, pulse)); };
        switch (z.kind) {
        case ZoneKind::LavaFissure:
            halo(Color{255, 110, 34, byte(80 + 120 * z.charge)}, 1.1f + 0.5f * z.charge);
            break;
        case ZoneKind::Leyline:
            halo(Color{160, 100, 255, 90}, 1.3f);
            break;
        case ZoneKind::ForgePad:
            halo(Color{255, 130, 40, 110}, 1.2f);
            break;
        case ZoneKind::ChronoWell:
            halo(Color{90, 200, 255, 60}, 1.1f);
            break;
        case ZoneKind::RiftPortal:
            halo(Color{224, 90, 255, 120}, 1.5f);
            break;
        case ZoneKind::NapalmPool:
            halo(Color{255, 96, 70, 130}, 1.3f);
            break;
        case ZoneKind::TidePool:
            halo(Color{70, 230, 230, 56}, 1.1f);
            break;
        default:
            break;
        }
    }
    EndBlendMode();
}

} // namespace ls
