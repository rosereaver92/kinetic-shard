#include "scene.hpp"

namespace ks {
namespace {
Transform link(V3 a, V3 b, V3 forwardDir = Z) {
    auto frame = frameY(a, b - a, forwardDir);
    frame.y = b - a;
    return frame;
}

V3 jointPoint(V3 start, V3 end, V3 bend, float halfLength) {
    auto ray = end - start;
    float h = std::sqrt(std::max(.0003f, halfLength * halfLength - .25f * dot(ray, ray)));
    auto dir = ray.normal();
    V3 axis = (bend - dir * dot(bend, dir)).normal();
    return (start + end) * .5f + axis * h;
}
} // namespace

void Scene::animate(const Arena& g, const Actor& a, int id, float t) {
    bool hero = id == 0, heavy = id == 3, mantis = id == 2;
    float scale = heavy ? 1.22f : mantis ? .98f : 1;
    auto s = a.state;
    float f = a.progress(g.now);
    float attack = s == Move::Windup    ? ease(f * 2.7f)
                   : s == Move::Cut     ? 1.f
                   : s == Move::Recover ? (1 - ease(f * 1.35f))
                                        : 0;
    float strike = s == Move::Cut ? ease(f * 1.63f) : s == Move::Recover ? 1.f : 0;
    if (s == Move::Dive)
        attack = ease(f * 2.5f);
    // The enemy's contact test runs on the first millisecond of Cut. Start
    // the downswing during the final part of the tell so the contact pose
    // crosses the target at that instant, including when time freezes.
    if (!hero && (s == Move::Windup || s == Move::Dive)) {
        float duration = heavy ? 161.f : 116.f;
        strike = .39f * ease(1 - float(a.left(g.now)) / duration);
    }
    if (!hero && s == Move::Cut)
        strike = .39f + .61f * ease(f * 1.41f);
    float guard = s == Move::Guard ? ease(float(a.age(g.now)) * .019f) : 0;
    float draw = s == Move::Draw ? ease(float(a.age(g.now)) * .004f) : 0;
    if (a.charged && s == Move::Windup)
        draw = 1 - ease(f);
    float dash = s == Move::Dash ? sinf(pi * f) : 0;
    float hurt = s == Move::Stun ? (.43f + .57f * cosf(f * 4)) * (1 - ease(f)) : 0;
    float death = s == Move::Dead ? ease(f) : 0;
    float walk = unit(a.velocity.len() * .33f);
    float stride = sinf(t * 12);
    float wave = sinf(t * 2.9f + id * 1.14f);
    float angle = a.sector * pi / 4;
    float dx = sinf(angle) * (hero ? 1 : -1), dy = cosf(angle);
    float lift = a.y;
    float wall = s == Move::RunWall ? ease(f) * ((a.pos.x > 0) ? 1.f : -1.f) : 0.f;
    float bend = .07f + dash * .47f + draw * .31f + hurt * .42f + attack * (.025f + strike * .24f);
    float twist = -.29f + guard * .31f + draw * .66f + attack * (dx * .66f * (1 - 2 * strike) + .21f);
    float height = .90f + .009f * wave + walk * .032f * std::abs(stride) - dash * .28f - draw * .13f -
                   guard * .047f - hurt * .13f;
    Transform root = shift(xyz(a.pos, lift + death * .20f)) * rotateY(a.yaw) * rotateZ(wall * .93f) *
                     rotateX(-death * 1.52f);
    root.x = root.x * scale;
    root.y = root.y * scale;
    root.z = root.z * scale;
    Transform body = root;
    // The local hand rig shares the exact camera basis. Looking up during
    // a wall dive rotates both hands together without moving them off screen.
    if (hero)
        root = Transform{camera.right, camera.up, camera.look, camera.pos} * shift({0, -1.585f, -.069f});
    auto put = [&](Joint j, Transform xf) {
        auto world = root * xf;
        if (hero && j >= ThighL && j <= BootR)
            world = body * xf;
        // A stowed sheath is below the left hip. Do not send it far offstage
        // when drawing, which would stretch the refitted acceleration bounds.
        if (hero && j == Scabbard && draw < .02f)
            world = body * shift({-.26f, .96f, -.21f}) * rotateX(-.32f) * rotateY(.33f);
        pose[id * NumJoints + j] = pack(world);
    };
    Transform hip = shift({0, height, 0}) * rotateY(twist * .52f);
    Transform trunk =
        shift({0, height + .083f, .02f}) * rotateY(twist) * rotateX(bend) * rotateZ(hurt * .36f);
    put(Hips, hip);
    put(Chest, trunk);
    put(Head, shift(trunk.point({0, .607f, .047f})) * rotateY(twist * .23f) *
                  rotateX(.052f + draw * .205f + hurt * .42f - .10f * attack));
    put(Scabbard, hip * shift({-.236f, .039f, .161f}) * rotateX(-.32f) * rotateY(.33f));
    put(Scarf, trunk * shift({.02f, .498f, -.121f}) * rotateY(.24f * sinf(t * 3) + .2f) *
                   rotateX(.12f * wave + .34f * walk));
    for (int q : {-1, 1}) {
        float sign = float(q);
        V3 socket = hip.point({sign * .105f, -.032f, 0});
        float step = sign * stride * walk;
        float kneeLift = unit(a.y * .92f) * (sign > 0 ? .52f : .22f);
        V3 boot{sign * (.234f + dash * .10f + draw * .12f), .095f + std::max(0.f, step) * .142f + kneeLift,
                sign * (.157f + dash * .30f + attack * .08f) - step * .33f + .07f};
        V3 knee = jointPoint(socket, boot, {sign * .34f, .07f, 1}, .436f);
        put(q < 0 ? ThighL : ThighR, link(socket, knee));
        put(q < 0 ? ShinL : ShinR, link(knee, boot));
        put(q < 0 ? BootL : BootR, shift(boot) * rotateY(sign * .21f) * rotateX(kneeLift * .58f));
        put(q < 0 ? SkirtL : SkirtR,
            hip * shift({sign * .091f, .016f, -.012f}) *
                rotateX(.07f + sinf(t * 4.5f + sign) * .088f + walk * .24f + dash * .52f) *
                rotateY(sign * .13f));
    }
    V3 hand = {.325f, height + .237f, .41f}, axis = {.64f, .525f, .59f};
    if (heavy) {
        hand = {.29f, height + .365f, .435f};
        axis = {.35f, 1, .05f};
    }
    if (mantis) {
        hand = {.39f, height + .28f, .42f};
        axis = {.66f, -.27f, .77f};
    }
    if (hero) {
        hand = {.385f + .009f * stride * walk, 1.381f + .009f * wave + .012f * walk * stride - .12f * dash,
                .678f};
        axis = {-.173f, .742f, .949f};
    }
    axis.y += wave * .037f;
    V3 radial = {dx, dy, 0}, tangent = {dy, -dx, 0};
    if (hero && (tangent.y < -.01f || (std::abs(tangent.y) < .01f && tangent.x > 0)))
        tangent = -tangent;
    V3 guardHand = hero ? radial * .205f + V3{.038f, 1.518f, .747f} - tangent * .324f
                        : radial * .27f + V3{.04f, height + .42f, .52f} - tangent * .24f;
    hand = mix(hand, guardHand, guard);
    axis = mix(axis, tangent * .95f + V3{0, .11f, hero ? .52f : .28f}, guard);
    V3 load = radial * .55f + V3{.086f, height + .45f, .34f};
    V3 through = V3{0, height + .34f, hero ? .87f : .744f};
    V3 follow = V3{.021f, height + .42f, .48f} - radial * .53f;
    float phase = std::min(1.f, strike / .39f);
    V3 attackHand = mix(mix(load, through, phase), follow, ease((strike - .39f) / .61f));
    V3 bladeDir = radial * cosf(strike * pi) + Z * (.18f + 1.6f * sinf(strike * pi)) + tangent * .16f;
    if (heavy && dy > .68f) {
        attackHand += V3{.295f, -.21f, -.027f} * (1 - strike);
        bladeDir += V3{.91f, -.81f, -.075f} * (1 - strike);
    }
    if (hero) {
        attackHand.y += .16f;
        attackHand.z += .18f;
    }
    hand = mix(hand, attackHand, attack);
    axis = mix(axis, bladeDir, attack);
    hand = mix(hand, hero ? V3{-.133f, 1.395f, .705f} : V3{-.23f, height + .096f, .29f}, draw);
    axis = mix(axis, hero ? V3{-.9f, -.20f, -.33f} : V3{-.24f, -.27f, -.98f}, draw);
    hand = mix(hand, {.48f, height + .004f, .18f}, hurt);
    float bind = 1 - ease(float(g.now - g.bindAt) / 143.f);
    if (bind > 0) {
        V3 delta = xyz(g.bindPoint, g.bindHeight) - root.t;
        V3 local{dot(delta, root.x) / (scale * scale), dot(delta, root.y) / (scale * scale),
                 dot(delta, root.z) / (scale * scale)};
        V3 gripPos{hero ? .38f : .32f, local.y + (hero ? -.27f : .32f),
                   std::clamp(local.z * .52f, .325f, .64f)};
        if (hero) {
            gripPos.z = std::max(.56f, gripPos.z);
            gripPos.y = std::clamp(gripPos.y, 1.375f, 1.681f);
        }
        hand = mix(hand, gripPos, bind);
        axis = mix(axis, (local - gripPos).normal(), bind);
    }
    auto sword = frameY(hand, axis, hero ? V3{.1f, 0, 1}.normal() : V3{-axis.z, .1f, axis.x}.normal());
    put(Weapon, sword);
    if (hero) {
        if (draw > .02f) {
            Transform sheath = {sword.x, sword.z, -sword.y, sword.point({0, .186f + .21f * (1 - draw), 0})};
            put(Scabbard, sheath);
        }
        blade = root.point(hand);
        bladeTip = root.point(sword.point({-.07f, 1.353f, 0}));
    }
    for (int q : {-1, 1}) {
        float sign = float(q);
        V3 shoulder = trunk.point({sign * (heavy ? .294f : .239f), .372f, .004f});
        V3 fist = hand;
        if (q < 0) {
            float twoHanded = heavy ? 1.f : mantis ? guard : std::max(guard, attack);
            V3 freeHand = {-.352f, height + .14f + .034f * wave, .246f};
            if (hero)
                freeHand = {-.388f, 1.331f + .014f * wave - .13f * dash, .60f};
            fist = mix(freeHand, sword.point({0, -.164f, 0}), twoHanded);
            fist = mix(fist, hero ? sword.point({0, .29f, 0}) : V3{-.259f, height + .024f, .121f}, draw);
        }
        if (hero)
            shoulder = {sign * .28f, 1.25f, .03f};
        V3 elbow = jointPoint(shoulder, fist, {sign * .77f, -1, -.38f}, .346f);
        auto upper = link(shoulder, elbow);
        put(q < 0 ? ArmL : ArmR, upper);
        if (heavy || (mantis && q < 0)) {
            const auto& piece = g.armorPieces[q < 0 ? 0 : 1];
            Joint cuff = q < 0 ? CuffL : CuffR;
            if (piece.lostAt < 0)
                put(cuff, upper);
            else {
                float seconds = float(g.now - piece.lostAt) * .001f;
                float roll = piece.settled ? pi * .5f : piece.spin * seconds;
                auto bodyPart = shift(xyz(piece.pos, piece.y)) * rotateY(piece.yaw) * rotateZ(roll);
                bodyPart.x = bodyPart.x * scale;
                bodyPart.z = bodyPart.z * scale;
                bodyPart.y = bodyPart.y * (.346f * scale);
                bodyPart.t = bodyPart.t - bodyPart.y * .36f;
                pose[id * NumJoints + cuff] = pack(bodyPart);
            }
        }
        put(q < 0 ? ElbowL : ElbowR, link(elbow, fist));
        if (hero && (q > 0 || draw > .35f || attack > .48f || guard > .48f)) {
            Transform grip = sword;
            grip.t = fist;
            put(q < 0 ? HandL : HandR, grip);
        } else
            put(q < 0 ? HandL : HandR, shift(fist) * rotateZ(q < 0 ? -.63f : -.21f));
    }
}

void Scene::update(const Arena& g, const View& v) {
    float t = v.title ? v.time : g.now * .001f;
    float heat = float(g.heat) / Arena::heatMax;
    heatColor = mix({1, .22f, .035f}, {.79f, .937f, 1}, ease(heat));
    camera = {};
    V3 aim = xyz(forward(v.yaw), 0);
    V3 right = cross(Y, aim);
    V3 base = xyz(g.hero.pos, 0);
    if (v.title) {
        V3 target = xyz(g.foe.pos, 1.08f);
        float pan = sin(t * .30f) * .24f;
        camera.pos = target + V3{-1.18f + pan, .09f, -3.29f};
        camera.fov = .768f;
        camera.orient(target + V3{-1.20f, .105f, 0});
    } else {
        const auto& player = g.hero;
        float stride = unit(player.velocity.len() * .23f);
        float dash = player.state == Move::Dash ? sinf(pi * player.progress(g.now)) : 0;
        float fall = player.state == Move::Dead ? ease(player.progress(g.now)) : 0;
        float height =
            1.585f + .004f * sinf(t * 3.f) + .012f * stride * sinf(t * 12) - .12f * dash - .72f * fall;
        camera.pos = base + Y * height + aim * .069f;
        camera.fov = 1.096f + .05f * dash;
        float pitch = v.pitch + .16f * fall;
        camera.orient(camera.pos + aim * cosf(pitch) + Y * sinf(pitch));
    }
    if (!v.title && g.now - g.clashAt < 110) {
        float k = .013f * (1 - ease(float(g.now - g.clashAt) / 110.f));
        camera.pos += right * (k * sinf(t * 135.f)) + Y * (k * cosf(t * 89.f));
    }
    for (auto& b : pose)
        b = pack(shift({0, -60, 0}));
    if (!v.title)
        animate(g, g.hero, 0, t);
    animate(g, g.foe, g.index() + 1, t);
    if (v.title)
        blade = bladeTip = {0, -15, 0};
    flash = {};
    flashPower = 0;
    if (!g.sparks.empty()) {
        int count = std::min(16, int(g.sparks.size()));
        for (int i = 1; i <= count; ++i) {
            auto& p = g.sparks[g.sparks.size() - i];
            flash += xyz(p.pos, p.y) * (1.f / count);
            flashPower += float(p.life) / p.total / count;
        }
        flashPower *= flashPower;
    }
    effects(g, v);
}

void Scene::effects(const Arena& g, const View& v) {
    fx.clear();
    auto quad = [&](V3 a, V3 b, V3 c, V3 d, V3 col, float alpha, float type) {
        auto push = [&](V3 pos, float u, float y) { fx.push_back({pos, type, col, alpha, u, y}); };
        push(a, 0, 0);
        push(b, 1, 0);
        push(c, 1, 1);
        push(a, 0, 0);
        push(c, 1, 1);
        push(d, 0, 1);
    };
    auto line = [&](V3 a, V3 b, float w, V3 rgb, float alpha, float type) {
        V3 side = cross(b - a, camera.look).normal() * w;
        quad(a - side, a + side, b + side, b - side, rgb, alpha, type);
    };
    uint32_t seed = 48247;
    auto rnd = [&]() {
        seed = 1664525u * seed + 1013904223u;
        return (seed >> 8) / 16777216.f;
    };
    float t = v.title ? v.time : g.now * .001f;
    for (int i = 0; i < 3450; ++i) {
        float x = rnd() * 26 - 13, z = rnd() * 26 - 13, y = rnd() * 12;
        float speed = rnd() * 3 + 10;
        y -= t * speed;
        y -= 12 * floorf(y / 12);
        V3 p = {x - .114f * y, y, z};
        float k = .45f + .55f * rnd();
        line(p, p + V3{.023f, -.202f, .001f} * k, .0034f * k, {.35f, .55f, .71f}, .24f * k, 0);
        if (y < .96f)
            line({p.x, .016f, z}, {p.x + .032f, .018f, z}, .009f, {.4f, .55f, .68f}, .38f * k, 0);
    }
    for (const Spark& p : g.sparks) {
        float k = unit(float(p.life) / p.total);
        V3 a = xyz(p.pos, p.y);
        V3 vel = xyz(p.vel, p.vy);
        float radius = std::min(.0035f, .0016f * (a - camera.pos).length());
        line(a - vel * .013f, a, radius, {7, 1.55f, .12f}, k, 1);
        line(a - vel * .003f, a, radius * 1.14f, {9, 5, 1.5f}, k, 1);
    }
    float age = float(g.now - g.cutAt);
    if (age >= 0 && age < (g.drawTrail ? 340 : 206)) {
        float a = g.trailDir * pi / 4.f;
        V3 dir = xyz(forward(g.trailYaw), 0), side = cross(Y, dir);
        V3 radial = side * sinf(a) + Y * cosf(a);
        V3 pivot = xyz(g.trailOrigin, 1.238f) + dir * .52f;
        float limit = unit(age / 95.f);
        for (int i = 0; i < 32; ++i) {
            float u = i / 32.f, vv = (i + 1) / 32.f;
            auto at = [&](float v0, float offset) {
                float arc = v0 * limit * 2.92f + .1f;
                return pivot +
                       (radial * cosf(arc) + dir * sinf(arc)) * (offset + (g.drawTrail ? .51f : 0.f));
            };
            float f = (1 - ease(age / (g.drawTrail ? 340 : 206))) * (.23f + .77f * u);
            quad(at(u, 1.23f), at(u, 1.81f), at(vv, 1.81f), at(vv, 1.23f),
                 heatColor * (g.drawTrail ? 4.f : 2.1f), f * .71f, g.drawTrail ? 3.f : 2.f);
        }
    }
    if (g.hero.state == Move::Dash) {
        V3 dir = xyz(g.dashVector, 0);
        for (int i = 0; i < 26; ++i) {
            auto p = xyz(g.hero.pos, .14f + rnd() * 1.60f) + camera.right * (rnd() - .5f);
            line(p - dir * (.45f + rnd() * 1.3f), p, .008f, {.19f, 1.27f, 1.56f}, .45f, 3);
        }
    }
}
} // namespace ks
