#include "core/gfx.hpp"
#include "core/game.hpp"
#include "core/ui_kit.hpp"
#include <algorithm>
#include <cmath>
#include <optional>
#include <rlgl.h>
#include <string>
#include <vector>

namespace ls {

namespace {

void paint_radial(Color* px, int atlas_w, int ox, int oy, int size, float (*profile)(float)) {
    float c = (static_cast<float>(size) - 1.0f) * 0.5f;
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            float dx = (static_cast<float>(x) - c) / c;
            float dy = (static_cast<float>(y) - c) / c;
            float d = std::sqrt(dx * dx + dy * dy);
            float a = std::clamp(profile(d), 0.0f, 1.0f);
            px[(oy + y) * atlas_w + (ox + x)] = Color{255, 255, 255, static_cast<unsigned char>(a * 255.0f)};
        }
    }
}

float profile_disc(float d) {
    return (1.0f - d) * 64.0f;
}
float profile_glow(float d) {
    float v = std::max(0.0f, 1.0f - d);
    return v * v;
}
float profile_ring(float d) {
    return (1.0f - std::abs(d - 0.92f) / 0.06f) * 1.6f;
}

void quad(const Texture2D& t, Rectangle src, Vec2 p, float rx, float ry, Color c) {
    Rectangle dst{p.x - rx, p.y - ry, rx * 2.0f, ry * 2.0f};
    DrawTexturePro(t, src, dst, {0, 0}, 0.0f, c);
}

// Stack-allocated null-terminated copy for zero-allocation text measurement & drawing.
struct CStrBuf {
    char stack[256];
    std::string heap;
    const char* ptr;

    explicit CStrBuf(std::string_view s) {
        if (s.size() < sizeof(stack)) {
            std::copy(s.begin(), s.end(), stack);
            stack[s.size()] = '\0';
            ptr = stack;
        } else {
            heap.assign(s);
            ptr = heap.c_str();
        }
    }
};

} // namespace

void Gfx::init() {
    constexpr int AW = 256;
    constexpr int CELL = 124;
    Image img = GenImageColor(AW, AW, BLANK);
    auto* px = static_cast<Color*>(img.data);
    paint_radial(px, AW, 2, 2, CELL, profile_disc);
    paint_radial(px, AW, 130, 2, CELL, profile_glow);
    paint_radial(px, AW, 2, 130, CELL, profile_ring);
    // Solid white quadrant (with wide margin) for raylib shape batching.
    for (int y = 132; y < 252; ++y) {
        for (int x = 132; x < 252; ++x) px[y * AW + x] = WHITE;
    }
    atlas = LoadTextureFromImage(img);
    UnloadImage(img);
    SetTextureFilter(atlas, TEXTURE_FILTER_BILINEAR);
    disc_rect = {2, 2, CELL, CELL};
    glow_rect = {130, 2, CELL, CELL};
    ring_rect = {2, 130, CELL, CELL};
    white_rect = {148, 148, 88, 88};
    SetShapesTexture(atlas, white_rect);

    const char* font_path = "assets/fonts/LilitaOne-Regular.ttf";
    if (FileExists(font_path)) {
        font = LoadFontEx(font_path, 72, nullptr, 0);
        GenTextureMipmaps(&font.texture);
        SetTextureFilter(font.texture, TEXTURE_FILTER_TRILINEAR);
        font_loaded = true;
    } else {
        font = GetFontDefault();
    }
}

void Gfx::unload() {
    SetShapesTexture(Texture2D{}, Rectangle{});
    UnloadTexture(atlas);
    if (font_loaded) UnloadFont(font);
}

Color with_alpha(Color c, float a) {
    c.a = static_cast<unsigned char>(std::clamp(a, 0.0f, 1.0f) * static_cast<float>(c.a));
    return c;
}

Color mix(Color a, Color b, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    auto l = [t](unsigned char x, unsigned char y) {
        return static_cast<unsigned char>(static_cast<float>(x) + (static_cast<float>(y) - static_cast<float>(x)) * t);
    };
    return {l(a.r, b.r), l(a.g, b.g), l(a.b, b.b), l(a.a, b.a)};
}

Color brighten(Color c, float amount) {
    return mix(c, Color{255, 255, 255, c.a}, amount);
}
Color darken(Color c, float amount) {
    return mix(c, Color{0, 0, 0, c.a}, amount);
}

