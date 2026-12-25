#pragma once
#include "core/rng.hpp"
#include "core/types.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace ls {

inline constexpr int MAX_SOLDIERS = 999;
inline constexpr int GATE_LEVELS = 5;
inline constexpr float GATE_SECONDS_PER_LEVEL = 1.5f;

// A gate is an investment. Shots charge it as they fly through, and every full charge moves it
// one step along a ladder fixed when it appeared.
//
// Safe gates start small and good. Cursed gates start as a loss, and only squads that stay on
// them long enough to purify them collect a prize no safe gate can match.
struct GateState {
    GateKind kind{GateKind::Add};
    bool cursed{false};
    int level{0};
    float charge{0.0f};
    std::array<int, GATE_LEVELS> ladder{};

    int value() const { return ladder[static_cast<size_t>(level)]; }
    bool good() const { return value() > 0; }
    bool maxed() const { return level >= GATE_LEVELS - 1; }
};

inline bool gate_is_stat(GateKind k) {
    return k == GateKind::Rate || k == GateKind::Power || k == GateKind::Crit || k == GateKind::Turret;
}

// Big squads recruit at a discount, so gates keep mattering without compounding out of control.
inline float gate_scale(int soldiers) {
    float s = static_cast<float>(std::max(1, soldiers));
    return s <= 50.0f ? s : 50.0f + (s - 50.0f) * 0.22f;
}

inline GateState make_gate(GateKind kind, bool cursed, int soldiers) {
    GateState g;
    g.kind = kind;
    g.cursed = cursed;
    if (kind == GateKind::Mul) {
        // Percent of the squad: a cursed doubling is the biggest swing on the field.
        g.cursed = true;
        g.ladder = {-50, -25, 25, 60, 100};
        return g;
    }
    if (kind == GateKind::Add) {
        float s = gate_scale(soldiers);
        int step = std::max(1, static_cast<int>(std::lround(s * 0.038f)));
        int base = 1 + static_cast<int>(s * 0.05f);
        if (!cursed) {
            for (int i = 0; i < GATE_LEVELS; ++i) g.ladder[static_cast<size_t>(i)] = base + step * i;
        } else {
            g.ladder = {-(2 + static_cast<int>(s * 0.2f)), -(1 + static_cast<int>(s * 0.1f)), base + step * 3,
                        base + step * 6, base + step * 9};
        }
        return g;
    }
    if (!cursed)
        g.ladder = {4, 7, 10, 13, 17};
    else
        g.ladder = {-12, -5, 14, 23, 34};
    if (kind == GateKind::Turret)
        for (int& v : g.ladder) v = v * 3 / 2;
    return g;
}

// How many shots fill one level: a few seconds of the whole squad's fire, whatever its size.
inline float shots_per_level(float shots_per_sec) {
    return std::max(3.0f, shots_per_sec * GATE_SECONDS_PER_LEVEL);
}

// Adds charge, in levels. Returns how many levels the gate climbed.
inline int gate_charge(GateState& g, float levels) {
    if (g.maxed()) return 0;
    g.charge += levels;
    int climbed = 0;
    while (g.charge >= 1.0f && !g.maxed()) {
        g.charge -= 1.0f;
        g.level++;
        climbed++;
    }
    if (g.maxed()) g.charge = 0.0f;
    return climbed;
}

inline int apply_gate(int soldiers, const GateState& g) {
    if (gate_is_stat(g.kind)) return soldiers;
    int v = g.value();
    int out =
        g.kind == GateKind::Add
            ? soldiers + v
            : static_cast<int>(std::lround(static_cast<float>(soldiers) * (1.0f + static_cast<float>(v) / 100.0f)));
    return std::clamp(out, 1, MAX_SOLDIERS);
}

// Rows pose a question: two different goods, or a sure thing beside a gamble. Two of the same
// kind side by side would be arithmetic, not a choice.
inline std::vector<GateState> roll_gate_row(Rng& rng, int wave, int soldiers, int lanes) {
    static constexpr std::array<GateKind, 5> stats{GateKind::Rate, GateKind::Power, GateKind::Crit, GateKind::Turret,
                                                   GateKind::Power};
    std::vector<GateState> row;
    float curse = std::min(0.6f, 0.28f + 0.035f * static_cast<float>(wave));
    int cursed_lane = rng.chance(curse) ? rng.range(0, lanes - 1) : -1;
    int recruit_lane = rng.range(0, lanes - 1);
    std::vector<GateKind> used;
    for (int i = 0; i < lanes; ++i) {
        GateKind k = GateKind::Add;
        if (i != recruit_lane) {
            do {
                k = stats[static_cast<size_t>(rng.range(0, 4))];
            } while (std::ranges::find(used, k) != used.end());
        } else if (i == cursed_lane && rng.chance(soldiers > 120 ? 0.05f : 0.35f)) {
            k = GateKind::Mul;
        }
        used.push_back(k);
        row.push_back(make_gate(k, i == cursed_lane, soldiers));
    }
    return row;
}

} // namespace ls
