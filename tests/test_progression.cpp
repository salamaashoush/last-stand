#include "game/balance.hpp"
#include "game/boss_patterns.hpp"
#include "game/hostile.hpp"
#include "game/meta.hpp"
#include "game/save.hpp"
#include "game/theme.hpp"
#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <set>

using namespace ls;

TEST_CASE("relic offers are distinct, unlocked and never already carried", "[relics]") {
    Rng rng{5};
    std::array<bool, RELIC_COUNT> owned{};
    owned[static_cast<size_t>(RelicId::GlassCannon)] = true;
    for (int i = 0; i < 400; ++i) {
        int rank = rng.range(1, 30);
        auto offer = roll_relics(owned, rank, rng);
        REQUIRE(offer.size() == 3);
        std::set<RelicId> unique(offer.begin(), offer.end());
        CHECK(unique.size() == 3);
        for (auto id : offer) {
            CHECK(id != RelicId::GlassCannon);
            CHECK(relic_def(id).unlock_rank <= rank);
        }
    }
    owned.fill(true);
    CHECK(roll_relics(owned, MAX_RANK, rng).empty());
}

TEST_CASE("relic definitions line up with their ids", "[relics]") {
    for (int i = 0; i < RELIC_COUNT; ++i) CHECK(static_cast<int>(RELIC_DEFS[static_cast<size_t>(i)].id) == i);
    for (int i = 0; i < OATH_COUNT; ++i) CHECK(static_cast<int>(OATH_DEFS[static_cast<size_t>(i)].id) == i);
}

TEST_CASE("oaths toggle independently and stack their bonuses", "[oaths]") {
    OathMask m = 0;
    CHECK(oath_reward_mult(m) == 1.0f);
    m = toggle_oath(toggle_oath(m, Oath::Iron), Oath::Fury);
    CHECK(has_oath(m, Oath::Iron));
    CHECK_FALSE(has_oath(m, Oath::Swift));
    CHECK(oath_count(m) == 2);
    CHECK(oath_bonus_percent(m) == 40);
    CHECK(toggle_oath(m, Oath::Fury) == toggle_oath(0, Oath::Iron));
}

TEST_CASE("the daily battle is the same all day and stays within reach", "[oaths]") {
    for (long long day = 20000; day < 20200; ++day) {
        auto a = daily_challenge(day, 9);
        auto b = daily_challenge(day, 9);
        CHECK(a.stage == b.stage);
        CHECK(a.oaths == b.oaths);
        CHECK(a.seed == b.seed);
        CHECK(a.seed != 0);
        CHECK(a.stage >= 1);
        CHECK(a.stage <= 9);
        CHECK(oath_count(a.oaths) == 2);
    }
    CHECK(daily_challenge(20000, 9).seed != daily_challenge(20001, 9).seed);
}

TEST_CASE("rank XP carries over and every rank pays out", "[ranks]") {
    MetaProgress m;
    int first = rank_xp_needed(1);
    CHECK(m.add_rank_xp(first - 1).empty());
    auto up = m.add_rank_xp(1 + rank_xp_needed(2) + 7);
    CHECK(up == std::vector<int>{2, 3});
    CHECK(m.rank_xp == 7);
    CHECK(m.gems == rank_reward_gems(2) + rank_reward_gems(3));
    m.add_rank_xp(100000000);
    CHECK(m.rank == MAX_RANK);
    for (int r = 1; r < MAX_RANK; ++r) CHECK(rank_xp_needed(r + 1) > rank_xp_needed(r));
}

TEST_CASE("a lost run still earns rank XP, a won one earns more", "[ranks]") {
    int lost = rank_xp_for_run(3, 4, 0, 0, 0, false, 1.0f);
    CHECK(lost > 0);
    CHECK(rank_xp_for_run(3, 10, 2, 2, 5, true, 1.0f) > lost);
    CHECK(rank_xp_for_run(3, 4, 0, 0, 0, false, 1.5f) > lost);
}

TEST_CASE("the daily battle pays once and oath records only climb", "[meta]") {
    MetaProgress m;
    CHECK(m.claim_daily_challenge(50, 4) == daily_challenge_reward(4));
    CHECK(m.claim_daily_challenge(50, 4) == 0);
    CHECK(m.claim_daily_challenge(51, 4) > 0);
    CHECK(m.record_oaths(3, 2));
    CHECK_FALSE(m.record_oaths(3, 2));
    CHECK_FALSE(m.record_oaths(3, 1));
    CHECK(m.record_oaths(3, 5));
}

