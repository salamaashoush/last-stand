#include "core/sprite_cache.hpp"
#include <array>
#include <cmath>
#include <rlgl.h>

namespace ls {

namespace {
constexpr int SIDE = 2048;
constexpr int PAD = 2;
constexpr std::array<int, 7> CELLS{32, 48, 64, 96, 128, 192, 256};
constexpr int PER_FRAME = 8;
constexpr int SHEET_CELL = CELLS.back();
constexpr int SHEET_COLS = 4;
constexpr int SHEET_ROWS = PER_FRAME / SHEET_COLS;
constexpr int SHAPES = 256;   // the top rows hold the shape atlas
constexpr unsigned IDLE = 20; // frames a sprite goes unused before its cell can be taken

// Blending onto nothing leaves colour already multiplied by its alpha. Stamps multiply again, which
// turns every soft glow into a grey smudge, so the alpha is divided back out on the way in.
constexpr const char* LIFT = R"(
uniform sampler2D texture0;
void main() {
    vec4 c = TEX(texture0, fragTexCoord);
    OUT = vec4(min(c.rgb / max(c.a, 0.004), vec3(1.0)), c.a);
}
)";

void use_shapes(Gfx& g, const Gfx& from) {
    g.atlas = from.atlas;
    g.disc_rect = from.disc_rect;
    g.glow_rect = from.glow_rect;
    g.ring_rect = from.ring_rect;
    g.white_rect = from.white_rect;
    SetShapesTexture(g.atlas, g.white_rect);
}
} // namespace

SpriteCache& sprites() {
    static SpriteCache cache;
    return cache;
}

bool SpriteCache::place(int cell, int& x, int& y) {
    for (auto& s : shelves_) {
        if (s.cell != cell || s.x + cell > SIDE) continue;
        x = s.x;
        y = s.y;
        s.x += cell;
        return true;
    }
    if (next_y_ + cell <= SIDE) {
        shelves_.push_back({cell, next_y_, cell});
        x = 0;
        y = next_y_;
        next_y_ += cell;
        return true;
    }
    auto oldest = sprites_.end();
    for (auto it = sprites_.begin(); it != sprites_.end(); ++it) {
        const auto& s = it->second;
        if (!s.ready || s.cell != cell || now_ - s.used < IDLE) continue;
        if (oldest == sprites_.end() || s.used < oldest->second.used) oldest = it;
    }
    if (oldest == sprites_.end()) return false;
    x = oldest->second.x;
    y = oldest->second.y;
    sprites_.erase(oldest);
    return true;
}

// Copies the shape atlas in as stored, so its rectangles only move.
void SpriteCache::adopt_shapes(Gfx& g) {
    plain_ = g;
    float side = static_cast<float>(SHAPES);
    begin_canvas(atlas_, 1.0f);
    ClearBackground(BLANK);
    rlSetBlendFactors(RL_ONE, RL_ZERO, RL_FUNC_ADD);
    BeginBlendMode(BLEND_CUSTOM);
    DrawTexturePro(plain_.atlas, {0, 0, side, -side}, {0, 0, side, side}, {0, 0}, 0.0f, WHITE);
    EndBlendMode();
    end_canvas();
    merged_ = plain_;
    merged_.atlas = atlas_.texture;
    for (Rectangle* r : {&merged_.disc_rect, &merged_.glow_rect, &merged_.ring_rect, &merged_.white_rect})
        r->y += static_cast<float>(SIDE - SHAPES);
}

