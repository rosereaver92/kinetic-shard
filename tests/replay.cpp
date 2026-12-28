#include "game.hpp"
#include <charconv>
#include <cstddef>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>
using namespace ks;

namespace {
// A second independent path routes the same script through the game's own
// Win32 input handler. No desktop key injection, focus or user input capture.
struct Controller {
    Game game;
    HWND h{};
    int direction = -1, bits = 0;
    V2 move{};

    void key(int code, bool down) {
        if (code == VK_LBUTTON || code == VK_RBUTTON) {
            UINT msg = code == VK_LBUTTON ? (down ? WM_LBUTTONDOWN : WM_LBUTTONUP)
                                          : (down ? WM_RBUTTONDOWN : WM_RBUTTONUP);
            SendMessage(h, msg, 0, 0);
        } else
            SendMessage(h, down ? WM_KEYDOWN : WM_KEYUP, code, 0);
    }

    void tap(int code) {
        key(code, true);
        key(code, false);
    }

    Controller() {
        game.hidden = true;
        WNDCLASSW cls{};
        cls.hInstance = GetModuleHandleW(nullptr);
        cls.lpfnWndProc = WindowProc;
        cls.lpszClassName = L"KineticShard.TapeReplay";
        if (!RegisterClass(&cls))
            throw std::runtime_error("Replay window class failed");
        h = CreateWindowEx(0, cls.lpszClassName, L"KS Controller Test", WS_POPUP, 0, 0, 1920, 1080, nullptr,
                           nullptr, cls.hInstance, &game);
        if (!h)
            throw std::runtime_error("Replay window creation failed");
        game.window = h;
        tap(VK_RETURN);
    }

    ~Controller() {
        if (h)
            DestroyWindow(h);
    }

    void step(const Input& action, int buttons, const Arena& ref) {
        auto& current = game.arena;
        if (current.index() != ref.index()) {
            tap(VK_RETURN);
            move = {};
            bits = 0;
            direction = -1;
        }
        if (current.phase == Phase::Duel) {
            if (action.sector != direction) {
                tap('1' + action.sector);
                direction = action.sector;
            }
            if (action.move.x != move.x) {
                key('A', action.move.x < 0);
                key('D', action.move.x > 0);
            }
            if (action.move.z != move.z) {
                key('W', action.move.z > 0);
                key('S', action.move.z < 0);
            }
            move = action.move;
            constexpr int mapping[] = {VK_RBUTTON, 'Q', VK_LBUTTON, VK_SPACE};
            for (int i = 0; i < 4; ++i) {
                if (((bits ^ buttons) >> i) & 1)
                    key(mapping[i], ((buttons >> i) & 1) != 0);
            }
            bits = buttons;
        }
        game.simulate();
        if (game.view.title || !game.view.locked || game.overlay.screen != Screen::Fight ||
            current.now != ref.now || current.wall != ref.wall || current.phase != ref.phase ||
            current.freeze != ref.freeze || current.heat != ref.heat ||
            current.hero.state != ref.hero.state || current.foe.state != ref.foe.state ||
            current.hero.hp != ref.hero.hp || current.foe.hp != ref.foe.hp ||
            current.foe.armor != ref.foe.armor || current.hero.posture != ref.hero.posture ||
            current.foe.posture != ref.foe.posture || (current.hero.pos - ref.hero.pos).len() > .00001f ||
            (current.foe.pos - ref.foe.pos).len() > .00001f || current.stats.parries != ref.stats.parries ||
            current.stats.dodges != ref.stats.dodges || current.stats.breaks != ref.stats.breaks)
            throw std::runtime_error("Win32 controller and direct simulation diverged");
    }
};

struct Row {
    std::string_view text;

