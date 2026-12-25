#include "core/game.hpp"
#include "core/sprite_cache.hpp"
#include "core/ui_kit.hpp"
#include "game/boss_patterns.hpp"
#include "game/card_art.hpp"
#include "game/emblem.hpp"
#include "game/formation.hpp"
#include "game/kids.hpp"
#include "game/pen.hpp"
#include "game/relic_art.hpp"
#include "game/render.hpp"
#include "game/render_parts.hpp"
#include "game/sim.hpp"
#include "game/turrets.hpp"
#include <algorithm>
#include <cmath>
#include <format>

namespace ls {

namespace {

using namespace ui;

float fi(int i) {
    return static_cast<float>(i);
}

float ease_out_back(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    float c1 = 1.70158f;
    float c3 = c1 + 1.0f;
    return 1.0f + c3 * std::pow(t - 1.0f, 3.0f) + c1 * std::pow(t - 1.0f, 2.0f);
}

std::string compact(long long v) {
    if (v >= 1000000) return std::format("{:.1f}M", static_cast<double>(v) / 1e6);
    if (v >= 10000) return std::format("{:.1f}K", static_cast<double>(v) / 1e3);
    return std::format("{}", v);
}

Color kind_color(CardId id, float time) {
    switch (card_kind(id)) {
    case CardKind::Ability:
        return {146, 62, 190, 255};
    case CardKind::Passive:
        return {44, 104, 184, 255};
    case CardKind::Instant:
        return {52, 138, 88, 255};
    case CardKind::Evolution:
        return mix(Color{236, 146, 26, 255}, Color{255, 92, 48, 255}, 0.5f + 0.5f * std::sin(time * 4.0f));
    }
    return STEEL;
}

// A hex socket holding a card emblem; how the build is shown everywhere.
void socket(Game& game, Vec2 c, float r, CardId id, int level, bool empty_ability) {
    const auto& g = game.gfx;
    bool filled = id != CardId::Count;
    bool evo = filled && card_kind(id) == CardKind::Evolution;
    Color face = filled ? kind_color(id, game.time) : empty_ability ? Color{52, 34, 66, 255} : Color{30, 40, 62, 255};
    if (evo) glow(g, c, r * 1.8f, with_alpha(face, 0.6f + 0.2f * std::sin(game.time * 4.0f)));
    fill_ngon(c, 6, r * 1.1f, 30, INK);
    fill_ngon(c, 6, r, 30, evo ? GILT : filled ? BRASS : Color{84, 80, 98, 255});
    fill_ngon(c, 6, r * 0.86f, 30, darken(face, 0.35f));
    fill_ngon((c + Vec2{0, -r * 0.05f}), 6, r * 0.74f, 30, face);
    if (!filled) return;
    if (r <= 40.0f) {
        const auto* s = sprites().get(sprite_key(4, id, r), r * 0.72f, [&game, id, r](Vec2 at) {
            draw_card_icon(game, id, at, r * 0.52f);
            return SpriteCache::Mark{};
        });
        if (s)
            sprites().stamp(*s, c);
        else
            draw_card_icon(game, id, c, r * 0.52f);
    } else {
        draw_card_icon(game, id, c, r * 0.52f);
    }
    if (evo || card_def(id).max_level == 0) return;
    int n = std::min(level, 8);
    for (int k = 0; k < n; ++k) {
        Vec2 p{c.x + (fi(k) - fi(n - 1) * 0.5f) * r * 0.32f, c.y + r * 0.98f};
        disc(g, p, r * 0.17f, INK);
        disc(g, p, r * 0.12f, GILT);
    }
}

struct Build {
    std::vector<CardId> abilities, passives;
};

// Evolved forms take the seat of the ability they grew from.
Build current_build(const RunStats& s) {
    Build b;
    for (const auto& d : CARD_DEFS) {
        if (s.level_of(d.id) == 0) continue;
        CardKind k = card_kind(d.id);
        if (k == CardKind::Instant || k == CardKind::Evolution) continue;
        CardId shown = d.id;
        for (const auto& e : CARD_DEFS) {
            if (e.rarity == Rarity::Evolution && e.needs[0].card == d.id && s.level_of(e.id) > 0) shown = e.id;
        }
        (k == CardKind::Ability ? b.abilities : b.passives).push_back(shown);
    }
    return b;
}

void build_tray(Game& game, Vec2 c, float r, float gap) {
    const auto& st = game.run->stats;
    Build b = current_build(st);
    auto row = [&](const std::vector<CardId>& ids, int slots, float y, bool ability) {
        for (int k = 0; k < slots; ++k) {
            Vec2 p{c.x + (fi(k) - fi(slots - 1) * 0.5f) * gap, y};
            CardId id = k < static_cast<int>(ids.size()) ? ids[static_cast<size_t>(k)] : CardId::Count;
            socket(game, p, r, id, id == CardId::Count ? 0 : st.level_of(id), ability);
            if (id != CardId::Count && pointer_in(game, {p.x - r, p.y - r, r * 2, r * 2})) {
                queue_tooltip(p + Vec2{0, -r}, card_def(id).name, card_def(id).desc, kind_color(id, game.time));
            }
        }
    };
    row(b.abilities, std::max(st.ability_slots, static_cast<int>(b.abilities.size())), c.y, true);
    row(b.passives, std::max(PASSIVE_SLOTS, static_cast<int>(b.passives.size())), c.y + r * 2.7f, false);
}

} // namespace

void draw_card_face(Game& game, CardId id, Rectangle rr, int lvl) {
    const auto& g = game.gfx;
    const auto& def = card_def(id);
    float s = rr.width / 212.0f;
    float cx = rr.x + rr.width * 0.5f;
    Color face = kind_color(id, game.time);
    bool evo = def.rarity == Rarity::Evolution;
    if (evo) glow(g, {cx, rr.y + rr.height * 0.45f}, rr.width * 1.15f, with_alpha(face, 0.55f));
    plate(g, rr, darken(face, 0.62f), evo ? GILT : BRASS, 22 * s, false);
    // Art window.
    Rectangle art{rr.x + 15 * s, rr.y + 15 * s, rr.width - 30 * s, 182 * s};
    DrawRectangleGradientV(static_cast<int>(art.x), static_cast<int>(art.y), static_cast<int>(art.width),
                           static_cast<int>(art.height), brighten(face, 0.12f), darken(face, 0.5f));
    begin_scissor(art.x, art.y, art.width, art.height);
    rays(g, {cx, art.y + art.height * 0.5f}, 220 * s, Color{255, 255, 255, 20}, game.time, 12);
    glow(g, {cx, art.y + art.height * 0.5f}, 108 * s, with_alpha(brighten(face, 0.5f), 0.45f));
    draw_card_icon(game, id, {cx, art.y + art.height * 0.5f}, 62 * s);
    EndScissorMode();
    DrawRectangleLinesEx(art, 3 * s, INK);
    ribbon(g, {cx, rr.y + 204 * s}, rr.width - 6 * s, 44 * s, evo ? Color{206, 96, 22, 255} : darken(face, 0.12f),
           def.name, 24 * s, false);
    std::string_view d = def.desc;
    auto nl = d.find('\n');
    float ty = rr.y + (nl == std::string_view::npos ? 266 : 254) * s;
    text_fit(g, d.substr(0, nl), {cx, ty}, 22 * s, rr.width - 34 * s, WHITE, false);
    if (nl != std::string_view::npos)
        text_fit(g, d.substr(nl + 1), {cx, ty + 26 * s}, 22 * s, rr.width - 34 * s, WHITE, false);
    if (evo) {
        icon(g, Icon::Crown, {cx, rr.y + 332 * s}, 20 * s, GILT, game.time);
        return;
    }
    // The recipe, told in emblems: partner, then what the pair becomes.
    CardId partner = evolution_partner(id), result = evolution_for(id);
    if (partner != CardId::Count) {
        bool have = game.run && game.run->stats.level_of(partner) > 0;
        float y = rr.y + 332 * s;
        Color dim = have ? WHITE : Color{255, 255, 255, 120};
        socket(game, {cx - 42 * s, y}, 19 * s, partner, 0, false);
        icon(g, Icon::Arrow, {cx, y}, 11 * s, dim, game.time);
        socket(game, {cx + 42 * s, y}, 19 * s, result, 0, false);
        if (!have) {
            DrawPoly({cx - 42 * s, y}, 6, 21 * s, 30, Color{12, 8, 20, 150});
            DrawPoly({cx + 42 * s, y}, 6, 21 * s, 30, Color{12, 8, 20, 150});
        }
    } else {
        icon(g, Icon::Plus, {cx, rr.y + 332 * s}, 15 * s, Color{190, 255, 200, 255});
    }
    if (def.max_level > 0) {
        for (int k = 0; k < def.max_level; ++k) {
            float w = (rr.width - 48 * s) / fi(def.max_level);
            Rectangle b{rr.x + 24 * s + fi(k) * w + 2, rr.y + rr.height - 27 * s, w - 4, 9 * s};
            DrawRectangleRec({b.x - 1, b.y - 1, b.width + 2, b.height + 2}, INK);
            Color c = k < lvl    ? GILT
                      : k == lvl ? mix(Color{120, 255, 150, 255}, WHITE, 0.5f + 0.5f * std::sin(game.time * 7.0f))
                                 : Color{40, 34, 54, 255};
            DrawRectangleRec(b, c);
        }
    }
    if (lvl == 0 && card_kind(id) != CardKind::Instant) {
        disc(g, {rr.x + rr.width - 18 * s, rr.y + 18 * s}, 19 * s, INK);
        disc(g, {rr.x + rr.width - 18 * s, rr.y + 18 * s}, 16 * s, Color{240, 66, 54, 255});
        icon(g, Icon::Star, {rr.x + rr.width - 18 * s, rr.y + 18 * s}, 10 * s, GILT);
    }
}

namespace {

bool pick_input(Game& game, int i, Rectangle r, float k) {
    return k > 0.9f && (hit(game, r) || (game.run->pick_focus == i && IsKeyPressed(KEY_ENTER)));
}

void draw_relic_choice(Game& game) {
    auto& run = *game.run;
    const auto& g = game.gfx;
    DrawRectangle(0, 0, VIRTUAL_W, VIRTUAL_H, Color{10, 6, 22, 214});
    BeginBlendMode(BLEND_ADDITIVE);
    rays(g, {360, 560}, 1000, Color{255, 180, 70, 20}, game.time, 16);
    EndBlendMode();
    ribbon(g, {360, 262}, 430, 74, Color{162, 40, 48, 255}, "RELIC", 48);
    constexpr float cw = 212.0f, ch = 392.0f, gap = 14.0f;
    int n = static_cast<int>(run.relic_offer.size());
    float x0 = (VIRTUAL_W - (cw * fi(n) + gap * fi(n - 1))) * 0.5f;
    for (int i = 0; i < n; ++i) {
        const auto& def = relic_def(run.relic_offer[static_cast<size_t>(i)]);
        float k = ease_out_back((run.pick_anim - fi(i) * 0.12f) / 0.35f);
        if (k <= 0.01f) continue;
        Rectangle r{x0 + fi(i) * (cw + gap), 372, cw, ch};
        bool focus = run.pick_focus == i || pointer_in(game, r);
        float s = k * (focus ? 1.05f : 1.0f);
        Vec2 c{r.x + cw * 0.5f, r.y + ch * 0.5f};
        Rectangle rr{c.x - cw * 0.5f * s, c.y - ch * 0.5f * s, cw * s, ch * s};
        if (focus) glow(g, c, cw * 1.15f, with_alpha(def.color, 0.4f));
        plate(g, rr, mix(Color{22, 16, 34, 255}, def.color, 0.16f), focus ? brighten(def.color, 0.2f) : BRASS, 22,
              false);
        draw_relic(g, def.id, {c.x, rr.y + 112 * s + std::sin(game.time * 2.4f + fi(i)) * 6}, 74 * s, game.time);
        ribbon(g, {c.x, rr.y + 224 * s}, rr.width - 6 * s, 44 * s, darken(def.color, 0.38f), def.name, 24 * s, false);
        std::string_view d = def.desc;
        auto nl = d.find('\n');
        text_fit(g, d.substr(0, nl), {c.x, rr.y + 286 * s}, 21 * s, rr.width - 30, WHITE, false);
        if (nl != std::string_view::npos)
            text_fit(g, d.substr(nl + 1), {c.x, rr.y + 313 * s}, 21 * s, rr.width - 30, WHITE, false);
        if (!game.meta.relic_found(def.id)) alert(g, {rr.x + rr.width - 14, rr.y + 14}, 1, game.time);
        key_hint(game, {c.x, rr.y + rr.height + 20}, KEY_ONE + i);
        if (pick_input(game, i, r, k)) {
            pick_card(game, i);
            return;
        }
    }
}

void draw_cards(Game& game) {
    auto& run = *game.run;
    const auto& g = game.gfx;
    if (run.pick_kind == PickKind::Relic) {
        draw_relic_choice(game);
        return;
    }
    DrawRectangle(0, 0, VIRTUAL_W, VIRTUAL_H, Color{8, 6, 20, 208});
    bool evo = card_kind(run.offer[0]) == CardKind::Evolution;
    BeginBlendMode(BLEND_ADDITIVE);
    rays(g, {360, 520}, 1000, evo ? Color{255, 150, 40, 30} : Color{90, 130, 255, 17}, game.time, 16);
    EndBlendMode();
    ribbon(g, {360, 196}, evo ? 460.0f : 330.0f, 70, evo ? Color{206, 96, 22, 255} : Color{44, 92, 176, 255},
           evo ? "EVOLUTION READY" : std::format("LEVEL {}", run.level), evo ? 40.0f : 44.0f);

    constexpr float cw = 218.0f, ch = 392.0f, gap = 10.0f;
    int n = run.offer_count;
    float x0 = (VIRTUAL_W - (cw * fi(n) + gap * fi(n - 1))) * 0.5f;
    for (int i = 0; i < n; ++i) {
        CardId id = run.offer[static_cast<size_t>(i)];
        float k = ease_out_back((run.pick_anim - fi(i) * 0.08f) / 0.3f);
        if (k <= 0.01f) continue;
        Rectangle r{x0 + fi(i) * (cw + gap), 290, cw, ch};
        Vec2 c{r.x + cw * 0.5f, r.y + ch * 0.5f};
        bool focus = run.pick_focus == i || pointer_in(game, r);
        float s = k * (focus ? 1.05f : 1.0f);
        Rectangle rr{c.x - cw * 0.5f * s, c.y - ch * 0.5f * s, cw * s, ch * s};
        if (focus) glow(g, c, cw * 1.1f, Color{255, 220, 120, 90});
        draw_card_face(game, id, rr, run.stats.level_of(id));
        if (completes_evolution(run.stats.card_levels, id)) {
            float b = std::sin(game.time * 6.0f) * 5.0f;
            ribbon(g, {c.x, rr.y - 20 + b}, 138, 34, Color{226, 108, 20, 255}, "EVOLVES!", 20);
        }
        key_hint(game, {c.x, rr.y + rr.height + 18}, KEY_ONE + i);
        if (pick_input(game, i, r, k)) {
            pick_card(game, i);
            return;
        }
    }
    build_tray(game, {360, 778}, 31, 84);

    bool free = run.rerolls > 0;
    bool can = free || run.coins >= reroll_cost(run);
    if (slab_button(game, {250, 960, 220, 76}, Icon::Dice,
                    free ? std::format("x{}", run.rerolls) : compact(reroll_cost(run)), Color{92, 74, 172, 255}, can,
                    KEY_R, 32)) {
        reroll_cards(game);
    }
    chip(g, {24, 52}, Icon::Coin, compact(run.coins), GILT, 30);
}

// Two emblems spiral together and burst into the evolved form.
void draw_evolution(Game& game) {
    auto& run = *game.run;
    const auto& g = game.gfx;
    const auto& def = card_def(run.evolved);
    float t = 1.9f - run.evolve_t;
    float out = std::clamp(run.evolve_t / 0.3f, 0.0f, 1.0f);
    DrawRectangle(0, 0, VIRTUAL_W, VIRTUAL_H, with_alpha(Color{12, 4, 20, 220}, std::min(1.0f, t * 5) * out));
    Vec2 c{360, 560};
    float merge = std::clamp(t / 0.7f, 0.0f, 1.0f);
    if (merge < 1.0f) {
        float d = 250.0f * (1 - merge * merge), a = t * 7.0f;
        for (int k = 0; k < 2; ++k) {
            Vec2 p = c + Vec2{std::cos(a + fi(k) * PI), std::sin(a + fi(k) * PI)} * d;
            for (int q = 1; q < 6; ++q)
                glow(g,
                     c + Vec2{std::cos(a + fi(k) * PI - fi(q) * 0.13f), std::sin(a + fi(k) * PI - fi(q) * 0.13f)} *
                             (d + fi(q) * 6),
                     44, Color{255, 170, 60, static_cast<unsigned char>(110 - q * 18)});
            socket(game, p, 54, def.needs[static_cast<size_t>(k)].card, 0, true);
        }
        return;
    }
    float k = ease_out_back((t - 0.7f) / 0.3f);
    BeginBlendMode(BLEND_ADDITIVE);
    rays(g, c, 900, with_alpha(Color{255, 170, 50, 66}, out), game.time * 2.0f, 18);
    glow(g, c, 420, with_alpha(Color{255, 180, 70, 150}, out));
    EndBlendMode();
    if (out < 0.95f) return;
    float burst = (t - 0.7f) * 900.0f;
    DrawRing(c.to_raylib(), burst, burst + 12, 0, 360, 64, with_alpha(GILT, std::max(0.0f, 1.0f - burst / 700.0f)));
    socket(game, c, 118 * k, run.evolved, 0, true);
    ribbon(g, {360, 742}, 540 * std::min(1.0f, k), 80, Color{206, 86, 18, 255}, def.name, 50);
}

// The link this turret would make on either side of the slot, if any.
Link link_preview(const Run& run, int slot, TurretType type) {
    for (int side : {slot - 1, slot + 1}) {
        if (side < 0 || side >= TURRET_SLOTS) continue;
        if (Link l = turret_link(type, run.turrets[static_cast<size_t>(side)].type); l != Link::None) return l;
    }
    return Link::None;
}

void draw_link_tag(const Gfx& g, Vec2 c, Link l, float size, float max_w) {
    const auto& def = link_def(l);
    float w = std::min(max_w, text_width(g, def.name, size) + size * 1.3f);
    icon(g, Icon::Bolt, {c.x - w * 0.5f + size * 0.45f, c.y}, size * 0.48f, def.color);
    text_fit(g, def.name, {c.x + size * 0.6f, c.y + 1}, size, max_w - size * 1.3f, def.color);
}

void draw_blueprints(Game& game, int slot) {
    auto& run = *game.run;
    const auto& g = game.gfx;
    Vec2 at{TURRET_SLOT_X[slot], TURRET_Y};
    int options = TURRET_KINDS;
    if (IsKeyPressed(KEY_RIGHT)) run.build_focus = (run.build_focus + 1) % options;
    if (IsKeyPressed(KEY_LEFT)) run.build_focus = (run.build_focus + options - 1) % options;
    if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_UP)) run.build_focus = (run.build_focus + 3) % options;
    run.build_focus = std::clamp(run.build_focus, 0, options - 1);
    constexpr float W = 216, H = 158, GAP = 12, TOP = 620;
    for (int k = 0; k < options; ++k) {
        Rectangle r{24 + fi(k % 3) * (W + GAP), TOP + fi(k / 3) * (H + GAP), W, H};
        if (pointer_in(game, r)) run.build_focus = k;
    }
    const auto& pick = turret_def(TURRET_DISPLAY_ORDER[static_cast<size_t>(run.build_focus)]);
    Link pick_link = link_preview(run, slot, pick.type);
    plate(g, {24, 520, 672, 88}, Color{34, 38, 56, 255}, BRASS, 16, false);
    text(g, pick.name, {360, 547}, 28, WHITE);
    text_fit(g, pick_link != Link::None ? link_def(pick_link).desc : pick.blurb, {360, 580}, 21, 600,
             pick_link != Link::None ? link_def(pick_link).color : PARCH, false);
    for (int k = 0; k < options; ++k) {
        const auto& def = turret_def(TURRET_DISPLAY_ORDER[static_cast<size_t>(k)]);
        bool open = turret_unlocked(def.type, run.unlocked_stage);
        int cost = turret_upgrade_cost(def.type, 0, run.turret_cost_mult);
        Rectangle r{24 + fi(k % 3) * (W + GAP), TOP + fi(k / 3) * (H + GAP), W, H};
        bool focus = run.build_focus == k, afford = open && run.coins >= cost;
        plate(g, r, open ? Color{44, 50, 72, 255} : Color{26, 26, 36, 255},
              focus  ? GILT
              : open ? BRASS
                     : Color{80, 78, 92, 255},
              16, false);
        Vec2 left{r.x + 62, r.y + H * 0.5f};
        float cx = r.x + 152;
        draw_turret(g, def.type, 1, left, -PI / 2 + std::sin(game.time * 1.4f + fi(k)) * 0.4f, 0, game.time, 1);
        if (!open) {
            DrawRectangleRec({r.x + 12, r.y + 12, r.width - 24, r.height - 24}, Color{10, 8, 18, 170});
            icon(g, Icon::Lock, left, 25, Color{190, 186, 206, 255});
            icon(g, Icon::Flag, {cx - 20, left.y}, 17, Color{236, 92, 74, 255}, game.time);
            text(g, std::format("{}", def.unlock_stage), {cx + 18, left.y + 1}, 32, PARCH);
            continue;
        }
        Link l = link_preview(run, slot, def.type);
        float dy = l != Link::None ? -14.0f : 0.0f;
        std::string price = std::format("{}", cost);
        text_fit(g, def.name, {cx, left.y - 24 + dy}, 20, 104, WHITE);
        chip(g, {cx - chip_width(g, price, 23) * 0.5f, left.y + 15 + dy}, Icon::Coin, price,
             afford ? GILT : Color{220, 110, 100, 255}, 23);
        if (l != Link::None) draw_link_tag(g, {cx, left.y + 44}, l, 15, 102);
        if (hit(game, r) || (focus && IsKeyPressed(KEY_ENTER))) {
            if (afford) {
                build_or_upgrade(game, slot, def.type);
                run.build_slot = -1;
                return;
            }
            game.sound.play(Sfx::GateBad, 0.6f);
        }
    }
    ring(g, at, 48 + std::sin(game.time * 6) * 3, GILT);
}

