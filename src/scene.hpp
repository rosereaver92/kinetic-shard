#pragma once
#include "combat.hpp"
#include <vector>
#include <array>
#include <algorithm>
#include <cstddef>

namespace ks {
struct V3 {
    float x = 0, y = 0, z = 0;

    V3 operator+(V3 v) const { return {x + v.x, y + v.y, z + v.z}; }

    V3 operator-(V3 v) const { return {x - v.x, y - v.y, z - v.z}; }

    V3 operator*(float s) const { return {x * s, y * s, z * s}; }

    V3 operator-() const { return {-x, -y, -z}; }

    void operator+=(V3 v) {
        x += v.x;
        y += v.y;
        z += v.z;
    }

    float length() const { return std::sqrt(x * x + y * y + z * z); }

    V3 normal() const {
        float l = length();
        return l > .00001f ? (*this) * (1 / l) : V3{};
    }
};

inline V3 xyz(V2 a, float y) {
    return {a.x, y, a.z};
}

inline V3 cross(V3 a, V3 b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

inline V3 mix(V3 a, V3 b, float t) {
    return a + (b - a) * t;
}

inline float dot(V3 a, V3 b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

constexpr V3 X{1, 0, 0}, Y{0, 1, 0}, Z{0, 0, 1};

struct F4 {
    float x = 0, y = 0, z = 0, w = 0;
};

inline F4 f4(V3 v, float w = 0) {
    return {v.x, v.y, v.z, w};
}

struct Transform {
    V3 x = X, y = Y, z = Z, t{};

    V3 dir(V3 p) const { return x * p.x + y * p.y + z * p.z; }

    V3 point(V3 p) const { return t + dir(p); }

    Transform operator*(Transform a) const { return {dir(a.x), dir(a.y), dir(a.z), point(a.t)}; }
};

inline Transform shift(V3 t) {
    return {X, Y, Z, t};
}

inline Transform rotateY(float a) {
    V3 z = xyz(forward(a), 0);
    return {cross(Y, z), Y, z, {}};
}

inline Transform rotateX(float a) {
    float c = cosf(a), s = sinf(a);
    return {X, {0, c, s}, {0, -s, c}, {}};
}

inline Transform rotateZ(float a) {
    float c = cosf(a), s = sinf(a);
    return {{c, s, 0}, {-s, c, 0}, Z, {}};
}

inline Transform frameY(V3 origin, V3 up, V3 toward = Z) {
    V3 y = up.normal();
    if (std::abs(dot(y, toward)) > .98f)
        toward = std::abs(y.y) < .98f ? Y : X;
    V3 x = cross(y, toward).normal();
    return {x, y, cross(x, y), origin};
}

struct Bone {
    F4 x, y, z, t;
};

inline Bone pack(Transform m) {
    return {f4(m.x), f4(m.y), f4(m.z), f4(m.t, 1)};
}
enum class Surface : uint32_t {
    Alloy,
    Street,
    City,
    Lamp,
    Sign,
    Steel,
    Carbon,
    Silk,
    Edge,
    Painted,
    Tile,
    Lantern,
    Wire,
    Insulator,
    Paper,
    Ring
};

struct Finish {
    uint32_t color;
    Surface kind = Surface::Alloy;
    float rough = .55f;
    float power = 0;

    constexpr Finish(uint32_t c, Surface k = Surface::Alloy, float r = .55f, float p = 0)
        : color(c), kind(k), rough(r), power(p) {}
};

inline Finish lamp(uint32_t rgb, float intensity = 4) {
    return {rgb, Surface::Lamp, .22f, intensity};
}

struct Vertex {
    V3 p;
    uint32_t color;
    V3 normal;
    Surface kind;
    float u, v, rough, power;
    V3 previous;
    uint32_t bone;
};

static_assert(sizeof(Vertex) == 64);

struct Mesh {
    std::vector<Vertex> vertices;
    uint32_t bone = 0;
    Transform transform{};
    void tri(V3 a, V3 b, V3 c, Finish m, V3 normal = {});
    void quad(V3 a, V3 b, V3 c, V3 d, Finish m, V3 normal = {}, float u = 1, float v = 1);
    void box(V3 center, V3 size, Finish m);
    void tube(V3 center, float height, V3 low, V3 high, Finish m, int sides = 10, float phase = 0);
    void rod(V3 a, V3 b, float radius, Finish m, int n = 7);
    void panel(V3 center, V3 right, V3 up, Finish m);
    void arc(V3 center, float radius, float width, float start, float end, Finish m, int segments = 48);
};

enum Joint : unsigned {
    Hips,
    Chest,
    Head,
    ArmL,
    ArmR,
    ElbowL,
    ElbowR,
    HandL,
    HandR,
    ThighL,
    ThighR,
    ShinL,
    ShinR,
    BootL,
    BootR,
    Weapon,
    Scabbard,
    SkirtL,
    SkirtR,
    Scarf,
    CuffL,
    CuffR,
    NumJoints
};

constexpr int MaxBones = NumJoints * 4;

struct Camera {
    V3 pos{}, right = X, up = Y, look = Z;
    float fov = .91f;

    void orient(V3 at) {
        look = (at - pos).normal();
        right = cross(Y, look).normal();
        up = cross(look, right);
    }
};

struct View {
    float yaw = 0, pitch = 0, time = 0;
    bool title = false, locked = true;
};

struct FxVertex {
    V3 pos;
    float type;
    V3 color;
    float alpha;
    float u, v;
};

struct Scene {
    Mesh city, characters;
    std::array<uint32_t, 5> vertexOffset{};
    std::array<Bone, MaxBones> pose{};
    Camera camera;
    V3 blade{}, bladeTip{}, flash{}, heatColor{};
    float flashPower = 0;
    std::vector<FxVertex> fx;
    Scene();
    void update(const Arena& game, const View& view);

private:
    void environment();
    void fighter(int variant);
    void animate(const Arena& g, const Actor& a, int variant, float t);
    void effects(const Arena& g, const View& v);
};
} // namespace ks
