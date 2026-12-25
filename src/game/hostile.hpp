#pragma once
#include "core/constants.hpp"
#include "core/rng.hpp"
#include "core/types.hpp"
#include "game/boss_patterns.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <vector>

namespace ls {

// Everything the horde throws. The heavy kinds can be shot out of the air; the light ones are
// too quick for that and have to be sidestepped.
enum class HostileKind : uint8_t {
    Venom,
    Fireball,
    IceShard,
    Skull,
    Boulder,
    Axe,
    Spear,
    Orb,
    Blade,
    Rocket,
    Web,
    Star,
    Count
};

struct HostileDef {
    float size;
    float tough; // seconds of the whole squad's fire it survives; 0 cannot be shot down
    float share; // of the soldiers it catches
    float wall;  // damage when it finds only stone
    Color glow;
};

inline const HostileDef& hostile_def(HostileKind k) {
    static constexpr std::array<HostileDef, static_cast<size_t>(HostileKind::Count)> D{{
        {15, 0.0f, 0.10f, 9, {186, 236, 70, 255}},
        {17, 0.0f, 0.11f, 10, {255, 128, 40, 255}},
        {14, 0.0f, 0.09f, 8, {130, 224, 255, 255}},
        {19, 0.16f, 0.13f, 12, {110, 255, 200, 255}},
        {27, 0.30f, 0.17f, 20, {214, 178, 130, 255}},
        {19, 0.0f, 0.11f, 11, {255, 190, 120, 255}},
        {13, 0.0f, 0.09f, 8, {255, 220, 130, 255}},
        {21, 0.20f, 0.13f, 12, {206, 120, 255, 255}},
        {16, 0.0f, 0.10f, 8, {216, 150, 255, 255}},
        {18, 0.14f, 0.14f, 14, {255, 120, 70, 255}},
        {22, 0.18f, 0.03f, 3, {236, 240, 255, 255}},
        {15, 0.0f, 0.10f, 9, {255, 214, 110, 255}},
    }};
    return D[std::min(static_cast<size_t>(k), D.size() - 1)];
}

// A shot flies to a point on the deck that is known the moment it leaves, so the ground marker
// under it never lies. Seekers move that point after the squad, then commit for the last third.
struct HostileShot {
    HostileKind kind{HostileKind::Venom};
    Vec2 from{};
    float land_x{};
    float flight{2.0f};
    float delay{};
    float bow{};  // swings out to one side and comes back
    float sway{}; // weaves
    float seek{}; // how fast land_x follows the squad, in px per second
    float t{};
    float hp{};
    float max_hp{};
    float hit_flash{};
    Vec2 pos{};
    bool minor{false}; // thrown by an ordinary enemy, and counted against the horde's allowance
    bool alive{true};

