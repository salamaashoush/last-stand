#pragma once
#include "game/meta.hpp"
#include <algorithm>
#include <nlohmann/json.hpp>
#include <string>

namespace ls {

inline constexpr int SAVE_VERSION = 2;

template <typename T, size_t N>
void read_array(const nlohmann::json& j, const char* key, std::array<T, N>& out) {
    if (!j.contains(key) || !j[key].is_array()) return;
    const auto& arr = j[key];
    for (size_t i = 0; i < N && i < arr.size(); ++i) out[i] = arr[i].get<T>();
}

inline std::string serialize_meta(const MetaProgress& m) {
    nlohmann::json j;
    j["version"] = SAVE_VERSION;
    j["gems"] = m.gems;
    j["unlocked_stage"] = m.unlocked_stage;
    j["levels"] = m.levels;
    j["stars"] = m.stars;
    j["unit_levels"] = m.unit_levels;
    j["loadout"] = m.loadout;
    j["lifetime"] = m.lifetime;
    j["missions_claimed"] = m.missions_claimed;
    j["last_daily_day"] = m.last_daily_day;
    j["daily_streak"] = m.daily_streak;
    j["music_volume"] = m.music_volume;
    j["sfx_volume"] = m.sfx_volume;
    j["tutorial_done"] = m.tutorial_done;
    j["difficulty"] = static_cast<int>(m.difficulty);
    j["rank"] = m.rank;
    j["rank_xp"] = m.rank_xp;
    j["relics_found"] = m.relics_found;
    j["sworn"] = m.sworn;
    j["best_oaths"] = m.best_oaths;
    j["last_challenge_day"] = m.last_challenge_day;
    j["skills"] = m.skills;
    j["hero_casts"] = m.hero_casts;
    return j.dump();
}

// Unknown or missing fields fall back to defaults so older saves keep loading.
inline MetaProgress deserialize_meta(const std::string& text) {
    MetaProgress m;
    auto j = nlohmann::json::parse(text, nullptr, false);
    if (j.is_discarded() || !j.is_object()) return m;
    m.gems = std::max(0, j.value("gems", 0));
    m.unlocked_stage = std::clamp(j.value("unlocked_stage", 1), 1, MAX_STAGE);
    read_array(j, "levels", m.levels);
    read_array(j, "stars", m.stars);
    read_array(j, "unit_levels", m.unit_levels);
    for (auto& l : m.unit_levels) l = std::clamp(l, 0, UNIT_MAX_LEVEL);
    m.unit_levels[0] = std::max(1, m.unit_levels[0]);
    m.loadout.fill(-1);
    read_array(j, "loadout", m.loadout);
    for (auto& slot : m.loadout) {
        if (slot < -1 || slot >= UNIT_COUNT || (slot >= 0 && m.unit_levels[static_cast<size_t>(slot)] == 0)) slot = -1;
    }
    if (std::ranges::all_of(m.loadout, [](int slot) { return slot < 0; })) m.loadout[0] = 0;
    read_array(j, "lifetime", m.lifetime);
    read_array(j, "missions_claimed", m.missions_claimed);
    m.last_daily_day = j.value("last_daily_day", -1LL);
    m.daily_streak = j.value("daily_streak", 0);
    m.music_volume = std::clamp(j.value("music_volume", 0.5f), 0.0f, 1.0f);
    m.sfx_volume = std::clamp(j.value("sfx_volume", 0.8f), 0.0f, 1.0f);
    m.tutorial_done = j.value("tutorial_done", false);
    int diff = std::clamp(j.value("difficulty", static_cast<int>(DifficultyMode::Veteran)), 0,
                          static_cast<int>(DifficultyMode::Count) - 1);
    m.difficulty = static_cast<DifficultyMode>(diff);
    m.rank = std::clamp(j.value("rank", 1), 1, MAX_RANK);
    m.rank_xp = std::max(0, j.value("rank_xp", 0));
    m.relics_found = j.value("relics_found", 0u);
    m.sworn = j.value("sworn", 0u) & ((1u << OATH_COUNT) - 1u);
    read_array(j, "best_oaths", m.best_oaths);
    m.last_challenge_day = j.value("last_challenge_day", -1LL);
    m.skills = j.value("skills", 0u) & ((1u << SKILL_COUNT) - 1u);
    read_array(j, "hero_casts", m.hero_casts);
    for (auto& h : m.hero_casts) h = std::max(0, h);
    for (size_t i = 0; i < m.levels.size(); ++i) {
        m.levels[i] = std::clamp(m.levels[i], 0, META_DEFS[i].max_level);
    }
    if (m.skill_points() < 0) m.skills = 0;
    return m;
}

} // namespace ls