// The fork at level 3: two cards, one decision, no way back.
void draw_masteries(Game& game, int slot, float top) {
    auto& run = *game.run;
    const auto& g = game.gfx;
    const auto t = run.turrets[static_cast<size_t>(slot)];
    int cost = turret_upgrade_cost(t.type, t.level, run.turret_cost_mult);
    if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_RIGHT)) run.build_focus = run.build_focus == 0 ? 1 : 0;
    for (int k = 0; k < 2; ++k) {
        const auto& sp = turret_spec(t.type, k + 1);
        Rectangle r{104 + fi(k) * 262, top, 250, 210};
        if (pointer_in(game, r)) run.build_focus = k;
        bool focus = std::min(run.build_focus, 1) == k;
        float cx = r.x + r.width * 0.5f;
        plate(g, r, Color{58, 48, 78, 255}, focus ? GILT : BRASS, 16, false);
        glow(g, {cx, r.y + 72}, 78, with_alpha(turret_def(t.type).color, focus ? 0.45f : 0.22f));
        draw_turret(g, t.type, 3, {cx, r.y + 76}, -PI / 2, 0, game.time + fi(k), 0.5f + 0.5f * std::sin(game.time * 3),
                    k + 1);
        text_fit(g, sp.name, {cx, r.y + 142}, 27, 214, WHITE);
        text_fit(g, sp.desc, {cx, r.y + 174}, 17, 216, PARCH, false);
        if (hit(game, r) || (focus && IsKeyPressed(KEY_ENTER))) {
            if (run.coins >= cost) {
                build_or_upgrade(game, slot, t.type, k + 1);
                return;
            }
            game.sound.play(Sfx::GateBad, 0.6f);
        }
    }
}

