#pragma once
#include <raylib.h>

namespace ls {

// Makes bright effects bleed light: takes the finished world image, keeps what is brighter than
// the scene around it, blurs that at low resolution and adds it back before the HUD is drawn.
class Bloom {
  public:
    void apply(const RenderTexture2D& canvas, float canvas_scale, bool touch);
    void unload();

  private:
    bool tried_{false};
    bool ok_{false};
    Shader bright_{};
    Shader blur_{};
    int dir_loc_{-1};
    RenderTexture2D a_{};
    RenderTexture2D b_{};
};

} // namespace ls
