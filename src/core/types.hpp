#pragma once
#include <cmath>
#include <cstdint>
#include <raylib.h>

namespace ls {

struct Vec2 {
    float x{}, y{};

    Vec2 operator+(Vec2 o) const { return {x + o.x, y + o.y}; }
    Vec2 operator-(Vec2 o) const { return {x - o.x, y - o.y}; }
    Vec2 operator*(float s) const { return {x * s, y * s}; }
    Vec2& operator+=(Vec2 o) {
        x += o.x;
        y += o.y;
        return *this;
    }
    bool operator==(const Vec2&) const = default;

    float length() const { return std::sqrt(x * x + y * y); }
    float length_sq() const { return x * x + y * y; }
    Vec2 normalized() const {
        float l = length();
        return l > 0.0001f ? Vec2{x / l, y / l} : Vec2{};
    }
    float distance_to(Vec2 o) const { return (*this - o).length(); }
    float dot(Vec2 o) const { return x * o.x + y * o.y; }

    Vector2 to_raylib() const { return {x, y}; }
    static Vec2 from_raylib(Vector2 v) { return {v.x, v.y}; }
};

enum class EnemyType : uint8_t {
    Walker,
    Runner,
    Brute,
    Exploder,
    Spitter,
    Shielder,
    Splitter,
    Flyer,
    Barrel,
    Boss,
    Healer,
    Burrower,
    Berserker,
    Warlord,
    Phantom,
    Juggernaut,
    Disruptor,
    Necromancer,
    Count
};

enum class DifficultyMode : uint8_t { Recruit, Veteran, Nightmare, Count };

inline const char* difficulty_name(DifficultyMode d) {
    switch (d) {
    case DifficultyMode::Recruit:
        return "RECRUIT";
    case DifficultyMode::Veteran:
        return "VETERAN";
    case DifficultyMode::Nightmare:
        return "NIGHTMARE";
    case DifficultyMode::Count:
        break;
    }
    return "VETERAN";
}

inline Color difficulty_color(DifficultyMode d) {
    switch (d) {
    case DifficultyMode::Recruit:
        return {115, 225, 145, 255};
    case DifficultyMode::Veteran:
        return {255, 195, 75, 255};
    case DifficultyMode::Nightmare:
        return {255, 85, 90, 255};
    case DifficultyMode::Count:
        break;
    }
    return WHITE;
}

enum class TurretType : uint8_t { None, Cannon, Tesla, Flamer, Laser, Frost, Missile, Count };

enum class GateKind : uint8_t { Add, Mul, Rate, Power, Crit, Turret };

enum class Formation : uint8_t { Line, Wedge, Guard, Count };

enum class GameStateId : uint8_t { Menu, Playing, Results, Armory, Missions };

} // namespace ls
