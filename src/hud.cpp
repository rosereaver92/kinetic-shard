#include "hud.hpp"
#include <cstdio>

namespace ks {
namespace {
constexpr F4 ice{.46f, .95f, 1, 1}, hot{1, .236f, .139f, 1}, white{.955f, .968f, .95f, 1},
    muted{.67f, .747f, .79f, 1}, ink{.018f, .035f, .055f, .92f}, amber{1, .677f, .231f, 1},
    black{.007f, .014f, .02f, 1};

F4 alpha(F4 c, float a) {
    c.w *= a;
    return c;
}

std::string fmt(const char* type, int n) {
    char b[48]{};
    snprintf(b, sizeof(b), type, n);
    return b;
}
} // namespace

void Hud::tri(float x, float y, float a, float b, float c, float d, F4 col) {
    vertices.push_back({x, y, -1, 0, col});
    vertices.push_back({a, b, -1, 0, col});
    vertices.push_back({c, d, -1, 0, col});
}

void Hud::rect(float x, float y, float w, float h, F4 col, float skew) {
    tri(x + skew, y, x + w + skew, y, x + w, y + h, col);
    tri(x + skew, y, x + w, y + h, x, y + h, col);
}

void Hud::line(float x, float y, float a, float b, float w, F4 col) {
    float dx = a - x, dy = b - y, scale = .5f * w / std::max(.0001f, sqrtf(dx * dx + dy * dy));
    float xx = -dy * scale, yy = dx * scale;
    tri(x - xx, y - yy, x + xx, y + yy, a + xx, b + yy, col);
    tri(x - xx, y - yy, a + xx, b + yy, a - xx, b - yy, col);
}

void Hud::arc(float x, float y, float r, float w, float a, float b, F4 col) {
    int n = std::max(2, int((b - a) * r / 3));
    for (int i = 0; i < n; ++i) {
        float t = mix(a, b, float(i) / n), s = mix(a, b, float(i + 1) / n);
        line(x + r * sinf(t), y - r * cosf(t), x + r * sinf(s), y - r * cosf(s), w, col);
    }
}

float Hud::text(float x, float y, float size, std::string_view str, F4 tint, int style, float spacing,
                float anchor, float shear) {
    float total = 0;
    for (unsigned char c : str)
        if (c >= 32 && c < 127)
            total += table[style][c - 32].advance * size + spacing;
    x -= anchor * (total - spacing);
    for (unsigned char c : str) {
        if (c < 32 || c > 126)
            continue;
        auto g = table[style][c - 32];
        float w = g.w * size, h = g.h * size, top = shear * size, bottom = shear * (size - h);
        auto add = [&](float a, float b, float u, float v) { vertices.push_back({a, b, u, v, tint}); };
        if (c != 32) {
            add(x + top, y, g.u0, g.v0);
            add(x + w + top, y, g.u1, g.v0);
            add(x + w + bottom, y + h, g.u1, g.v1);
            add(x + top, y, g.u0, g.v0);
            add(x + w + bottom, y + h, g.u1, g.v1);
            add(x + bottom, y + h, g.u0, g.v1);
        }
        x += g.advance * size + spacing;
    }
    return total - spacing;
}

void Hud::build(const Arena& g, const View& view, const Overlay& info) {
    vertices.clear();
    auto label = [&](float x, float y, float sz, std::string_view str, F4 color, float shift = 0) {
        text(x + 1.3f, y + 2, sz, str, alpha(black, .84f), 1, 1.3f, shift);
        text(x, y, sz, str, color, 1, 1.3f, shift);
    };
    auto emblem = [&](float x, float y, float k) {
        tri(x, y + 47 * k, x + 21 * k, y, x + 33 * k, y, hot);
        tri(x + 11 * k, y + 49 * k, x + 42 * k, y + 1 * k, x + 34 * k, y + 28 * k, white);
        tri(x + 28 * k, y + 51 * k, x + 41 * k, y + 28 * k, x + 54 * k, y + 28 * k, hot);
    };
    auto menu = [&](float x, float y, std::initializer_list<const char*> entries) {
        int n = 0;
        for (auto name : entries) {
            bool selected = info.choice == n;
            if (selected) {
                rect(x - 7, y, 392, 62, hot, 13);
                rect(x + 395, y, 4, 62, hot, 13);
                rect(x + 405, y, 2, 62, hot, 13);
                tri(x + 354, y + 22, x + 366, y + 31, x + 354, y + 40, black);
            }
            text(x + 21, y + 20, 19, name, selected ? black : white, 0, 2.4f);
            ++n;
            y += 70;
        }
    };
    if (info.screen == Screen::Title) {
        emblem(104, 72, 1.04f);
        text(184, 88, 15, "DISTRICT  07", white, 1, 4.2f);
        rect(377, 95, 52, 1, muted);
        text(453, 88, 15, "NIGHT SHIFT", muted, 1, 3.8f);
        text(109, 224, 118, "KINETIC", white, 2, -3.3f, 0, .191f);
        text(82, 349, 144, "SHARD", hot, 2, -4.7f, 0, .191f);
        rect(77, 443, 697, 3, alpha(black, .78f), 2);
        rect(102, 531, 52, 3, hot, 1);
        text(178, 525, 15, "ROOFTOP DUELS   /   01 - 03", white, 1, 2.95f);
        menu(109, 644, {"START DUEL", "FIELD MANUAL", "EXIT"});
        label(129, 882, 14, "F3    PARRY DRILL", ice);
        label(108, 987, 13, "UP / DOWN    SELECT       ENTER    CONFIRM", muted);
        label(1819, 987, 13, "SECTOR  01    /    THE RONIN", white, 1);
        rect(1818, 953, 3, 17, hot, 4);
        for (int j = 0; j < 20; ++j)
            rect(1621 + 9.f * j, 954, (j * 7) % 4 + 1.f, 16, alpha(white, .51f));
    } else if (info.screen == Screen::Paused) {
        rect(0, 0, 1920, 1080, alpha(black, .64f));
        emblem(97, 96, 1);
        text(100, 236, 78, "PAUSED", white, 2, -1, 0, .18f);
        menu(111, 421, {"RESUME", "FIELD MANUAL", "RETRY DUEL", "TITLE SCREEN"});
        label(110, 988, 14, "ESC    RESUME", muted);
    } else if (info.screen == Screen::Help) {
        rect(0, 0, 1920, 1080, alpha(black, .91f));
        emblem(95, 85, 1.05f);
        text(171, 93, 26, "FIELD MANUAL", white, 0, 4);
        text(1820, 98, 15, "07    /    COMBAT SYSTEMS", hot, 1, 3, 1);
        rect(100, 161, 1720, 2, alpha(muted, .45f));
        text(100, 214, 21, "01     BLADE CONTROL", ice, 0, 2);
        text(988, 214, 21, "02     READ THE ENEMY", hot, 0, 2);
        auto row = [&](int i, const char* key, const char* action) {
            float y = 286 + 59.f * i;
            text(104, y, 17, key, white, 1, .9f);
            text(408, y, 16, action, muted, 0, .4f);
        };
        row(0, "W A S D", "Move relative to the camera");
        row(1, "MOUSE / WHEEL", "Select a guard sector while locked");
        row(2, "1 - 8  /  NUMPAD", "North first, then clockwise on 1 - 8");
        row(3, "LMB  /  J", "Cut from your selected sector");
        row(4, "RMB  /  K", "Hold guard to heat. Tap for a parry");
        row(5, "SPACE + MOVE", "Dash with 150 ms of immunity");
        row(6, "HOLD Q", "Release after 550 ms to draw");
        row(7, "TAB  /  MMB", "Switch target lock or free look");
        row(8, "F  /  T", "Turn 180 degrees / toggle assist");
        row(9, "F2  /  M", "Performance overlay / mute sound");
        row(10, "R  /  ESC", "Retry opponent / pause");
        auto tip = [&](float y, const char* a, const char* b, const char* c) {
            text(990, y, 21, a, white, 0, 1.1f);
            text(990, y + 47, 17, b, muted, 0, .36f);
            text(990, y + 82, 17, c, muted, 0, .36f);
        };
        tip(285, "MATCH THE RED SECTOR", "Press guard in the final 120 ms as the ring closes.",
            "Assist selects the angle. You still time the parry.");
        tip(444, "RONIN  /  BREAK THE RHYTHM", "Change direction to beat the mirror. Three identical",
            "quick cuts open a counter. Strike after a parry.");
        tip(603, "MANTIS  /  TRACK THE DIVE", "Watch the wall run. A held block collapses on impact.",
            "Parry the landing or dash away. A draw breaks armor.");
        tip(762, "HEAVY  /  FOLLOW THE ARROW", "Dash with the arrow to unlock the last armor plate.",
            "Use a charged draw while exposed or strike at 5240 K.");
        rect(100, 939, 1720, 1, alpha(muted, .53f));
        label(100, 984, 16, "ESC  /  ENTER     BACK", white);
    } else {
        const auto& p = g.hero;
        const auto& e = g.foe;
        emblem(64, 57, .93f);
        label(129, 63, 15, info.drill.enabled ? "PARRY DRILL" : "SHARD   /   01", white);
        auto meter = [&](float x, float y, float width, float height, float filled, F4 col) {
            rect(x - 2, y - 2, width + 4, height + 4, alpha(black, .86f), height * .25f);
            rect(x, y, width, height, {.102f, .142f, .17f, .91f}, height * .25f);
            if (filled > 0)
                rect(x, y, width * unit(filled), height, col, height * .25f);
        };
        meter(128, 94, 320, 12, p.hp * .01f, ice);
        meter(128, 116, 237, 5, p.posture * .01f, amber);
        for (int j = 1; j < 5; ++j)
            rect(128 + 64.f * j, 94, 2, 12, ink, 3);
        label(447, 64, 15, fmt("%03d", p.hp), ice, 1);
        label(1852, 64, 15, names[g.index()], white, 1);
        label(1466, 64, 15, fmt("0%d / 03", g.index() + 1), white);
        meter(1492, 94, 360, 12, float(e.hp) / e.maxHp, hot);
        meter(1589, 116, 263, 5, e.posture * .01f, amber);
        for (int i = 0; i < e.armor; ++i)
            rect(1493 + i * 29.f, 119, 21, 10, amber, 3);
        if (g.phase == Phase::Duel) {
            if (info.drill.enabled) {
                rect(641, 61, 630, 65, ink, 9);
                label(960, 78, 18,
                      fmt("%d", info.drill.parries) + " / " + fmt("%d   PARRIES", info.drill.attempts) +
                          "     /     " + fmt("%d   STREAK", info.drill.streak),
                      ice, .5f);
            }
            float x = 960, y = 531;
            float radius = 65;
            bool danger = g.threatened() && g.impactIn() >= 0 && e.state != Move::Cut;
            bool timely = g.impactIn() < (g.crush ? Arena::dashMs : Arena::parryMs);
            // Stance remains readable during unlocked camera turns too.
            {
                for (int d = 0; d < 8; ++d) {
                    float t = d * pi * .25f;
                    bool incoming = danger && e.sector == d && !g.crush;
                    bool pointing = info.direction == d;
                    float a = pointing ? 6 : 2.4f;
                    arc(x, y, radius, a + 4, t - .31f, t + .31f, alpha(black, .75f));
                    arc(x, y, radius, a, t - .31f, t + .31f, pointing ? ice : alpha(white, .52f));
                    if (incoming) {
                        arc(x, y, radius + 14, 15, t - .36f, t + .36f, alpha(black, .9f));
                        arc(x, y, radius + 14, 11, t - .34f, t + .34f, timely ? white : hot);
                        float px = x + sinf(t) * 101, py = y - cosf(t) * 101;
                        rect(px - 18, py - 13, 36, 26, alpha(black, .87f), 3);
                        label(px, py - 6, 13, sectors[d], white, .5f);
                    }
                }
                if (danger) {
                    float radius2 = 86 + std::min(1.f, g.impactIn() / 740.f) * 53;
                    F4 col = timely ? ice : g.crush ? amber : hot;
                    arc(x, y, radius2, 4, 0, tau, alpha(black, .55f));
                    arc(x, y, radius2, 2.5f, 0, tau, alpha(col, .92f));
                    std::string msg = g.crush  ? (g.dodgeSign > 0 ? "DASH RIGHT  >>" : "<<  DASH LEFT")
                                      : timely ? "PARRY"
                                      : g.air  ? "DIVE"
                                               : "INCOMING";
                    rect(x - 117, y + 143, 234, 43, ink, 10);
                    text(x, y + 156, 15, msg, col, 0, 2.4f, .5f);
                }
            }
            rect(x - 2, y - 2, 4, 4, white);
            if (g.now - g.noticeAt < 640 && !danger) {
                float opacity = 1 - ease(float(g.now - g.noticeAt - 370) / 270);
                text(x + 1, y + 127, 20, g.notice, alpha(black, opacity), 0, 3, .5f);
                text(x, y + 125, 20, g.notice, alpha(g.hitAt == g.noticeAt ? hot : white, opacity), 0, 3,
                     .5f);
            }
            if (p.state == Move::Draw)
                arc(x, y, 53, 5, 0, tau * unit(p.age(g.now) / 550.f), amber);
            if (g.activeGuard())
                arc(x, y, 55, 3, 0, tau, ice);
            if (g.openingEnd > g.now)
                label(x, y - 179, 15, "EXPOSED", amber, .5f);
            if (info.drill.enabled) {
                rect(540, 817, 830, 66, ink, 9);
                label(960, 839, 17, info.drill.feedback(),
                      info.drill.strike < 0 ? white
                      : info.drill.success  ? ice
                                            : amber,
                      .5f);
            } else if (g.now < 3550) {
                const char* tip[] = {"MATCH RED  /  TAP GUARD AS THE RING CLOSES",
                                     "PARRY THE DIVE  /  DRAW TO BREAK ARMOR",
                                     "DASH WITH THE ARROW  /  CHARGE A DRAW"};
                float op = 1 - ease(float(g.now - 2750) / 800);
                rect(642, 829, 636, 47, alpha(ink, op * .86f), 10);
                text(960, 843, 15, tip[g.index()], alpha(white, op), 1, .8f, .5f);
            }
        } else if (g.now - g.endAt > 380) {
            rect(0, 0, 1920, 1080, alpha(black, .57f));
            const char* heading = g.phase == Phase::Won    ? "SECTOR CLEAR"
                                  : g.phase == Phase::Lost ? "DEFEATED"
                                                           : "DUEL CLEAR";
            text(960, 380, 73, heading, g.phase == Phase::Lost ? hot : white, 2, -1, .5f, .14f);
            label(960, 510, 17,
                  fmt("%02d PARRIES", g.stats.parries) + "     /     " +
                      fmt("%02d DODGES", g.stats.dodges) + "     /     " +
                      fmt("%02d ARMOR BREAKS", g.stats.breaks),
                  ice, .5f);
            rect(758, 621, 398, 63, hot, 13);
            text(960, 643, 17,
                 g.phase == Phase::Won    ? "ENTER    /    PLAY AGAIN"
                 : g.phase == Phase::Lost ? "ENTER    /    RETRY"
                                          : "ENTER    /    NEXT DUEL",
                 black, 0, 2, .5f);
            label(960, 730, 14, "ESC    TITLE SCREEN", muted, .5f);
        }
        label(72, 902, 14, "BLADE TEMPERATURE", white);
        F4 heat = g.overclock() ? ice : amber;
        text(72, 941, 34, fmt("%d K", int(g.kelvin())), heat, 0, 1);
        if (g.overclock())
            label(275, 951, 13, "OVERCLOCK", ice);
        meter(72, 997, 320, 9, float(g.heat) / Arena::heatMax, heat);
        for (int j = 1; j < 16; ++j)
            rect(72 + 20.f * j, 997, 2, 9, ink);
        rect(300, 989, 2, 24, white);
        bool ready = g.now >= g.dashReady;
        label(1851, 906, 14, ready ? "DASH READY" : "RECHARGING", ready ? ice : muted, 1);
        meter(1645, 938, 206, 5, unit(1 - (g.dashReady - g.now) / 535.f), ice);
        label(1851, 970, 14, view.locked ? (info.assist ? "LOCK  /  ASSIST" : "TARGET LOCK") : "FREE LOOK",
              white, 1);
        label(1851, 1000, 13, info.drill.enabled ? "T   ANGLE ASSIST" : "TAB   TOGGLE LOCK", muted, 1);
        label(960, 993, 14,
              info.drill.enabled ? "1 - 8   STANCE     RMB   GUARD     T   ASSIST     ESC   PAUSE"
                                 : "LMB   CUT      RMB   GUARD      SPACE   DASH      Q   DRAW",
              white, .5f);
    }
    if (info.stats) {
        char b[256]{};
        snprintf(b, sizeof(b), "%dx%d   %.1f BASE FPS   GPU %.2f MS   %s   %s   FSR %s   FG %s   AL2 %s",
                 info.width, info.height, info.fps, info.gpuMs, info.rayTracing ? "DXR" : "PROBE",
                 info.asyncSkin ? "ASYNC" : "DIRECT", info.provider.c_str(),
                 info.interpolate ? info.frameGen.c_str() : "OFF", info.antiLag ? "ON" : "OFF");
        rect(304, 4, 1312, 36, ink);
        text(960, 14, 13, b, white, 1, 1, .5f);
    }
    if (info.latency)
        rect(920, 500, 80, 80, info.flash ? white : black);
}
} // namespace ks
