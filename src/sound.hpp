#pragma once
#include "combat.hpp"
#include <memory>
#include <string>

namespace ks {
class Sound {
    struct Impl;
    std::unique_ptr<Impl> data;

public:
    Sound();
    ~Sound();
    bool init(bool muted = false);
    uint64_t voiceSamples() const;
    void enabled(bool on);
    void play(Cue type, bool enemy = false);
    static void exportDuel(const std::string& path, const std::vector<Strike>& events, int frames);
};
} // namespace ks