    template <class T> T pop() {
        auto end = text.find(',');
        auto cell = text.substr(0, end);
        if (cell.empty())
            throw std::runtime_error("Missing field");
        T value{};
        auto result = std::from_chars(cell.data(), cell.data() + cell.size(), value);
        if (result.ec != std::errc{} || result.ptr != cell.data() + cell.size())
            throw std::runtime_error("Invalid number");
        text = end == text.npos ? std::string_view{} : text.substr(end + 1);
        return value;
    }

    void match(int want, const char* label) {
        if (pop<int>() != want)
            throw std::runtime_error(label);
    }

    void match(float want, const char* label) {
        const auto value = pop<float>();
        if (!std::isfinite(value) || std::abs(value - want) > .00001f)
            throw std::runtime_error(label);
    }
};
} // namespace

int main(int argc, char** argv) {
    int line = 0;
    try {
        if (argc != 2)
            throw std::runtime_error("Usage: Replay path-to-scripted-actions.csv");
        std::ifstream file(argv[1]);
        std::string text;
        if (!std::getline(file, text) || !text.starts_with("time_ms,round,wall_ms,"))
            throw std::runtime_error("Invalid tape header");
        Arena g;
        int rounds = 0;
        Controller controller;
        while (std::getline(file, text)) {
            Row r{text};
            r.match(line, "Noncontiguous clock");
            int round = r.pop<int>();
            if (round != g.index()) {
                if (!g.advanceRound() || g.index() != round)
                    throw std::runtime_error("Illegal transition");
            }
            rounds |= 1 << round;
            r.match(g.wall + 1, "Wall clock");
            Input action;
            action.sector = r.pop<int>();
            action.yaw = r.pop<float>();
            action.move.x = r.pop<float>();
            action.move.z = r.pop<float>();
            int keys = r.pop<int>();
            if (keys < 0 || keys > 15 || action.sector < 0 || action.sector > 7 ||
                !std::isfinite(action.yaw) || !(std::abs(action.move.x) <= 1) ||
                !(std::abs(action.move.z) <= 1))
                throw std::runtime_error("Input envelope");
            action.guard = (keys & 1) != 0;
            action.draw = (keys & 2) != 0;
            action.attack = (keys & 4) != 0;
            action.dash = (keys & 8) != 0;
            g.tick(action);
            g.events.clear();
            controller.step(action, keys, g);
            r.match(g.hero.hp, "Hero HP");
            r.match(g.foe.hp, "Foe HP");
            r.match(g.foe.armor, "Armor");
            r.match(g.heat, "Heat");
            r.match(g.now, "Simulation clock");
            r.match(g.freeze, "Hit-stop");
            r.match(int(g.hero.state), "Hero state");
            r.match(int(g.foe.state), "Foe state");
            r.match(int(g.phase), "Phase");
            r.match(g.hero.pos.x, "Hero x");
            r.match(g.hero.pos.z, "Hero z");
            r.match(g.foe.pos.x, "Foe x");
            r.match(g.foe.y, "Foe y");
            r.match(g.foe.pos.z, "Foe z");
            r.match(g.hero.posture, "Hero posture");
            r.match(g.foe.posture, "Foe posture");
            r.match(g.stats.parries, "Parry count");
            r.match(g.stats.dodges, "Dash count");
            r.match(g.stats.breaks, "Break count");
            if (!r.text.empty())
                throw std::runtime_error("Extra field");
            ++line;
        }
        if (!file.eof() || rounds != 7 || g.phase != Phase::Won)
            throw std::runtime_error("Replay did not reach victory");
        std::cout
            << "PASS: " << line
            << " consecutive input samples replayed at 1 ms through both Win32 and Arena. Three duels, "
            << g.stats.parries << " parries, " << g.stats.dodges << " dodges, " << g.stats.breaks
            << " armor breaks, " << g.stats.draws << " charged draws, " << g.stats.damage
            << " damage taken.\n";
    } catch (const std::exception& e) {
        std::cerr << "FAIL at sample " << line << ": " << e.what() << "\n";
        return 1;
    }
}