void draw_build_menu(Game& game) {
    auto& run = *game.run;
    const auto& g = game.gfx;
    int slot = run.build_slot;
    auto& t = run.turrets[static_cast<size_t>(slot)];
    auto close = [&] { run.build_slot = -1; };
    DrawRectangleGradientV(0, 400, VIRTUAL_W, 590, Color{6, 4, 14, 0}, Color{6, 4, 14, 200});
    if (t.type == TurretType::None) {
        draw_blueprints(game, slot);
    } else {
        const auto& def = turret_def(t.type);
        bool fork = t.level == TURRET_SPEC_LEVEL - 1;
        bool full = t.level >= TURRET_MAX_LEVEL;
        Rectangle r{80, fork ? 440.0f : 640.0f, 560, fork ? 500.0f : 300.0f};
        plate(g, r, Color{40, 46, 66, 255}, full ? GILT : BRASS, 20);
        medal(g, {r.x + 104, r.y + 104}, 70, Color{66, 74, 104, 255}, BRASS, t.overdrive_t > 0, game.time);
        draw_turret(g, t.type, t.level, {r.x + 104, r.y + 106}, -PI / 2, 0, game.time, 1, t.spec);
        float cx = r.x + 366;
        text_fit(g, t.spec > 0 ? turret_spec(t.type, t.spec).name : def.name, {cx, r.y + 42}, 31, 320, WHITE);
        pips(g, {cx, r.y + 78}, t.level, TURRET_MAX_LEVEL, 10, GILT);
        std::string_view note = fork                              ? "CHOOSE A MASTERY"
                                : t.level == TURRET_MAX_LEVEL - 1 ? def.apex
                                : t.spec > 0                      ? turret_spec(t.type, t.spec).desc
                                                                  : def.blurb;
        text_fit(g, note, {cx, r.y + 112}, 19, 340, PARCH, false);
        Link links[2] = {slot_link(run, slot - 1), slot_link(run, slot)};
        int n = (links[0] != Link::None) + (links[1] != Link::None);
        float lx = cx - (n == 2 ? 86.0f : 0.0f);
        for (Link l : links) {
            if (l == Link::None) continue;
            draw_link_tag(g, {lx, r.y + 150}, l, 18, 164);
            lx += 172;
        }
        if (n == 0) {
            icon(g, Icon::Bolt, {cx - text_width(g, def.ultimate, 18) * 0.5f - 16, r.y + 150}, 9, GILT);
            text(g, def.ultimate, {cx, r.y + 151}, 18, GILT);
        }
        int cost = full ? overdrive_cost(run) : turret_upgrade_cost(t.type, t.level, run.turret_cost_mult);
        float by = r.y + r.height - 98;
        if (fork) {
            draw_masteries(game, slot, r.y + 186);
            std::string price = std::format("{}", cost);
            chip(g, {r.x + 206 - chip_width(g, price, 32) * 0.5f, by + 36}, Icon::Coin, price,
                 run.coins >= cost ? GILT : Color{220, 110, 100, 255}, 32);
        } else if (!full) {
            if (slab_button(game, {r.x + 28, by, 372, 72}, Icon::Coin, std::format("{}", cost), Color{56, 158, 78, 255},
                            run.coins >= cost, KEY_ENTER, 34)) {
                build_or_upgrade(game, slot, t.type);
                return;
            }
        } else {
            bool on = t.overdrive_t > 0.0f;
            if (slab_button(game, {r.x + 28, by, 372, 72}, on ? Icon::Flame : Icon::Coin,
                            on ? "OVERDRIVE" : std::format("{}  OVERDRIVE", cost), Color{214, 92, 28, 255},
                            !on && run.coins >= cost, KEY_ENTER, 28)) {
                overdrive_turret(game, slot);
                close();
                return;
            }
        }
        if (slab_button(game, {r.x + 412, by, 120, 72}, Icon::Close,
                        compact(turret_refund(t.type, t.level, run.turret_cost_mult)), Color{168, 52, 52, 255}, true,
                        KEY_S, 24)) {
            sell_turret(game, slot);
            close();
            return;
        }
    }
    if (game.input.pressed && !game.input.consumed) {
        game.input.consumed = true;
        close();
    }
}

