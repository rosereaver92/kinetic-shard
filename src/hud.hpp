#pragma once
#include "scene.hpp"
#include "drill.hpp"
#include <string>
#include <vector>

namespace ks {
enum class Screen { Title, Fight, Paused, Help };

struct Overlay {
    ParryDrill drill{};
    Screen screen = Screen::Title;
    bool stats = false, assist = false, interpolate = false, mute = false, antiLag = true,
         rayTracing = true, latency = false;
    int choice = 0, direction = 0;
    bool flash = false, asyncSkin = true;
    float gpuMs = 0, fps = 0;
    std::string provider, frameGen;
    int width = 3840, height = 2160;
};

struct UiVertex {
    float x, y, u, v;
    F4 color;
};

struct Glyph {
    float u0, v0, u1, v1, w, h, advance;
};

struct Hud {
    static constexpr int Tex = 2048;
    std::vector<uint8_t> fontAtlas, signAtlas;
    std::vector<UiVertex> vertices;
    std::array<std::array<Glyph, 96>, 3> table{};
    Hud();
    void build(const Arena& world, const View& view, const Overlay& info);

private:
    void tri(float x, float y, float x1, float y1, float x2, float y2, F4 tint);
    void rect(float x, float y, float w, float h, F4 tint, float shear = 0);
    void line(float x, float y, float a, float b, float w, F4 tint);
    void arc(float x, float y, float radius, float thickness, float start, float end, F4 tint);
    float text(float x, float y, float size, std::string_view str, F4 tint, int style = 0,
               float spacing = 0, float anchor = 0, float shear = 0);
};
} // namespace ks
