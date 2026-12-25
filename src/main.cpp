#include "core/game.hpp"
#include "core/sprite_cache.hpp"
#include "game/autopilot.hpp"
#include "game/probe.hpp"
#include "game/render.hpp"
#include "states/states.hpp"
#include <algorithm>
#include <cstdlib>
#include <raylib.h>
#include <rlgl.h>
#include <string>

#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#endif

namespace {

ls::Game* g_game = nullptr;
bool g_game_touch = false;

void draw_toasts(ls::Game& game, float dt) {
    float y = 26.0f;
    for (auto& t : game.toasts) {
        t.timer -= dt;
        float a = std::min(1.0f, t.timer * 2.0f);
        float w = ls::text_width(game.gfx, t.text, 28) + 60;
        Rectangle r{ls::VIRTUAL_W * 0.5f - w * 0.5f, y, w, 56};
        DrawRectangleRounded(r, 0.5f, 8, Color{10, 10, 30, static_cast<unsigned char>(220 * a)});
        DrawRectangleRoundedLinesEx(r, 0.5f, 8, 3, ls::with_alpha(t.color, a));
        ls::text(game.gfx, t.text, {r.x + w * 0.5f, y + 29}, 28, ls::with_alpha(t.color, a));
        y += 66.0f;
    }
    std::erase_if(game.toasts, [](const ls::Toast& t) { return t.timer <= 0.0f; });
}

// LS_SHOT_DIR + LS_SHOT_EVERY dump the canvas periodically, for checking visuals without a human.
void capture_if_requested(ls::Game& game) {
    static const char* dir = std::getenv("LS_SHOT_DIR");
    static const float every = std::getenv("LS_SHOT_EVERY") ? std::strtof(std::getenv("LS_SHOT_EVERY"), nullptr) : 5.0f;
    static float next = 1.0f;
    static int index = 0;
    if (!dir || game.time < next) return;
    next = game.time + every;
    Image img = LoadImageFromTexture(game.canvas.texture);
    ImageFlipVertical(&img);
    ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_R8G8B8);
    std::string path = std::string(dir) + "/shot_" + std::to_string(index++) + ".png";
    ExportImage(img, path.c_str());
    UnloadImage(img);
}

// LS_PERF=1 logs the CPU cost of a frame every two seconds, next to how crowded the field was.
void perf_sample(const ls::Game& game, double seconds) {
    static const bool on = std::getenv("LS_PERF") != nullptr;
    if (!on) return;
    static double sum = 0.0, worst = 0.0;
    static int n = 0;
    sum += seconds;
    worst = std::max(worst, seconds);
    if (++n < 120) return;
    TraceLog(LOG_INFO, "PERF avg=%.2fms worst=%.2fms fps=%d enemies=%d bullets=%d particles=%d", sum * 1000.0 / n,
             worst * 1000.0, GetFPS(), game.run ? static_cast<int>(game.run->enemies.size()) : 0,
             game.run ? static_cast<int>(game.run->bullets.size()) : 0,
             game.run ? static_cast<int>(game.run->particles.size()) : 0);
    sum = worst = 0.0;
    n = 0;
}

#ifdef __EMSCRIPTEN__
// Render at the screen's real pixel density (capped lower on mobile touch devices to keep
// WebGL fill-rate and battery usage lean); raylib scales touch/mouse coordinates automatically.
void fit_canvas() {
    double cap = g_game_touch ? 1.75 : 2.0;
    double dpr = std::min(EM_ASM_DOUBLE({ return window.devicePixelRatio || 1; }), cap);
    int w = static_cast<int>(EM_ASM_DOUBLE({ return Module.canvas.getBoundingClientRect().width; }) * dpr);
    int h = static_cast<int>(EM_ASM_DOUBLE({ return Module.canvas.getBoundingClientRect().height; }) * dpr);
    if (w > 0 && h > 0 && (w != GetScreenWidth() || h != GetScreenHeight())) SetWindowSize(w, h);
}

