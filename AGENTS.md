# Working on Last Stand

The rules for everyone who changes this repository, people and agents alike. `README.md` describes
the game and its `LS_` switches; `CONTRIBUTING.md` covers setting up and sending a change.

`just` lists every command. `just ready` must exit 0 before a commit.

## How the code fits together

`main.cpp` owns the frame. Each one takes input, lets the active state in `states/` update, then draws
it to a virtual 720x1280 canvas that is scaled to the window. All positions are in those units.

- **Rules live in headers.** `game/balance.hpp`, `cards.hpp`, `gates.hpp`, `meta.hpp`, `theme.hpp` and
  the like are data tables and pure functions. The unit tests compile them against the stub
  `tests/raylib.h`, so they may use raylib's plain structs and never call it.
- **`game/sim.cpp` moves the battle.** It is the only place that changes a `Run` (`game/world.hpp`).
  It must run without a window, because the probe and the autopilot simulate thousands of fights.
- **Drawing only reads.** `render.cpp`, `hud.cpp` and the `*_art.cpp` files take a `const Run`.
- **Enemies are found by index** through a grid. Anything that removes from `run.enemies` must
  rebuild the grid before other code looks an enemy up.
- **Randomness that affects a fight comes from `run.rng`**, so a seed replays the same run.
- **Saves outlive versions.** `game/save.hpp` reads every field with a default and clamps it. Append to
  enums that are stored by position, never reorder them.

## Browsers and phones

The same code runs in WebGL 1 on phones, where vertices and target switches are what cost.

- Art is vector shapes. Creatures, soldiers and small icons go through `core/sprite_cache.hpp`, which
  paints each one once. A sprite's key must contain everything that changes how it looks.
- Create render targets with `load_target`. raylib's own adds a depth buffer phones pay for.
- An asset the browser needs must also be listed in `CMakeLists.txt`.
- Nothing may sleep or block: only opening the audio device is allowed to under Asyncify.

## Adding things

Start from an existing neighbour and search for its name; that finds every place to touch.

- **Card:** `cards.hpp` for the entry, `sim.cpp` for the effect, `card_art.cpp` for the emblem,
  `probe.cpp` to prove it does something.
- **Enemy:** `types.hpp`, `balance.hpp` for stats, `sim.cpp` for behaviour, `monster_art.cpp` for the
  drawing, `hostile.hpp` if it shoots.
- **Relic, unit, turret:** `relics.hpp`, `units.hpp` or `turrets.hpp`, then `sim.cpp` and the matching
  art file.

## Rules for code

- Fix the cause. What the compiler, clang-tidy or a sanitizer reports is the work, so fix the code
  rather than silencing the tool.
- A failing test reports a bug in the code. Change what a test asserts only when the intended
  behaviour changed, and say so in the commit.
- Extend what exists before adding something beside it.
- The default number of comments is none. Write one for a reason the code cannot show: a hidden
  constraint, a surprising behaviour, a workaround for a named bug.
- Describe the code as it is today. Plans, phases and ticket numbers go in the issue or the commit.
- Constants at file scope are `UPPER_CASE`, types `CamelCase`, everything else `snake_case`, private
  members end in `_`.
- Use neutral names in fixtures and examples: `acme`, `example.com`. This repository is public.
- No emoji in code, docs or commits.

## Checking a change

`just ready` proves the code is sound. It cannot see the screen or judge the fun, so also:

- **Changed how something looks:** render it with `just closeup <group>` or `just gallery` and look at
  the pictures. For anything that is cached, compare against a run with `LS_SPRITES=1`.
- **Changed balance or AI:** run `just sim` before and after with the same seed, on more than one seed.
- **Changed an upgrade:** `just probe` must show it moving the number it claims to move.
- **Changed drawing cost or `web/`:** run `just web-serve` and play a late stage in a browser, for
  example `?LS_AUTOPILOT=1&LS_STAGE=20&LS_WAVE=8`.

## Commits

One logical change each: `type: what it does now`, 72 characters at most, then a blank line and a
short body saying what was wrong or missing and what fixes it. Skip listing files. No tool
signatures and no AI co-authors.

Leave pushing, tagging and releasing to the maintainer unless they asked for it.