TEST_CASE("chests always hold something, and better clears hold more", "[meta]") {
    Rng rng{77};
    for (int i = 0; i < 300; ++i) {
        MetaProgress m;
        int before = m.gems + m.unit_level(UnitType::Rifleman);
        CHECK(m.open_chest(4, 1, 0, rng).size() == 1);
        CHECK(m.gems + m.unit_level(UnitType::Rifleman) > before);
        CHECK(m.open_chest(4, 3, 3, rng).size() == 3);
    }
}

TEST_CASE("new progress survives a save round trip and bad values are clamped", "[save]") {
    MetaProgress m;
    m.rank = 12;
    m.rank_xp = 34;
    m.relics_found = 0x81u;
    m.sworn = toggle_oath(0, Oath::Swift);
    m.best_oaths[7] = 4;
    m.last_challenge_day = 20123;
    auto b = deserialize_meta(serialize_meta(m));
    CHECK(b.rank == 12);
    CHECK(b.rank_xp == 34);
    CHECK(b.relics_found == 0x81u);
    CHECK(b.sworn == m.sworn);
    CHECK(b.best_oaths[7] == 4);
    CHECK(b.last_challenge_day == 20123);
    auto bad = deserialize_meta(R"({"rank": 9999, "rank_xp": -5, "sworn": 4294967295})");
    CHECK(bad.rank == MAX_RANK);
    CHECK(bad.rank_xp == 0);
    CHECK(oath_count(bad.sworn) == OATH_COUNT);
    CHECK(deserialize_meta(R"({"gems": 5})").rank == 1);
}

TEST_CASE("every campaign boss has a body of its own", "[theme]") {
    std::set<BossBody> bodies;
    for (int key = 1; key <= 20; ++key) bodies.insert(make_boss(key, false).shape);
    CHECK(bodies.size() == 20);
    for (int key = 100; key < 160; ++key) CHECK(static_cast<int>(make_boss(key, false).shape) < BOSS_BODY_COUNT);
}

// Walks each pattern through time and measures the clear deck at the instant strikes land.
TEST_CASE("boss signatures always leave a wedge-sized gap", "[bosses]") {
    Rng rng{9};
    constexpr float W = static_cast<float>(VIRTUAL_W);
    for (int body = 0; body < BOSS_BODY_COUNT; ++body) {
        for (int phase = 1; phase <= 3; ++phase) {
            for (float squad : {100.0f, 250.0f, 360.0f, 520.0f, 640.0f}) {
                auto strikes = signature_pattern(static_cast<BossBody>(body), squad, phase, rng);
                REQUIRE_FALSE(strikes.empty());
                for (const auto& at : strikes) {
                    float when = at.delay + at.warn;
                    std::vector<std::pair<float, float>> hit;
                    for (const auto& s : strikes) {
                        CHECK(s.warn >= 0.9f);
                        if (std::abs(s.delay + s.warn - when) < 0.05f) hit.push_back({s.x - s.half, s.x + s.half});
                    }
                    std::ranges::sort(hit);
                    float edge = 0.0f, gap = 0.0f;
                    for (auto [lo, hi] : hit) {
                        gap = std::max(gap, lo - edge);
                        edge = std::max(edge, hi);
                    }
                    gap = std::max(gap, W - edge);
                    INFO("body " << body << " phase " << phase << " squad " << squad);
                    CHECK(gap >= DECK_MIN_GAP);
                }
            }
        }
    }
}