void SpriteCache::begin_frame(Gfx& g, float canvas_scale) {
    if (!enabled) return;
    now_++;
    if (atlas_.id == 0) {
        atlas_ = load_target(SIDE, SIDE);
        SetTextureFilter(atlas_.texture, TEXTURE_FILTER_BILINEAR);
        SetTextureWrap(atlas_.texture, TEXTURE_WRAP_CLAMP);
        sheet_ = load_target(SHEET_CELL * SHEET_COLS, SHEET_CELL * SHEET_ROWS);
        lift_ = LoadShaderFromMemory(nullptr, TextFormat("%s%s", SHADER_HEAD, LIFT));
        next_y_ = SHAPES;
        adopt_shapes(g);
        use_shapes(g, merged_);
    }
    if (canvas_scale != scale_) clear();
    scale_ = canvas_scale;
    if (queue_.empty()) return;
    use_shapes(g, plain_);
    struct Copy {
        int from_x, from_y, x, y, cell;
    };
    std::vector<Copy> copies;
    size_t n = std::min(queue_.size(), static_cast<size_t>(PER_FRAME));
    for (size_t k = 0; k < n; ++k) {
        auto& job = queue_[k];
        int want = static_cast<int>(std::ceil(job.half * 2.0f * canvas_scale)) + PAD * 2;
        int cell = CELLS.back();
        for (int c : CELLS) {
            if (c >= want) {
                cell = c;
                break;
            }
        }
        int x = 0, y = 0;
        if (!place(cell, x, y)) {
            sprites_.erase(job.key); // every cell is in use; it is drawn live and asked for again
            continue;
        }
        float inner = static_cast<float>(cell - PAD * 2), ppu = inner / (job.half * 2.0f);
        int slot = static_cast<int>(copies.size());
        int px = slot % SHEET_COLS * SHEET_CELL, py = slot / SHEET_COLS * SHEET_CELL;
        copies.push_back({px, py, x, y, cell});
        begin_canvas(sheet_, ppu);
        BeginScissorMode(px, py, cell, cell);
        ClearBackground(BLANK);
        // Alpha has to build up as coverage, or everything painted would be see-through.
        rlSetBlendFactorsSeparate(RL_SRC_ALPHA, RL_ONE_MINUS_SRC_ALPHA, RL_ONE, RL_ONE_MINUS_SRC_ALPHA, RL_FUNC_ADD,
                                  RL_FUNC_ADD);
        BeginBlendMode(BLEND_CUSTOM_SEPARATE);
        Camera2D cam{};
        float mid = static_cast<float>(cell) * 0.5f / ppu;
        cam.offset = {static_cast<float>(px) / ppu + mid, static_cast<float>(py) / ppu + mid};
        cam.zoom = 1.0f;
        begin_camera(cam);
        painting_ = true;
        Mark m = job.paint({0, 0});
        painting_ = false;
        end_camera();
        EndBlendMode();
        EndScissorMode();
        end_canvas();
        auto& s = sprites_[job.key];
        s.src = {static_cast<float>(x + PAD), static_cast<float>(SIDE - y - cell + PAD), inner, -inner};
        s.mark = m.at;
        s.mark_r = m.r;
        s.ready = true;
        s.cell = cell;
        s.x = x;
        s.y = y;
        s.used = now_;
    }
    queue_.erase(queue_.begin(), queue_.begin() + static_cast<std::ptrdiff_t>(n));
    if (!copies.empty()) {
        begin_canvas(atlas_, 1.0f);
        BeginShaderMode(lift_);
        rlSetBlendFactors(RL_ONE, RL_ZERO, RL_FUNC_ADD);
        BeginBlendMode(BLEND_CUSTOM);
        for (const auto& c : copies) {
            float side = static_cast<float>(c.cell);
            DrawTexturePro(sheet_.texture,
                           {static_cast<float>(c.from_x), static_cast<float>(sheet_.texture.height - c.from_y - c.cell),
                            side, -side},
                           {static_cast<float>(c.x), static_cast<float>(c.y), side, side}, {0, 0}, 0.0f, WHITE);
        }
        EndBlendMode();
        EndShaderMode();
        end_canvas();
    }
    use_shapes(g, merged_);
}

void SpriteCache::stamp(const Sprite& s, Vec2 at, float scale, Color tint) const {
    float h = s.half * scale;
    DrawTexturePro(atlas_.texture, s.src, {at.x - h, at.y - h, h * 2, h * 2}, {0, 0}, 0.0f, tint);
}

void SpriteCache::clear() {
    sprites_.clear();
    queue_.clear();
    shelves_.clear();
    next_y_ = SHAPES;
}

void SpriteCache::unload(Gfx& g) {
    clear();
    if (atlas_.id == 0) return;
    use_shapes(g, plain_); // hand back the atlas it owns
    UnloadRenderTexture(atlas_);
    UnloadRenderTexture(sheet_);
    UnloadShader(lift_);
    atlas_ = {};
    sheet_ = {};
}

} // namespace ls
