#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <string_view>
#include <utility>
#include <vector>

namespace ks {
constexpr float pi = std::numbers::pi_v<float>;
constexpr float tau = pi * 2;

inline float unit(float x) {
    return std::clamp(x, 0.f, 1.f);
}

inline float ease(float x) {
    x = unit(x);
    return x * x * (3 - 2 * x);
}

inline float mix(float a, float b, float t) {
    return a + (b - a) * t;
}

inline float wrap(float x) {
    return std::remainder(x, tau);
}

struct V2 {
    float x = 0, z = 0;

    V2 operator+(V2 v) const { return {x + v.x, z + v.z}; }

    V2 operator-(V2 v) const { return {x - v.x, z - v.z}; }

    V2 operator*(float s) const { return {x * s, z * s}; }

    V2 operator-() const { return {-x, -z}; }

    void operator+=(V2 v) {
        x += v.x;
        z += v.z;
    }

    float len2() const { return x * x + z * z; }

    float len() const { return std::sqrt(len2()); }

    V2 normal() const {
        float n = len();
        return n > 1.e-6f ? (*this) * (1 / n) : V2{};
    }

    V2 right() const { return {z, -x}; }

    float yaw() const { return std::atan2(x, z); }
};

inline V2 forward(float a) {
    return {std::sin(a), std::cos(a)};
}

inline float dot(V2 a, V2 b) {
    return a.x * b.x + a.z * b.z;
}

inline V2 mix(V2 a, V2 b, float t) {
    return a + (b - a) * t;
}

constexpr float wallX = 7.6f, wallZ = 8.3f;

inline void contain(V2& v) {
    v.x = std::clamp(v.x, -wallX, wallX);
    v.z = std::clamp(v.z, -wallZ, wallZ);
}
enum class Enemy : int { Ronin, Mantis, Heavy };
enum class Move : uint8_t { Idle, Guard, Draw, Windup, Cut, Recover, Stun, Dash, RunWall, Dive, Dead };
enum class Phase : uint8_t { Duel, Cleared, Lost, Won };
enum class Cue : uint8_t {
    Swing,
    Parry,
    Block,
    Hit,
    Shatter,
    Dodge,
    Dash,
    Charge,
    Tell,
    Counter,
    Sank,
    Death,
    Ready
};
inline constexpr const char* names[] = {"RONIN ENFORCER", "MANTIS INTERCEPTOR", "HEAVY JUGGERNAUT"};
inline constexpr const char* sectors[] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};

struct Input {
    V2 move{}; // relative to the camera, right and forward
    float yaw = 0;
    int sector = 0; // clockwise, north is zero
    bool guard = false, draw = false;
    bool attack = false, dash = false; // edge events
    bool guardEdge = false, drawEdge = false;

    void clearEdges() { attack = dash = guardEdge = drawEdge = false; }
};

struct Actor {
    V2 pos{}, velocity{};
    float yaw = 0, y = 0;
    int hp = 100, maxHp = 100, posture = 0, armor = 0;
    int sector = 0;
    Move state = Move::Idle;
    int began = 0, duration = 0;
    int lastImpact = -10000, lastPosture = -10000;
    bool connected = false, charged = false;

    bool free() const { return state == Move::Idle || state == Move::Guard; }

    int age(int t) const { return t - began; }

    int left(int t) const { return began + duration - t; }

    float progress(int t) const { return duration > 0 ? unit(float(age(t)) / float(duration)) : 0; }

    void set(Move m, int time, int len = 0) {
        state = m;
        began = time;
        duration = len;
        connected = false;
    }

    void strain(int amount, int t) {
        posture = std::min(posture + amount, 100);
        lastPosture = t;
    }
};

struct Strike {
    Cue type;
    int time;
    V2 position;
    float height;
    bool fromEnemy;
};

struct Spark {
    V2 pos, vel;
    float y, vy;
    int life, total;
};