TEST_CASE("the war tree is climbed in order and refunds in full", "[skills]") {
    MetaProgress m;
    CHECK(m.skill_points() == 0);
    CHECK_FALSE(m.learn(Skill::OpeningSalvo));
    m.rank = 11;
    CHECK(m.skill_points() == 10);
    CHECK_FALSE(m.can_learn(Skill::DeadlyFocus));
    CHECK(m.learn(Skill::OpeningSalvo));
    CHECK(m.learn(Skill::DeadlyFocus));
    CHECK(m.skill_points() == 5);
    CHECK_FALSE(m.learn(Skill::DeadlyFocus));
    CHECK(m.initial_stats().crit_chance > MetaProgress{}.initial_stats().crit_chance);
    auto back = deserialize_meta(serialize_meta(m));
    CHECK(back.skills == m.skills);
    m.reset_skills();
    CHECK(m.skill_points() == 10);
    // A save claiming keystones it never earned loses them.
    CHECK(deserialize_meta(R"({"rank": 1, "skills": 4095})").skills == 0);
}

TEST_CASE("heroes level through use and stop at their cap", "[skills]") {
    CHECK(hero_level(0) == 1);
    CHECK(hero_level(HERO_XP[1]) == 2);
    CHECK(hero_level(1000000) == HERO_MAX_LEVEL);
    for (int l = 1; l < HERO_MAX_LEVEL; ++l) CHECK(hero_power(l + 1) > hero_power(l));
    for (int i = 0; i < SKILL_COUNT; ++i) CHECK(static_cast<int>(SKILL_DEFS[static_cast<size_t>(i)].id) == i);
}

TEST_CASE("boss volleys always leave somewhere to stand and time to get there", "[bosses]") {
    Rng rng{21};
    constexpr float W = static_cast<float>(VIRTUAL_W);
    for (int body = 0; body < BOSS_BODY_COUNT; ++body) {
        for (int phase = 1; phase <= 3; ++phase) {
            for (float squad : {60.0f, 250.0f, 360.0f, 520.0f, 680.0f}) {
                auto volley = boss_volley(static_cast<BossBody>(body), {360, 370}, squad, phase, rng);
                REQUIRE_FALSE(volley.empty());
                for (const auto& at : volley) {
                    CHECK(at.flight >= 1.5f);
                    std::vector<std::pair<float, float>> hit;
                    for (const auto& s : volley) {
                        if (std::abs(s.eta() - at.eta()) < 0.15f)
                            hit.push_back({s.land_x - s.half(), s.land_x + s.half()});
                    }
                    std::ranges::sort(hit);
                    float edge = 0.0f, gap = 0.0f;
                    for (auto [lo, hi] : hit) {
                        gap = std::max(gap, lo - edge);
                        edge = std::max(edge, hi);
                    }
                    gap = std::max(gap, W - edge);
                    INFO("body " << body << " phase " << phase << " squad " << squad);
                    CHECK(gap >= DECK_MIN_GAP);
                }
            }
        }
    }
}

TEST_CASE("a shot lands exactly where its marker said", "[bosses]") {
    HostileShot s;
    s.from = {500, 300};
    s.land_x = 140;
    s.bow = 200;
    s.sway = 120;
    CHECK(std::abs(s.at(0.0f).x - 500.0f) < 0.01f);
    CHECK(std::abs(s.at(1.0f).x - 140.0f) < 0.01f);
    CHECK(std::abs(s.at(1.0f).y - SQUAD_Y) < 0.01f);
}

TEST_CASE("a boss cannot be burst down before its shortest fight", "[bosses]") {
    for (float raw : {0.05f, 0.2f, 1.0f, 4.0f}) { // share of its health dealt per second
        for (bool mini : {true, false}) {
            float least = boss_min_seconds(mini, false, DifficultyMode::Veteran);
            float hp = 1.0f, heat = 0.0f, t = 0.0f;
            constexpr float dt = 1.0f / 60.0f;
            while (hp > 0.0f && t < 200.0f) {
                float dmg = raw * dt * boss_guard_mult(heat);
                hp -= dmg;
                heat = std::max(0.0f, heat + dmg - dt / least);
                t += dt;
            }
            INFO("raw " << raw << " mini " << mini);
            CHECK(t >= least * 0.65f);
            // A player who is merely strong enough is never slowed down.
            if (raw <= 1.0f / least) CHECK(t <= 1.2f / raw);
        }
    }
}

TEST_CASE("ordinary enemies share a small allowance of shots", "[bosses]") {
    CHECK(throw_allowance(1, 1, 1) == 0);
    for (int stage = 1; stage <= 20; ++stage)
        for (int wave = 1; wave <= 10; ++wave) CHECK(throw_allowance(stage, wave, 2) <= 6);
}
