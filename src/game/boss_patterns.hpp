#pragma once
#include "core/constants.hpp"
#include "core/rng.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

namespace ls {

enum class BossBody : uint8_t {
    Brute,
    Serpent,
    Golem,
    Demon,
    Toad,
    Eye,
    Stalker,
    Pharaoh,
    Kraken,
    Mech,
    Lich,
    Spider,
    Devourer,
    Sovereign,
    Knight,
    Mammoth,
    Crawler,
    Angler,
    Reaper,
    Clockwork,
    Count
};

inline constexpr int BOSS_BODY_COUNT = static_cast<int>(BossBody::Count);

// A strike lands on the squad's deck behind the wall. The squad has `warn` seconds of visible
// ground marker to step out of [x - half, x + half].
struct DeckStrike {
    float x{};
    float half{};
    float delay{};
    float warn{1.1f};
    float t{};
    bool tracks{false}; // slides with the squad until the last third of the warning
    bool web{false};
    bool alive{true};
};

struct Signature {
    const char* name;
    float loss; // share of the soldiers caught that fall
};

inline Signature boss_signature(BossBody b) {
    static constexpr std::array<Signature, static_cast<size_t>(BossBody::Count)> S{{
        {"WALL QUAKE!", 0.40f},    {"BURROW SURGE!", 0.30f},  {"GLACIAL VISE!", 0.35f}, {"HELLFIRE STOMP!", 0.30f},
        {"PLAGUE LOBS!", 0.30f},   {"DEATH GAZE!", 0.30f},    {"NIGHT SLASH!", 0.25f},  {"JUDGEMENT!", 0.45f},
        {"TENTACLE SLAM!", 0.32f}, {"ORBITAL SWEEP!", 0.28f}, {"SOUL CHECKER!", 0.30f}, {"WEB TRAP!", 0.35f},
        {"EVENT HORIZON!", 0.35f}, {"TOTAL ECLIPSE!", 0.40f}, {"HAMMERFALL!", 0.38f},   {"AVALANCHE!", 0.32f},
        {"LASER GRID!", 0.26f},    {"RIPTIDE MAW!", 0.35f},   {"SCYTHE ARC!", 0.30f},   {"MIDNIGHT STRIKES!", 0.28f},
    }};
    return S[std::min(static_cast<size_t>(b), S.size() - 1)];
}

inline constexpr float DECK_MIN_GAP = 170.0f;

// Every body fights with its own learnable rhythm. Whatever lands together always leaves at
// least DECK_MIN_GAP of clear deck, wide enough for a full wedge.
inline std::vector<DeckStrike> signature_pattern(BossBody body, float squad_x, int phase, Rng& rng) {
    constexpr float W = static_cast<float>(VIRTUAL_W);
    std::vector<DeckStrike> out;
    float warn = phase >= 3 ? 0.95f : phase == 2 ? 1.05f : 1.2f;
    auto add = [&](float x, float half, float delay, bool tracks = false, bool web = false) {
        out.push_back({std::clamp(x, 0.0f, W), half, delay, warn, 0.0f, tracks, web, true});
    };
    auto all_but = [&](float gap_x, float gap, float delay) {
        float lo = std::clamp(gap_x - gap * 0.5f, 0.0f, W - gap);
        float hi = lo + gap;
        if (lo > 8.0f) add(lo * 0.5f, lo * 0.5f, delay);
        if (hi < W - 8.0f) add((hi + W) * 0.5f, (W - hi) * 0.5f, delay);
    };
    auto far_gap = [&] { return squad_x < W * 0.5f ? rng.uniform(430.0f, 620.0f) : rng.uniform(100.0f, 290.0f); };

    switch (body) {
    case BossBody::Brute:
        add(squad_x, 130.0f, 0.0f, true);
        if (phase >= 2) add(squad_x, 130.0f, 1.3f, true);
        break;
    case BossBody::Serpent:
    case BossBody::Mech: {
        bool ltr = body == BossBody::Serpent ? squad_x > W * 0.5f : squad_x < W * 0.5f;
        int n = 6;
        float step = body == BossBody::Mech ? 0.22f : 0.32f;
        for (int i = 0; i < n; ++i) {
            int k = ltr ? i : n - 1 - i;
            add(60.0f + 120.0f * static_cast<float>(k), 62.0f, step * static_cast<float>(i));
        }
        break;
    }
    case BossBody::Golem:
        add(110.0f, 110.0f, 0.0f);
        add(W - 110.0f, 110.0f, 0.0f);
        if (phase >= 2) add(W * 0.5f, 130.0f, 1.25f);
        break;
    case BossBody::Demon:
    case BossBody::Lich:
        for (int beat = 0; beat < (phase >= 2 ? 3 : 2); ++beat) {
            float delay = (body == BossBody::Lich ? 1.05f : 1.25f) * static_cast<float>(beat);
            if (beat % 2 == 0) {
                add(90.0f, 90.0f, delay);
                add(450.0f, 90.0f, delay);
            } else {
                add(270.0f, 90.0f, delay);
                add(630.0f, 90.0f, delay);
            }
        }
        break;
    case BossBody::Toad:
        for (int i = 0; i < 2 + phase; ++i)
            add(squad_x + rng.uniform(-170.0f, 170.0f), 72.0f, 0.45f * static_cast<float>(i));
        break;
    case BossBody::Eye:
        for (int i = 0; i < 2 + phase; ++i) add(squad_x, 78.0f, 0.75f * static_cast<float>(i), true);
        break;
    case BossBody::Stalker:
        for (int i = 0; i < 2 + phase; ++i) {
            float side = i % 2 == 0 ? -1.0f : 1.0f;
            add(squad_x + side * 80.0f, 95.0f, 0.55f * static_cast<float>(i), true);
        }
        break;
    case BossBody::Pharaoh:
        all_but(far_gap(), 240.0f, 0.0f);
        break;
    case BossBody::Kraken:
        add(100.0f, 90.0f, 0.0f);
        add(W - 100.0f, 90.0f, 0.0f);
        add(W * 0.5f, 105.0f, 1.0f);
        if (phase >= 2) {
            add(100.0f, 90.0f, 2.0f);
            add(W - 100.0f, 90.0f, 2.0f);
        }
        break;
    case BossBody::Spider:
        add(squad_x, 90.0f, 0.0f, true, true);
        add(squad_x, 140.0f, 1.5f);
        break;
    case BossBody::Devourer: {
        float gap_x = rng.uniform(200.0f, W - 200.0f);
        for (int i = 0; i < 1 + phase; ++i)
            all_but(gap_x, std::max(200.0f, 420.0f - 110.0f * static_cast<float>(i)), 0.8f * static_cast<float>(i));
        break;
    }
    case BossBody::Sovereign: {
        float first = far_gap();
        all_but(first, 230.0f, 0.0f);
        all_but(first < W * 0.5f ? first + 250.0f : first - 250.0f, 230.0f, 1.5f);
        break;
    }
    case BossBody::Knight:
        // One heavy blow that follows, then the ground answers on both sides of it.
        add(squad_x, 105.0f, 0.0f, true);
        add(squad_x - 210.0f, 80.0f, 0.95f);
        add(squad_x + 210.0f, 80.0f, 0.95f);
        break;
    case BossBody::Mammoth: {
        // Rolls inward from both edges; the middle is safe until it is not.
        for (int i = 0; i < 2; ++i) {
            float x = 70.0f + 130.0f * static_cast<float>(i);
            add(x, 66.0f, 0.4f * static_cast<float>(i));
            add(W - x, 66.0f, 0.4f * static_cast<float>(i));
        }
        add(W * 0.5f, 90.0f, 1.9f);
        break;
    }
    case BossBody::Crawler:
        for (int beat = 0; beat < 1 + phase; ++beat) {
            float shift = beat % 2 == 0 ? 0.0f : 120.0f;
            for (int k = 0; k < 3; ++k)
                add(60.0f + shift + 240.0f * static_cast<float>(k), 34.0f, 0.8f * static_cast<float>(beat));
        }
        break;
    case BossBody::Angler:
        // Drags everything toward the lure, then bites where the squad ended up.
        add(squad_x, 80.0f, 0.0f, true, true);
        all_but(far_gap(), 300.0f, 1.5f);
        break;
    case BossBody::Reaper: {
        bool ltr = squad_x > W * 0.5f;
        for (int pass = 0; pass < (phase >= 2 ? 2 : 1); ++pass) {
            for (int i = 0; i < 4; ++i) {
                int k = (ltr != (pass == 1)) ? i : 3 - i;
                add(90.0f + 180.0f * static_cast<float>(k), 86.0f,
                    0.24f * static_cast<float>(i) + 1.7f * static_cast<float>(pass));
            }
        }
        break;
    }
    case BossBody::Clockwork: {
        // Twelve chimes compressed into a sweep that doubles back on itself.
        int n = 5 + 2 * phase;
        for (int i = 0; i < n; ++i) {
            int fold = i % 10;
            int k = fold < 6 ? fold : 10 - fold;
            add(60.0f + 120.0f * static_cast<float>(k), 58.0f, 0.42f * static_cast<float>(i));
        }
        break;
    }
    case BossBody::Count:
        break;
    }
    return out;
}

} // namespace ls
