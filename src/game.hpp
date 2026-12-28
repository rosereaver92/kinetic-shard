#pragma once
#include "renderer.hpp"
#include "sound.hpp"

namespace ks {
class Game {
public:
    Arena arena;
    View view{};
    Overlay overlay{};
    Sound sound;
    Input input{};
    bool done = false, reset = true, active = true, capture = false, hidden = false;
    HWND window = nullptr;
    unsigned transitions = 0;
    bool latencyFlash = false;
    // Used only by the synthetic benchmark and offline recording. Interactive
    // input is neither recorded nor sent outside this process.
    std::ostream* tape = nullptr;
    std::vector<Strike> effectsLog;
    void startTape(std::ostream& out);
    void change(Screen next);
    void startDrill();
    void press(int key, bool down);
    void mouse(int x, int y);
    void simulate();
    void showcase(int frame, int length, const string& name);
    void focus(bool focused);
    void updatePointer(int x, int y, bool click);
    void clear();

private:
    Screen returnScreen = Screen::Title;
    std::array<bool, 256> keys{};
    int motionX = 0, motionY = 0, lastMotion = -999;
    void choose();
    void retry(int round);
};

LRESULT CALLBACK WindowProc(HWND hwnd, UINT message, WPARAM key, LPARAM value);
} // namespace ks