// Gives up some polish when frames keep arriving late. A page cannot ask how fast the GPU is, only
// notice that it is not keeping up.
void ease_off(ls::Game& game, double interval) {
    constexpr int WINDOW = 90;
    constexpr double LATE = 1.0 / 45.0;
    static double sum = 0.0, at_first = 0.0;
    static int n = 0, late = 0, bad_windows = 0;
    static bool settled = false;
    if (settled || interval > 0.25) return; // a gap that long is a hidden tab
    sum += interval;
    late += interval > LATE ? 1 : 0;
    if (++n < WINDOW) return;
    double mean = sum / n;
    bad_windows = late > WINDOW / 2 ? bad_windows + 1 : 0;
    sum = 0.0;
    n = late = 0;
    if (bad_windows < 2) return;
    bad_windows = 0;
    if (game.relief == 0) at_first = mean;
    if (game.relief < 3) {
        game.relief++;
    } else {
        // Nothing helped, so the browser is holding frames back, as phones do to save battery.
        if (mean > at_first * 0.9) game.relief = 0;
        settled = true;
    }
    TraceLog(LOG_INFO, "PERF frames at %.1fms, relief %d", mean * 1000.0, game.relief);
}
#endif

void frame() {
    auto& game = *g_game;
#ifdef __EMSCRIPTEN__
    // A 120 Hz phone would otherwise draw everything twice for no visible gain.
    static double due = 0.0;
    double now = GetTime();
    constexpr double STEP = 1.0 / ls::TARGET_FPS;
    if (now < due - STEP * 0.25) return;
    due = std::max(due + STEP, now);
    static double last = now;
    ease_off(game, now - last);
    last = now;
    fit_canvas();
#endif
    double frame_start = GetTime();
    float dt = std::min(GetFrameTime(), 1.0f / 20.0f);
    game.time += dt;
    game.update_input();
    game.size_canvas();
    game.update_music();
    game.states.update(game, dt);

    ls::sprites().begin_frame(game.gfx, game.canvas_scale);
    ls::begin_canvas(game.canvas, game.canvas_scale);
    ClearBackground(BLACK);
    game.states.render(game);
    ls::flush_ui_overlays(game.gfx);
    draw_toasts(game, dt);
    ls::end_canvas();

    Rectangle src{0, 0, static_cast<float>(game.canvas.texture.width), -static_cast<float>(game.canvas.texture.height)};
    bool letterboxed = game.viewport.x > 2.0f || game.viewport.y > 2.0f;
    static RenderTexture2D blur{};
    if (letterboxed) {
        if (blur.id == 0) {
            blur = ls::load_target(18, 32);
            SetTextureFilter(blur.texture, TEXTURE_FILTER_BILINEAR);
        }
        BeginTextureMode(blur);
        DrawTexturePro(game.canvas.texture, src, {0, 0, 18, 32}, {0, 0}, 0.0f, WHITE);
        EndTextureMode();
    }

    BeginDrawing();
    ClearBackground(Color{6, 6, 12, 255});
    if (letterboxed) {
        // Letterbox bars show a dimmed, heavily blurred copy of the scene instead of flat black.
        float sw = static_cast<float>(GetScreenWidth());
        float sh = static_cast<float>(GetScreenHeight());
        float cover = std::max(sw / ls::VIRTUAL_W, sh / ls::VIRTUAL_H) * 1.15f;
        Rectangle bg{(sw - ls::VIRTUAL_W * cover) * 0.5f, (sh - ls::VIRTUAL_H * cover) * 0.5f, ls::VIRTUAL_W * cover,
                     ls::VIRTUAL_H * cover};
        Rectangle blur_src{0, 0, 18, -32};
        DrawTexturePro(blur.texture, blur_src, bg, {0, 0}, 0.0f, Color{80, 80, 92, 255});
    }
    DrawTexturePro(game.canvas.texture, src, game.viewport, {0, 0}, 0.0f, WHITE);
    if (std::getenv("LS_DEBUG_SIZE")) {
        static int n = 0;
        if (n < 4 || n == 60) {
            TraceLog(LOG_INFO, "SIZE frame=%d screen=%dx%d render=%dx%d dpi=%.2f", n, GetScreenWidth(),
                     GetScreenHeight(), GetRenderWidth(), GetRenderHeight(), GetWindowScaleDPI().x);
            rlDrawRenderBatchActive();
            Image img = LoadImageFromScreen();
            ExportImage(img, TextFormat("%s/screen_%d.png", std::getenv("LS_DEBUG_SIZE"), n));
            UnloadImage(img);
        }
        n++;
    }
    rlDrawRenderBatchActive();
    perf_sample(game, GetTime() - frame_start);
    EndDrawing();

    game.sound.end_frame();
    game.states.apply_pending(game);
    capture_if_requested(game);
}

} // namespace