void disc(const Gfx& g, Vec2 p, float r, Color c) {
    quad(g.atlas, g.disc_rect, p, r, r, c);
}
void ellipse(const Gfx& g, Vec2 p, float rx, float ry, Color c) {
    quad(g.atlas, g.disc_rect, p, rx, ry, c);
}
void glow(const Gfx& g, Vec2 p, float r, Color c) {
    quad(g.atlas, g.glow_rect, p, r, r, c);
}
void ring(const Gfx& g, Vec2 p, float r, Color c) {
    quad(g.atlas, g.ring_rect, p, r, r, c);
}

namespace {

float g_canvas_scale = 1.0f;

float fade_width() {
    return 1.1f / g_canvas_scale;
}

struct ShapeQuads {
    float u, v;
    ShapeQuads() {
        // Drawn as textured quads: switching to raylib's line or triangle mode would split the
        // batch every time a sprite mixes strokes with discs.
        Texture2D t = GetShapesTexture();
        Rectangle s = GetShapesTextureRectangle();
        u = (s.x + s.width * 0.5f) / static_cast<float>(t.width);
        v = (s.y + s.height * 0.5f) / static_cast<float>(t.height);
        rlSetTexture(t.id);
        rlBegin(RL_QUADS);
    }
    ~ShapeQuads() {
        rlEnd();
        rlSetTexture(0);
    }
    ShapeQuads(const ShapeQuads&) = delete;
    ShapeQuads& operator=(const ShapeQuads&) = delete;

    void put(const std::array<Vec2, 4>& p, const std::array<Color, 4>& c) const {
        float turn = (p[1].x - p[0].x) * (p[2].y - p[0].y) - (p[1].y - p[0].y) * (p[2].x - p[0].x) +
                     (p[2].x - p[0].x) * (p[3].y - p[0].y) - (p[2].y - p[0].y) * (p[3].x - p[0].x);
        for (size_t k = 0; k < 4; ++k) {
            size_t q = turn > 0.0f ? 3 - k : k;
            rlColor4ub(c[q].r, c[q].g, c[q].b, c[q].a);
            rlTexCoord2f(u, v);
            rlVertex2f(p[q].x, p[q].y);
        }
    }
    void fade(Vec2 a, Vec2 b, Vec2 inside, Color c) const {
        Vec2 d = b - a;
        float len = d.length();
        if (len < 0.001f) return;
        float w = fade_width();
        Vec2 n{-d.y / len * w, d.x / len * w};
        if (n.dot(inside - a) > 0.0f) n = n * -1.0f;
        Color out{c.r, c.g, c.b, 0};
        put({a, b, b + n, a + n}, {c, c, out, out});
    }
};

} // namespace

void quad4(const std::array<Vec2, 4>& p, const std::array<Color, 4>& c) {
    ShapeQuads{}.put(p, c);
}

void fade_edge(Vec2 a, Vec2 b, Vec2 inside, Color c) {
    ShapeQuads{}.fade(a, b, inside, c);
}

void line(Vec2 a, Vec2 b, float w, Color c) {
    Vec2 d = b - a;
    float len = d.length();
    if (len < 0.001f || w <= 0.0f) return;
    Vec2 n{-d.y / len * w * 0.5f, d.x / len * w * 0.5f};
    ShapeQuads q;
    q.put({a - n, a + n, b + n, b - n}, {c, c, c, c});
    q.fade(a + n, b + n, a, c);
    q.fade(a - n, b - n, a, c);
}

void fill_poly(std::span<const Vec2> p, Color c) {
    if (p.size() < 3) return;
    Vec2 m{};
    for (Vec2 v : p) m += v * (1.0f / static_cast<float>(p.size()));
    ShapeQuads q;
    for (size_t k = 1; k + 1 < p.size(); k += 2) {
        Vec2 last = k + 2 < p.size() ? p[k + 2] : p[k + 1];
        q.put({p[0], p[k], p[k + 1], last}, {c, c, c, c});
    }
    for (size_t k = 0; k < p.size(); ++k) q.fade(p[k], p[(k + 1) % p.size()], m, c);
}

void fill_ngon(Vec2 c, int n, float r, float turn_deg, Color col) {
    std::array<Vec2, 16> p{};
    n = std::clamp(n, 3, 16);
    for (int k = 0; k < n; ++k) {
        float a = turn_deg * DEG2RAD + static_cast<float>(k) * 2.0f * PI / static_cast<float>(n);
        p[static_cast<size_t>(k)] = c + Vec2{std::cos(a), std::sin(a)} * r;
    }
    fill_poly(std::span(p).first(static_cast<size_t>(n)), col);
}

