#pragma once
#include <array>
#include <cstddef>

namespace ks {
// One-way change within a play session. A long actor+wait interval is a
// scheduling signal only if the kernel and build themselves were short.
// One spurious outlier, including a new BLAS, cannot move the queue.
class QueuePolicy {
    std::array<unsigned char, 64> history{};
    std::size_t written = 0;
    int stalls = 0;
    bool switched = false;

public:
    bool observe(double actorMs, double skinMs, double blasMs) {
        if (switched)
            return false;
        auto& old = history[written % history.size()];
        stalls -= old;
        old = static_cast<unsigned char>(actorMs > 2.5 && skinMs + blasMs < 1.5);
        stalls += old;
        ++written;
        if (written >= 32 && stalls >= 4) {
            switched = true;
            return true;
        }
        return false;
    }
};
} // namespace ks