    float half() const { return hostile_def(kind).size + 9.0f; }
    float progress() const { return std::clamp(t / flight, 0.0f, 1.0f); }
    float eta() const { return delay + flight - t; }
    Vec2 at(float u) const {
        Vec2 p = from + (Vec2{land_x, SQUAD_Y} - from) * u;
        p.x += bow * 4.0f * u * (1.0f - u) + sway * std::sin(u * 3.0f * std::numbers::pi_v<float>) * (1.0f - u);
        return p;
    }
};

inline constexpr float SEEK_COMMIT = 0.66f;

struct Thrower {
    HostileKind kind{HostileKind::Count};
    float cooldown{};
    float flight{};
    float seek{};
};

// Which ordinary enemies can hurt the squad from range. Spitters keep their own rhythm.
inline Thrower thrower_for(EnemyType t) {
    switch (t) {
    case EnemyType::Brute:
        return {HostileKind::Boulder, 9.0f, 2.3f, 0.0f};
    case EnemyType::Shielder:
        return {HostileKind::Spear, 7.5f, 1.7f, 0.0f};
    case EnemyType::Berserker:
        return {HostileKind::Axe, 7.0f, 1.8f, 0.0f};
    case EnemyType::Necromancer:
        return {HostileKind::Skull, 6.5f, 2.6f, 80.0f};
    case EnemyType::Phantom:
        return {HostileKind::Blade, 6.0f, 1.6f, 0.0f};
    case EnemyType::Juggernaut:
        return {HostileKind::Rocket, 8.5f, 2.4f, 60.0f};
    case EnemyType::Flyer:
        return {HostileKind::Fireball, 9.0f, 1.6f, 0.0f};
    default:
        return {};
    }
}

// How many shots ordinary enemies may have in the air between them, however many could throw.
inline int throw_allowance(int stage, int wave, int difficulty) {
    if (stage <= 1 && wave < 3) return 0;
    return std::min(6, 1 + (stage >= 3 ? 1 : 0) + wave / 4 + (difficulty >= 2 ? 1 : 0));
}

// Each body's ranged attack. Whatever lands together leaves DECK_MIN_GAP of clear deck.
inline std::vector<HostileShot> boss_volley(BossBody body, Vec2 from, float aim, int phase, Rng& rng) {
    constexpr float W = static_cast<float>(VIRTUAL_W);
    std::vector<HostileShot> out;
    auto shot = [&](HostileKind k, float x, float delay, float flight = 2.0f) -> HostileShot& {
        HostileShot s;
        s.kind = k;
        s.from = s.pos = from;
        s.land_x = std::clamp(x, 26.0f, W - 26.0f);
        s.delay = delay;
        s.flight = flight;
        out.push_back(s);
        return out.back();
    };
    auto f = [](int i) { return static_cast<float>(i); };
    // A rank across the whole deck with one place to stand.
    auto rank = [&](HostileKind k, float gap_x, float delay, float flight) {
        for (int i = 0; i < 9; ++i) {
            float x = 40.0f + 80.0f * f(i);
            if (std::abs(x - gap_x) < 125.0f) continue;
            shot(k, x, delay, flight);
        }
    };
    float far_side = aim < W * 0.5f ? rng.uniform(400.0f, 590.0f) : rng.uniform(130.0f, 320.0f);

    switch (body) {
    case BossBody::Brute:
        for (int i = 0; i < phase; ++i)
            shot(HostileKind::Boulder, aim + (i == 0 ? 0.0f : rng.uniform(-190, 190)), 0.6f * f(i), 2.3f);
        break;
    case BossBody::Serpent:
        for (int i = 0; i < 3 + phase; ++i)
            shot(HostileKind::Venom, aim + (f(i) - 2.0f) * 70.0f, 0.24f * f(i), 2.1f).sway = i % 2 ? 90.0f : -90.0f;
        break;
    case BossBody::Golem:
        for (int beat = 0; beat < 1 + (phase >= 2); ++beat)
            for (int i = -2; i <= 2; ++i)
                shot(HostileKind::IceShard, aim + f(i) * 232.0f + (beat ? 116.0f : 0.0f), 0.9f * f(beat), 1.8f);
        break;
    case BossBody::Demon:
        for (int i = 0; i < 4 + 2 * phase; ++i)
            shot(HostileKind::Fireball, 60.0f + std::fmod(f(i) * 233.0f + aim, W - 120.0f), 0.28f * f(i), 1.9f).bow =
                i % 2 ? 80.0f : -80.0f;
        break;
    case BossBody::Toad:
        for (int i = 0; i < 3 + phase; ++i) shot(HostileKind::Venom, aim + rng.uniform(-200, 200), 0.42f * f(i), 2.0f);
        break;
    case BossBody::Eye:
        for (int i = 0; i < phase; ++i) {
            auto& s = shot(HostileKind::Orb, aim, 0.7f * f(i), 2.9f);
            s.seek = 105.0f;
            s.bow = i % 2 ? 150.0f : -150.0f;
        }
        break;
    case BossBody::Stalker:
        for (int i = 0; i < 2 + 2 * phase; ++i)
            shot(HostileKind::Blade, aim + (i % 2 ? 70.0f : -70.0f), 0.4f * f(i), 1.6f).bow = i % 2 ? -230.0f : 230.0f;
        break;
    case BossBody::Pharaoh:
        rank(HostileKind::Spear, far_side, 0.0f, 2.2f);
        if (phase >= 2) rank(HostileKind::Spear, W - far_side, 1.5f, 2.2f);
        break;
    case BossBody::Kraken:
        for (int i = 0; i < 2 + phase; ++i)
            shot(HostileKind::Orb, aim + (f(i) - 1.5f) * 150.0f, 0.5f * f(i), 2.6f).sway = 120.0f;
        break;
    case BossBody::Mech:
        for (int i = 0; i < 1 + phase; ++i) {
            auto& s = shot(HostileKind::Rocket, aim, 0.45f * f(i), 2.5f);
            s.seek = 85.0f;
            s.bow = i % 2 ? 210.0f : -210.0f;
        }
        break;
    case BossBody::Lich:
        for (int i = 0; i < 1 + phase; ++i) {
            auto& s = shot(HostileKind::Skull, aim + (i % 2 ? 160.0f : -160.0f), 0.55f * f(i), 2.8f);
            s.seek = 95.0f;
            s.sway = 70.0f;
        }
        break;
    case BossBody::Spider:
        shot(HostileKind::Web, aim, 0.0f, 1.8f).seek = 60.0f;
        for (int i = 0; i < 1 + phase; ++i)
            shot(HostileKind::Venom, aim + rng.uniform(-90, 90), 0.8f + 0.35f * f(i), 1.9f);
        break;
    case BossBody::Devourer:
        for (int i = 0; i < 4 + 2 * phase; ++i)
            shot(HostileKind::Star, 50.0f + std::fmod(f(i) * 97.0f + aim, W - 100.0f), 0.2f * f(i), 2.3f).bow =
                200.0f * std::sin(f(i) * 1.1f);
        break;
    case BossBody::Sovereign:
        rank(HostileKind::Star, far_side, 0.0f, 2.3f);
        for (int i = 0; i < phase; ++i) shot(HostileKind::Orb, aim, 1.4f + 0.6f * f(i), 2.6f).seek = 80.0f;
        break;
    case BossBody::Knight:
        for (int i = 0; i < 1 + phase; ++i)
            shot(HostileKind::Axe, aim + (f(i) - 1.0f) * 60.0f, 0.7f * f(i), 1.9f).bow = i % 2 ? 260.0f : -260.0f;
        break;
    case BossBody::Mammoth:
        for (int i = 0; i < 2 + phase; ++i)
            shot(HostileKind::Boulder, aim + (i % 2 ? 1.0f : -1.0f) * 95.0f * f((i + 1) / 2), 0.5f * f(i), 2.4f);
        break;
    case BossBody::Crawler:
        for (int burst = 0; burst < 1 + phase; ++burst)
            for (int i = 0; i < 3; ++i)
                shot(HostileKind::Fireball, aim + (f(burst) - 1.0f) * 130.0f, 0.75f * f(burst) + 0.13f * f(i), 1.6f);
        break;
    case BossBody::Angler:
        for (int i = 0; i < 2 + phase; ++i) {
            auto& s = shot(HostileKind::Orb, 90.0f + std::fmod(f(i) * 250.0f + aim, W - 180.0f), 0.35f * f(i), 3.1f);
            s.seek = 45.0f;
            s.sway = 60.0f;
        }
        break;
    case BossBody::Reaper: {
        bool ltr = aim > W * 0.5f;
        for (int i = 0; i < 6 + phase; ++i) {
            int k = ltr ? i : 7 - i % 8;
            shot(HostileKind::Blade, 60.0f + 86.0f * f(k % 8), 0.26f * f(i), 1.7f).bow = ltr ? -120.0f : 120.0f;
        }
        break;
    }
    case BossBody::Clockwork:
        for (int i = 0; i < 6 + 2 * phase; ++i) {
            int fold = i % 14, k = fold < 8 ? fold : 14 - fold;
            shot(HostileKind::Star, 50.0f + 88.0f * f(k), 0.3f * f(i), 1.9f);
        }
        break;
    case BossBody::Count:
        break;
    }
    return out;
}

} // namespace ls