void toggle_mute_all(Game& game) {
    bool muted = game.meta.music_volume <= 0.0f && game.meta.sfx_volume <= 0.0f;
    if (muted) {
        game.meta.music_volume = game.saved_music_vol > 0.0f ? game.saved_music_vol : 0.5f;
        game.meta.sfx_volume = game.saved_sfx_vol > 0.0f ? game.saved_sfx_vol : 0.8f;
    } else {
        if (game.meta.music_volume > 0.0f) game.saved_music_vol = game.meta.music_volume;
        if (game.meta.sfx_volume > 0.0f) game.saved_sfx_vol = game.meta.sfx_volume;
        game.meta.music_volume = 0.0f;
        game.meta.sfx_volume = 0.0f;
    }
    game.apply_volumes();
    game.save();
}

void cycle_sim_speed(Game& game) {
    game.sim_speed = game.sim_speed < 1.25f ? 1.5f : game.sim_speed < 1.75f ? 2.0f : 1.0f;
    game.sound.play(Sfx::Click, 0.7f, 0.9f + game.sim_speed * 0.2f);
}

void draw_pause(Game& game) {
    const auto& g = game.gfx;
    auto& run = *game.run;
    auto& meta = game.meta;
    DrawRectangle(0, 0, VIRTUAL_W, VIRTUAL_H, Color{8, 6, 20, 214});
    ribbon(g, {360, 150}, 380, 78, Color{58, 66, 112, 255}, "PAUSED", 52);
    // What this run has become. The plate only grows a third row once there are relics to show.
    bool relics = !run.relic_order.empty();
    float ph = relics ? 306.0f : 228.0f, top = relics ? 224.0f : 262.0f;
    plate(g, {44, top, 632, ph}, Color{34, 34, 50, 255});
    build_tray(game, {360, top + 66}, 36, 98);
    for (size_t i = 0; i < run.relic_order.size(); ++i) {
        Vec2 p{360 + (static_cast<float>(i) - static_cast<float>(run.relic_order.size() - 1) * 0.5f) * 74, top + 252};
        const auto& def = relic_def(run.relic_order[i]);
        draw_relic(g, def.id, p, 29, game.time);
        if (pointer_in(game, {p.x - 30, p.y - 30, 60, 60}))
            queue_tooltip(p + Vec2{0, -28}, def.name, def.desc, def.color);
    }
    const ChipSpec stats[] = {
        {Icon::Sword, compact(static_cast<long long>(squad_power_estimate(run))), {255, 150, 120, 255}},
        {Icon::Target,
         std::format("{:.0f}%", std::min(100.0f, (run.stats.crit_chance + formation_crit_bonus(run.formation)) * 100)),
         GILT},
        {Icon::Skull, compact(run.tally.kills), PARCH},
        {Icon::Flame, std::format("{}", run.tally.max_combo), {255, 140, 60, 255}}};
    chip_row(g, {360, 572}, stats, 27, 26);
    if (medal_button(game, {360, 742}, 100, Icon::Play, Color{52, 160, 80, 255}, true, KEY_ENTER, true))
        game.paused = false;
    if (medal_button(game, {150, 742}, 62, Icon::Retry, Color{54, 112, 190, 255}, true, KEY_R)) {
        game.paused = false;
        game.states.request(GameStateId::Playing);
    }
    if (medal_button(game, {570, 742}, 62, Icon::Home, Color{176, 56, 56, 255}, true, KEY_Q)) {
        game.paused = false;
        game.states.request(GameStateId::Menu);
    }
    auto toggle = [&](Vec2 c, Icon on, Icon off, float& v, float& saved, float fallback) {
        bool is_on = v > 0.0f;
        if (!medal_button(game, c, 48, is_on ? on : off, is_on ? Color{70, 84, 128, 255} : Color{58, 54, 66, 255}))
            return;
        if (is_on) {
            saved = v;
            v = 0.0f;
        } else {
            v = saved > 0.0f ? saved : fallback;
        }
        game.apply_volumes();
        game.save();
    };
    toggle({230, 916}, Icon::Note, Icon::NoteOff, meta.music_volume, game.saved_music_vol, 0.5f);
    toggle({360, 916}, Icon::Sound, Icon::SoundOff, meta.sfx_volume, game.saved_sfx_vol, 0.8f);
    if (medal_button(game, {490, 916}, 48, Icon::Fast,
                     game.sim_speed > 1.2f ? Color{214, 126, 38, 255} : Color{70, 84, 128, 255}, true, KEY_S,
                     game.sim_speed > 1.2f))
        cycle_sim_speed(game);
    DrawRectangleRounded({460, 948, 60, 26}, 0.6f, 6, INK);
    text(g, std::format("{:g}x", game.sim_speed), {490, 962}, 20, PARCH);
    if (IsKeyPressed(KEY_M)) toggle_mute_all(game);
}

