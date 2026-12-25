#pragma once
#include "core/bloom.hpp"
#include "core/constants.hpp"
#include "core/gfx.hpp"
#include "core/state_machine.hpp"
#include "game/meta.hpp"
#include "game/world.hpp"
#include "managers/asset_manager.hpp"
#include "managers/sound_manager.hpp"
#include <memory>
#include <string>
#include <vector>

namespace ls {

struct Input {
    Vec2 pos{};
    Vec2 press_pos{};
    bool down{false};
    bool pressed{false};
    bool released{false};
    bool consumed{false};
    float drag_dx{};
};

struct RunRequest {
    int stage{1};
    bool endless{false};
    DifficultyMode difficulty{DifficultyMode::Veteran};
    OathMask oaths{0};
    bool daily{false};
    uint64_t seed{0};
};

struct RunResult {
    bool won{false};
    bool endless{false};
    int stage{1};
    DifficultyMode difficulty{DifficultyMode::Veteran};
    int waves_cleared{0};
    int stars{0};
    int gems{0};
    int new_stars{0};
    bool new_unlock{false};
    std::vector<std::string> unlocks;
    std::vector<ChestPrize> chest;
    float wall_low{1.0f};
    OathMask oaths{0};
    bool daily{false};
    bool new_oath_record{false};
    int rank_before{1};
    int rank_xp_before{0};
    int rank_xp{0};
    std::vector<int> rank_ups;
    std::array<int, HERO_COUNT> hero_ups{};
    RunStatsTally tally;
};

struct Toast {
    std::string text;
    Color color{WHITE};
    float timer{};
};

struct Game {
    StateMachine states;
    AssetManager assets;
    SoundManager sound;
    Gfx gfx;
    Bloom bloom;
    MetaProgress meta;
    std::unique_ptr<Run> run;
    RunRequest request;
    RunResult result;
    Input input;
    RenderTexture2D canvas{};
    float canvas_scale{1.0f};
    int relief{0}; // how much a struggling GPU is spared: 1 drops bloom, 2 and 3 also resolution
    Rectangle viewport{};
    std::vector<Toast> toasts;
    Music* music{nullptr};
    std::string music_name;
    float time{};
    float sim_speed{1.0f};
    int screen_tab{0}; // which page of a tabbed screen the next state opens on
    float saved_music_vol{0.5f};
    float saved_sfx_vol{0.8f};
    bool running{true};
    bool paused{false};
    bool persist{true};
    bool touch_ui{false};

    void save();
    void load();
    void play_music(const char* name);
    void update_music();
    void apply_volumes();
    void toast(std::string text, Color color);
    void update_input();
    void size_canvas();
};

void load_assets(Game& game);
long long today_index();

} // namespace ls
