# Run `just` to list the recipes, and `just ready` before every commit.

# Homebrew keeps LLVM off PATH. Set LLVM_BIN when yours lives somewhere else.
llvm := env("LLVM_BIN", "/opt/homebrew/opt/llvm/bin")
export PATH := llvm + ":" + env("PATH")
export EMSDK := env("EMSDK", home_directory() / "emsdk")
export SDKROOT := if os() == "macos" { `xcrun --show-sdk-path 2>/dev/null || true` } else { "" }

sources := "find src tests -name '*.cpp' -o -name '*.hpp'"

[private]
default:
    @just --list --unsorted

# Check the tools this repository needs and turn on its commit hook
[group('start here')]
setup:
    python3 scripts/check_tools.py
    git config core.hooksPath .githooks

# Everything a commit must pass
[group('start here')]
ready: format-check rules tidy sanitize
    @echo "ready to commit"

# Build one preset: debug, release, sanitize or web
[group('build')]
build preset="debug":
    cmake --preset {{ preset }}
    cmake --build --preset {{ preset }}

# Build and play; LS_ switches pass through, e.g. LS_STAGE=9 LS_AUTOPILOT=1 just run
[group('build')]
run preset="debug": (build preset)
    ./build/{{ preset }}/LastStand

# Build for the browser
[group('build')]
web: (build "web")
    cp build/web/LastStand.html build/web/index.html

# Build for the browser and serve it on this machine and the local network
[group('build')]
web-serve port="8080": web
    python3 -m http.server {{ port }} --directory build/web

# Delete everything built; downloaded dependencies stay
[group('build')]
clean:
    cmake -E rm -rf build/debug build/release build/sanitize build/web

# Unit tests, or only those matching a filter: just test "gates*"
[group('check')]
test filter="": build
    ./build/debug/tests/LastStandTests {{ if filter == "" { "" } else { quote(filter) } }}

# Prove in real fights that every upgrade does what it claims
[group('check')]
probe: (build "release")
    LS_PROBE=1 ./build/release/LastStand

# Let the autopilot play whole runs, to judge balance
[group('check')]
sim runs="24" seed="1" difficulty="1": (build "release")
    LS_HEADLESS={{ runs }} LS_SEED={{ seed }} LS_DIFFICULTY={{ difficulty }} ./build/release/LastStand

# Tests, probe and full autopilot runs under the address and undefined-behaviour sanitizers
[group('check')]
sanitize: (build "sanitize") sanitized-runs

[parallel]
[private]
sanitized-runs: sanitized-tests sanitized-probe sanitized-sim

[private]
sanitized-tests:
    ctest --preset sanitize

[private]
sanitized-probe:
    LS_PROBE=1 ./build/sanitize/LastStand

[private]
sanitized-sim:
    LS_HEADLESS=2 LS_SEED=1 LS_STAGE=9 ./build/sanitize/LastStand

# Static analysis; every finding is an error
[group('check')]
tidy:
    cmake --preset debug
    find src -name '*.cpp' | xargs -P {{ num_cpus() }} -n 1 clang-tidy --quiet -p build/debug

# Repository rules that no compiler checks
[group('check')]
rules:
    python3 scripts/check_rules.py

# Format the code
[group('check')]
format:
    {{ sources }} | xargs clang-format -i

# Fail if anything is unformatted
[group('check')]
format-check:
    {{ sources }} | xargs clang-format --dry-run --Werror

# Render every screen to PNG, or some pages: just gallery out "16 24"
[group('look')]
gallery dir="build/gallery" pages="": (build "release")
    mkdir -p {{ quote(dir) }}
    LS_GALLERY={{ quote(dir) }} {{ if pages == "" { "" } else { "LS_PAGES=" + quote(pages) } }} ./build/release/LastStand

# Render each asset of a group alone and enlarged: just closeup enemy
[group('look')]
closeup group dir="build/closeup": (build "release")
    mkdir -p {{ quote(dir) }}
    LS_CLOSEUP={{ group }} LS_GALLERY={{ quote(dir) }} ./build/release/LastStand