void taper(const Gfx& g, Vec2 a, Vec2 b, float wa, float wb, Color c) {
    Vec2 d = (b - a).normalized(), n{-d.y * 0.5f, d.x * 0.5f};
    if (a.distance_to(b) > 0.01f) fill_poly(std::array{a + n * wa, b + n * wb, b - n * wb, a - n * wa}, c);
    disc(g, a, wa * 0.5f, c);
    disc(g, b, wb * 0.5f, c);
}

void band(std::span<const Vec2> p, std::span<const float> w, Color c) {
    if (p.size() < 2 || w.size() < p.size()) return;
    auto side = [&](size_t k) {
        Vec2 d = (p[std::min(k + 1, p.size() - 1)] - p[k == 0 ? 0 : k - 1]).normalized();
        return Vec2{-d.y, d.x} * (w[k] * 0.5f);
    };
    ShapeQuads q;
    for (size_t k = 0; k + 1 < p.size(); ++k) {
        Vec2 a = side(k), b = side(k + 1);
        q.put({p[k] + a, p[k + 1] + b, p[k + 1] - b, p[k] - a}, {c, c, c, c});
        q.fade(p[k] + a, p[k + 1] + b, p[k], c);
        q.fade(p[k] - a, p[k + 1] - b, p[k], c);
    }
}

namespace {

void begin_base_camera() {
    Camera2D base{};
    base.zoom = g_canvas_scale;
    BeginMode2D(base);
}
} // namespace

RenderTexture2D load_target(int w, int h) {
    RenderTexture2D t{};
    t.id = rlLoadFramebuffer();
    if (t.id == 0) return LoadRenderTexture(w, h);
    rlEnableFramebuffer(t.id);
    t.texture.id = rlLoadTexture(nullptr, w, h, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8, 1);
    t.texture.width = w;
    t.texture.height = h;
    t.texture.format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8;
    t.texture.mipmaps = 1;
    rlFramebufferAttach(t.id, t.texture.id, RL_ATTACHMENT_COLOR_CHANNEL0, RL_ATTACHMENT_TEXTURE2D, 0);
    rlDisableFramebuffer();
    return t;
}

void begin_canvas(const RenderTexture2D& target, float scale) {
    g_canvas_scale = scale;
    BeginTextureMode(target);
    begin_base_camera();
}

void end_canvas() {
    EndMode2D();
    EndTextureMode();
    g_canvas_scale = 1.0f;
}

void begin_camera(Camera2D cam) {
    cam.offset.x *= g_canvas_scale;
    cam.offset.y *= g_canvas_scale;
    cam.zoom *= g_canvas_scale;
    BeginMode2D(cam);
}

void end_camera() {
    EndMode2D();
    begin_base_camera();
}

void begin_scissor(float x, float y, float w, float h) {
    float s = g_canvas_scale;
    int x0 = static_cast<int>(std::floor(x * s));
    int y0 = static_cast<int>(std::floor(y * s));
    int x1 = static_cast<int>(std::ceil((x + w) * s));
    int y1 = static_cast<int>(std::ceil((y + h) * s));
    BeginScissorMode(x0, y0, x1 - x0, y1 - y0);
}

float text_width(const Gfx& g, std::string_view s, float size) {
    CStrBuf tmp{s};
    return MeasureTextEx(g.font, tmp.ptr, size, size * 0.02f).x;
}

void text(const Gfx& g, std::string_view s, Vec2 p, float size, Color c, Align align, bool outline) {
    CStrBuf tmp{s};
    float spacing = size * 0.02f;
    Vector2 m = MeasureTextEx(g.font, tmp.ptr, size, spacing);
    float x = p.x;
    if (align == Align::Center) x -= m.x * 0.5f;
    if (align == Align::Right) x -= m.x;
    float y = p.y - m.y * 0.5f;
    if (outline) {
        float o = std::max(2.0f, size * 0.07f);
        Color oc = Color{20, 16, 30, c.a};
        DrawTextEx(g.font, tmp.ptr, {x, y + o * 1.3f}, size, spacing, oc);
        DrawTextEx(g.font, tmp.ptr, {x - o, y}, size, spacing, oc);
        DrawTextEx(g.font, tmp.ptr, {x + o, y}, size, spacing, oc);
        DrawTextEx(g.font, tmp.ptr, {x, y - o}, size, spacing, oc);
    }
    DrawTextEx(g.font, tmp.ptr, {x, y}, size, spacing, c);
}