void draw_boss_intro(Game& game) {
    auto& run = *game.run;
    const auto& g = game.gfx;
    const BossGenome& b = run.boss_intro_mini ? run.mini_boss : run.boss;
    float t = 2.0f - run.boss_intro_t;
    float in = std::min(1.0f, ease_out_back(t / 0.25f));
    float out = std::clamp(run.boss_intro_t / 0.3f, 0.0f, 1.0f);
    float bh = 96.0f * std::min(1.0f, t * 6.0f) * out;
    DrawRectangleRec({0, 0, VIRTUAL_W, bh}, BLACK);
    DrawRectangleRec({0, VIRTUAL_H - bh, VIRTUAL_W, bh}, BLACK);
    if (out < 1.0f) return;
    float slide = (1.0f - in) * 760.0f;
    ribbon(g, {360 - slide, 660}, 600, 92, darken(b.accent, 0.5f), b.name, 48);
    for (int k = 0; k < (run.boss_intro_mini ? 1 : 3); ++k)
        icon(g, Icon::Skull, {360 + slide + (fi(k) - (run.boss_intro_mini ? 0.0f : 1.0f)) * 56, 750}, 21, b.accent);
}

void draw_wave_track(Game& game) {
    const auto& run = *game.run;
    const auto& g = game.gfx;
    auto d = difficulty_for(run);
    float progress = 1.0f;
    if (run.phase == WavePhase::Fighting && !run.spawns.empty()) {
        int alive = 0;
        for (const auto& e : run.enemies) alive += e.dead ? 0 : 1;
        progress = std::clamp(
            (fi(static_cast<int>(run.spawn_cursor)) - fi(alive)) / fi(static_cast<int>(run.spawns.size())), 0.0f, 1.0f);
    } else if (run.phase == WavePhase::Intro) {
        progress = 0.0f;
    }
    constexpr float X0 = 210, X1 = 514, Y = 44;
    float step = (X1 - X0) / 9.0f;
    float done = X0 + (fi(d.wave - 1) - 0.5f + progress * 0.98f) * step;
    line({X0, Y}, {X1, Y}, 13, INK);
    line({X0, Y}, {X1, Y}, 7, Color{52, 48, 68, 255});
    if (done > X0) line({X0, Y}, {std::min(done, X1), Y}, 7, Color{255, 168, 50, 255});
    for (int w = 1; w <= WAVES_PER_STAGE; ++w) {
        Vec2 p{X0 + fi(w - 1) * step, Y};
        bool boss = w == MINI_BOSS_WAVE || w == WAVES_PER_STAGE;
        bool past = run.wave > 0 && w < d.wave, now = run.wave > 0 && w == d.wave;
        float r = boss ? 16.0f : 8.0f;
        if (now)
            glow(g, p, r * 2.6f, Color{255, 190, 70, static_cast<unsigned char>(150 + 70 * std::sin(game.time * 6))});
        disc(g, p, r + 3, INK);
        disc(g, p, r, past ? Color{226, 150, 44, 255} : now ? Color{255, 226, 120, 255} : Color{84, 78, 104, 255});
        if (boss)
            icon(g, Icon::Skull, p, 11,
                 past  ? Color{120, 70, 20, 255}
                 : now ? Color{190, 40, 30, 255}
                       : Color{198, 190, 214, 255});
    }
    if (run.endless) {
        icon(g, Icon::Infinity, {VIRTUAL_W * 0.5f - 28, 80}, 15, Color{206, 150, 255, 255});
        text(g, std::format("{}", std::max(1, run.wave)), {VIRTUAL_W * 0.5f + 14, 81}, 27, WHITE);
    }
    // Threat burns hotter beside the track.
    int tier = std::min(run.threat_tier, 6);
    float fx = run.endless ? 452.0f : VIRTUAL_W * 0.5f - fi(std::max(0, tier - 1)) * 11.0f;
    for (int k = 0; k < tier; ++k)
        icon(g, Icon::Flame, {fx + fi(k) * 22, 78}, 11,
             mix(Color{255, 180, 60, 255}, Color{255, 50, 40, 255}, fi(k) / 6.0f), game.time);
    if (pointer_in(game, {200, 14, 330, 80})) {
        const auto& hz = stage_hazard_def(run.theme.hazard);
        if (run.mod != WaveMod::None)
            queue_tooltip({360, 70}, wave_mod_def(run.mod).name, wave_mod_def(run.mod).desc, Color{255, 160, 70, 255});
        else
            queue_tooltip({360, 70}, hz.name, hz.short_desc, hz.accent);
    }
}

