#include "scene.hpp"

namespace ks {
void Mesh::tri(V3 a, V3 b, V3 c, Finish m, V3 normal) {
    if (normal.length() < .001f)
        normal = cross(b - a, c - a).normal();
    normal = transform.dir(normal).normal();
    auto add = [&](V3 p, float u, float v) {
        p = transform.point(p);
        vertices.push_back({p, m.color, normal, m.kind, u, v, m.rough, m.power, p, bone});
    };
    add(a, 0, 1);
    add(b, 1, 1);
    add(c, .5f, 0);
}

void Mesh::quad(V3 a, V3 b, V3 c, V3 d, Finish m, V3 n, float u, float v) {
    if (n.length() < .001f)
        n = cross(b - a, c - a).normal();
    n = transform.dir(n).normal();
    auto add = [&](V3 p, float s, float t) {
        p = transform.point(p);
        vertices.push_back({p, m.color, n, m.kind, s, t, m.rough, m.power, p, bone});
    };
    add(a, 0, v);
    add(b, u, v);
    add(c, u, 0);
    add(a, 0, v);
    add(c, u, 0);
    add(d, 0, 0);
}

void Mesh::panel(V3 p, V3 r, V3 h, Finish m) {
    quad(p - r - h, p + r - h, p + r + h, p - r + h, m, cross(r, h).normal(),
         m.kind == Surface::City ? r.length() * 2 : 1.f, m.kind == Surface::City ? h.length() * 2 : 1.f);
}

void Mesh::box(V3 p, V3 size, Finish m) {
    V3 x = X * (size.x * .5f), y = Y * (size.y * .5f), z = Z * (size.z * .5f);
    panel(p + z, x, y, m);
    panel(p - z, -x, y, m);
    panel(p + x, -z, y, m);
    panel(p - x, z, y, m);
    panel(p + y, x, -z, m);
    panel(p - y, x, z, m);
}

void Mesh::tube(V3 p, float height, V3 low, V3 high, Finish m, int sides, float phase) {
    V3 o = p - Y * (height * .5f), q = p + Y * (height * .5f);
    auto point = [&](int i, V3 r) {
        float a = phase + tau * float(i) / float(sides);
        return V3{sinf(a) * r.x, 0, cosf(a) * r.z};
    };
    for (int i = 0; i < sides; ++i) {
        V3 a = o + point(i, low), b = o + point(i + 1, low), c = q + point(i + 1, high),
           d = q + point(i, high);
        quad(a, b, c, d, m);
        tri(o, b, a, m, -Y);
        tri(q, d, c, m, Y);
    }
}

void Mesh::rod(V3 a, V3 b, float r, Finish m, int n) {
    V3 d = b - a;
    if (d.length() < .0001f)
        return;
    Transform last = transform;
    transform = last * frameY((a + b) * .5f, d);
    tube({}, d.length(), {r, 0, r}, {r, 0, r}, m, n);
    transform = last;
}

void Mesh::arc(V3 p, float r, float w, float a, float b, Finish m, int segments) {
    for (int i = 0; i < segments; ++i) {
        float t = mix(a, b, float(i) / segments), s = mix(a, b, float(i + 1) / segments);
        V3 e{cosf(t), sinf(t), 0}, f{cosf(s), sinf(s), 0};
        quad(p + e * (r - w), p + e * r, p + f * r, p + f * (r - w), m, Z);
    }
}

Scene::Scene() {
    city.vertices.reserve(300000);
    characters.vertices.reserve(240000);
    fx.reserve(36000);
    environment();
    for (int id = 0; id < 4; ++id) {
        fighter(id);
        if (id == 0) {
            // First-person geometry only. All three vertices of a triangle
            // share one rigid bone, so filtering preserves primitive indices.
            std::erase_if(characters.vertices, [](const Vertex& v) {
                return v.bone == Hips || v.bone == Chest || v.bone == Head || v.bone == Scarf ||
                       v.bone == SkirtL || v.bone == SkirtR;
            });
        }
        vertexOffset[id + 1] = uint32_t(characters.vertices.size());
    }
}
} // namespace ks
