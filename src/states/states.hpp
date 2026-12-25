#pragma once
#include "core/state_machine.hpp"
#include "core/types.hpp"
#include <vector>

namespace ls {

class MenuState : public IGameState {
  public:
    void enter(Game& game) override;
    void exit(Game&) override {}
    void update(Game& game, float dt) override;
    void render(Game& game) override;
    GameStateId id() const override { return GameStateId::Menu; }
    void open_oaths() { oaths_open_ = true; }

  private:
    int selected_stage_{1};
    float scroll_{};
    float scroll_target_{};
    float last_drag_y_{};
    float drag_travel_{};
    bool dragging_{false};
    bool daily_open_{false};
    bool oaths_open_{false};
    bool settings_open_{false};
    int daily_amount_{0};
    int oath_shown_{0};
};

class PlayingState : public IGameState {
  public:
    void enter(Game& game) override;
    void exit(Game& game) override;
    void update(Game& game, float dt) override;
    void render(Game& game) override;
    GameStateId id() const override { return GameStateId::Playing; }
};

class ResultsState : public IGameState {
  public:
    void enter(Game& game) override;
    void exit(Game&) override {}
    void update(Game& game, float dt) override;
    void render(Game& game) override;
    GameStateId id() const override { return GameStateId::Results; }

  private:
    float t_{};
    float gems_shown_{};
    int last_rank_{};
    bool chest_opened_{false};
};

class ArmoryState : public IGameState {
  public:
    void enter(Game& game) override;
    void exit(Game&) override {}
    void update(Game&, float) override {}
    void render(Game& game) override;
    GameStateId id() const override { return GameStateId::Armory; }
    void set_tab(int tab) { tab_ = tab; }

  private:
    void render_tree(Game& game);
    void render_squad(Game& game);
    void render_heroes(Game& game);

    int tab_{0};
    int focus_{0};
};

class MissionsState : public IGameState {
  public:
    void enter(Game& game) override;
    void exit(Game&) override {}
    void update(Game&, float) override {}
    void render(Game& game) override;
    GameStateId id() const override { return GameStateId::Missions; }
    void set_tab(int tab) { tab_ = tab; }

  private:
    int tab_{0};
    int focus_{0};
};

} // namespace ls