void draw_boss_bar(Game& game) {
    const auto& run = *game.run;
    const auto& g = game.gfx;
    static float ghost = -1.0f;
    const Enemy* boss = nullptr;
    for (const auto& e : run.enemies) {
        if (!e.dead && e.type == EnemyType::Boss && !e.is_clone && !e.entering) {
            boss = &e;
            break;
        }
    }
    if (!boss) {
        ghost = -1.0f;
        return;
    }
    const Enemy& e = *boss;
    const BossGenome& b = e.mini_boss ? run.mini_boss : run.boss;
    float k = e.hp / std::max(1.0f, e.max_hp);
    ghost = ghost < 0.0f ? k : std::max(k, ghost - GetFrameTime() * 0.25f);
    float y = 134;
    bool broken = e.broken_t > 0.0f, window = e.telegraph_t > 0.0f || e.exposed_t > 0.0f;
    Vec2 face{74, y + 8};
    Color hot = e.phase3 ? Color{255, 62, 44, 255} : e.phase2 ? Color{246, 86, 40, 255} : Color{222, 46, 52, 255};

    gauge(g, {112, y - 14, 560, 28}, k, e.plate_timer > 0 ? Color{206, 172, 90, 255} : hot, ghost);
    if (!e.mini_boss) {
        for (float n : {0.5f, 0.25f}) {
            if (n < 0.4f && !boss_has_final_phase(run)) continue;
            float x = 112 + 560 * n;
            fill_quad({x, y - 22}, {x + 8, y - 14}, {x, y - 6}, {x - 8, y - 14}, INK);
            fill_quad({x, y - 19}, {x + 5, y - 14}, {x, y - 9}, {x - 5, y - 14},
                      k > n ? GILT : Color{110, 104, 126, 255});
            line({x, y - 8}, {x, y + 13}, 2.5f, with_alpha(INK, 0.8f));
        }
    }
    if (e.shield_hp > 0.0f) {
        float w = 556 * std::min(1.0f, e.shield_hp / std::max(1.0f, e.shield_max));
        DrawRectangleRec({114, y + 2, w, 10}, Color{120, 214, 255, 225});
        DrawRectangleRec({114, y + 2, w, 3}, Color{230, 250, 255, 255});
    }
    float pulse = 0.5f + 0.5f * std::sin(game.time * 20.0f);
    gauge(g, {122, y + 27, 508, 14}, broken ? e.broken_t / (e.mini_boss ? 3.2f : 4.2f) : e.poise / e.poise_max,
          broken ? mix(GILT, WHITE, pulse) : mix(Color{255, 164, 40, 255}, WHITE, window ? pulse * 0.7f : 0.0f));
    icon(g, broken ? Icon::Sword : Icon::Hammer, {654, y + 34}, window || broken ? 17 + 3 * pulse : 14,
         broken   ? GILT
         : window ? WHITE
                  : Color{255, 186, 84, 255});

    medal(g, face, 47, darken(b.body, 0.25f),
          broken   ? GILT
          : window ? mix(BRASS, Color{255, 90, 50, 255}, pulse)
                   : BRASS,
          window || broken, game.time);
    begin_scissor(face.x - 34, face.y - 34, 68, 68);
    draw_boss(g, b, run.theme.biome, face + Vec2{0, 4}, 23, 0, e.flash, e.enraged, game.time, 0, false);
    EndScissorMode();
    text_fit(g, b.name, {392, y - 1}, 19, 500, WHITE);
    if (!run.boss_casting.empty() && e.telegraph_t > 0.0f) {
        std::string label = run.boss_casting;
        while (!label.empty() && label.back() == '!') label.pop_back();
        ribbon(g, {332, y + 66}, 330, 34, Color{176, 44, 40, 255}, label, 22);
    }
}

void draw_side_trays(Game& game) {
    const auto& run = *game.run;
    float top = run.boss_alive() ? 246.0f : 130.0f;
    for (size_t i = 0; i < run.relic_order.size(); ++i) {
        Vec2 p{30, top + static_cast<float>(i) * 48};
        const auto& def = relic_def(run.relic_order[i]);
        draw_relic(game.gfx, def.id, p, 20, game.time);
        if (pointer_in(game, {p.x - 22, p.y - 22, 44, 44}))
            queue_tooltip(p + Vec2{120, 20}, def.name, def.desc, def.color);
    }
    Build b = current_build(run.stats);
    for (size_t i = 0; i < b.abilities.size(); ++i) {
        Vec2 p{692, top + static_cast<float>(i) * 50};
        CardId id = b.abilities[i];
        socket(game, p, 19, id, run.stats.level_of(id), true);
        if (pointer_in(game, {p.x - 22, p.y - 22, 44, 44}))
            queue_tooltip(p + Vec2{-120, 20}, card_def(id).name, card_def(id).desc, kind_color(id, game.time));
    }
}

// Hero portrait that fills like a flask and flares when it is ready.
bool hero_button(Game& game, Vec2 c, Kid who, float charge, bool active, int level, Color tint, int key) {
    const auto& g = game.gfx;
    const auto& run = *game.run;
    bool ready = charge >= 1.0f && !active;
    float r = 37.0f * (ready ? 1.0f + 0.03f * std::sin(game.time * 8) : 1.0f);
    if (ready || active) {
        glow(g, c, r * 1.8f, with_alpha(tint, 0.6f + 0.2f * std::sin(game.time * 8)));
        for (int k = 0; k < 6; ++k) {
            float a = game.time * 2 + fi(k) * PI / 3;
            Vec2 d{std::cos(a), std::sin(a)}, n{-d.y, d.x};
            fill_tri(c + d * (r + 2) + n * 7.0f, c + d * (r + 2) - n * 7.0f, c + d * (r + 13), tint);
        }
    }
    disc(g, c, r + 4, INK);
    DrawCircleSector(c.to_raylib(), r + 1, -90, 270, 40, Color{44, 40, 58, 255});
    DrawCircleSector(c.to_raylib(), r + 1, -90, -90 + 360 * std::clamp(active ? 1.0f : charge, 0.0f, 1.0f), 40, tint);
    disc(g, c, r - 6, INK);
    disc(g, c, r - 8, ready || active ? brighten(tint, 0.15f) : darken(tint, 0.62f));
    begin_scissor(c.x - r + 9, c.y - r + 9, (r - 9) * 2, (r - 9) * 2);
    draw_kid_portrait(g, who, c + Vec2{0, 3}, 29, game.time, ready || active);
    EndScissorMode();
    if (!ready && !active) disc(g, c, r - 8, Color{16, 12, 26, 130});
    if (level > 1) {
        for (int k = 0; k < level - 1; ++k) disc(g, c + Vec2{(fi(k) - fi(level - 2) * 0.5f) * 10, r}, 5.4f, INK);
        for (int k = 0; k < level - 1; ++k) disc(g, c + Vec2{(fi(k) - fi(level - 2) * 0.5f) * 10, r}, 3.8f, GILT);
    }
    key_hint(game, {c.x - 27, c.y - 32}, key);
    return ready && !run.picking && !game.paused && hit(game, {c.x - r, c.y - r, r * 2, r * 2});
}

