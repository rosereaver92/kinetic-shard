#include "combat.hpp"
#include <iostream>
#include <iomanip>
#include <cstdlib>
#include <bit>
#include <string>

using namespace ks;
static int checks = 0, failures = 0;
#define EXPECT(condition)                                                                                  \
    do {                                                                                                   \
        ++checks;                                                                                          \
        if (!(condition)) {                                                                                \
            ++failures;                                                                                    \
            std::cerr << "FAIL line " << __LINE__ << ": " << #condition << "\n";                           \
        }                                                                                                  \
    } while (false)

static Arena duel(int angle, int window, int kind = 0) {
    Arena g(kind);
    g.hero.pos = {0, 0};
    g.foe.pos = {0, 1.9f};
    g.foe.set(Move::Windup, -1, window + 1);
    g.foe.sector = angle;
    g.targetAxis = {0, -1};
    g.nextAttack = 20000;
    return g;
}

static void run(Arena& g, int ms, Input in = {}) {
    for (int i = 0; i < ms; ++i) {
        g.tick(in);
        in.clearEdges();
    }
}

static void matrix() {
    for (int a = 0; a < 8; ++a) {
        V2 v = forward(tau * a / 8.f);
        EXPECT(Arena::sectorFor(v.x, v.z) == a);
        for (int d = 0; d < 8; ++d) {
            auto g = duel(a, 119);
            Input in{};
            in.sector = d;
            in.guard = true;
            run(g, 120, in);
            EXPECT((g.stats.parries == 1) == (a == d));
            EXPECT((g.hero.hp == 100) == (a == d));
            EXPECT(g.foe.hp == g.foe.maxHp);
            if (a == d) {
                EXPECT(g.freeze == 45);
                EXPECT(g.foe.posture == 39);
                EXPECT(g.sparks.size() == 88);
                int t = g.now;
                auto pos = g.sparks.front().pos;
                run(g, 45);
                EXPECT(g.now == t && g.freeze == 0 && g.sparks.front().pos.x == pos.x);
                run(g, 1);
                EXPECT(g.now == t + 1 && g.sparks.front().pos.x != pos.x);
                run(g, 670);
                EXPECT(g.sparks.empty());
            }
        }
    }
    for (int age : {0, 1, 118, 119, 120, 121, 350}) {
        auto g = duel(4, age);
        Input guard{};
        guard.sector = 4;
        guard.guard = true;
        run(g, age + 1, guard);
        EXPECT(g.stats.parries == (age < 120 ? 1 : 0));
        EXPECT(g.stats.blocks == (age < 120 ? 0 : 1));
        EXPECT(g.hero.hp == 100);
    }
    auto behind = duel(0, 40);
    auto tapped = duel(6, 119);
    Input quick{};
    quick.sector = 6;
    quick.guardEdge = true;
    run(tapped, 120, quick);
    EXPECT(tapped.stats.parries == 1 && tapped.guardAcceptedAt == 1 && tapped.heat == 24200);
    auto expired = duel(6, 120);
    run(expired, 121, quick);
    EXPECT(expired.stats.parries == 0 && expired.hero.hp < 100);
    Input b{};
    b.guard = true;
    b.yaw = pi;
    run(behind, 41, b);
    EXPECT(behind.hero.hp < 100 && behind.stats.parries == 0);
    auto held = duel(2, 170);
    Input h{};
    h.guard = true;
    h.sector = 2;
    run(held, 105, h);
    run(held, 4);
    run(held, 62, h);
    EXPECT(held.stats.parries == 0 && held.stats.blocks == 1);
    auto change = duel(2, 85);
    h.sector = 0;
    run(change, 65, h);
    h.sector = 2;
    run(change, 21, h);
    EXPECT(change.stats.blocks == 1 && change.stats.parries == 0);
    auto dive = duel(2, 150, 1);
    dive.air = true;
    run(dive, 151, h);
    EXPECT(dive.hero.state == Move::Stun && dive.hero.hp == 100);
    auto chain = duel(2, 45);
    run(chain, 46, h);
    int heat = chain.heat;
    run(chain, 350);
    chain.foe.set(Move::Windup, chain.now, 55);
    chain.foe.sector = 2;
    run(chain, 56, h);
    EXPECT(chain.chain == 2 && chain.heat > heat * 1.9f && chain.foe.posture > 78);
}

