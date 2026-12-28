#pragma once
#include "combat.hpp"
#include <string>

namespace ks {
// This drill uses the real Ronin windup, attack volume, guard logic and
// hit-stop. The result belongs to this trial only, never a campaign save.
struct ParryDrill {
    bool enabled = false;
    int attempts = 0, parries = 0, streak = 0;
    int strike = -1, firstGuard = -1, accepted = -1;
    int direction = -1, expected = -1;
    bool success = false;

    void next() {
        strike = firstGuard = accepted = direction = expected = -1;
        success = false;
    }

    void before(const Arena& arena, const Input& input) {
        if (input.guardEdge && firstGuard < 0) {
            firstGuard = arena.wall + 1;
            direction = input.sector;
        }
    }

    void after(const Arena& arena) {
        if (arena.guardAcceptedAt == arena.wall && strike < 0) {
            accepted = arena.wall;
            direction = arena.guardDir;
        }
        if (strike >= 0)
            return;
        // A parry, a normal block and an unguarded hit all commit on the
        // contact tick. A held block can never count as a successful parry.
        if (arena.stats.parries + arena.stats.blocks + arena.stats.damage == 0)
            return;
        strike = arena.wall;
        expected = arena.foe.sector;
        success = arena.stats.parries == 1;
        ++attempts;
        if (success) {
            ++parries;
            ++streak;
        } else
            streak = 0;
    }

    bool finished(const Arena& arena) const { return strike >= 0 && arena.wall - strike >= 1050; }

    std::string feedback() const {
        if (strike < 0)
            return "MATCH THE ANGLE   /   TAP GUARD AS THE RING CLOSES";
        if (firstGuard < 0)
            return "MISSED   /   TAP RIGHT MOUSE OR K";
        int lead = strike - (accepted < 0 ? firstGuard : accepted);
        if (lead < 0)
            return "LATE   /   " + std::to_string(-lead) + " MS AFTER IMPACT";
        if (direction != expected)
            return std::string("WRONG ANGLE   /   MATCH ") + sectors[expected];
        if (lead >= Arena::parryMs)
            return "EARLY   /   " + std::to_string(lead) + " MS BEFORE IMPACT";
        if (success)
            return "PARRY   /   " + std::to_string(lead) + " MS BEFORE IMPACT";
        return "GUARD MISSED   /   RELEASE AND TAP AGAIN";
    }
};
} // namespace ks
