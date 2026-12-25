#pragma once
#include "core/gfx.hpp"
#include <raylib.h>
#include <span>
#include <string>
#include <string_view>

namespace ls {

struct Game;

enum class Icon : uint8_t {
    None,
    Sword,
    Shield,
    Tree,
    Hero,
    Map,
    Squad,
    Relic,
    Scroll,
    Gear,
    Sound,
    SoundOff,
    Note,
    NoteOff,
    Skull,
    Star,
    Gem,
    Coin,
    Hammer,
    Play,
    Pause,
    Fast,
    Home,
    Retry,
    Lock,
    Crown,
    Flame,
    Infinity,
    Calendar,
    Bullet,
    Target,
    Clock,
    Heart,
    Bolt,
    Plus,
    Arrow,
    Check,
    Dice,
    Line,
    Wedge,
    Guard,
    Flag,
    Seal,
    Turret,
    Close
};

namespace ui {

inline constexpr Color BRASS{214, 160, 74, 255};
inline constexpr Color BRASS_HI{255, 220, 140, 255};
inline constexpr Color BRASS_LO{112, 70, 30, 255};
inline constexpr Color STEEL{46, 48, 64, 255};
inline constexpr Color STEEL_LO{24, 24, 36, 255};
inline constexpr Color INK{14, 12, 22, 255};
inline constexpr Color PARCH{238, 220, 178, 255};
inline constexpr Color GILT{255, 206, 72, 255};
inline constexpr Color GEM{120, 226, 255, 255};

void icon(const Gfx& g, Icon i, Vec2 c, float r, Color tint, float time = 0.0f);

// Cut-corner forged plate with a brass rim and rivets; the surface every panel is made of.
void plate(const Gfx& g, Rectangle r, Color fill = STEEL, Color rim = BRASS, float cut = 16.0f, bool rivets = true);
// A title nameplate. With `ends` off it is the plain band that crosses a card.
void ribbon(const Gfx& g, Vec2 c, float w, float h, Color cloth, std::string_view label, float size, bool ends = true);
// A gauge with a glassy fill, set into a metal groove.
void gauge(const Gfx& g, Rectangle r, float k, Color fill, float ghost = -1.0f);
void medal(const Gfx& g, Vec2 c, float r, Color face, Color rim = BRASS, bool lit = false, float time = 0.0f);
void chip(const Gfx& g, Vec2 left, Icon i, std::string_view value, Color tint, float size = 28.0f);
float chip_width(const Gfx& g, std::string_view value, float size = 28.0f);
struct ChipSpec {
    Icon i;
    std::string value;
    Color tint;
};
// A row of chips centred as a group, with even gaps whatever their widths.
void chip_row(const Gfx& g, Vec2 c, std::span<const ChipSpec> chips, float size, float gap);
// Left-aligned text that shrinks to fit.
void text_left(const Gfx& g, std::string_view s, Vec2 p, float size, float max_width, Color c, bool outline = true);
void pips(const Gfx& g, Vec2 c, int filled, int total, float r, Color on);
void stars(const Gfx& g, Vec2 c, int filled, float r, float gap);
void alert(const Gfx& g, Vec2 c, int n, float time);
void rays(const Gfx& g, Vec2 c, float len, Color c1, float time, int n = 14);
void textured_disc(const Texture2D& t, Rectangle src, Vec2 c, float r, Color tint = WHITE);

// Buttons. Both report a tap or their key, and squash when held.
bool medal_button(Game& game, Vec2 c, float r, Icon i, Color face, bool enabled = true, int key = 0, bool lit = false);
bool slab_button(Game& game, Rectangle r, Icon i, std::string_view label, Color face, bool enabled = true, int key = 0,
                 float size = 30.0f);

// Keyboard hints only matter to someone who has not learnt them: first battles, or while TAB is held.
bool show_keys(const Game& game);
void key_hint(Game& game, Vec2 at, int key);

} // namespace ui
} // namespace ls