int main() {
    if (std::getenv("LS_PROBE")) {
        SetTraceLogLevel(LOG_WARNING);
        return ls::run_probe();
    }
    if (const char* runs = std::getenv("LS_HEADLESS")) {
        SetTraceLogLevel(LOG_INFO);
        return ls::run_headless(std::max(1, std::atoi(runs)));
    }
#ifdef __EMSCRIPTEN__
    // The browser build renders at CSS-pixel size: raylib's web backend sizes the canvas
    // backing store by devicePixelRatio under HIGHDPI without scaling its own viewport,
    // which shrank the game into a corner on Retina screens.
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT);
#else
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT | FLAG_WINDOW_HIGHDPI);
#endif
    InitWindow(540, 960, "Last Stand - Horde Defense");
#ifdef __EMSCRIPTEN__
    g_game_touch = EM_ASM_INT({ return window.matchMedia('(pointer: coarse)').matches ? 1 : 0; }) != 0;
    fit_canvas();
#else
    int monitor = GetCurrentMonitor();
    int h = std::min(1100, static_cast<int>(static_cast<float>(GetMonitorHeight(monitor)) * 0.85f));
    if (h > 400) {
        SetWindowSize(h * 9 / 16, h);
        SetWindowPosition((GetMonitorWidth(monitor) - h * 9 / 16) / 2, (GetMonitorHeight(monitor) - h) / 2);
    }
#endif
    SetExitKey(KEY_NULL);
#ifndef __EMSCRIPTEN__
    // raylib paces frames by sleeping, and in a browser that sleep is a spin: it kept a core flat
    // out between frames. There requestAnimationFrame already does the waiting.
    SetTargetFPS(ls::TARGET_FPS);
#endif
    InitAudioDevice();

    auto game = std::make_unique<ls::Game>();
    g_game = game.get();
    game->touch_ui = g_game_touch; // before the canvas, whose size depends on it
    game->size_canvas();
    game->gfx.init();
    game->sound.init();
    ls::load_assets(*game);
    game->load();
#ifdef __EMSCRIPTEN__
    ls::sprites().enabled = std::getenv("LS_NOSPRITES") == nullptr;
#else
    ls::sprites().enabled = std::getenv("LS_SPRITES") != nullptr; // to check the phone path on a desktop
#endif

    game->states.register_state<ls::MenuState>();
    game->states.register_state<ls::PlayingState>();
    game->states.register_state<ls::ResultsState>();
    game->states.register_state<ls::ArmoryState>();
    game->states.register_state<ls::MissionsState>();
    game->states.request(ls::GameStateId::Menu);
    game->states.apply_pending(*game);

#ifndef __EMSCRIPTEN__
    if (const char* dir = std::getenv("LS_GALLERY")) {
        game->persist = false;
        if (const char* group = std::getenv("LS_CLOSEUP")) {
            ls::render_closeups(*game, dir, group);
            game->running = false;
        }
        game->meta = ls::MetaProgress{};
        game->meta.gems = 1234;
        game->meta.unlocked_stage = 6;
        game->meta.unit_levels = {4, 2, 0, 1, 0, 0, 2, 0};
        game->meta.loadout = {0, 1, 3, 6};
        // LS_PAGES="16 24" renders only those sheets.
        const char* only = std::getenv("LS_PAGES");
        std::string wanted = only ? std::string(" ") + only + " " : "";
        for (int page = 0; game->running && page < ls::gallery_page_count(); ++page) {
            if (only && wanted.find(" " + std::to_string(page) + " ") == std::string::npos) continue;
            game->input = {};
            ls::gallery_prepare(*game, page);
            ls::begin_canvas(game->canvas, game->canvas_scale);
            ClearBackground(BLACK);
            ls::render_gallery(*game, page);
            ls::flush_ui_overlays(game->gfx);
            ls::end_canvas();
            Image img = LoadImageFromTexture(game->canvas.texture);
            ImageFlipVertical(&img);
            ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_R8G8B8);
            ExportImage(img, TextFormat("%s/gallery_%02d.png", dir, page));
            UnloadImage(img);
        }
        ls::unload_ground();
        ls::sprites().unload(game->gfx);
        game->bloom.unload();
        game->gfx.unload();
        UnloadRenderTexture(game->canvas);
        game.reset();
        CloseAudioDevice();
        CloseWindow();
        return 0;
    }
#endif

#ifdef __EMSCRIPTEN__
    emscripten_set_main_loop(frame, 0, 1);
#else
    while (!WindowShouldClose() && game->running) frame();
    game->save();
    ls::unload_ground();
    game->sound.cleanup();
    ls::sprites().unload(game->gfx);
    game->bloom.unload();
    game->gfx.unload();
    UnloadRenderTexture(game->canvas);
    game.reset();
    CloseAudioDevice();
    CloseWindow();
#endif
    return 0;
}