struct ArmorPiece {
    V2 pos{}, velocity{};
    float y = 0, vy = 0, yaw = 0, spin = 0;
    int lostAt = -1;
    bool settled = false;
};

struct Stats {
    int parries = 0, hits = 0, draws = 0, breaks = 0, dodges = 0, blocks = 0, feints = 0, wallRuns = 0,
        damage = 0;
};

struct Buffer {
    int until = -1, sector = 0;
    V2 dir{};

    void push(int t, int s, V2 d = {}) {
        until = t + 165;
        sector = s;
        dir = d;
    }

    bool pending(int t) const { return t < until; }

    void clear() { until = -1; }
};

// All decisions use integers in milliseconds. wall advances through hit-stop,
// now advances only on unfrozen simulation steps. Intervals are [start,end).
class Arena {
public:
    static constexpr int parryMs = 120, freezeMs = 45, dashMs = 150, drawMs = 550;
    static constexpr int heatMax = 100000, hot = 72000;
    Actor hero, foe;
    Enemy kind = Enemy::Ronin;
    Phase phase = Phase::Duel;
    int wall = 0, now = 0, freeze = 0, endAt = 0;
    int heat = 0, chain = 0, lastParry = -9999, guardAt = -9999, guardDir = 0, guardReady = 0,
        dashReady = 0;
    int guardAcceptedAt = -9999;
    bool flankEarned = false;
    std::array<ArmorPiece, 2> armorPieces{};
    int nextAttack = 0, combo = 0, repeat = 0, lastSector = -1, lastSwing = -9999, turn = 0;
    int clashAt = -9999, noticeAt = -9999, cutAt = -9999, brokenAt = -9999, hitAt = -9999;
    int bindAt = -9999;
    V2 bindPoint{};
    float bindHeight = 1.3f;
    int dodgeSign = 0, openingEnd = -1, trailDir = 0;
    float trailYaw = 0;
    bool punish = false, air = false, crush = false, drawTrail = false;
    V2 dashVector{}, takeoff{}, wallPoint{}, landing{}, targetAxis{}, trailOrigin{};
    uint32_t randomState = 0x5ba4a37u;
    std::string_view notice{};
    Stats stats{};
    std::vector<Strike> events;
    std::vector<Spark> sparks;
    explicit Arena(int round = 0);

    int index() const { return int(kind); }

    float kelvin() const { return 2000.f + 4500.f * float(heat) / heatMax; }

    bool overclock() const { return heat >= hot; }

    bool activeGuard() const {
        return hero.state == Move::Guard && hero.sector == guardDir && now >= guardAt &&
               now - guardAt < parryMs;
    }

    bool invulnerable() const {
        return hero.state == Move::Dash && hero.age(now) >= 0 && hero.age(now) < dashMs;
    }

    bool threatened() const {
        return foe.state == Move::Windup || foe.state == Move::Dive || foe.state == Move::Cut;
    }

    int impactIn() const { return threatened() ? (foe.state == Move::Cut ? 0 : foe.left(now)) : -1; }

    float distance() const { return (hero.pos - foe.pos).len(); }

    bool advanceRound();
    void tick(Input in);
    void clearControls();

    static bool matches(int guard, int attack) { return guard == attack && guard >= 0 && guard < 8; }

    static int sectorFor(float right, float up);

private:
    bool heldGuard = false, heldDraw = false;
    Buffer slashQ, dashQ, guardQ, drawQ;
    int mirrorAt = 0, mirrorSector = 0;
    float rand01();
    void emit(Cue type, V2 where, bool enemy = false, float height = 1.2f);
    void flash(std::string_view text);
    void shower(V2 p, float h, int n);
    void particles();
    void detachArmor();
    void player(const Input& in, V2 direction);
    void enemy();
    void tell(bool counter = false);
    void slash(bool charged, int dir);
    void playerContact();
    void enemyContact();
    void settle();
    void posture(Actor& a);
};
} // namespace ks
