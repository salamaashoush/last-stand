#pragma once
#include "game/relics.hpp"
#include <algorithm>
#include <cmath>

namespace ls {

inline constexpr int MAX_RANK = 60;

// Rank is earned by every run, won or lost, so a defeat still moves the player forward.
inline int rank_xp_needed(int rank) {
    return 90 + 40 * rank + 5 * rank * rank;
}

inline int rank_xp_for_run(int stage, int waves_cleared, int bosses, int breaks, int dodges, bool won,
                           float reward_mult) {
    float base = static_cast<float>(waves_cleared * (8 + 2 * stage) + bosses * (20 + 5 * stage) + breaks * 8 +
                                    std::min(dodges, 30) * 2 + (won ? 40 + 12 * stage : 0));
    return static_cast<int>(std::lround(base * reward_mult));
}

inline const char* rank_title(int rank) {
    static constexpr const char* titles[] = {"RECRUIT", "CORPORAL", "SERGEANT", "LIEUTENANT", "CAPTAIN", "MAJOR",
                                             "COLONEL", "GENERAL",  "WARLORD",  "LEGEND",     "IMMORTAL"};
    constexpr int n = static_cast<int>(std::size(titles));
    return titles[std::clamp((rank - 1) / 6, 0, n - 1)];
}

inline int rank_reward_gems(int rank) {
    return rank % 5 == 0 ? 60 + 20 * rank : 20 + 6 * rank;
}

inline const RelicDef* rank_relic(int rank) {
    if (rank <= 1) return nullptr;
    for (const auto& d : RELIC_DEFS) {
        if (d.unlock_rank == rank) return &d;
    }
    return nullptr;
}

} // namespace ls