void text_fit(const Gfx& g, std::string_view s, Vec2 p, float size, float max_width, Color c, bool outline) {
    float w = text_width(g, s, size);
    if (w > max_width && w > 0.0f) size *= max_width / w;
    text(g, s, p, size, c, Align::Center, outline);
}

void panel(Rectangle r, Color fill, Color border, float roundness, float border_w) {
    DrawRectangleRounded({r.x, r.y + 6.0f, r.width, r.height}, roundness, 8, Color{0, 0, 0, 70});
    DrawRectangleRounded(r, roundness, 8, fill);
    if (border_w > 0.0f) DrawRectangleRoundedLinesEx(r, roundness, 8, border_w, border);
}

void bar(Rectangle r, float ratio, Color fill, Color back) {
    ratio = std::clamp(ratio, 0.0f, 1.0f);
    DrawRectangleRounded(r, 0.5f, 6, back);
    if (ratio > 0.0f) {
        Rectangle f{r.x, r.y, std::max(r.height, r.width * ratio), r.height};
        DrawRectangleRounded(f, 0.5f, 6, fill);
        DrawRectangleRounded({f.x + 3, f.y + 2, f.width - 6, f.height * 0.35f}, 0.5f, 6, Color{255, 255, 255, 60});
    }
}

bool pointer_in(const Game& game, Rectangle r) {
    return CheckCollisionPointRec(game.input.pos.to_raylib(), r);
}

bool hit(Game& game, Rectangle r) {
    if (game.input.consumed || !game.input.pressed) return false;
    if (!pointer_in(game, r)) return false;
    game.input.consumed = true;
    return true;
}

const char* key_name(int key) {
    switch (key) {
    case KEY_ENTER:
        return "ENTER";
    case KEY_SPACE:
        return "SPACE";
    case KEY_ESCAPE:
        return "ESC";
    case KEY_TAB:
        return "TAB";
    case KEY_LEFT:
        return "<";
    case KEY_RIGHT:
        return ">";
    default:
        break;
    }
    static char buf[2] = {0, 0};
    buf[0] = (key >= 32 && key < 127) ? static_cast<char>(key) : '?';
    return buf;
}

namespace {

struct QueuedKeyBadge {
    Vec2 at;
    std::string label;
};

struct QueuedTooltip {
    Vec2 anchor;
    std::string title;
    std::string body;
    Color accent;
};

std::vector<QueuedKeyBadge> g_key_badges;
std::optional<QueuedTooltip> g_tooltip;

} // namespace

void key_badge(const Gfx& g, Vec2 at, const char* label) {
    float w = std::max(22.0f, text_width(g, label, 14) + 12.0f);
    Rectangle r{at.x - w * 0.5f, at.y - 11.0f, w, 22.0f};
    DrawRectangleRounded({r.x, r.y + 2.5f, r.width, r.height}, 0.42f, 6, Color{0, 0, 0, 130});
    DrawRectangleRounded(r, 0.42f, 6, Color{240, 242, 250, 255});
    DrawRectangleRoundedLinesEx(r, 0.42f, 6, 1.8f, Color{50, 54, 74, 255});
    text(g, label, {at.x, at.y}, 14, Color{36, 40, 60, 255}, Align::Center, false);
}

void queue_key_badge(Vec2 at, std::string_view label) {
    g_key_badges.push_back({at, std::string(label)});
}

void queue_tooltip(Vec2 anchor, std::string title, std::string body, Color accent) {
    g_tooltip = QueuedTooltip{anchor, std::move(title), std::move(body), accent};
}

void flush_key_badges(const Gfx& g) {
    for (const auto& kb : g_key_badges) {
        key_badge(g, kb.at, kb.label.c_str());
    }
    g_key_badges.clear();
}