void draw_command_bar(Game& game) {
    auto& run = *game.run;
    const auto& g = game.gfx;
    bool live = !run.picking && !game.paused;
    // XP runs along the seam between the deck and the bar.
    DrawRectangleRec({0, PANEL_TOP - 3, VIRTUAL_W, VIRTUAL_H - PANEL_TOP + 3}, INK);
    DrawRectangleGradientV(0, static_cast<int>(PANEL_TOP) + 9, VIRTUAL_W, 91, Color{58, 58, 78, 255},
                           Color{24, 22, 36, 255});
    float xp = static_cast<float>(run.xp) / static_cast<float>(xp_for_level(run.level));
    DrawRectangleRec({0, PANEL_TOP - 1, VIRTUAL_W, 10}, Color{16, 22, 44, 255});
    DrawRectangleRec({0, PANEL_TOP - 1, VIRTUAL_W * std::clamp(xp, 0.0f, 1.0f), 10}, Color{74, 184, 255, 255});
    DrawRectangleRec({0, PANEL_TOP - 1, VIRTUAL_W * std::clamp(xp, 0.0f, 1.0f), 3.5f}, Color{200, 240, 255, 255});
    line({0, PANEL_TOP + 10.5f}, {VIRTUAL_W, PANEL_TOP + 10.5f}, 3, BRASS);
    for (int k = 0; k < 13; ++k) disc(g, {28 + fi(k) * 56, PANEL_TOP + 10.5f}, 3.2f, BRASS_HI);

    constexpr float CY = PANEL_TOP + 57.0f;
    float wall = std::clamp(run.wall_hp / run.stats.wall_max, 0.0f, 1.0f);
    Color wc = wall > 0.5f    ? Color{86, 200, 96, 255}
               : wall > 0.25f ? Color{240, 180, 48, 255}
                              : Color{236, 58, 50, 255};
    static float ghost = 1.0f;
    ghost = std::max(wall, ghost - GetFrameTime() * 0.2f);
    gauge(g, {54, CY - 17, 178, 34}, wall, wc, ghost);
    if (run.wall_shield > 0.0f && run.wall_shield_max > 0.0f)
        DrawRectangleRec({56, CY - 15, 174 * run.wall_shield / run.wall_shield_max, 8}, Color{130, 226, 255, 235});
    for (int k = 1; k < 4; ++k)
        line({54 + fi(k) * 44.5f, CY - 15}, {54 + fi(k) * 44.5f, CY + 15}, 2, with_alpha(INK, 0.45f));
    text(g, compact(static_cast<long long>(std::max(0.0f, run.wall_hp))), {146, CY + 1}, 23, WHITE);
    icon(g, Icon::Shield, {34, CY}, 27, INK);
    icon(g, Icon::Shield, {34, CY}, 23,
         wall < 0.25f ? mix(wc, WHITE, 0.5f + 0.5f * std::sin(game.time * 10)) : Color{206, 212, 230, 255});

    Icon form = run.formation == Formation::Wedge   ? Icon::Wedge
                : run.formation == Formation::Guard ? Icon::Guard
                                                    : Icon::Line;
    Color fc = run.formation == Formation::Wedge   ? Color{196, 116, 34, 255}
               : run.formation == Formation::Guard ? Color{46, 134, 90, 255}
                                                   : Color{48, 100, 178, 255};
    if (medal_button(game, {270, CY}, 32, form, fc, live, KEY_F)) cycle_formation(game);
    if (pointer_in(game, {238, CY - 32, 64, 64}))
        queue_tooltip({270, CY - 32}, formation_name(run.formation), formation_blurb(run.formation), fc);
    int cost = repair_cost(run);
    if (medal_button(game, {344, CY}, 32, Icon::Hammer, Color{54, 144, 84, 255},
                     live && run.coins >= cost && wall < 1.0f, KEY_R))
        repair_wall(game);
    DrawRectangleRounded({320, CY + 21, 48, 20}, 0.6f, 6, INK);
    text(g, std::format("{}", cost), {344, CY + 32}, 18, run.coins >= cost ? GILT : Color{200, 110, 100, 255});

    if (hero_button(game, {425, CY}, Kid::Ali, run.ali_charge, run.ali_t >= 0, run.hero_lv[0],
                    Color{255, 122, 178, 255}, KEY_Q))
        trigger_ali(game);
    if (hero_button(game, {511, CY}, Kid::Salama, run.salama_charge, run.salama_t >= 0, run.hero_lv[1],
                    Color{86, 156, 255, 255}, KEY_W))
        trigger_salama(game);
    if (hero_button(game, {597, CY}, Kid::Omar, run.frenzy_t > 0 ? run.frenzy_t / 6.0f : run.rage, run.frenzy_t > 0,
                    run.hero_lv[2], Color{255, 158, 42, 255}, KEY_E))
        trigger_frenzy(game);

    Vec2 ab{680, CY};
    float cd = std::clamp(run.airstrike_cd / run.stats.airstrike_cooldown(), 0.0f, 1.0f);
    bool ready = run.airstrike_cd <= 0.0f && run.plane_t < 0.0f;
    medal(g, ab, 32, ready ? Color{206, 62, 44, 255} : Color{66, 62, 76, 255}, BRASS, ready, game.time);
    Color hull = ready ? Color{232, 238, 250, 255} : Color{138, 140, 154, 255};
    emblem::jet(emblem::pen(g, 22), ab, 21, hull, ready ? Color{255, 206, 72, 255} : Color{104, 104, 118, 255});
    if (!ready && run.plane_t < 0.0f)
        DrawCircleSector(ab.to_raylib(), 25, -90, -90 + 360 * cd, 28, Color{10, 8, 18, 170});
    key_hint(game, {ab.x, ab.y - 38}, KEY_SPACE);
    if (live && ready && hit(game, {ab.x - 36, ab.y - 36, 72, 72})) trigger_airstrike(game);
}

} // namespace