static void movement() {
    for (int ms : {0, 1, 149, 150, 151, 204, 205}) {
        Arena g;
        g.nextAttack = 5000;
        Input dash{};
        dash.move = {1, 0};
        dash.dash = true;
        g.tick(dash);
        EXPECT(g.invulnerable());
        g.now = ms;
        EXPECT(g.invulnerable() == (ms < 150));
    }
    auto buffered = duel(1, 10);
    Input b{};
    b.sector = 1;
    b.guard = true;
    run(buffered, 11, b);
    b.guard = false;
    b.dash = true;
    run(buffered, 45, b);
    EXPECT(buffered.hero.state != Move::Dash);
    run(buffered, 1);
    EXPECT(buffered.hero.state == Move::Dash && buffered.hero.pos.z < 0);
    auto expire = duel(2, 5000);
    expire.hero.set(Move::Stun, 0, 195);
    run(expire, 196, b);
    EXPECT(expire.hero.state == Move::Idle);
    for (int s : {-1, 1}) {
        auto g = duel(0, 80, 2);
        g.crush = true;
        g.dodgeSign = 1;
        b.move = {float(s), 0};
        run(g, 81, b);
        EXPECT(g.hero.hp == 100 && g.stats.dodges == 1);
        EXPECT((g.openingEnd > g.now) == (s == 1));
        EXPECT(g.flankEarned == (s == 1));
    }
    auto cleave = duel(0, 45, 2);
    cleave.crush = true;
    Input guard{};
    guard.guard = true;
    run(cleave, 46, guard);
    EXPECT(cleave.hero.hp < 100 && cleave.stats.parries == 0);
    auto miss = duel(0, 25);
    miss.foe.pos = {0, 7};
    run(miss, 330);
    EXPECT(miss.hero.hp == 100);
    for (int age : {149, 150}) {
        auto g = duel(0, age, 2);
        g.crush = true;
        g.dodgeSign = 1;
        g.hero.pos = {-1, 0};
        g.foe.pos = {0, 1.9f};
        b.move = {1, 0};
        run(g, age + 1, b);
        EXPECT((g.flankEarned) == (age == 149));
        EXPECT((g.hero.hp == 100) == (age == 149));
    }
}

static void thermal() {
    auto g = duel(2, 5000, 2);
    EXPECT(g.kelvin() == 2000);
    Input warm{};
    warm.guard = true;
    run(g, 1799, warm);
    EXPECT(!g.overclock());
    run(g, 1, warm);
    EXPECT(g.overclock());
    run(g, 720, warm);
    EXPECT(g.kelvin() == 6500 && g.heat == 100000);
    run(g, 50);
    EXPECT(g.kelvin() < 6500);
    Input attack{};
    attack.attack = true;
    run(g, 185, attack);
    EXPECT(g.foe.armor == 1 && g.stats.breaks == 1 && g.foe.hp < g.foe.maxHp);
    EXPECT(g.armorPieces[0].lostAt >= 0 && g.armorPieces[1].lostAt < 0);
    auto anchor = g.armorPieces[0].pos;
    run(g, 1);
    EXPECT((g.armorPieces[0].pos - anchor).len2() == 0);
    run(g, 2300);
    EXPECT(g.armorPieces[0].settled && g.armorPieces[0].y >= .14f);
    for (bool flanked : {true, false}) {
        auto h = duel(3, 4000, 2);
        h.foe.armor = 1;
        h.heat = Arena::heatMax;
        h.flankEarned = flanked;
        run(h, 185, attack);
        EXPECT((h.foe.armor == 0) == flanked);
        EXPECT((h.armorPieces[1].lostAt >= 0) == flanked);
        EXPECT((h.foe.hp < h.foe.maxHp) == flanked);
    }
    auto armor = duel(2, 5000, 2);
    run(armor, 200, attack);
    EXPECT(armor.foe.hp == armor.foe.maxHp && armor.foe.armor == 2);
    for (int duration : {549, 550, 900}) {
        auto iaido = duel(5, 4000, 1);
        Input draw{};
        draw.draw = true;
        run(iaido, duration, draw);
        run(iaido, 220);
        EXPECT((iaido.stats.draws == 1) == (duration >= 550));
        EXPECT((iaido.foe.armor == 0) == (duration >= 550));
        EXPECT(iaido.stats.hits == 1);
        EXPECT(iaido.drawTrail == (duration >= 550));
    }
    auto reads = duel(2, 5000);
    reads.nextAttack = 10000;
    reads.foe.set(Move::Recover, 0, 1100);
    for (int i = 0; i < 3; i++) {
        attack.yaw = (reads.foe.pos - reads.hero.pos).yaw();
        run(reads, 600, attack);
    }
    EXPECT(reads.stats.feints == 1);
    auto mirror = duel(2, 5000);
    mirror.foe.set(Move::Idle, 0);
    Input x{};
    x.sector = 3;
    run(mirror, 218, x);
    EXPECT(mirror.foe.sector == 3);
}

