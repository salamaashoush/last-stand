#include "game/gates.hpp"
#include <catch2/catch_test_macros.hpp>

using namespace ls;

TEST_CASE("recruit gates add or take soldiers but never empty the squad", "[gates]") {
    GateState g = make_gate(GateKind::Add, false, 20);
    CHECK(apply_gate(20, g) == 20 + g.value());
    GateState bad = make_gate(GateKind::Add, true, 400);
    CHECK(apply_gate(1, bad) == 1);
    g.ladder.fill(5000);
    CHECK(apply_gate(20, g) == MAX_SOLDIERS);
}

TEST_CASE("multiplier gates run from halving to doubling", "[gates]") {
    GateState g = make_gate(GateKind::Mul, false, 30);
    CHECK(g.cursed);
    CHECK(apply_gate(30, g) == 15);
    gate_charge(g, 10.0f);
    CHECK(apply_gate(30, g) == 60);
}

TEST_CASE("every ladder only climbs, safe gates are never a loss", "[gates]") {
    for (GateKind k : {GateKind::Add, GateKind::Rate, GateKind::Power, GateKind::Crit, GateKind::Turret}) {
        for (int soldiers : {1, 8, 40, 200, 900}) {
            GateState safe = make_gate(k, false, soldiers), cursed = make_gate(k, true, soldiers);
            for (size_t i = 0; i < GATE_LEVELS; ++i) {
                CHECK(safe.ladder[i] > 0);
                if (i > 0) CHECK(safe.ladder[i] > safe.ladder[i - 1]);
                if (i > 0) CHECK(cursed.ladder[i] > cursed.ladder[i - 1]);
            }
        }
    }
}

TEST_CASE("a purified curse beats the best safe gate, an ignored one costs", "[gates]") {
    for (GateKind k : {GateKind::Add, GateKind::Power, GateKind::Crit}) {
        for (int soldiers : {5, 40, 300}) {
            GateState safe = make_gate(k, false, soldiers), cursed = make_gate(k, true, soldiers);
            CHECK_FALSE(cursed.good());
            gate_charge(safe, 9.0f);
            gate_charge(cursed, 9.0f);
            CHECK(cursed.value() > safe.value());
        }
    }
}

TEST_CASE("charge carries over between hits and stops at the top", "[gates]") {
    GateState g = make_gate(GateKind::Add, false, 10);
    CHECK(gate_charge(g, 0.6f) == 0);
    CHECK(gate_charge(g, 0.6f) == 1);
    CHECK(g.level == 1);
    CHECK(gate_charge(g, 50.0f) == GATE_LEVELS - 2);
    CHECK(g.maxed());
    CHECK(gate_charge(g, 1.0f) == 0);
}

TEST_CASE("rows always offer different kinds and at most one curse", "[gates]") {
    Rng rng{42};
    int cursed_rows = 0;
    for (int i = 0; i < 800; ++i) {
        int lanes = rng.range(2, 3);
        auto row = roll_gate_row(rng, rng.range(1, 10), rng.range(1, 400), lanes);
        REQUIRE(static_cast<int>(row.size()) == lanes);
        int cursed = 0;
        for (size_t a = 0; a < row.size(); ++a) {
            cursed += row[a].cursed ? 1 : 0;
            for (size_t b = a + 1; b < row.size(); ++b) CHECK(row[a].kind != row[b].kind);
        }
        CHECK(cursed <= 1);
        cursed_rows += cursed;
    }
    CHECK(cursed_rows > 200);
    CHECK(cursed_rows < 600);
}

TEST_CASE("charging takes the same time at any fire rate", "[gates]") {
    CHECK(shots_per_level(200.0f) / 200.0f == GATE_SECONDS_PER_LEVEL);
    CHECK(shots_per_level(20.0f) / 20.0f == GATE_SECONDS_PER_LEVEL);
    CHECK(shots_per_level(0.5f) == 3.0f);
}

TEST_CASE("big squads gain proportionally less from recruit gates", "[gates]") {
    GateState small = make_gate(GateKind::Add, false, 40), big = make_gate(GateKind::Add, false, 400);
    gate_charge(small, 9.0f);
    gate_charge(big, 9.0f);
    CHECK(static_cast<float>(big.value()) / 400.0f < static_cast<float>(small.value()) / 40.0f);
}
