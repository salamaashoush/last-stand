#include "core/bloom.hpp"
#include "core/constants.hpp"
#include "core/gfx.hpp"

namespace ls {

namespace {

#ifdef __EMSCRIPTEN__
constexpr const char* HEAD = "#version 100\nprecision mediump float;\nvarying vec2 fragTexCoord;\n"
                             "#define TEX texture2D\n#define OUT gl_FragColor\n";
#else
constexpr const char* HEAD = "#version 330\nin vec2 fragTexCoord;\nout vec4 finalColor;\n"
                             "#define TEX texture\n#define OUT finalColor\n";
#endif

// Weighting by saturation as well as peak keeps snow and sand from glowing like muzzle fire.
constexpr const char* BRIGHT = R"(
uniform sampler2D texture0;
void main() {
    vec3 c = TEX(texture0, fragTexCoord).rgb;
    float hi = max(c.r, max(c.g, c.b));
    float lo = min(c.r, min(c.g, c.b));
    float sat = (hi - lo) / max(hi, 0.001);
    float k = smoothstep(0.80, 1.0, hi) * (0.25 + 0.75 * sat);
    OUT = vec4(c * k, 1.0);
}
)";

constexpr const char* BLUR = R"(
uniform sampler2D texture0;
uniform vec2 dir;
void main() {
    vec3 c = TEX(texture0, fragTexCoord).rgb * 0.227;
    c += (TEX(texture0, fragTexCoord + dir * 1.385).rgb + TEX(texture0, fragTexCoord - dir * 1.385).rgb) * 0.316;
    c += (TEX(texture0, fragTexCoord + dir * 3.231).rgb + TEX(texture0, fragTexCoord - dir * 3.231).rgb) * 0.070;
    OUT = vec4(c, 1.0);
}
)";

constexpr int BW = VIRTUAL_W / 4;
constexpr int BH = VIRTUAL_H / 4;

void copy(const Texture2D& src, const RenderTexture2D& dst) {
    DrawTexturePro(src, {0, 0, static_cast<float>(src.width), -static_cast<float>(src.height)},
                   {0, 0, static_cast<float>(dst.texture.width), static_cast<float>(dst.texture.height)}, {0, 0}, 0.0f,
                   WHITE);
}

} // namespace

void Bloom::apply(const RenderTexture2D& canvas, float canvas_scale, bool touch) {
    if (!tried_) {
        tried_ = true;
        bright_ = LoadShaderFromMemory(nullptr, TextFormat("%s%s", HEAD, BRIGHT));
        blur_ = LoadShaderFromMemory(nullptr, TextFormat("%s%s", HEAD, BLUR));
        ok_ = IsShaderValid(bright_) && IsShaderValid(blur_);
        if (ok_) {
            dir_loc_ = GetShaderLocation(blur_, "dir");
            a_ = LoadRenderTexture(BW, BH);
            b_ = LoadRenderTexture(BW, BH);
            for (auto* t : {&a_, &b_}) {
                SetTextureFilter(t->texture, TEXTURE_FILTER_BILINEAR);
                SetTextureWrap(t->texture, TEXTURE_WRAP_CLAMP);
            }
        }
    }
    if (!ok_) return;

    end_canvas();
    BeginTextureMode(a_);
    BeginShaderMode(bright_);
    copy(canvas.texture, a_);
    EndShaderMode();
    EndTextureMode();
    int passes = touch ? 1 : 2;
    for (int i = 0; i < passes; ++i) {
        float spread = 1.0f + static_cast<float>(i) * 1.2f;
        Vector2 h{spread / BW, 0.0f};
        Vector2 v{0.0f, spread / BH};
        BeginTextureMode(b_);
        BeginShaderMode(blur_);
        SetShaderValue(blur_, dir_loc_, &h, SHADER_UNIFORM_VEC2);
        copy(a_.texture, b_);
        EndShaderMode();
        EndTextureMode();
        BeginTextureMode(a_);
        BeginShaderMode(blur_);
        SetShaderValue(blur_, dir_loc_, &v, SHADER_UNIFORM_VEC2);
        copy(b_.texture, a_);
        EndShaderMode();
        EndTextureMode();
    }
    begin_canvas(canvas, canvas_scale);
    BeginBlendMode(BLEND_ADDITIVE);
    DrawTexturePro(a_.texture, {0, 0, BW, -BH}, {0, 0, VIRTUAL_W, VIRTUAL_H}, {0, 0}, 0.0f, Color{255, 255, 255, 112});
    EndBlendMode();
}

void Bloom::unload() {
    if (!ok_) return;
    UnloadShader(bright_);
    UnloadShader(blur_);
    UnloadRenderTexture(a_);
    UnloadRenderTexture(b_);
    ok_ = false;
}

} // namespace ls
