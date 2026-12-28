#include "game.hpp"
#include <windowsx.h>

namespace ks {
namespace {
float lockPitch(const Arena& arena) {
    float center = arena.kind == Enemy::Heavy ? 1.48f : 1.215f;
    return std::clamp(std::atan2(arena.foe.y + center - 1.585f, std::max(1.33f, arena.distance())), -.61f,
                      .93f);
}
} // namespace

void Game::clear() {
    keys.fill(false);
    input = {};
    arena.clearControls();
    motionX = motionY = 0;
    lastMotion = -999;
    latencyFlash = false;
}

void Game::change(Screen next) {
    if (overlay.screen == next)
        return;
    ++transitions;
    if (next == Screen::Help)
        returnScreen = overlay.screen;
    overlay.screen = next;
    overlay.choice = 0;
    if (next == Screen::Title) {
        overlay.drill = {};
        arena = Arena();
        view.title = true;
        view.yaw = 0;
        view.pitch = 0;
    } else if (next != Screen::Help)
        view.title = false;
    clear();
    reset = true;
    if (!hidden && window && GetForegroundWindow() == window) {
        if (next == Screen::Fight && arena.phase == Phase::Duel) {
            RECT r{};
            GetClientRect(window, &r);
            MapWindowPoints(window, nullptr, reinterpret_cast<POINT*>(&r), 2);
            ClipCursor(&r);
            SetCursor(nullptr);
        } else {
            ClipCursor(nullptr);
            SetCursor(LoadCursor(nullptr, IDC_ARROW));
        }
    }
}

void Game::focus(bool focused) {
    active = focused;
    if (!focused && !hidden) {
        if (overlay.screen == Screen::Fight && arena.phase == Phase::Duel)
            change(Screen::Paused);
        clear();
        ClipCursor(nullptr);
    }
    sound.enabled(active && !overlay.mute);
}

void Game::retry(int round) {
    arena = Arena(round);
    if (overlay.drill.enabled) {
        overlay.drill.next();
        arena.turn = overlay.drill.attempts % 8;
    }
    view.locked = true;
    view.yaw = view.pitch = 0;
    clear();
    change(Screen::Fight);
    reset = true;
    view.title = false;
    overlay.flash = false;
    sound.play(Cue::Ready);
}

void Game::startDrill() {
    overlay.drill = {};
    overlay.drill.enabled = true;
    retry(0);
}

void Game::choose() {
    switch (overlay.screen) {
        case Screen::Title:
            if (overlay.choice == 0)
                retry(0);
            else if (overlay.choice == 1)
                change(Screen::Help);
            else
                done = true;
            break;
        case Screen::Paused:
            if (overlay.choice == 0)
                change(Screen::Fight);
            else if (overlay.choice == 1)
                change(Screen::Help);
            else if (overlay.choice == 2)
                retry(arena.index());
            else
                change(Screen::Title);
            break;
        case Screen::Help:
            change(returnScreen);
            break;
        case Screen::Fight:
            if (arena.now - arena.endAt < 450)
                break;
            if (arena.phase == Phase::Cleared) {
                if (arena.advanceRound()) {
                    clear();
                    view.yaw = view.pitch = 0;
                    view.locked = true;
                    reset = true;
                }
            } else if (arena.phase == Phase::Lost)
                retry(arena.index());
            else if (arena.phase == Phase::Won)
                retry(0);
            break;
    }
}

void Game::updatePointer(int x, int y, bool click) {
    if (overlay.screen != Screen::Title && overlay.screen != Screen::Paused)
        return;
    RECT rect{};
    GetClientRect(window, &rect);
    if (rect.right <= 0 || rect.bottom <= 0)
        return;
    x = int(1920.f * x / rect.right);
    y = int(1080.f * y / rect.bottom);
    bool title = overlay.screen == Screen::Title;
    int start = title ? 644 : 421;
    if (x >= 92 && x <= 526 && y >= start && y < start + 70 * (title ? 3 : 4)) {
        overlay.choice = (y - start) / 70;
        if (click)
            choose();
    }
}

void Game::press(int key, bool down) {
    if (key < 0 || key >= 256 || keys[key] == down)
        return;
    keys[key] = down;
    if (key == VK_LBUTTON)
        latencyFlash = down;
    if (!down)
        return;
    if (key == VK_F2) {
        overlay.stats = !overlay.stats;
        return;
    }
    if (key == VK_F12) {
        capture = true;
        return;
    }
    if (key == 'M') {
        overlay.mute = !overlay.mute;
        sound.enabled(!overlay.mute && active);
        return;
    }
    auto screen = overlay.screen;
    if (key == VK_F3 && screen == Screen::Title) {
        startDrill();
        return;
    }
    if (screen == Screen::Help) {
        if (key == VK_RETURN || key == VK_ESCAPE || key == VK_F1)
            choose();
        return;
    }
    if (key == VK_F1) {
        if (screen == Screen::Fight)
            change(Screen::Paused);
        change(Screen::Help);
        return;
    }
    if (screen != Screen::Fight) {
        int n = screen == Screen::Title ? 3 : 4;
        if (key == VK_UP || key == 'W')
            overlay.choice = (overlay.choice + n - 1) % n;
        if (key == VK_DOWN || key == 'S')
            overlay.choice = (overlay.choice + 1) % n;
        if (key == VK_RETURN || key == VK_SPACE)
            choose();
        if (key == VK_ESCAPE) {
            if (screen == Screen::Paused)
                change(Screen::Fight);
            else
                done = true;
        }
        return;
    }
    if (key == VK_ESCAPE) {
        change(arena.phase == Phase::Duel ? Screen::Paused : Screen::Title);
        return;
    }
    if (key == 'R') {
        retry(arena.index());
        return;
    }
    if (arena.phase != Phase::Duel) {
        if (key == VK_RETURN || key == VK_SPACE || key == VK_LBUTTON)
            choose();
        return;
    }
    if (overlay.drill.enabled && (key == 'F' || key == VK_TAB || key == VK_MBUTTON))
        return;
    if (key == VK_LBUTTON || key == 'J')
        input.attack = true;
    if (key == VK_RBUTTON || key == 'K')
        input.guardEdge = true;
    if (key == 'Q')
        input.drawEdge = true;
    if (key == VK_SPACE)
        input.dash = true;

    if (key == 'T')
        overlay.assist = !overlay.assist;
    if (key == 'F') {
        view.locked = false;
        view.yaw = wrap(view.yaw + pi);
        reset = true;
    }
    if (key == VK_TAB || key == VK_MBUTTON) {
        view.locked = !view.locked;
        reset = true;
    }
    if (key >= '1' && key <= '8')
        input.sector = key - '1';
    if (key >= VK_NUMPAD1 && key <= VK_NUMPAD9) {
        constexpr int dirs[] = {5, 4, 3, 6, 0, 2, 7, 0, 1};
        input.sector = dirs[key - VK_NUMPAD1];
    }
}

void Game::mouse(int x, int y) {
    if (overlay.screen != Screen::Fight || arena.phase != Phase::Duel || !active)
        return;
    if (view.locked) {
        if (arena.wall - lastMotion > 90)
            motionX = motionY = 0;
        lastMotion = arena.wall;
        motionX += std::clamp(x, -5000, 5000);
        motionY += std::clamp(y, -5000, 5000);
        if (motionX * motionX + motionY * motionY >= 18 * 18) {
            input.sector = Arena::sectorFor(float(motionX), float(-motionY));
            motionX = motionY = 0;
        }
    } else {
        view.yaw = wrap(view.yaw + x * .00215f);
        view.pitch = std::clamp(view.pitch - y * .00195f, -.79f, .84f);
    }
}

void Game::simulate() {
    if (overlay.screen != Screen::Fight)
        return;
    auto& drill = overlay.drill;
    if (drill.enabled && drill.finished(arena)) {
        // Carry the current selection forward. Held buttons need a fresh
        // edge but the direction belongs to the player, not the opponent.
        int selection = input.sector;
        retry(0);
        input.sector = selection;
    }
    if (view.locked) {
        view.yaw = (arena.foe.pos - arena.hero.pos).yaw();
        view.pitch = lockPitch(arena);
    }
    Input in = input;
    in.move = {float(keys['D'] - keys['A']), float(keys['W'] - keys['S'])};
    in.yaw = view.yaw;
    in.guard = keys[VK_RBUTTON] || keys['K'];
    in.draw = keys['Q'];
    if (overlay.assist && arena.threatened() && !arena.crush)
        in.sector = arena.foe.sector;
    overlay.direction = in.sector;
    if (drill.enabled) {
        in.move = {};
        in.attack = in.dash = in.draw = in.drawEdge = false;
        drill.before(arena, in);
    }
    arena.tick(in);
    input.clearEdges();
    if (drill.enabled)
        drill.after(arena);
    for (auto& e : arena.events)
        sound.play(e.type, e.fromEnemy);
    arena.events.clear();
    // The latency trial marks the first simulation step that accepts guard,
    // including an immediate perfect parry. The 60 ms tail aids a photodiode.
    overlay.flash = overlay.latency ? arena.wall - arena.guardAcceptedAt < 60 : latencyFlash;
}

void Game::startTape(std::ostream& out) {
    out << "time_ms,round,wall_ms,sector,yaw_rad,right,forward,action_bits,hero_hp,foe_hp,armor,heat,sim_"
           "ms,freeze_ms,"
           "hero_state,foe_state,phase,hero_x,hero_z,foe_x,foe_y,foe_z,hero_posture,foe_posture,parries,"
           "dodges,breaks\n";
    out << std::setprecision(9);
    tape = &out;
}

void Game::showcase(int frame, int length, const string& name) {
    const bool film = name == "film";
    constexpr int intro = 180; // 1.5 s of the actual animated title
    if (film && frame < intro) {
        view.title = true;
        view.time = frame / 120.f;
        return;
    }
    if (film)
        frame -= intro;
    if (frame == 0) {
        if (name == "drill") {
            startDrill();
        } else if (name == "title" || name == "help") {
            view.title = true;
            if (name == "help")
                change(Screen::Help);
        } else {
            int id = name == "mantis" ? 1 : name == "heavy" ? 2 : 0;
            retry(id);
        }
    }
    view.time = frame / 120.f;
    if (name == "drill") {
        const int until = (frame + 1) * 2010 / length;
        while (arena.wall < until) {
            input.sector = 2;
            if (arena.impactIn() == 74)
                press('K', true);
            if (arena.impactIn() == 64)
                press('K', false);
            simulate();
        }
        return;
    }
    if (name == "title" || name == "help")
        return;
    if (name == "bench" || film) {
        if (arena.phase != Phase::Duel && arena.now - arena.endAt > 650) {
            if (arena.phase == Phase::Cleared) {
                arena.advanceRound();
                reset = true;
            } else if (!film) {
                retry(arena.phase == Phase::Won ? 0 : arena.index());
                reset = true;
            }
        }
        if (film && reset && arena.wall == 0)
            effectsLog.push_back({Cue::Ready, (frame + intro) * 1000 / 120, {}, 1, false});
        for (int i = frame * 1000 / 120; i < (frame + 1) * 1000 / 120; ++i) {
            Input in{};
            view.yaw = in.yaw = (arena.foe.pos - arena.hero.pos).yaw();

            view.pitch = lockPitch(arena);
            in.sector = (arena.stats.hits * 3 + 1) % 8;
            auto& e = arena.foe;
            if (e.state == Move::RunWall)
                in.guard = true;
            else if (arena.threatened()) {
                in.sector = e.sector;
                int t = arena.impactIn();
                if (arena.crush && t == 78) {
                    in.dash = true;
                    in.move.x = float(arena.dodgeSign);
                } else if (!arena.crush)
                    in.guard = t < 75 || t > 260;
                else
                    in.guard = t > 200;
            } else if (arena.hero.state == Move::Draw)
                in.draw = arena.hero.age(arena.now) < 566;
            else if (arena.distance() > 2.24f) {
                in.move.z = 1;
                in.guard = arena.distance() < 3.35f;
            } else if (arena.hero.free()) {
                if (e.armor > 0 && !arena.overclock() && arena.now >= arena.openingEnd &&
                    arena.index() == 2)
                    in.guard = true;
                else if (e.armor > 0 && !arena.overclock())
                    in.draw = true;
                else if (e.state != Move::Idle || arena.now + 405 < arena.nextAttack)
                    in.attack = true;
            }
            arena.tick(in);
            overlay.direction = in.sector;
            if (tape) {
                const auto& p = arena.hero;
                int buttons = int(in.guard) + 2 * int(in.draw) + 4 * int(in.attack) + 8 * int(in.dash);
                *tape << i << ',' << arena.index() << ',' << arena.wall << ',' << in.sector << ',' << in.yaw
                      << ',' << in.move.x << ',' << in.move.z << ',' << buttons << ',' << p.hp << ','
                      << e.hp << ',' << e.armor << ',' << arena.heat << ',' << arena.now << ','
                      << arena.freeze << ',' << int(p.state) << ',' << int(e.state) << ','
                      << int(arena.phase) << ',' << p.pos.x << ',' << p.pos.z << ',' << e.pos.x << ','
                      << e.y << ',' << e.pos.z << ',' << p.posture << ',' << e.posture << ','
                      << arena.stats.parries << ',' << arena.stats.dodges << ',' << arena.stats.breaks
                      << '\n';
            }
            if (film) {
                for (auto event : arena.events) {
                    event.time = i + intro * 1000 / 120;
                    effectsLog.push_back(event);
                }
                arena.events.clear();
            }
        }
        arena.events.clear();
        return;
    }
    int finalTime = name == "mantis"   ? 1460
                    : name == "heavy"  ? 1600
                    : name == "parry"  ? 1662
                    : name == "draw"   ? 771
                    : name == "first"  ? 550
                    : name == "flick"  ? 400
                    : name == "sheath" ? 566
                    : name == "guard"  ? 480
                                       : 1150;
    int until = (frame + 1) * finalTime / length;
    while (arena.wall < until) {
        Input in{};
        in.sector = 2;
        if (name == "flick") {
            in.guard = true;
            in.sector = frame >= length / 2 ? 6 : 2;
        }
        if (name == "parry")
            in.guard = arena.impactIn() >= 0 && arena.impactIn() < 65;
        if (name == "draw" || name == "sheath")
            in.draw = arena.wall < 615;
        if (name == "guard")
            in.guard = true;
        in.yaw = view.yaw =
            name == "flick" ? (frame >= length / 2 ? pi : 0.f) : (arena.foe.pos - arena.hero.pos).yaw();
        arena.tick(in);
        overlay.direction = in.sector;
    }
    view.pitch = lockPitch(arena);
    if (name == "flick") {
        view.locked = false;
        view.yaw = frame >= length / 2 ? pi : 0;
    }
}

LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM w, LPARAM l) {
    if (msg == WM_NCCREATE) {
        auto* create = reinterpret_cast<CREATESTRUCT*>(l);
        SetWindowLongPtr(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(create->lpCreateParams));
    }
    auto* g = reinterpret_cast<Game*>(GetWindowLongPtr(hwnd, GWLP_USERDATA));
    if (!g)
        return DefWindowProc(hwnd, msg, w, l);
    switch (msg) {
        case WM_CLOSE:
            g->done = true;
            return 0;
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        case WM_ACTIVATEAPP:
            if (!g->hidden)
                g->focus(w != 0);
            return 0;
        case WM_KEYDOWN:
        case WM_KEYUP:
            g->press(int(w), msg == WM_KEYDOWN);
            return 0;
        case WM_MOUSEMOVE:
            g->updatePointer(GET_X_LPARAM(l), GET_Y_LPARAM(l), false);
            return 0;
        case WM_LBUTTONDOWN:
            if (g->overlay.screen != Screen::Fight)
                g->updatePointer(GET_X_LPARAM(l), GET_Y_LPARAM(l), true);
            else
                g->press(VK_LBUTTON, true);
            return 0;
        case WM_LBUTTONUP:
            g->press(VK_LBUTTON, false);
            return 0;
        case WM_RBUTTONDOWN:
        case WM_RBUTTONUP:
            g->press(VK_RBUTTON, msg == WM_RBUTTONDOWN);
            return 0;
        case WM_MBUTTONDOWN:
        case WM_MBUTTONUP:
            g->press(VK_MBUTTON, msg == WM_MBUTTONDOWN);
            return 0;
        case WM_MOUSEWHEEL:
            g->input.sector = (g->input.sector + (GET_WHEEL_DELTA_WPARAM(w) > 0 ? 1 : 7)) % 8;
            return 0;
        case WM_INPUT: {
            RAWINPUT raw{};
            UINT size = sizeof(raw);
            if (GetRawInputData(reinterpret_cast<HRAWINPUT>(l), RID_INPUT, &raw, &size,
                                sizeof(RAWINPUTHEADER)) == size &&
                raw.header.dwType == RIM_TYPEMOUSE && !(raw.data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE))
                g->mouse(raw.data.mouse.lLastX, raw.data.mouse.lLastY);
            break;
        }
        case WM_SETCURSOR:
            if (g->overlay.screen == Screen::Fight && g->arena.phase == Phase::Duel &&
                LOWORD(l) == HTCLIENT) {
                SetCursor(nullptr);
                return TRUE;
            }
            break;
    }
    return DefWindowProc(hwnd, msg, w, l);
}
} // namespace ks
