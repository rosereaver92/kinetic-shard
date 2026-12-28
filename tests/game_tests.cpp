#include "game.hpp"
#include <iostream>

using namespace ks;
static int checks = 0, failures = 0;
#define EXPECT(c)                                                                                          \
    do {                                                                                                   \
        ++checks;                                                                                          \
        if (!(c)) {                                                                                        \
            ++failures;                                                                                    \
            std::cerr << "FAIL line " << __LINE__ << ": " << #c << "\n";                                   \
        }                                                                                                  \
    } while (false)

int main() {
    QueuePolicy policy;
    bool early = false;
    for (int i = 0; i < 100; ++i)
        early |= policy.observe(8, 1, 1);
    for (int i = 0; i < 100; ++i)
        early |= policy.observe(i % 30 == 0 ? 4 : .1, .002, .07);
    EXPECT(!early);
    bool switched = false;
    for (int i = 0; i < 4; ++i)
        switched |= policy.observe(5, .01, .05);
    EXPECT(switched);
    EXPECT(!policy.observe(5, .01, .05));
    Game game;
    game.hidden = true;
    game.view.title = true;
    HINSTANCE inst = GetModuleHandleW(nullptr);
    WNDCLASSW cls{};
    cls.hInstance = inst;
    cls.lpfnWndProc = WindowProc;
    cls.lpszClassName = L"KineticShard.InputHarness";
    if (!RegisterClass(&cls))
        return 2;
    HWND h = CreateWindowEx(0, cls.lpszClassName, L"KS local input tests", WS_POPUP, 0, 0, 1920, 1080,
                            nullptr, nullptr, inst, &game);
    if (!h)
        return 2;
    game.window = h;
    auto down = [&](int k) { SendMessage(h, WM_KEYDOWN, k, 0); };
    auto up = [&](int k) { SendMessage(h, WM_KEYUP, k, 0); };
    auto key = [&](int k) {
        down(k);
        up(k);
    };
    auto step = [&](int ms) {
        for (int i = 0; i < ms; ++i)
            game.simulate();
    };
    key(VK_DOWN);
    key(VK_RETURN);
    EXPECT(game.overlay.screen == Screen::Help);
    key(VK_ESCAPE);
    EXPECT(game.overlay.screen == Screen::Title);
    SendMessage(h, WM_LBUTTONDOWN, 0, MAKELPARAM(213, 677));
    SendMessage(h, WM_LBUTTONUP, 0, 0);
    EXPECT(game.overlay.screen == Screen::Fight && !game.view.title);
    Scene scene;
    step(1);
    scene.update(game.arena, game.view);
    EXPECT(scene.camera.pos.y > 1.55f && scene.camera.pos.y < 1.62f);
    auto eye = scene.camera.pos;
    for (unsigned i = 0; i < 4; ++i) {
        auto start = scene.vertexOffset[i], end = scene.vertexOffset[i + 1];
        EXPECT(start < end && start % 3 == 0 && end % 3 == 0);
        bool valid = true;
        for (unsigned j = start; j < end; ++j)
            valid &= scene.characters.vertices[j].bone / NumJoints == i;
        EXPECT(valid);
    }
    key('V');
    scene.update(game.arena, game.view);
    EXPECT((eye - scene.camera.pos).length() < .0001f);
    for (int dir = 0; dir < 8; ++dir) {
        key('1' + dir);
        step(1);
        EXPECT(game.overlay.direction == dir);
        auto v = forward(dir * pi / 4);
        game.mouse(int(v.x * 56), int(-v.z * 56));
        step(1);
        EXPECT(game.overlay.direction == dir);
    }
    key(VK_NUMPAD9);
    step(1);
    EXPECT(game.overlay.direction == 1);
    SendMessage(h, WM_MOUSEWHEEL, MAKEWPARAM(0, WHEEL_DELTA), 0);
    step(1);
    EXPECT(game.overlay.direction == 2);
    SendMessage(h, WM_RBUTTONDOWN, 0, 0);
    step(119);
    EXPECT(game.arena.activeGuard());
    step(1);
    EXPECT(!game.arena.activeGuard());
    SendMessage(h, WM_RBUTTONUP, 0, 0);
    step(1);
    EXPECT(game.arena.hero.state == Move::Idle);
    key('F');
    step(1);
    scene.update(game.arena, game.view);
    EXPECT(!game.view.locked && scene.camera.look.z < -.94f);
    key(VK_TAB);
    step(1);
    EXPECT(game.view.locked);
    key(VK_TAB);
    game.mouse(0, -320);
    step(2);
    scene.update(game.arena, game.view);
    EXPECT(scene.camera.look.y > .4f && dot(scene.blade - scene.camera.pos, scene.camera.look) > .42f);
    key('R');
    step(1);
    EXPECT(game.view.locked && !game.view.title);
    down('W');
    step(110);
    up('W');
    EXPECT(game.arena.hero.pos.z > -1.61f);
    down('D');
    key(VK_SPACE);
    step(1);
    EXPECT(game.arena.invulnerable() && game.arena.hero.pos.x > 0);
    up('D');
    step(210);
    EXPECT(!game.arena.invulnerable());
    key('R');
    game.overlay.latency = true;
    SendMessage(h, WM_RBUTTONDOWN, 0, 0);
    SendMessage(h, WM_RBUTTONUP, 0, 0);
    step(1);
    EXPECT(game.overlay.flash && game.arena.activeGuard());
    step(59);
    EXPECT(game.overlay.flash);
    step(1);
    EXPECT(!game.overlay.flash && game.arena.activeGuard());
    game.overlay.latency = false;
    key('R');
    down('Q');
    step(550);
    up('Q');
    step(1);
    EXPECT(game.arena.stats.draws == 1);
    key(VK_ESCAPE);
    int saved = game.arena.now;
    step(100);
    EXPECT(game.overlay.screen == Screen::Paused && game.arena.now == saved);
    key(VK_F1);
    EXPECT(game.overlay.screen == Screen::Help);
    key(VK_RETURN);
    EXPECT(game.overlay.screen == Screen::Paused);
    key(VK_ESCAPE);
    EXPECT(game.overlay.screen == Screen::Fight);
    key('R');
    key('T');
    step(865);
    EXPECT(game.overlay.assist && game.overlay.direction == game.arena.foe.sector);
    step(660);
    down('K');
    step(100);
    up('K');
    EXPECT(game.arena.stats.parries == 1);
    key('R');
    SendMessage(h, WM_LBUTTONDOWN, 0, 0);
    step(1);
    EXPECT(game.arena.hero.state == Move::Windup && game.overlay.flash);
    SendMessage(h, WM_LBUTTONUP, 0, 0);
    step(1);
    EXPECT(!game.overlay.flash);
    step(30000);
    EXPECT(game.arena.phase == Phase::Lost);
    key(VK_RETURN);
    EXPECT(game.arena.phase == Phase::Duel && game.arena.hero.hp == 100);
    key(VK_F2);
    EXPECT(game.overlay.stats);
    key('M');
    EXPECT(game.overlay.mute);
    key(VK_ESCAPE);
    key(VK_UP);
    key(VK_RETURN);
    EXPECT(game.overlay.screen == Screen::Title);
    game.overlay.assist = false;
    key(VK_F3);
    EXPECT(game.overlay.screen == Screen::Fight && game.overlay.drill.enabled);
    key('F');
    key(VK_TAB);
    key('J');
    key('Q');
    key(VK_SPACE);
    down('A');
    step(50);
    up('A');
    EXPECT(game.view.locked && game.arena.hero.state == Move::Idle && game.arena.hero.pos.x == 0);
    auto approach = [&](int lead) {
        for (int i = 0; i < 2200 && game.arena.impactIn() != lead; ++i)
            game.simulate();
        return game.arena.impactIn() == lead;
    };
    auto nextTrial = [&]() {
        for (int i = 0; i < 1100 && game.overlay.drill.strike >= 0; ++i)
            game.simulate();
        return game.overlay.drill.strike < 0 && game.arena.wall == 1 && game.arena.hero.hp == 100;
    };
    game.overlay.latency = true;
    auto& drill = game.overlay.drill;
    int angles = 0;
    bool exact = true;
    for (int trial = 0; trial < 128; ++trial) {
        const int lead = trial % 3 == 0 ? 119 : trial % 3 == 1 ? 61 : 0;
        if (!approach(lead)) {
            exact = false;
            break;
        }
        angles |= 1 << game.arena.foe.sector;
        key('1' + game.arena.foe.sector);
        SendMessage(h, WM_RBUTTONDOWN, 0, 0);
        SendMessage(h, WM_RBUTTONUP, 0, 0);
        step(1);
        exact &= game.overlay.flash;
        step(lead);
        exact &= drill.success && drill.strike - drill.accepted == lead && drill.streak == trial + 1;
        exact &= drill.feedback() == "PARRY   /   " + std::to_string(lead) + " MS BEFORE IMPACT";
        step(60);
        exact &= !game.overlay.flash;
        exact &= nextTrial();
    }
    EXPECT(exact && angles == 255 && drill.parries == 128 && drill.attempts == 128);
    EXPECT(approach(120));
    key('1' + game.arena.foe.sector);
    key('K');
    step(121);
    EXPECT(!drill.success && drill.streak == 0 && drill.feedback().starts_with("EARLY"));
    EXPECT(nextTrial());
    EXPECT(approach(60));
    key('1' + (game.arena.foe.sector + 1) % 8);
    key('K');
    step(61);
    EXPECT(!drill.success && drill.feedback().starts_with("WRONG ANGLE"));
    EXPECT(nextTrial());
    EXPECT(approach(0));
    step(1);
    EXPECT(drill.feedback().starts_with("MISSED"));
    step(41);
    key('K');
    step(1);
    EXPECT(drill.feedback() == "LATE   /   42 MS AFTER IMPACT");
    EXPECT(drill.attempts == 131 && drill.parries == 128);
    std::cout << "First-person drill " << drill.parries << " parries, " << drill.attempts
              << " trials, angle mask " << angles << "\n";
    key(VK_ESCAPE);
    key(VK_UP);
    key(VK_RETURN);
    EXPECT(game.overlay.screen == Screen::Title && !game.overlay.drill.enabled);
    game.overlay.latency = false;
    key(VK_RETURN);
    EXPECT(game.overlay.screen == Screen::Fight);
    // Both the demo and the profiler use the live eye camera. Bound movement
    // against the root on every scripted simulation frame, including a dive,
    // the dashes and inter-round overlays. The menu has an opponent portrait.
    for (std::string name : {"bench", "film"}) {
        Game scripted;
        scripted.hidden = true;
        bool low = true, forwardOnly = true, valid = true;
        int rounds = 0, poses = 0;
        const int length = name == "film" ? 3120 : 2670;
        for (int i = 0; i < length; ++i) {
            scripted.showcase(i, length, name);
            if (name == "film" && i < 180)
                continue;
            auto& g = scripted.arena;
            scene.update(g, scripted.view);
            auto& eyePose = scene.camera;
            auto root = xyz(g.hero.pos, eyePose.pos.y);
            valid &= !scripted.view.title && scripted.overlay.screen == Screen::Fight;
            low &= (eyePose.pos - root).length() < .09f && eyePose.pos.y > 1.40f && eyePose.pos.y < 1.65f;
            forwardOnly &= dot(scene.blade - eyePose.pos, eyePose.look) > .055f;
            rounds |= 1 << g.index();
            ++poses;
            scripted.reset = false;
        }
        EXPECT(valid && low && forwardOnly);
        EXPECT(rounds == 7 && poses > 2600);
        EXPECT(scripted.arena.phase == Phase::Won);
        EXPECT(scripted.arena.stats.parries >= 5 && scripted.arena.stats.breaks == 3);
        EXPECT(scripted.arena.stats.dodges > 0 && scripted.arena.stats.damage == 0);
        if (name == "film")
            EXPECT(scripted.effectsLog.size() > 40);
        std::cout << name << " first-person poses " << poses << " rounds mask " << rounds << " final phase "
                  << int(scripted.arena.phase) << " effects " << scripted.effectsLog.size() << "\n";
    }
    DestroyWindow(h);
    std::cout << checks << " input and camera checks; " << failures << " failures\n";
    return failures ? 1 : 0;
}
