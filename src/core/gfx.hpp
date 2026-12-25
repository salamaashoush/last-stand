#pragma once
#include "core/types.hpp"
#include <array>
#include <raylib.h>
#include <span>
#include <string>
#include <string_view>

namespace ls {

struct Game;

enum class Align : uint8_t { Left, Center, Right };

struct Gfx {
    // Single procedural atlas holding disc, glow, ring, and a solid white swatch bound to
    // SetShapesTexture() so shapes + radial primitives share one texture with zero WebGL flushes.
    Texture2D atlas{};
    Rectangle disc_rect{};
    Rectangle glow_rect{};
    Rectangle ring_rect{};
    Rectangle white_rect{};
    Font font{};
    bool font_loaded{false};

    void init();
    void unload();
};

Color with_alpha(Color c, float a);
Color mix(Color a, Color b, float t);
Color brighten(Color c, float amount);
Color darken(Color c, float amount);

void disc(const Gfx& g, Vec2 p, float r, Color c);
void ellipse(const Gfx& g, Vec2 p, float rx, float ry, Color c);
void glow(const Gfx& g, Vec2 p, float r, Color c);
void ring(const Gfx& g, Vec2 p, float r, Color c);
void line(Vec2 a, Vec2 b, float w, Color c);

// Filled shapes with a one pixel fade along their outer edges; raylib's own have none, so every
// diagonal stair-steps. Polygons must be convex, in either winding.
void quad4(const std::array<Vec2, 4>& p, const std::array<Color, 4>& c);
void fade_edge(Vec2 a, Vec2 b, Vec2 inside, Color c);
void fill_poly(std::span<const Vec2> p, Color c);
void fill_ngon(Vec2 c, int n, float r, float turn_deg, Color col);
// A round-ended limb that narrows from wa to wb.
void taper(const Gfx& g, Vec2 a, Vec2 b, float wa, float wb, Color c);
// A curved band through `p`, `w[i]` wide at each point.
void band(std::span<const Vec2> p, std::span<const float> w, Color c);

// The canvas is backed at a multiple of the virtual resolution so dense screens stay sharp.
// Drawing stays in virtual units; cameras and scissor rectangles, which raylib applies in
// framebuffer pixels, go through these so they pick up the canvas scale.
// Opens every fragment shader, so one body compiles for both the desktop and WebGL.
#ifdef __EMSCRIPTEN__
inline constexpr const char* SHADER_HEAD = "#version 100\nprecision mediump float;\nvarying vec2 fragTexCoord;\n"
                                           "#define TEX texture2D\n#define OUT gl_FragColor\n";
#else
inline constexpr const char* SHADER_HEAD = "#version 330\nin vec2 fragTexCoord;\nout vec4 finalColor;\n"
                                           "#define TEX texture\n#define OUT finalColor\n";
#endif

// Colour only. raylib adds a depth buffer to every target, which a 2D game never reads and a
// phone GPU still has to load and store each pass.
RenderTexture2D load_target(int w, int h);
void begin_canvas(const RenderTexture2D& target, float scale);
void end_canvas();
void begin_camera(Camera2D cam);
void end_camera();
void begin_scissor(float x, float y, float w, float h);

void text(const Gfx& g, std::string_view s, Vec2 p, float size, Color c, Align align = Align::Center,
          bool outline = true);
float text_width(const Gfx& g, std::string_view s, float size);
void text_fit(const Gfx& g, std::string_view s, Vec2 p, float size, float max_width, Color c, bool outline = true);

void panel(Rectangle r, Color fill, Color border, float roundness = 0.25f, float border_w = 4.0f);
void bar(Rectangle r, float ratio, Color fill, Color back);

// Immediate-mode button: draws itself and reports a tap released inside its bounds.
// A keyboard shortcut (raylib KeyboardKey) also triggers it and shows as a small badge.
// `focused` draws the selection outline used for arrow-key navigation.
bool button(Game& game, Rectangle r, std::string_view label, Color color, bool enabled = true, float font_size = 34.0f,
            int key = 0, bool focused = false);
const char* key_name(int key);
void key_badge(const Gfx& g, Vec2 at, const char* label);
void queue_key_badge(Vec2 at, std::string_view label);
void queue_tooltip(Vec2 anchor, std::string title, std::string body, Color accent = Color{255, 205, 60, 255});
void flush_key_badges(const Gfx& g);
void flush_ui_overlays(const Gfx& g);
bool hit(Game& game, Rectangle r);
bool pointer_in(const Game& game, Rectangle r);

} // namespace ls
