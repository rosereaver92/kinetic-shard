// Browser boundary. Pointers returned here are byte offsets into WASM memory.
// JavaScript reacquires all views after an allocation or scene update.
#include "scene.hpp"
#include "drill.hpp"
using namespace ks;

namespace {
Arena arena;
View view;
Scene scene;
ParryDrill drill;
std::string message;
int direction = 2;
uint32_t soundBits = 0;

void track() {
    view.yaw = (arena.foe.pos - arena.hero.pos).yaw();
    const float center = arena.kind == Enemy::Heavy ? 1.48f : 1.215f;
    view.pitch = std::clamp(std::atan2(arena.foe.y + center - 1.585f,
                                      std::max(1.33f,arena.distance())), -.61f,.93f);
}
void fresh(int round) {
    arena = Arena(round);
    view = {};
    direction = 2;
    soundBits = 0;
    drill.next();
    track();
}
}

#define API(name) extern "C" __attribute__((export_name(#name)))
API(start) void start(int round, int practice) {
    drill = {};
    drill.enabled = practice != 0;
    fresh(practice ? 0 : round);
}
API(release) void release() { arena.clearControls(); }
API(nextRound) int nextRound() {
    if (!arena.advanceRound()) return 0;
    soundBits = 0;
    direction = 2;
    track();
    return 1;
}
API(step) void step(int count, float x, float z, int sector, int bits, int assist,
                    int lock, float yaw, float pitch) {
    view.locked = lock;
    view.yaw = yaw;
    view.pitch = pitch;
    for (int i = 0; i < count; ++i) {
        if (drill.enabled && drill.finished(arena)) fresh(0);
        if (lock) track();
        direction = assist && arena.threatened() && !arena.crush ? arena.foe.sector : sector;
        Input input{{x,z}, view.yaw, direction, bool(bits&1), bool(bits&2),
                    bool(bits&4), bool(bits&8), bool(bits&16), bool(bits&32)};
        if (drill.enabled) {
            input.move = {};
            input.attack = input.dash = input.draw = input.drawEdge = false;
            drill.before(arena, input);
        }
        arena.tick(input);
        if (drill.enabled) drill.after(arena);
        for (const auto& e:arena.events) soundBits |= 1u << unsigned(e.type);
        arena.events.clear();
        bits &= 3;
    }
}
API(sounds) uint32_t sounds() { return std::exchange(soundBits,0u); }
API(state) const float* state() {
    auto &a = arena;
    auto &p = a.hero;
    auto &e = a.foe;
    static std::array<float, 42> out;
    out = {
        float(a.index()),float(a.phase),float(p.hp),float(e.hp),float(e.maxHp),float(e.armor),
        float(p.posture),float(e.posture),float(a.heat)/Arena::heatMax,float(direction),
        float(e.sector),float(a.impactIn()),float(a.crush ? a.dodgeSign : 0),float(e.duration),
        float(p.state),float(p.state==Move::Draw ? p.age(a.now) : 0),float(a.activeGuard()),
        float(a.now),float(a.wall),float(a.freeze),float(a.now-a.endAt),float(a.now-a.hitAt),
        float(a.now-a.clashAt),float(a.dashReady-a.now),float(a.stats.parries),float(a.stats.dodges),
        float(a.stats.breaks),float(drill.parries),float(drill.attempts),view.yaw,view.pitch,
        e.pos.x,e.pos.z,a.distance(),float(a.now-a.noticeAt),float(a.guardReady-a.now),
        float(drill.strike),float(a.stats.draws),float(a.stats.hits),float(a.stats.damage),
        float(e.state),float(a.openingEnd-a.now)
    };
    return out.data();
}
API(notice) const char* notice() {
    message = drill.enabled ? drill.feedback() : std::string(arena.notice);
    return message.c_str();
}
API(layout) const uint32_t* layout() {
    static_assert(sizeof(Bone)==64 && sizeof(Camera)==52 && sizeof(FxVertex)==40);
    static const uint32_t info[] = {
        uintptr_t(scene.city.vertices.data()),uint32_t(scene.city.vertices.size()),
        uintptr_t(scene.characters.vertices.data()),uint32_t(scene.characters.vertices.size()),
        scene.vertexOffset[1],scene.vertexOffset[2],scene.vertexOffset[3],scene.vertexOffset[4],
        uintptr_t(scene.pose.data()),uintptr_t(&scene.camera)
    };
    return info;
}
API(frame) const uint32_t* frame(int title, float seconds, float aspect) {
    view.title = title;
    view.time = seconds;
    scene.update(arena,view);
    auto& c = scene.camera;
    if (aspect < 1.22f) {
        if (title) {
            c.pos.x = arena.foe.pos.x - .32f;
            c.pos.y = 1.25f;
            c.orient(xyz(arena.foe.pos,1.22f));
        } else c.fov = std::min(1.67f,c.fov + (1.22f-aspect)*.85f);
    }
    static uint32_t data[3];
    static float lights[13];
    std::array<V3,4> points{scene.heatColor,scene.blade,scene.bladeTip,scene.flash};
    for (int i=0; i<4; ++i) {
        lights[3*i] = points[i].x;
        lights[3*i+1] = points[i].y;
        lights[3*i+2] = points[i].z;
    }
    lights[12]=scene.flashPower;
    data[0]=uintptr_t(scene.fx.data());
    data[1]=scene.fx.size();
    data[2]=uintptr_t(lights);
    return data;
}
