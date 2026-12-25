#include "game/autopilot.hpp"
#include "core/game.hpp"
#include "game/sim.hpp"
#include "game/turrets.hpp"
#include <algorithm>
#include <cstdlib>

namespace ls {

bool autopilot_enabled() {
    static const bool on = std::getenv("LS_AUTOPILOT") != nullptr || std::getenv("LS_HEADLESS") != nullptr;
    return on;
}

int autopilot_speed() {
    static const int speed = std::getenv("LS_SPEED") ? std::max(1, std::atoi(std::getenv("LS_SPEED"))) : 1;
    return speed;
}

int autopilot_start_stage() {
    static const int stage = std::getenv("LS_STAGE") ? std::max(1, std::atoi(std::getenv("LS_STAGE"))) : 1;
    return stage;
}

int autopilot_start_wave() {
    static const int wave =
        autopilot_enabled() && std::getenv("LS_WAVE") ? std::clamp(std::atoi(std::getenv("LS_WAVE")), 1, 10) : 1;
    return wave;
}

void autopilot_update(Game& game, float dt) {
    static float pick_timer = 0.0f;
    auto& run = *game.run;
    if (run.picking) {
        pick_timer += dt;
        if (pick_timer > 0.6f) {
            pick_timer = 0.0f;
            if (run.pick_kind == PickKind::Relic) {
                pick_card(game, 0);
                return;
            }
            int best = 0;
            auto worth = [&](int i) {
                CardId id = run.offer[static_cast<size_t>(i)];
                return static_cast<int>(card_def(id).rarity) + (completes_evolution(run.stats.card_levels, id) ? 2 : 0);
            };
            for (int i = 0; i < run.offer_count; ++i) {
                if (worth(i) > worth(best)) best = i;
            }
            pick_card(game, best);
        }
        return;
    }

    // Pick the lowest gate row and stand under the gate that will be best when it lands,
    // counting the growth we can still shoot into it on the way down.
    int row = -1;
    float row_y = -1e9f;
    for (const auto& g : run.gates) {
        if (g.y > row_y) {
            row_y = g.y;
            row = g.row;
        }
    }
    const Gate* target = nullptr;
    if (row != -1) {
        // Camping a gate lands roughly half the squad's shots in it on the way down.
        float best = 0.0f;
        float time_left = std::max(0.0f, (WALL_TOP - row_y) / GATE_SPEED);
        for (const auto& g : run.gates) {
            if (g.row != row) continue;
            GateState then = g.state;
            gate_charge(then, time_left * 0.5f / GATE_SECONDS_PER_LEVEL * run.stats.gate_growth);
            float score = gate_is_stat(then.kind) ? static_cast<float>(then.value()) / 100.0f
                                                  : static_cast<float>(apply_gate(run.soldiers, then) - run.soldiers) /
                                                        static_cast<float>(std::max(8, run.soldiers)) * 0.7f;
            if (score > best) {
                best = score;
                target = &g;
            }
        }
        // Nothing worth taking: slip through the open middle.
        if (!target && time_left < 1.2f) run.squad_target_x = VIRTUAL_W * 0.5f;
    }
    // Urgency: anything close to the wall outranks gate farming, like a real player would.
    float threat_x = 0.0f;
    float threat_w = 0.0f;
    float urgent_x = 0.0f;
    float urgent_w = 0.0f;
    for (const auto& e : run.enemies) {
        if (e.dead || e.entering || e.phase_ghost_t > 0.0f || e.pos.y < 240.0f) continue;
        float w = (e.pos.y - 200.0f) * (e.type == EnemyType::Boss && !e.is_clone ? 6.0f : 1.0f) *
                  (e.hp / std::max(1.0f, run.stats.damage));
        threat_x += e.pos.x * w;
        threat_w += w;
        if (e.pos.y > WALL_TOP - 220.0f) {
            urgent_x += e.pos.x * w;
            urgent_w += w;
        }
    }
    float urgency = urgent_w / std::max(1.0f, run.stats.damage * 60.0f);
    const Loot* ice = nullptr;
    for (const auto& f : run.loot) {
        if (f.pos.y > 200.0f && (!ice || f.pos.y > ice->pos.y)) ice = &f;
    }
    float gate_eta = target ? (WALL_TOP - target->y) / GATE_SPEED : 1e9f;
    if (urgent_w > 0.0f && (urgency > 1.0f || (!target && !ice))) {
        run.squad_target_x = urgent_x / urgent_w;
    } else if (ice && gate_eta > 3.0f) {
        run.squad_target_x = ice->pos.x;
    } else if (target) {
        run.squad_target_x = target->x;
    } else if (threat_w > 0.0f) {
        run.squad_target_x = threat_x / threat_w;
    }

    // LS_NODODGE stands still under boss strikes, to measure how much dodging is worth.
    static const bool dodges = std::getenv("LS_NODODGE") == nullptr;
    if (dodges) run.squad_target_x = safest_squad_x(run, run.squad_target_x);
    if (run.boss_alive()) {
        for (int s = 0; s < TURRET_SLOTS; ++s) {
            if (run.coins > overdrive_cost(run) * 2) overdrive_turret(game, s);
        }
    }
    if (run.intensity > 0.3f || run.boss_alive()) {
        for (int s = 0; s < TURRET_SLOTS; ++s) fire_ultimate(game, s);
    }

    // Smart tactical formation switching: Wedge against bosses, Guard when wall is low, Line otherwise.
    Formation want_form = run.wall_hp < run.stats.wall_max * 0.45f ? Formation::Guard
                          : run.boss_alive()                       ? Formation::Wedge
                                                                   : Formation::Line;
    if (run.formation != want_form) run.formation = want_form;

    trigger_airstrike(game);
    trigger_frenzy(game);
    if (!run.enemies.empty()) trigger_salama(game);
    if (run.wall_hp < run.stats.wall_max * 0.9f) trigger_ali(game);
    if (run.wall_hp < run.stats.wall_max * 0.75f) repair_wall(game);

    static const TurretType order[TURRET_SLOTS] = {TurretType::Cannon, TurretType::Frost, TurretType::Tesla,
                                                   TurretType::Missile};
    static const TurretType fallback[TURRET_SLOTS] = {TurretType::Cannon, TurretType::Flamer, TurretType::Cannon,
                                                      TurretType::Flamer};
    for (int s = 0; s < TURRET_SLOTS; ++s) {
        auto& t = run.turrets[static_cast<size_t>(s)];
        TurretType pref = turret_unlocked(order[s], run.unlocked_stage)                      ? order[s]
                          : turret_unlocked(TurretType::Laser, run.unlocked_stage) && s == 3 ? TurretType::Laser
                                                                                             : fallback[s];
        TurretType type = t.type == TurretType::None ? pref : t.type;
        if (t.level < TURRET_MAX_LEVEL && run.coins >= turret_upgrade_cost(type, t.level, run.turret_cost_mult) + 20) {
            build_or_upgrade(game, s, type, 1 + (s + run.stage) % 2);
            break;
        }
    }
}

} // namespace ls

