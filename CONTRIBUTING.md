# Contributing

You need a C++26 compiler (Clang 18+, GCC 14+), CMake 3.30+, Ninja, Python 3,
[just](https://just.systems) and LLVM 23 for `clang-format` and `clang-tidy`. On Linux, raylib also
needs `libgl-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev`.

```bash
just setup   # checks your tools and turns on the commit message hook
just run     # builds and starts the game
just ready   # everything a commit must pass
```

The first build downloads raylib, nlohmann/json and Catch2 into `.cache/`. Browser builds also need
[emsdk](https://emscripten.org/docs/getting_started/downloads.html), found through `EMSDK` or in
`~/emsdk`.

[AGENTS.md](AGENTS.md) explains how the code fits together and the rules it follows. It is written
for people as much as for coding agents, so read it before your first change.

To send a change, branch from `main`, keep each commit to one logical step, and open a pull request
that says what changed and why. Add a screenshot when it changes something you can see. For a new
mechanic or a large rework, open an issue first so nobody builds something that will not fit.