void flush_ui_overlays(const Gfx& g) {
    flush_key_badges(g);
    if (!g_tooltip) return;
    const auto& tt = *g_tooltip;
    std::vector<std::string_view> lines;
    size_t pos = 0;
    while (pos <= tt.body.size()) {
        size_t nl = tt.body.find('\n', pos);
        if (nl == std::string::npos) {
            if (pos < tt.body.size()) lines.emplace_back(tt.body.data() + pos, tt.body.size() - pos);
            break;
        }
        lines.emplace_back(tt.body.data() + pos, nl - pos);
        pos = nl + 1;
    }

    float max_w = text_width(g, tt.title, 18.0f);
    for (auto ln : lines) max_w = std::max(max_w, text_width(g, ln, 15.0f));
    float w = std::clamp(max_w + 32.0f, 190.0f, 460.0f);
    float h = 38.0f + static_cast<float>(lines.size()) * 21.0f + 10.0f;

    float x = std::clamp(tt.anchor.x - w * 0.5f, 16.0f, static_cast<float>(VIRTUAL_W) - w - 16.0f);
    bool below = tt.anchor.y - h - 18.0f < 16.0f;
    float y = below ? (tt.anchor.y + 18.0f) : (tt.anchor.y - h - 16.0f);
    y = std::clamp(y, 16.0f, static_cast<float>(VIRTUAL_H) - h - 16.0f);

    Rectangle box{x, y, w, h};
    DrawRectangleRounded({box.x, box.y + 5.0f, box.width, box.height}, 0.22f, 8, Color{0, 0, 0, 140});
    DrawRectangleRounded(box, 0.22f, 8, Color{16, 19, 32, 248});
    DrawRectangleRoundedLinesEx(box, 0.22f, 8, 2.0f, tt.accent);

    float ax = std::clamp(tt.anchor.x, box.x + 20.0f, box.x + box.width - 20.0f);
    if (below) {
        DrawTriangle({ax, box.y - 9.0f}, {ax - 8.0f, box.y + 1.0f}, {ax + 8.0f, box.y + 1.0f}, Color{16, 19, 32, 248});
    } else {
        DrawTriangle({ax - 8.0f, box.y + box.height - 1.0f}, {ax, box.y + box.height + 9.0f},
                     {ax + 8.0f, box.y + box.height - 1.0f}, Color{16, 19, 32, 248});
    }

    text_fit(g, tt.title, {box.x + box.width * 0.5f, box.y + 21.0f}, 18.0f, box.width - 24.0f, tt.accent, false);
    for (size_t i = 0; i < lines.size(); ++i) {
        text_fit(g, lines[i], {box.x + box.width * 0.5f, box.y + 46.0f + static_cast<float>(i) * 21.0f}, 15.0f,
                 box.width - 24.0f, Color{220, 228, 245, 255}, false);
    }
    g_tooltip.reset();
}

bool button(Game& game, Rectangle r, std::string_view label, Color color, bool enabled, float font_size, int key,
            bool focused) {
    bool held = enabled && game.input.down && pointer_in(game, r);
    Color fill = enabled ? color : Color{90, 90, 100, 255};
    Rectangle body = r;
    float lift = held ? 2.0f : 0.0f;
    DrawRectangleRounded({r.x, r.y + 8.0f, r.width, r.height}, 0.35f, 8, darken(fill, 0.45f));
    body.y += lift + (held ? 4.0f : 0.0f);
    DrawRectangleRounded(body, 0.35f, 8, fill);
    DrawRectangleRounded({body.x + 6, body.y + 4, body.width - 12, body.height * 0.42f}, 0.35f, 8,
                         Color{255, 255, 255, 50});
    if (focused) {
        float pulse = 0.5f + 0.5f * std::sin(game.time * 8.0f);
        DrawRectangleRoundedLinesEx(body, 0.35f, 8, 3.5f,
                                    Color{255, 234, 138, static_cast<unsigned char>(185 + 70 * pulse)});
    } else {
        DrawRectangleRoundedLinesEx(body, 0.35f, 8, 3.0f, darken(fill, 0.35f));
    }
    if (!label.empty()) {
        text(game.gfx, label, {body.x + body.width * 0.5f, body.y + body.height * 0.5f}, font_size,
             enabled ? WHITE : Color{200, 200, 200, 255});
    }
    if (key != 0 && ui::show_keys(game)) {
        const char* kn = key_name(key);
        float bw = std::max(22.0f, text_width(game.gfx, kn, 14) + 12.0f);
        float bx = std::max(body.x + body.width * 0.5f, body.x + body.width - bw * 0.5f + 3.0f);
        queue_key_badge({bx, body.y - 2.0f}, kn);
    }
    if (!enabled) return false;
    if (key != 0 && IsKeyPressed(key)) {
        game.sound.play(Sfx::Click, 0.7f);
        return true;
    }
    if (hit(game, r)) {
        game.sound.play(Sfx::Click, 0.7f);
        return true;
    }
    return false;
}

} // namespace ls
