# Last Stand

A portrait horde-defense arcade game: hold the fortress wall while hundreds of monsters pour down the
screen. Charge gates and pass under the right one, crack open supply drops, build turrets that master
one of two paths, pair cards into evolutions, unleash family hero powers (**Omar, Ali & Dad Salama**),
and fight through a **20-stage campaign** plus infinite **Endless Mode**.

Built in C++26 on raylib 6.2, playable on desktop and heavily optimized for mobile browsers (touch,
mouse, or keyboard).

[**Play in the browser**](https://salamaashoush.github.io/last-stand/)

<p>
  <img src="docs/screenshots/battle.png" width="240" alt="V-formation airstrike, explosions, turrets and horde charging the wall">
  <img src="docs/screenshots/cards.png" width="240" alt="Choosing an upgrade card with evolution hints">
  <img src="docs/screenshots/bosses.png" width="240" alt="Handcrafted signature campaign bosses">
</p>

## How it plays

- **Hold the fortified wall.** Your squad defends behind biome-styled battlements that visually
  upgrade with steel/gilded armor bands and active **thorns spikes** as you invest in wall defense.
  Drag (or hold `A`/`D`, arrow keys) to move along the wall, and press `F` to switch between
  **Line** (balanced), **Wedge** (`+20%` damage / `+10%` crit), and **Guard** (`-20%` wall damage)
  formations.
- **Gates are an investment.** Shots charge a gate as they fly through it and carry on into the
  horde. Safe gates start small and climb. Cursed gates start as a loss, and pay more than any safe
  gate if you stay on them long enough to purify them. Stand under the one you want, or slip between
  them and take neither.
- **Prisms rewrite your fire.** Drifting frames split, explode, freeze, pierce or home every shot
  fired through them, so where you stand changes what you shoot.
- **Supply drops.** Crates parachute in among the horde, throw your shots back at nearby enemies,
  spill coins as they crack and burst like a bomb. Goblins sprint across with the same rewards.
- **40 cards, 5 ability slots, 5 passive slots.** Abilities such as meteors, saw drones and wolf
  packs fight on their own. The right pair of cards evolves into one of 13 stronger forms.
- **16 relics.** Offered three times a run, each one bends the rules for the rest of it.
- **Family hero powers (Omar, Ali & Salama) + V-Formation Airstrike.**
  - **Ali (`Q`)**: Strikes a sunglasses peace sign, charming monsters with floating hearts, healing
    the wall, and bursting bonus coins.
  - **Salama (`W` — *"Baba Boom!"*)**: Dad hurls giant spinning, laughing Salama heads that lock
    onto bosses and clusters, bounce once (`BOING!`), and detonate into coin & confetti mega-blasts!
  - **Omar (`E` — *"Yalla!"*)**: Rallies the squad for `2×` fire rate, `+30%` damage, `+20%` crit,
    and blasts back monsters crowding the wall.
  - **Airstrike (`Space`)**: Calls in a 3-jet swept-wing fighter squadron with forward autocannon
    strafing and finned carpet-bombing (upgraded to Napalm firestorms with *Orbital Fury*).
- **6 turrets, 12 masteries.** At level 3 a turret commits to one of two paths: Mortar or Gatling,
  Storm or Overload, Dragon or Furnace, and so on. Neighbours link up (Cannon beside Flamer sets the
  ground alight), and every turret charges an ultimate you trigger yourself.
- **8 soldier classes & squad synergies.** **Rifleman, Gunner, Shotgunner, Sniper, Grenadier,
  Flamer, Cryo Trooper, and Volt Trooper**, each with unique projectiles, passives, and Armory
  levels (up to Lv10). Field up to 4 classes in your Active Squad to trigger **Combined Arms**,
  **Bullet Hose**, **Ordnance**, and **Elemental** synergies.
- **A lot to work towards.** A War Tree of 12 keystones and 8 upgrades, soldier levels, hero levels,
  60 ranks, a relic vault, quests, a daily battle, and oaths that make runs harder for more gems.
- **20 stages, 20 bosses.** Every stage has its own battlefield, hazard and boss. Each boss has its
  own ranged attack and signature move, and charges the wall down a marked lane. Step out of the lane
  and it is stuck and exposed. Later phases aim for the side you keep dodging to.
- **The horde shoots back.** Brutes hurl boulders, shield-bearers throw spears, berserkers throw axes
  and necromancers send skulls after you. Shots with a ring around them can be shot down; the rest
  land on a marker you can step away from.
- **Escalating Endless Mode.** Unlocked after Stage 3: shifts realms and twists every 5 waves,
  awards Wall repairs, Gems, and free upgrade cards on 5/10-wave milestones, spawns **Double
  Bosses** from Wave 20+, and tracks live personal-best records.
- **Tactical Pause Menu.** Includes one-tap **Mute All (`M`)**, separate Music/SFX toggles,
  **Game Speed (`1x / 1.5x / 2x`)**, live run stats & evolutions overview, and a full controls
  reference.

<p>
  <img src="docs/screenshots/menu.png" width="180" alt="Main menu and stage selector">
  <img src="docs/screenshots/armory.png" width="180" alt="Armory squad and units screen">
  <img src="docs/screenshots/victory.png" width="180" alt="Victory celebration and new weapon unlocks">
  <img src="docs/screenshots/heroes.png" width="180" alt="Omar, Ali and Dad Salama hero powers">
</p>

<p>
  <img src="docs/screenshots/turrets.png" width="180" alt="All 6 turrets across Lv1, Lv3 and Lv5">
  <img src="docs/screenshots/themes.png" width="180" alt="Handcrafted stage themes and biome walls">
  <img src="docs/screenshots/gates-loot.png" width="180" alt="Gates, projectiles, bombs and locked loot">
  <img src="docs/screenshots/pause.png" width="180" alt="Tactical pause menu with speed, mute and live stats">
</p>

## Controls

Everything works with touch, mouse, or keyboard:

- **Move squad:** Drag, `A` / `D`, or Left / Right.
- **Change formation:** `F` (Line / Wedge / Guard).
- **Hero powers:** `Q` (Ali), `W` (Salama *Baba Boom*), `E` (Omar *Yalla* Rally).
- **Airstrike:** `Space`.
- **Turret slots:** Tap a wall slot or press `1`-`4`, then arrow keys and `Enter` to build, upgrade
  or choose a mastery, `S` to sell, `Esc` to close.
- **Turret ultimates:** Tap the bolt above a charged turret, or `Z` / `X` / `C` / `V`.
- **Repair wall:** `R`.
- **Game speed:** Tap the `1x` button (top-right) or press `S` while paused (`1x` / `1.5x` / `2x`).
- **Upgrade cards:** `1` / `2` / `3`, or Left / Right and `Enter` (`R` to reroll).
- **Pause & Mute:** `Esc` or `P` to pause; `M` in the pause menu to mute/unmute all audio.
- **Menus:** `Enter` confirms. `T` War Tree, `H` heroes, `M` map, `A` squad, `V` relic vault,
  `Q` quests. `F` fields or benches a unit.

## Building

Needs a C++26 compiler (Clang 18+, GCC 14+) and CMake 3.30+. raylib, nlohmann/json and Catch2 are
fetched by CPM. On Linux, raylib also needs `libgl-dev libx11-dev libxrandr-dev libxinerama-dev
libxcursor-dev libxi-dev`.

```bash
make run        # debug build and run
make release    # optimized build
make test       # unit tests (52 Catch2 cases)
make web        # browser build (needs emsdk; set EMSDK if it is not in ~/emsdk)
make web-serve  # serve build-web on http://localhost:8080
```

## Development tools

Built-in modes make balancing and visual checks fast without playing by hand:

- `LS_PROBE=1`: Runs controlled fights and reports whether every card, evolution, upgrade, hero power,
  unit, turret mastery, link, ultimate and prism does something measurable.
- `LS_HEADLESS=<runs>`: Simulates full runs with the autopilot playing and spending gems between
  stages. `LS_SEED`, `LS_STAGE`, `LS_DIFFICULTY` (0-2) and `LS_OATHS` set the scene; `LS_REPEAT=1`
  replays fresh and `LS_NODODGE=1` stands still under boss strikes.
- `LS_AUTOPILOT=1`: Runs the autopilot in a live window; combine with `LS_SHOT_DIR=<dir>`,
  `LS_SHOT_EVERY=<seconds>`, `LS_SPEED=<n>` and `LS_WAVE=<n>` to capture gameplay. `LS_PERF=1` logs
  frame times.
- `LS_GALLERY=<dir>`: Renders every screen and asset sheet to PNG. `LS_PAGES="10 53"` picks pages.
- `LS_SPRITES=1`: Draws creatures, soldiers and icons from the sprite cache on desktop, as browsers
  always do. In a browser, `LS_` switches go in the address, for example `?LS_AUTOPILOT=1&LS_STAGE=9`,
  and `LS_NOSPRITES=1` turns the cache off.
- `LS_CLOSEUP=<group>` with `LS_GALLERY`: Renders each asset of a group alone and enlarged. Groups:
  `icon`, `ui`, `card`, `relic`, `enemy`, `enemyfx`, `hostile`, `boss`, `bossrage`, `miniboss`, `soldier`,
  `shot`, `turret`, `gate`, `loot`, `kid`, `zone`.

## Project layout

```
src/
  core/        window, input, procedural atlas & drawing helpers, state machine
  game/        simulation, rendering, HUD, balance, cards, gates, units, turrets,
               kids/heroes, themes & bosses, meta progression, saves, autopilot, probe, gallery
  managers/    asset loading, synthesized sound effects, save storage
  states/      menu, battle, results, armory, missions
tests/         Catch2 unit tests for pure game logic, unlocks, gates, cards & saves
web/           browser shell, manifest, and mobile PWA icons
```

Sound effects are synthesized at startup; the only audio files are the music tracks. Saves go to
`laststand_save.json` on desktop and to `localStorage` in the browser.

## Credits

- [Kenney](https://kenney.nl) Tower Defense (top-down) and Particle packs, CC0
- [Ninja Adventure](https://pixel-boy.itch.io/ninja-adventure-asset-pack) by Pixel-boy and AAA, CC0,
  for the music
- [Lilita One](https://fonts.google.com/specimen/Lilita+One) by Juan Montoreano, SIL Open Font License
  (`assets/fonts/LilitaOne-OFL.txt`)
