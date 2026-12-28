#include "platform.hpp"
#include "sound.hpp"

int main() try {
    DX(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
    {
        ks::Sound sound;
        if (!sound.init(true))
            throw std::runtime_error("No XAudio2 output device");
        for (int i = 0; i <= int(ks::Cue::Ready); ++i)
            sound.play(ks::Cue(i), i % 2 == 1);
        Sleep(120);
        const auto first = sound.voiceSamples();
        Sleep(150);
        const auto last = sound.voiceSamples();
        std::cout << "XAudio2 13 effect voices, muted master. Sample counts " << first << " -> " << last
                  << "\n";
        if (!first || last <= first)
            throw std::runtime_error("Audio device did not consume samples");
    }
    CoUninitialize();
    return 0;
} catch (const std::exception& e) {

    std::cerr << "FAIL: " << e.what() << "\n";
    return 1;
}
