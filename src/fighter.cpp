#include "scene.hpp"

namespace ks {
void Scene::fighter(int id) {
    auto& m = characters;
    const bool player = id == 0, ronin = id == 1, mantis = id == 2, heavy = id == 3;
    uint32_t accent = std::array<uint32_t, 4>{0x79f6ff, 0xff3d26, 0x68ffd4, 0xff9d32}[id];
    Finish glow = lamp(accent, 5.8f), dim = lamp(accent, 1.5f);
    Finish shell{std::array<uint32_t, 4>{0xadbfbe, 0x81232b, 0xb4e3d5, 0xb36132}[id], Surface::Painted,
                 .31f};
    Finish robe{player   ? 0x192331u
                : ronin  ? 0x371621u
                : mantis ? 0x06383au
                         : 0x313136u,
                Surface::Silk, .7f};
    constexpr Finish black{0x101421, Surface::Carbon, .61f}, steel{0xa5b1c6, Surface::Steel, .25f},
        gunmetal{0x455462, Surface::Steel, .32f}, gold{0xd5923f, Surface::Steel, .24f},
        dark{0x202530, Surface::Alloy, .39f}, grip{0x12141a, Surface::Silk, .84f};
    auto joint = [&](Joint j) {
        m.bone = id * NumJoints + j;
        m.transform = {};
    };
    auto ring = [&](float y, float h, float rx, float rz, Finish mat, int n = 10) {
        m.tube({0, y, 0}, h, {rx, 0, rz}, {rx, 0, rz}, mat, n, pi / n);
    };
    float w = heavy ? 1.27f : mantis ? .9f : 1;
    joint(Hips);
    m.tube({}, .23f, {.19f * w, 0, .135f}, {.16f * w, 0, .13f}, black, 10);
    ring(.06f, .092f, .206f * w, .15f, grip);
    ring(.099f, .012f, .211f * w, .157f, ronin ? gold : steel);
    m.box({0, .057f, .148f}, {.116f, .071f, .023f}, gunmetal);
    m.box({0, .057f, .163f}, {.073f, .018f, .012f}, dim);
    for (float a : {-1.f, 1.f}) {
        m.box({a * .184f * w, .042f, -.062f}, {.082f, .117f, .10f}, dark);
        m.box({a * .18f * w, .071f, -.063f}, {.096f, .036f, .105f}, shell);
        m.box({a * .101f, .038f, -.141f}, {.065f, .092f, .05f}, gunmetal);
    }
    joint(Chest);
    m.tube({0, .19f, 0}, .46f, {.145f * w, 0, .125f}, {.232f * w, 0, .141f}, robe, 10, pi / 10);
    for (int j = 0; j < 4; ++j) {
        float yy = .03f + j * .059f;
        m.tube({0, yy, 0}, .058f, {(.155f + .011f * j) * w, 0, .134f}, {(.167f + .011f * j) * w, 0, .152f},
               j == 3 ? shell : dark, 10, pi / 10);
    }
    m.tube({0, .332f, 0}, .202f, {.226f * w, 0, .156f}, {.255f * w, 0, .136f}, heavy ? shell : gunmetal, 12,
           pi / 12);
    m.tube({0, .468f, 0}, .138f, {.181f, 0, .133f}, {.144f, 0, .135f}, black, 10);
    for (int i = 0; i < 3; ++i)
        ring(.445f + i * .037f, .043f, .175f - i * .009f, .149f, ronin ? robe : dark);
    for (float a : {-1.f, 1.f}) {
        for (float z : {-1.f, 1.f}) {
            m.quad({a * .012f, .235f, z * .167f}, {a * .181f * w, .286f, z * .136f},
                   {a * .225f * w, .407f, z * .117f}, {a * .031f, .399f, z * .168f}, shell);
            m.rod({a * .022f, .258f, z * .17f}, {a * .187f * w, .316f, z * .141f}, .008f, dim, 5);
            m.rod({a * .042f, .388f, z * .172f}, {a * .211f * w, .407f, z * .123f}, .014f, dark, 5);
        }
        m.rod({a * .109f, .05f, -.122f}, {a * .17f * w, .427f, -.129f}, .022f, black);
        if (mantis) {
            for (int j = 0; j < 2; ++j) {
                V3 a0{a * .159f, .3f, -.091f}, b{a * (.51f + j * .16f), .88f - j * .26f, -.36f};
                m.rod(a0, b, .036f, gunmetal);
                m.rod(b, b + V3{a * .10f, .12f, -.06f}, .017f, glow);
                m.tri(a0, b, b + V3{a * .06f, -.24f, .15f}, shell);
            }
        }
        if (heavy) {
            m.box({a * .152f, .356f, -.164f}, {.14f, .38f, .135f}, dark);
            for (int k = 0; k < 4; ++k)
                m.box({a * .152f, .261f + .057f * k, -.236f}, {.101f, .012f, .015f}, glow);
        }
    }
    m.box({0, .263f, -.173f}, {.088f, .32f, .048f}, black);
    for (int k = 0; k < 6; ++k)
        m.box({0, .147f + k * .045f, -.204f}, {.052f, .022f, .025f}, k % 2 ? dim : steel);
    if (player) {
        m.rod({-.17f, .20f, -.179f}, {.17f, .423f, -.179f}, .024f, grip);
        m.box({0, .314f, -.213f}, {.087f, .087f, .012f}, gold);
        m.box({0, .314f, -.222f}, {.062f, .062f, .013f}, black);
        m.rod({-.012f, .296f, -.23f}, {.012f, .331f, -.23f}, .007f, glow);
    }
    // Helmet with stacked jaw plates, a slit visor and an articulated neck.
    joint(Head);
    m.tube({0, .015f, -.01f}, .221f, {.103f, 0, .111f}, {.122f, 0, .123f}, black, 12, pi / 12);
    m.tube({0, .128f, -.016f}, .102f, {.126f, 0, .127f}, {.068f, 0, .078f}, dark, 12);
    m.tube({0, -.071f, .061f}, .115f, {.06f, 0, .072f}, {.113f, 0, .094f}, gunmetal, 8);
    m.box({0, .041f, .111f}, {.201f, .055f, .043f}, grip);
    for (float s : {-1.f, 1.f}) {
        m.rod({s * .011f, .027f, .139f}, {s * .098f, .045f, .119f}, heavy ? .016f : .009f, glow);
        m.rod({s * .103f, .084f, .097f}, {s * .03f, .061f, .147f}, .018f, shell);
        m.tri({s * .095f, .013f, .129f}, {s * .12f, -.019f, .048f}, {s * .051f, -.108f, .117f}, shell);
        m.rod({s * .106f, .021f, 0}, {s * .135f, .021f, 0}, .05f, gunmetal);
        for (int k = 0; k < 3; ++k)
            m.rod({s * .017f, -.027f - .022f * k, .151f}, {s * .068f, -.013f - .022f * k, .134f}, .005f,
                  black, 4);
        if (mantis || heavy) {
            m.rod({s * .099f, .063f, -.025f},
                  {s * (mantis ? .182f : .136f), mantis ? .343f : .164f, -.094f}, .023f, shell);
            m.rod({s * .111f, .086f, -.023f}, {s * .129f, .16f, -.043f}, .009f, glow);
        }
    }
    if (ronin || player) {
        float r = ronin ? .41f : .336f;
        m.tube({0, .179f, 0}, .177f, {r, 0, r}, {.061f, 0, .061f}, ronin ? robe : dark, 32);
        ring(.093f, .021f, r + .004f, r + .004f, black, 32);
        ring(.101f, .008f, r + .009f, r + .009f, dim, 32);
        ring(.262f, .032f, .071f, .071f, ronin ? gold : shell, 12);
        for (int i = 0; i < 16; ++i) {
            V3 axis = xyz(forward(i * pi / 8), 0);
            m.rod(axis * .064f + Y * .269f, axis * r + Y * .102f, .0047f, i % 4 == 0 ? gunmetal : black, 4);
        }
        for (int j = 0; j < 4; ++j) {
            float a = 3.0f + j * .17f;
            V3 p = xyz(forward(a), 0) * .124f;
            m.rod(p + Y * .086f, p - Y * (.202f + j * .035f) - Z * .064f, .015f, grip, 6);
        }
    } else {
        m.tube({0, .123f, 0}, .077f, {.14f, 0, .142f}, {.119f, 0, .10f}, shell, 8);
        m.box({0, .171f, -.017f}, {.062f, .045f, .212f}, dark);
    }
    for (int s : {-1, 1}) {
        bool left = s < 0;
        joint(left ? ArmL : ArmR);
        m.tube(Y * .5f, 1, {.086f * w, 0, .082f * w}, {.064f, 0, .061f}, robe, 9);
        if (heavy || (mantis && left)) {
            ring(.18f, .18f, .089f, .087f, gunmetal, 8);
            ring(.30f, .048f, .088f, .085f, dim, 8);
            ring(.64f, .4f, .073f, .073f, steel, 8);
            m.rod({0, .13f, .069f}, {0, .8f, .055f}, .011f, glow, 6);
            joint(left ? CuffL : CuffR);
        }
        for (int k = 0; k < (heavy ? 4 : 3); ++k) {
            float r = (.114f - .009f * k) * w;
            ring(.108f + .178f * k, .198f, r, r * .94f, k == 0 ? shell : dark, 8);
            ring(.173f + .178f * k, .031f, r + .004f, r * .94f + .006f, k == 0 ? dim : gunmetal, 8);
        }
        joint(left ? ElbowL : ElbowR);
        m.tube(Y * .5f, .91f, {.086f * w, 0, .079f}, {.052f, 0, .056f}, gunmetal, 8);
        ring(.15f, .23f, .089f * w, .089f, black, 8);
        ring(.46f, .37f, .081f * w, .075f, shell, 8);
        ring(.78f, .15f, .066f, .068f, black, 8);
        ring(.85f, .048f, .072f, .071f, dim, 8);
        m.box({float(s) * .077f, .51f, 0}, {.017f, .35f, .036f}, steel);
        joint(left ? HandL : HandR);
        if (player) {
            // Articulated gauntlet wrapped around a 48 mm grip. Back plates and
            // hinge pins are sized for the foreground, not for a distant model.
            m.box({.033f * s, 0, -.016f}, {.073f, .135f, .098f}, grip);
            m.box({.042f * s, 0, -.06f}, {.076f, .111f, .028f}, gunmetal);
            for (int j = 0; j < 4; ++j) {
                float y = .0495f - .033f * j;
                float k = j == 3 ? .90f : 1;
                V3 a{.048f * s, y, -.035f}, b{.033f * s, y, .039f}, c{-.021f * s * k, y, .054f},
                    d{-.043f * s * k, y, .006f}, e{-.037f * s * k, y, -.036f};
                m.rod(a, b, .019f, grip, 8);
                m.rod(b, c, .017f, gunmetal, 8);
                m.rod(c, d, .0168f, grip, 8);
                m.rod(d, e, .0155f, gunmetal, 8);
                m.box({-.023f * s * k, y, -.046f}, {.052f * k, .028f, .033f}, black);
                m.box({-.014f * s * k, y, -.065f}, {.047f * k, .024f, .014f}, j == 0 ? shell : gunmetal);
                m.box({.034f * s, y, -.078f}, {.054f, .027f, .014f}, dark);
                m.box({.038f * s, y, -.087f}, {.029f, .004f, .003f}, j == 0 ? dim : steel);
                m.rod(d - X * (s * .012f), d - X * (s * .018f), .006f, gold, 7);
                m.rod({.062f * s, y, -.074f}, {.062f * s, y, -.082f}, .005f, steel, 8);
            }
            V3 thumb = {-.041f * s, .015f, -.076f};
            m.rod({.025f * s, .056f, -.055f}, thumb, .024f, grip, 8);
            m.rod(thumb, {-.059f * s, .029f, -.028f}, .02f, dark, 8);
            m.rod({.023f * s, .055f, -.072f}, thumb - Z * .015f, .011f, shell, 7);
            m.rod({.061f * s, -.062f, -.059f}, {.061f * s, .058f, -.059f}, .012f, black, 8);
        } else {
            m.box({0, 0, 0}, {.108f, .124f, .107f}, black);
            for (int j = 0; j < 4; ++j)
                m.box({0, -.042f + .028f * j, .03f}, {.118f, .021f, .076f}, j == 0 ? gunmetal : grip);
        }
        joint(left ? ThighL : ThighR);
        m.tube(Y * .5f, 1, {.113f * w, 0, .119f * w}, {.089f, 0, .085f}, robe, 10);
        ring(.43f, .161f, .119f * w, .122f, grip);
        ring(.80f, .175f, .096f * w, .099f, gunmetal);
        joint(left ? ShinL : ShinR);
        m.tube(Y * .5f, 1, {.10f * w, 0, .095f * w}, {.071f, 0, .072f}, black, 9);
        m.box({0, .094f, .072f}, {.142f * w, .27f, .096f}, shell);
        m.box({0, .11f, .125f}, {.082f, .044f, .017f}, dim);
        m.tube(Y * .478f, .42f, {.097f * w, 0, .094f}, {.075f, 0, .081f}, gunmetal, 8);
        for (int j = 0; j < 3; ++j)
            ring(.632f + .113f * j, .063f, .084f, .085f, j == 2 ? shell : dark, 8);
        joint(left ? BootL : BootR);
        m.box({0, -.004f, .041f}, {.168f, .124f, .30f}, black);
        m.box({0, -.066f, .05f}, {.176f, .041f, .314f}, grip);
        m.box({0, .006f, .157f}, {.153f, .098f, .097f}, gunmetal);
        m.box({0, -.023f, -.105f}, {.103f, .018f, .022f}, dim);
        joint(left ? SkirtL : SkirtR);
        float len = heavy ? .285f : mantis ? .23f : ronin ? .66f : .59f;
        V3 a{-.055f * s, .008f, -.14f}, b{.146f * s, .025f, -.053f}, c{.241f * s, -len * .85f, -.17f},
            d{.027f * s, -len, -.287f};
        m.quad(a, b, c, d, robe);
        m.rod(c, d, .007f, shell, 4);
        m.quad(b, b + Z * .125f, c + Z * .19f, c, robe);
        for (int j = 0; j < 3; ++j) {
            float t = j * .135f;
            m.quad(mix(a, d, t), mix(b, c, t), mix(b, c, t + .118f), mix(a, d, t + .118f),
                   j == 0 ? shell : dark);
        }
    }
    joint(Scarf);
    if (!heavy) {
        for (int j = 0; j < 2; ++j) {
            float s = j ? .075f : -.031f;
            m.quad({s, 0, 0}, {s + .069f, .013f, 0}, {s - .08f, -.11f, -.41f}, {s - .145f, -.091f, -.36f},
                   ronin ? Finish{0xcb2a28, Surface::Silk, .72f} : shell);
            m.tri({s - .145f, -.091f, -.36f}, {s - .08f, -.11f, -.41f}, {s - .27f, -.25f, -.61f - j * .18f},
                  robe);
        }
    }
    joint(Scabbard);
    if (!heavy) {
        m.rod({0, 0, 0}, {0, 0, -1.03f}, .041f, black, 8);
        for (float z : {0.f, -.24f, -.95f})
            m.rod({0, 0, z}, {0, 0, z - .036f}, .047f, gold, 8);
    }
    joint(Weapon);
    float h = heavy ? .45f : .32f;
    m.rod({0, -h, 0}, {0, .104f, 0}, heavy ? .039f : .024f, grip, 10);
    for (int i = 0; i < 12; ++i)
        ring(.085f - i * (h + .058f) / 12.f, .009f, heavy ? .041f : .027f, heavy ? .041f : .027f,
             i % 3 ? gunmetal : gold, 8);
    ring(-h, .046f, .043f, .043f, gold, 8);
    if (player) {
        ring(.116f, .020f, .089f, .077f, dark, 24);
        ring(.131f, .012f, .081f, .070f, gunmetal, 24);
        ring(.099f, .014f, .055f, .05f, black, 12);
        ring(.088f, .008f, .036f, .034f, gold, 12);
        for (int i = 0; i < 24; ++i) {
            float a = tau * i / 24, b = tau * (i + 1) / 24;
            V3 v{.09f * sinf(a), .111f, .078f * cosf(a)}, u{.09f * sinf(b), .111f, .078f * cosf(b)};
            m.rod(v, u, .0043f, i % 6 < 2 ? dim : gold, 6);
            if (i % 3 == 0) {
                V3 p{.067f * sinf(a), .107f, .06f * cosf(a)};
                m.rod(p - Y * .003f, p - Y * .012f, .007f, steel, 8);
                m.rod(p - Y * .012f, p - Y * .014f, .0035f, grip, 6);
            }
        }
        for (int i = 0; i < 10; ++i) {
            float y = -.043f - i * .028f;
            m.rod({-.018f, y, -.019f}, {.018f, y - .024f, -.019f}, .004f, i % 3 ? steel : gold, 5);
        }
    } else
        ring(.117f, .035f, heavy ? .183f : .087f, heavy ? .097f : .082f, gold, 12);
    ring(.154f, .056f, .039f, .028f, black, 8);
    Finish edge = player ? Finish{0xffffff, Surface::Edge, .12f, 4.0f} : glow;
    if (heavy) {
        m.box({0, .792f, 0}, {.288f, 1.235f, .087f}, dark);
        m.box({.033f, .874f, 0}, {.312f, 1.025f, .105f}, gunmetal);
        m.box({.188f, .862f, 0}, {.054f, 1.07f, .084f}, glow);
        m.box({-.121f, .802f, 0}, {.043f, 1.12f, .136f}, shell);
        for (int j = 0; j < 6; ++j)
            m.box({.041f, .55f + j * .131f, 0}, {.135f, .033f, .114f}, dim);
        m.tri({-.142f, 1.406f, 0}, {.212f, 1.406f, 0}, {.21f, 1.59f, 0}, steel);
        m.rod({-.142f, 1.406f, 0}, {.21f, 1.59f, 0}, .026f, glow, 6);
    } else {
        for (int j = 0; j < 11; ++j) {
            float t = j / 11.f, s = (j + 1) / 11.f;
            V3 a{-.053f * t * t, .174f + t * 1.091f, 0}, b{-.053f * s * s, .174f + s * 1.091f, 0};
            float width = mantis ? .041f : player ? .032f : .026f;
            for (float q : {-1.f, 1.f}) {
                m.quad(a - X * width, b - X * width, b + Z * (q * .009f), a + Z * (q * .009f), gunmetal);
                m.quad(a + Z * (q * .009f), b + Z * (q * .009f), b + X * width, a + X * width, steel);
            }
            m.rod(a + X * width, b + X * width, .009f, edge, 5);
            m.rod(a - X * width, b - X * width, .0047f, black, 4);
            if (player) {
                V3 offset = -X * .012f - Z * .009f;
                m.rod(a + offset, b + offset, .0023f, black, 5);
                if (j > 0 && j < 6)
                    m.rod(a + offset + Y * .006f, a + offset + Y * .036f, .0016f, dim, 4);
                if (j < 2) {
                    for (int k = 0; k < 6; ++k) {
                        V3 q = a + Y * (.022f + k * .012f) - X * .017f - Z * .01f;
                        m.rod(q, q + X * .014f + Y * .004f, .0017f, k % 2 ? gold : black, 4);
                    }
                }
            }
        }
        float bladeHalf = mantis ? .041f : player ? .032f : .026f;
        m.tri({-.053f - bladeHalf, 1.264f, 0}, {-.053f + bladeHalf, 1.264f, 0}, {-.088f, 1.381f, 0}, steel);
        m.rod({-.053f + bladeHalf, 1.264f, 0}, {-.088f, 1.381f, 0}, .007f, edge, 5);
    }
}
} // namespace ks