namespace ls {

void autopilot_spend(Game& game) {
    auto& m = game.meta;
    static const MetaId priority[] = {MetaId::Firepower, MetaId::RateOfFire, MetaId::Recruits, MetaId::TurretTech,
                                      MetaId::Commander, MetaId::Fortress,   MetaId::WarChest, MetaId::Lucky};
    bool bought = true;
    for (int u = 1; u < UNIT_COUNT; ++u) {
        if (m.buy_unit(static_cast<UnitType>(u))) break;
    }
    for (auto u : m.squad()) m.upgrade_unit(u);
    while (bought) {
        bought = false;
        for (auto id : priority) {
            if (m.buy(id)) {
                bought = true;
                break;
            }
        }
    }
    for (const auto& s : SKILL_DEFS) m.learn(s.id);
    game.save();
}

void autopilot_log_wave(const Game& game) {
    if (!autopilot_enabled()) return;
    const auto& r = *game.run;
    int turrets = 0;
    for (const auto& t : r.turrets) turrets += t.level;
    TraceLog(LOG_INFO,
             "AP wave s=%d w=%d t=%.0f sold=%d lvl=%d wall=%.0f%% coins=%d tur=%d threat=%.2f mod=%d dmg=%.1f "
             "rate=%.2f multi=%d",
             r.stage, r.wave, r.tally.time, r.soldiers, r.level, 100.0f * r.wall_hp / r.stats.wall_max, r.coins,
             turrets, r.threat, static_cast<int>(r.mod), r.stats.damage, r.stats.fire_rate, r.stats.multishot);
}

void autopilot_log_result(const Game& game) {
    if (!autopilot_enabled()) return;
    const auto& r = game.result;
    TraceLog(LOG_INFO,
             "AP result stage=%d won=%d waves=%d stars=%d gems=%d kills=%d max_soldiers=%d bosses=%d breaks=%d "
             "dodges=%d time=%.0f low=%.2f rank=%d total_gems=%d",
             r.stage, r.won ? 1 : 0, r.waves_cleared, r.stars, r.gems, r.tally.kills, r.tally.max_soldiers,
             r.tally.bosses, r.tally.breaks, r.tally.dodges, r.tally.time, r.wall_low, game.meta.rank, game.meta.gems);
}

} // namespace ls

