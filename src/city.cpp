#include "scene.hpp"
#include <random>

namespace ks {
void Scene::environment() {
    auto& m = city;
    std::mt19937 rng(17011);
    auto rnd = [&]() { return float(rng() >> 8) / 16777216.f; };
    constexpr Finish deck{0x283342, Surface::Street, .245f}, alloy{0x384551, Surface::Alloy, .41f},
        seam{0x141b28, Surface::Carbon, .76f}, metal{0x9caab2, Surface::Steel, .28f},
        vermilion{0x9f252a, Surface::Painted, .34f}, marks{0xd6c4a0, Surface::Painted, .38f},
        asphalt{0x202838, Surface::Tile, .34f};
    const Finish scarlet = lamp(0xff3727, 6.8f), ice = lamp(0x67eaff, 4.7f), warm = lamp(0xffaf65, 3.8f);
    m.panel({}, X * 10.f, -Z * 10.f, deck);
    // Inlaid dojo circle, platform seams, drainage grates and service access.
    m.transform = shift(Y * .004f) * rotateX(-pi * .5f);
    m.arc({}, 4.67f, .038f, 0, tau, marks, 128);
    m.arc({}, 4.52f, .014f, 0, tau, marks, 128);
    m.arc({}, 1.19f, .032f, 0, tau, vermilion, 60);
    for (int i = 0; i < 32; ++i) {
        float a = tau * i / 32;
        m.arc({}, 4.79f, .067f, a - .015f, a + .015f,
              i % 4 == 0 ? Finish{0xe8432c, Surface::Painted, .38f} : marks, 2);
    }
    m.transform = {};
    for (float side : {-1.f, 1.f}) {
        for (int i = -8; i <= 8; ++i) {
            m.box({side * 6.92f, .003f, float(i)}, {.74f, .008f, .989f}, asphalt);
            m.box({side * 7.52f, .006f, float(i)}, {.30f, .012f, .985f}, seam);
            for (int j = 0; j < 7; ++j)
                m.panel({side * 7.52f, .014f, i - .42f + .14f * j}, X * .141f, -Z * .014f, alloy);
            m.panel({side * 6.31f, .011f, float(i)}, X * .022f, -Z * .395f, marks);
            if (i % 3 == 0)
                m.box({side * 7.13f, .016f, float(i)}, {.018f, .02f, .65f}, ice);
        }
        m.box({0, .006f, 8.26f * side}, {15.15f, .01f, .47f}, asphalt);
        for (int i = -7; i <= 7; ++i) {
            m.box({float(i), .01f, 7.89f * side}, {.76f, .018f, .043f}, marks);
            m.box({float(i), .01f, 8.49f * side}, {.92f, .018f, .08f}, seam);
        }
    }
    for (int s = 0; s < 4; ++s) {
        m.transform = rotateY(.5f * pi * s);
        float edge = s % 2 ? 8.16f : 8.88f, span = s % 2 ? 8.75f : 8.1f;
        m.box({0, .135f, edge}, {span * 2, .27f, .37f}, seam);
        m.box({0, .296f, edge}, {span * 2, .053f, .40f}, metal);
        m.box({0, .19f, edge - .195f}, {span * 2, .036f, .013f}, s % 2 ? ice : scarlet);
        for (int k = 0; k < 8; ++k) {
            float x = mix(-span, span, (k + .5f) * .125f);
            m.box({x, .71f, edge}, {.10f, 1.05f, .13f}, alloy);
            m.box({x, .85f, edge - .08f}, {.064f, .32f, .043f}, s % 2 ? ice : warm);
            m.box({x, .39f, edge - .02f}, {.225f, .21f, .31f}, alloy);
            m.box({x, 1.23f, edge}, {.148f, .058f, .17f}, seam);
        }
        for (float h : {.56f, .76f, 1.21f})
            m.box({0, h, edge}, {2 * span, h > 1 ? .065f : .026f, .095f}, alloy);
        for (float f : {-1.f, 1.f}) {
            float x = f * (span - .28f);
            m.box({x, 2.4f, edge}, {.45f, 4.8f, .42f}, seam);
            m.box({x, 3.25f, edge - .233f}, {.165f, 2.55f, .08f}, warm);
            for (int j = 0; j < 5; ++j)
                m.box({x, 1.94f + j * .52f, edge - .27f}, {.35f, .047f, .067f}, alloy);
            m.box({x, 4.65f, edge}, {.72f, .22f, .70f}, alloy);
            m.box({x, 4.81f, edge}, {.54f, .06f, .54f}, scarlet);
            m.box({x, 4.36f, edge}, {.66f, .05f, .58f}, metal);
        }
    }
    // A ceremonial lintel suspended between two service towers.
    for (int s : {0, 2}) {
        m.transform = rotateY(.5f * pi * s);
        float d = s == 0 ? 12.8f : 13.6f;
        for (float side : {-1.f, 1.f}) {
            float x = 5.75f * side;
            m.box({x, 1.55f, d}, {.60f, 8.9f, .71f}, vermilion);
            m.box({x, 1.55f, d - .38f}, {.065f, 8.4f, .04f}, scarlet);
            for (float h : {.4f, 4.22f, 5.63f})
                m.box({x, h, d}, {.87f, .30f, .90f}, seam);
            for (int i = 0; i < 3; ++i) {
                float xx = side * (4.88f - .60f * i), h = 2.63f + .24f * (i % 2);
                m.rod({xx, h + .38f, d}, {xx, 4.32f, d}, .018f, seam);
                m.tube({xx, h, d}, .79f, {.213f, 0, .213f}, {.213f, 0, .213f},
                       {0xff5434, Surface::Lantern, .56f, 3.6f}, 12);
                for (float off : {-.42f, .42f})
                    m.tube({xx, h + off, d}, .10f, {.21f, 0, .21f}, {.21f, 0, .21f}, seam);
                m.rod({xx, h - .48f, d}, {xx, h - .76f, d}, .022f, vermilion);
            }
            for (int k = 0; k < 3; ++k) {
                V3 p = {x, 5.38f - .14f * k, d};
                for (int j = 1; j <= 16; ++j) {
                    float t = j / 16.f;
                    V3 q = {mix(x, side * 16.f, t),
                            mix(5.38f - .14f * k, 8.9f + k * .32f, t) - sinf(pi * t) * (2.2f + .38f * k),
                            d - 10 * t};
                    m.rod(p, q, .021f, seam, 4);
                    p = q;
                }
            }
        }
        m.box({0, 4.27f, d}, {14.6f, .24f, .45f}, vermilion);
        m.box({0, 4.35f, d - .26f}, {14.5f, .037f, .04f}, scarlet);
        m.box({0, 5.59f, d}, {15.7f, .44f, .83f}, vermilion);
        m.box({0, 5.96f, d}, {16.2f, .37f, 1.18f}, seam);
        m.box({0, 5.79f, d - .60f}, {16.22f, .072f, .036f}, scarlet);
        m.box({0, 4.92f, d - .28f}, {1.17f, 1.43f, .27f}, seam);
        m.panel({0, 4.93f, d - .43f}, X * .50f, Y * .67f, {0xffb978, Surface::Sign, .34f, 10});
    }
    // Dedicated contact walls for the interceptor. Cutouts reveal the skyline.
    for (int s : {1, 3}) {
        m.transform = rotateY(.5f * pi * s);
        for (int i = -3; i <= 3; ++i) {
            float x = 2.36f * i;
            m.box({x, 1.2f, 8.74f}, {2.30f, 4.5f, .38f}, asphalt);
            for (int j = 0; j < 7; ++j)
                m.box({x, 1.51f + j * .22f, 8.51f}, {1.97f, .057f, .14f}, seam);
            m.box({x, 3.32f, 8.49f}, {2.15f, .053f, .079f}, ice);
            m.box({x, 3.62f, 8.72f}, {2.33f, .21f, .50f}, seam);
            if (i % 2 == 0) {
                m.box({x, 5, 8.78f}, {1.33f, 3.08f, .51f}, alloy);
                m.panel({x, 5.01f, 8.49f}, X * .60f, Y * 1.41f,
                        {0x7effff, Surface::Sign, .28f, float(i == 0 ? 2 : 6)});
            }
        }
    }
    // The lower blocks are sparse enough to leave air and silhouette between towers.
    for (int s = 0; s < 4; ++s) {
        m.transform = rotateY(.5f * pi * s);
        for (int ring = 0; ring < 3; ++ring) {
            float x = -47.f - ring * 30.f;
            while (x < 47.f + ring * 30.f) {
                float w = 4.2f + 8 * rnd() + ring * 2.7f, depth = 4 + rnd() * 7;
                float z = 19.f + ring * 21.f + 6 * rnd();
                float h = .8f + (13 + ring * 21) * rnd();
                if ((s == 0 || s == 2) && std::abs(x) < w * .5f + 6)
                    h = -1 + rnd() * 2.9f;
                if ((s == 0 || s == 2) && std::abs(x) < w * .5f + 15 && ring > 0)
                    h *= .34f;
                uint32_t color = std::array<uint32_t, 4>{0x152436, 0x243b50, 0x25334a, 0x11232a}[rng() % 4];
                m.box({x, (h - 18) * .5f, z + depth * .5f}, {w, h + 18, depth},
                      {color, Surface::City, .71f, rnd() * 72.f});
                m.box({x, h + .15f, z + depth * .5f}, {w + .18f, .33f, depth + .19f}, seam);
                m.box({x, h + .64f, z + depth * .47f}, {w * .68f, 1.13f, depth * .72f},
                      {0x192a3b, Surface::City, .8f, rnd() * 24});
                if (rnd() < .65f) {
                    float r = 2 + rnd() * 5;
                    m.box({x, h + r * .5f, z + 2}, {.09f, r, .09f}, metal);
                    m.box({x, h + r, z + 2}, {.14f, .22f, .14f}, scarlet);
                }
                if (h > 4) {
                    auto c = std::array{0x67edffu, 0xff4333u, 0xff8d48u, 0x5088ffu, 0x96fff4u}[rng() % 5];
                    float left = x - w * .46f;
                    m.box({left, h - 9, z - .03f}, {.072f, 17, .08f}, lamp(c, 3.65f));
                    if (ring < 2) {
                        for (float k : {.23f, .58f, .81f})
                            m.box({x, h * k, z - .14f}, {w, .23f, .27f}, seam);
                        float dh = std::min(h * .72f, 10.5f), dw = std::min(w * .69f, 4.2f);
                        m.box({x, h * .57f, z - .42f}, {dw + .36f, dh + .38f, .54f}, seam);
                        m.panel({x, h * .57f, z - .71f}, X * (dw * .5f), Y * (dh * .5f),
                                {c, Surface::Sign, .31f, float(rng() % 9)});
                    }
                }
                x += w + 1 + rnd() * 3;
            }
        }
    }
    // Holographic split sun, concentric calibration bands and flanking typography.
    for (int s : {0, 2}) {
        m.transform = rotateY(.5f * pi * s);
        float x = s == 0 ? 1.8f : -4.7f;
        V3 ctr{x, 11.4f, 38.2f};
        Finish halo = lamp(s == 0 ? 0xff3d23 : 0x32d4fc, 5.6f);
        m.arc(ctr, 8.18f, .13f, -.57f, 4.94f, halo, 164);
        m.arc(ctr, 8.59f, .026f, .31f, 4.55f, halo, 104);
        m.arc(ctr, 8.52f, .056f, -1.47f, .18f, halo);
        for (int j = 0; j < 102; ++j) {
            float t = (j + .5f) / 102.f;
            float y = 2 * t - 1;
            float rx = sqrtf(std::max(.0f, 1 - y * y)) * 7.66f;
            V3 pos = ctr + Y * (y * 7.66f);
            float hh = .075f * (.36f + .635f * ease(t * 1.74f));
            m.panel(pos, X * rx, Y * hh,
                    {s == 0 ? 0xff3924u : 0x42c8eeu, Surface::Ring, .4f, .94f + 1.86f * t});
        }
        for (int j = 0; j < 68; ++j) {
            float a = tau * j / 68.f;
            m.arc(ctr, 8.94f, (j % 4 == 0 ? .33f : .16f), a, a + .0036f, halo, 1);
        }
        for (float sign : {-1.f, 1.f}) {
            V3 c{sign * 10.48f, 5.64f, 15.1f};
            m.box(c, {2.9f, 12.3f, .6f}, seam);
            m.panel(c - Z * .33f, X * 1.3f, Y * 5.96f,
                    {sign > 0 ? 0xff5338u : 0x6eedffu, Surface::Sign, .3f, sign > 0 ? 0.f : 1.f});
            m.box(c - Z * .33f + X * 1.38f, {.047f, 12, .04f}, sign > 0 ? scarlet : ice);
        }
    }
    m.transform = {};
}
} // namespace ks