void render_hud(Game& game) {
    auto& run = *game.run;
    const auto& g = game.gfx;
    int visible = visible_soldiers(run.soldiers);
    bool live = !run.picking && !game.paused;

    // Head count rides along with the squad, on whichever side stays on screen.
    if (run.collapse_t < 0.0f && run.soldiers > 0) {
        float half = formation_half_width(visible, run.formation);
        bool right = omar_x(run.squad_x, visible, run.formation) < run.squad_x;
        std::string n = std::format("{}", run.soldiers);
        float size = 27.0f * (1.0f + 0.35f * run.soldier_pop);
        float w = chip_width(g, n, size);
        float x = right ? run.squad_x + half + 12.0f : run.squad_x - half - 12.0f - w;
        chip(g, {std::clamp(x, 6.0f, VIRTUAL_W - w - 6.0f), SQUAD_Y + 42.0f}, Icon::Squad, n,
             run.squad_hit_t > 0 ? Color{255, 110, 100, 255} : Color{160, 226, 255, 255}, size);
    }

    DrawRectangleGradientV(0, 0, VIRTUAL_W, 130, Color{8, 6, 18, 225}, Color{8, 6, 18, 0});
    chip(g, {12, 44}, Icon::Coin, compact(run.coins), GILT, 29);
    if (run.gems_found > 0) chip(g, {12, 90}, Icon::Gem, compact(run.gems_found), GEM, 21);
    draw_wave_track(game);
    if (!run.picking) {
        bool fast = game.sim_speed > 1.25f;
        if (medal_button(game, {598, 44}, 32, Icon::Fast, fast ? Color{214, 126, 38, 255} : Color{62, 70, 108, 255},
                         true, 0, fast))
            cycle_sim_speed(game);
        if (medal_button(game, {674, 44}, 32, Icon::Pause, Color{62, 70, 108, 255})) game.paused = true;
    }
    if (run.combo >= 10) {
        float k = std::clamp(run.combo_timer / 2.4f, 0.0f, 1.0f);
        Color c = mix(Color{255, 190, 60, 255}, Color{255, 50, 50, 255}, std::min(1.0f, fi(run.combo) / 300.0f));
        float size = 40 + std::min(26.0f, fi(run.combo) * 0.07f);
        // Top centre is the one column no gate, turret or squad ever covers.
        Vec2 at = run.boss_alive() ? Vec2{118, 216} : Vec2{376, 122};
        float w = text_width(g, std::format("{}", run.combo), size);
        icon(g, Icon::Flame, {at.x - w * 0.5f - size * 0.42f, at.y}, size * 0.36f, with_alpha(c, 0.7f + 0.3f * k),
             game.time);
        text(g, std::format("{}", run.combo), at, size, with_alpha(c, 0.6f + 0.4f * k));
        DrawRectangleRec({at.x - 16 - 40 * k, at.y + size * 0.5f, 80 * k, 4}, with_alpha(c, 0.9f));
    }
    if (live) {
        draw_boss_bar(game);
        draw_side_trays(game);
    }
    if (run.squad_hit_t > 0.0f) {
        DrawRectangleGradientV(0, static_cast<int>(WALL_BOTTOM), VIRTUAL_W, static_cast<int>(PANEL_TOP - WALL_BOTTOM),
                               Color{255, 40, 40, 0},
                               Color{255, 40, 40, static_cast<unsigned char>(run.squad_hit_t * 330)});
    }
    if (run.frenzy_t > 0.0f) {
        unsigned char a = static_cast<unsigned char>(70 + 40 * std::sin(game.time * 10.0f));
        DrawRectangleGradientH(0, 0, 70, VIRTUAL_H, Color{255, 160, 30, a}, Color{255, 160, 30, 0});
        DrawRectangleGradientH(VIRTUAL_W - 70, 0, 70, VIRTUAL_H, Color{255, 160, 30, 0}, Color{255, 160, 30, a});
    }
    draw_command_bar(game);

    if (live && run.collapse_t < 0.0f) {
        for (int s = 0; s < TURRET_SLOTS; ++s) {
            key_hint(game, {TURRET_SLOT_X[s] + 30, TURRET_Y - 30}, KEY_ONE + s);
            const auto& t = run.turrets[static_cast<size_t>(s)];
            if (run.build_slot < 0 && t.type != TurretType::None && t.charge >= 1.0f && t.jam_timer <= 0.0f) {
                static constexpr int keys[TURRET_SLOTS] = {KEY_Z, KEY_X, KEY_C, KEY_V};
                float bob = std::sin(game.time * 5.0f + fi(s)) * 3.0f;
                if (medal_button(game, {TURRET_SLOT_X[s], TURRET_Y - 78 + bob}, 29, Icon::Bolt,
                                 darken(turret_def(t.type).color, 0.2f), true, keys[s], true)) {
                    if (fire_ultimate(game, s))
                        run.banner = {turret_def(t.type).ultimate, "", turret_def(t.type).color, 1.1f, 1.1f, true};
                }
            }
            if (s != run.build_slot && hit(game, {TURRET_SLOT_X[s] - 40, TURRET_Y - 40, 80, 80})) {
                run.build_slot = s;
                game.sound.play(Sfx::Click, 0.7f);
            }
        }
    }
    if (run.banner.timer > 0.0f && run.evolve_t <= 0.0f && run.boss_intro_t <= 0.0f) {
        float t = 1.0f - run.banner.timer / run.banner.duration;
        float in = ease_out_back(t / 0.18f), out = std::clamp(run.banner.timer / 0.3f, 0.0f, 1.0f);
        if (run.banner.slim) {
            text(g, run.banner.title, {360, WALL_TOP - 34}, 34 * in, with_alpha(run.banner.color, out));
        } else {
            float y = 330 - (1 - out) * 40;
            if (out > 0.4f)
                ribbon(g, {360, y}, 520 * std::min(1.0f, in), 74, darken(run.banner.color, 0.52f), run.banner.title,
                       42);
            if (in > 0.9f && !run.banner.subtitle.empty()) {
                float w = std::min(600.0f, text_width(g, run.banner.subtitle, 23)) + 44.0f;
                DrawRectangleRounded({360 - w * 0.5f, y + 48, w, 36}, 0.5f, 8, with_alpha(INK, 0.82f * out));
                text_fit(g, run.banner.subtitle, {360, y + 67}, 23, 600, with_alpha(WHITE, out));
            }
        }
    }
    if (run.hint_timer > 0.0f && live) {
        float a = std::min(1.0f, run.hint_timer);
        std::string hint = run.hint;
        if (hint.starts_with("DRAG")) {
            float hx = run.squad_x + std::sin(game.time * 3.0f) * 120.0f;
            for (float s : {-1.0f, 1.0f}) icon(g, Icon::Play, {hx + s * 58, SQUAD_Y + 6}, s * 17, with_alpha(GILT, a));
            disc(g, {hx, SQUAD_Y + 6}, 25, with_alpha(WHITE, a * 0.8f));
            ring(g, {hx, SQUAD_Y + 6}, 36, with_alpha(GILT, a));
        } else {
            auto nl = hint.find('\n');
            text_fit(g, hint.substr(0, nl), {360, 800}, 26, 600, with_alpha(PARCH, a));
            if (nl != std::string::npos) text_fit(g, hint.substr(nl + 1), {360, 834}, 26, 600, with_alpha(PARCH, a));
        }
    }

    flush_key_badges(g);
    if (run.build_slot >= 0 && live) draw_build_menu(game);
    if (live && run.boss_intro_t > 0.0f) draw_boss_intro(game);
    if (run.evolve_t > 0.0f && !run.picking) draw_evolution(game);
    if (run.picking) draw_cards(game);
    if (game.paused) draw_pause(game);

    if (live && run.build_slot < 0 && game.input.down && !game.input.consumed && game.input.press_pos.y < PANEL_TOP) {
        run.squad_target_x += game.input.drag_dx * 1.25f;
    }
}

} // namespace ls
