#pragma once
#include "core/gfx.hpp"
#include <algorithm>
#include <cstdint>
#include <functional>
#include <unordered_map>
#include <vector>

namespace ls {

// Paints small drawings once into an atlas and stamps them as a single quad afterwards. The art is
// all vector shapes, so a creature is a couple of hundred quads; a phone cannot push two hundred
// of those every frame, but it can push two hundred stamps.
//
// A drawing that is not in the atlas yet is queued and the caller draws it live, so nothing ever
// waits on the cache.
class SpriteCache {
  public:
    struct Sprite {
        Rectangle src{};
        float half{}; // half the side of the square it covers, in the units it was painted in
        Vec2 mark{};  // a point the painter reported, relative to the centre
        float mark_r{};
        bool ready{false};
        int cell{}, x{}, y{};
        unsigned used{};
    };
    struct Mark {
        Vec2 at{};
        float r{};
    };
    using Paint = std::function<Mark(Vec2 centre)>;

    bool enabled{false};

    // Returns the sprite once painted. `half` bounds the drawing around its centre.
    template <class F>
    const Sprite* get(uint64_t key, float half, F&& paint) {
        // A painter may draw things that are cached themselves, and the atlas cannot be read while
        // it is being painted into.
        if (!enabled || painting_) return nullptr;
        auto it = sprites_.find(key);
        if (it != sprites_.end()) {
            it->second.used = now_;
            return it->second.ready ? &it->second : nullptr;
        }
        auto& s = sprites_[key];
        s.half = half;
        s.used = now_;
        queue_.push_back({key, half, Paint(std::forward<F>(paint))});
        return nullptr;
    }
    void stamp(const Sprite& s, Vec2 at, float scale = 1.0f, Color tint = WHITE) const;

    // Paints what was asked for last frame, a few at a time. Call outside any render target.
    void begin_frame(Gfx& g, float canvas_scale);
    void clear();
    void unload(Gfx& g);
    int count() const { return static_cast<int>(sprites_.size()); }

  private:
    struct Job {
        uint64_t key;
        float half;
        Paint paint;
    };
    struct Shelf {
        int cell, y, x;
    };
    bool place(int cell, int& x, int& y);
    void adopt_shapes(Gfx& g);

    RenderTexture2D atlas_{};
    RenderTexture2D sheet_{}; // where sprites are painted before being copied into the atlas
    Shader lift_{};
    std::unordered_map<uint64_t, Sprite> sprites_;
    std::vector<Job> queue_;
    std::vector<Shelf> shelves_;
    int next_y_{0};
    unsigned now_{0};
    bool painting_{false};
    Gfx plain_{};  // the shapes as they were loaded, to paint with
    Gfx merged_{}; // the same shapes copied into this atlas, so stamps and shapes share a texture
    float scale_{1.0f};
};

SpriteCache& sprites();

// Mixes small integers into a cache key.
template <class... T>
uint64_t sprite_key(T... parts) {
    uint64_t h = 1469598103934665603ull;
    ((h = (h ^ static_cast<uint64_t>(parts)) * 1099511628211ull, h ^= h >> 29), ...);
    return h;
}
// Colours pulse; without rounding every shade would be a sprite of its own.
inline uint32_t key_color(Color c) {
    return static_cast<uint32_t>((c.r >> 3) << 15 | (c.g >> 3) << 10 | (c.b >> 3) << 5 | (c.a >> 3));
}

} // namespace ls
