#include "core/game.hpp"
#include "game/save.hpp"
#include "managers/storage.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <ctime>
#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#endif

namespace ls {

namespace {
constexpr const char* SAVE_KEY = "laststand_save";
#ifndef __EMSCRIPTEN__
constexpr const char* NINJA = "assets/packs/ninja-adventure/audio/music/";
#endif
} // namespace

void Game::save() {
    if (persist) storage_write(SAVE_KEY, serialize_meta(meta));
}

void Game::load() {
    if (auto text = storage_read(SAVE_KEY)) meta = deserialize_meta(*text);
    apply_volumes();
}

void Game::apply_volumes() {
    sound.volume = meta.sfx_volume;
    if (music) SetMusicVolume(*music, meta.music_volume * 0.6f);
}

void Game::play_music(const char* name) {
    if (music_name == name) return;
    if (music) StopMusicStream(*music);
    music = assets.get_music(name);
    music_name = name;
    if (music) {
        music->looping = true;
        PlayMusicStream(*music);
        apply_volumes();
    }
}

void Game::update_music() {
    if (music) UpdateMusicStream(*music);
}

void Game::toast(std::string text, Color color) {
    toasts.push_back({std::move(text), color, 2.6f});
    if (toasts.size() > 4) toasts.erase(toasts.begin());
}

void Game::update_input() {
    float sw = static_cast<float>(GetScreenWidth());
    float sh = static_cast<float>(GetScreenHeight());
    float scale = std::min(sw / VIRTUAL_W, sh / VIRTUAL_H);
    viewport = {(sw - VIRTUAL_W * scale) * 0.5f, (sh - VIRTUAL_H * scale) * 0.5f, VIRTUAL_W * scale, VIRTUAL_H * scale};

    Vector2 raw = GetMousePosition();
    bool down = IsMouseButtonDown(MOUSE_BUTTON_LEFT);
    if (GetTouchPointCount() > 0) {
        raw = GetTouchPosition(0);
        down = true;
        touch_ui = true;
    }
    Vec2 prev = input.pos;
    input.pos = {(raw.x - viewport.x) / scale, (raw.y - viewport.y) / scale};
    input.pressed = down && !input.down;
    input.released = !down && input.down;
    input.drag_dx = (down && input.down) ? input.pos.x - prev.x : 0.0f;
    input.down = down;
    input.consumed = false;
    if (input.pressed) input.press_pos = input.pos;
}

void Game::size_canvas() {
    // Quarter steps keep a browser toolbar sliding in and out from reallocating the canvas
    // every frame; mobile touch screens cap at 1.5x (1080x1920) to keep GPU fill-rate fast.
    float max_scale = relief >= 3 ? 1.0f : relief == 2 ? 1.25f : touch_ui ? 1.5f : 2.0f;
    float density = static_cast<float>(GetRenderWidth()) / static_cast<float>(std::max(1, GetScreenWidth()));
    float want = std::ceil(viewport.width * density / VIRTUAL_W * 4.0f) / 4.0f;
    want = std::clamp(want, 1.0f, max_scale);
    if (canvas.id != 0 && want == canvas_scale) return;
    if (canvas.id != 0) UnloadRenderTexture(canvas);
    canvas = load_target(static_cast<int>(VIRTUAL_W * want), static_cast<int>(VIRTUAL_H * want));
    SetTextureFilter(canvas.texture, TEXTURE_FILTER_BILINEAR);
    canvas_scale = want;
}

long long today_index() {
    return static_cast<long long>(std::time(nullptr)) / 86400LL;
}

namespace {

struct Track {
    const char* name;
    const char* file;
};
constexpr std::array<Track, 4> TRACKS{{{"menu", "theme_dream.ogg"},
                                       {"battle", "theme_plain.ogg"},
                                       {"boss", "theme_lost_village.ogg"},
                                       {"battle2", "theme_swamp.ogg"}}};

void add_track(Game& game, const Track& t, const std::string& path) {
    if (!game.assets.load_music(t.name, path)) {
        TraceLog(LOG_WARNING, "ASSET: missing music %s", t.file);
        return;
    }
    // Something may already be waiting for it.
    if (game.music == nullptr && game.music_name == t.name) {
        game.music_name.clear();
        game.play_music(t.name);
    }
}

#ifdef __EMSCRIPTEN__
Game* g_music_for = nullptr;
size_t g_track = 0;

// One at a time, in the order they are first heard.
void fetch_next_track() {
    if (g_track >= TRACKS.size()) return;
    std::string url = std::string("music/") + TRACKS[g_track].file;
    emscripten_async_wget(
        url.c_str(), (std::string("/") + TRACKS[g_track].file).c_str(),
        [](const char* path) {
            add_track(*g_music_for, TRACKS[g_track++], path);
            fetch_next_track();
        },
        [](const char*) {
            TraceLog(LOG_WARNING, "ASSET: could not fetch music %s", TRACKS[g_track++].file);
            fetch_next_track();
        });
}
#endif

} // namespace

void load_assets(Game& game) {
    auto& a = game.assets;
#ifdef __EMSCRIPTEN__
    g_music_for = &game;
    fetch_next_track();
#else
    for (const auto& t : TRACKS) add_track(game, t, std::string(NINJA) + t.file);
#endif

    const std::string td = "assets/packs/kenney-tower-defense-top-down/PNG/Default size/towerDefense_tile";
    auto tex = [&](const char* name, const std::string& path) {
        if (auto t = a.load_texture(name, path)) {
            SetTextureFilter(*a.get_texture(name), TEXTURE_FILTER_BILINEAR);
        } else {
            TraceLog(LOG_WARNING, "ASSET: missing texture %s", path.c_str());
        }
    };
    tex("tree", td + "130.png");
    tex("bush", td + "131.png");
    tex("plane", td + "271.png");
    tex("plane_shadow", td + "294.png");

    const std::string pt = "assets/packs/kenney-particle-pack/PNG (Transparent)/";
    auto ptex = [&](const char* name, const char* file) {
        if (auto t = a.load_texture(name, pt + file)) {
            GenTextureMipmaps(a.get_texture(name));
            SetTextureFilter(*a.get_texture(name), TEXTURE_FILTER_TRILINEAR);
        }
    };
    ptex("p_smoke", "smoke_04.png");
    ptex("p_star", "star_06.png");
    ptex("p_scorch", "scorch_02.png");
}

} // namespace ls