namespace ls {

int run_headless(int runs) {
    Game game;
    game.persist = false;
    int stage = autopilot_start_stage();
    DifficultyMode diff = DifficultyMode::Veteran;
    if (const char* ds = std::getenv("LS_DIFFICULTY")) {
        int v = std::clamp(std::atoi(ds), 0, static_cast<int>(DifficultyMode::Count) - 1);
        diff = static_cast<DifficultyMode>(v);
    }
    OathMask oaths = 0;
    if (const char* os = std::getenv("LS_OATHS")) oaths = static_cast<OathMask>(std::atoi(os));
    uint64_t seed = std::getenv("LS_SEED") ? std::strtoull(std::getenv("LS_SEED"), nullptr, 10) : 1;
    MetaProgress start_meta = game.meta;
    for (int i = 0; i < runs; ++i) {
        if (std::getenv("LS_REPEAT")) game.meta = start_meta;
        game.request = {stage, false, diff, oaths};
        game.request.seed = seed * 7919u + static_cast<uint64_t>(i) * 104729u + 1u;
        start_run(game);
        constexpr float dt = 1.0f / 60.0f;
        int steps = 0;
        float boss_time = 0.0f;
        int last_boss_kills = 0;
        auto mark = game.run->tally;
        while (!game.run->finished && steps < 60 * 60 * 30) {
            autopilot_update(game, dt);
            update_run(game, dt);
            game.run->pending_decals.clear();
            if (game.run->boss_alive()) {
                if (boss_time == 0.0f) mark = game.run->tally;
                boss_time += dt;
            }
            if (game.run->tally.bosses > last_boss_kills) {
                const auto& t = game.run->tally;
                TraceLog(LOG_INFO,
                         "AP boss_killed stage=%d wave=%d fight_sec=%.1f assaults=%d wall=%.3f lost=%d shot_down=%d",
                         game.run->stage, game.run->wave, boss_time, t.assaults - mark.assaults,
                         (t.wall_damage_taken - mark.wall_damage_taken) / game.run->stats.wall_max,
                         t.squad_lost - mark.squad_lost, t.shot_down - mark.shot_down);
                boss_time = game.run->boss_alive() ? boss_time : 0.0f;
                last_boss_kills = game.run->tally.bosses;
            }
            steps++;
        }
        autopilot_log_result(game);
        if (!std::getenv("LS_NOSPEND")) autopilot_spend(game);
        if (game.result.won && !std::getenv("LS_REPEAT")) stage = std::min(stage + 1, MAX_STAGE);
    }
    return 0;
}

} // namespace ls