static uint64_t hash(uint64_t h, uint32_t v) {
    return (h ^ v) * 1099511628211ULL;
}

static uint64_t replay(int hz) {
    Arena g(1);
    uint64_t h = 1469598103934665603ULL;
    int tick = 0;
    for (int frame = 1; tick < 8000; ++frame) {
        int until = std::min(8000, int(1000LL * frame / hz));
        while (tick < until) {
            Input in{};
            in.yaw = (g.foe.pos - g.hero.pos).yaw();
            in.sector = (tick / 307) % 8;
            in.guard = tick % 1550 < 210;
            in.dash = tick % 1991 == 968;
            in.attack = tick % 720 == 340;
            in.move = {float((tick / 700) % 3 - 1), .6f};
            g.tick(in);
            ++tick;
            h = hash(h, g.hero.hp);
            h = hash(h, g.foe.hp);
            h = hash(h, g.heat);
            h = hash(h, g.now);
            h = hash(h, std::bit_cast<uint32_t>(g.hero.pos.x));
            h = hash(h, std::bit_cast<uint32_t>(g.foe.pos.z));
            h = hash(h, int(g.foe.state));
            h = hash(h, int(g.hero.state));
            h = hash(h, uint32_t(g.sparks.size()));
        }
    }
    EXPECT(g.stats.wallRuns > 0);
    std::cout << hz << " Hz replay " << std::hex << h << std::dec << "\n";
    return h;
}

// Test driver using only information visible in the duel. Never edits health or AI.
static void finish() {
    Arena g;
    for (int round = 0; round < 3; ++round) {
        bool sawWall = false, sawDive = false, sawHeavy = false;
        for (int step = 0; step < 85000 && g.phase == Phase::Duel; ++step) {
            Input in{};
            in.yaw = (g.foe.pos - g.hero.pos).yaw();
            in.sector = (g.stats.hits * 3 + 1) % 8;
            sawWall |= g.foe.state == Move::RunWall;
            sawDive |= g.foe.state == Move::Dive;
            sawHeavy |= g.crush;
            if (g.foe.state == Move::RunWall)
                in.guard = true;
            else if (g.threatened()) {
                in.sector = g.foe.sector;
                int t = g.impactIn();
                if (g.crush && t <= 78 && t > 65) {
                    in.dash = true;
                    in.move.x = float(g.dodgeSign);
                } else if (!g.crush)
                    in.guard = t < 75 || t > 260;
                else
                    in.guard = t > 200;
            } else if (g.hero.state == Move::Draw)
                in.draw = g.hero.age(g.now) < 566;
            else if (g.distance() > 2.24f) {
                in.move.z = 1;
                in.guard = g.distance() < 3.35f;
            } else if (g.hero.free()) {
                if (g.foe.armor > 0 && !g.overclock() && g.now >= g.openingEnd && round == 2)
                    in.guard = true;
                else if (g.foe.armor > 0 && !g.overclock())
                    in.draw = true;
                else if (g.foe.state != Move::Idle || g.now + 405 < g.nextAttack)
                    in.attack = true;
            }
            g.tick(in);
        }
        std::cout << names[round] << " " << g.wall << " ms, HP " << g.hero.hp << " / enemy " << g.foe.hp
                  << ", armor left " << g.foe.armor << ", parries " << g.stats.parries << ", dodges "
                  << g.stats.dodges << "\n";
        EXPECT(g.foe.hp == 0 && g.hero.hp > 0);
        EXPECT(g.phase == (round == 2 ? Phase::Won : Phase::Cleared));
        if (round == 1)
            EXPECT(sawWall && sawDive);
        if (round == 2)
            EXPECT(sawHeavy && g.foe.armor == 0 && g.stats.dodges > 0);
        if (round < 2) {
            EXPECT(!g.advanceRound());
            run(g, 650);
            EXPECT(g.advanceRound());
        }
    }
    Arena fail;
    run(fail, 28000);
    EXPECT(fail.phase == Phase::Lost && fail.hero.hp == 0 && fail.foe.hp == fail.foe.maxHp);
}

int main() {
    matrix();
    movement();
    thermal();
    finish();
    auto reference = replay(30);
    for (int hz : {60, 90, 120, 144, 165, 240, 360})
        EXPECT(replay(hz) == reference);
    std::cout << checks << " checks; " << failures << " failures\n";
    return failures ? 1 : 0;
}
