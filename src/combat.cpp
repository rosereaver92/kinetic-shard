#include "combat.hpp"

namespace ks {
Arena::Arena(int round) {
    kind = Enemy(std::clamp(round, 0, 2));
    hero.pos = {0, -2.05f};
    foe.pos = {0, 2.1f};
    foe.yaw = pi;
    foe.hp = foe.maxHp = std::array{145, 160, 230}[index()];
    foe.armor = index();
    nextAttack = kind == Enemy::Mantis ? 370 : 850;
    events.reserve(64);
    sparks.reserve(400);
}

bool Arena::advanceRound() {
    if (phase != Phase::Cleared || now - endAt < 450)
        return false;
    auto record = stats;
    *this = Arena(index() + 1);
    stats = record;
    return true;
}

void Arena::clearControls() {
    heldGuard = heldDraw = false;
    slashQ.clear();
    dashQ.clear();
    guardQ.clear();
    drawQ.clear();
    if (hero.state == Move::Guard || hero.state == Move::Draw)
        hero.set(Move::Idle, now);
}

int Arena::sectorFor(float right, float up) {
    return (int(std::floor(std::atan2(right, up) * (8.f / tau) + 0.5f)) + 8) % 8;
}

float Arena::rand01() {
    randomState ^= randomState << 13;
    randomState ^= randomState >> 17;
    randomState ^= randomState << 5;
    return float(randomState >> 8) * (1.f / 16777216.f);
}

void Arena::emit(Cue c, V2 p, bool e, float h) {
    if (events.size() == 128)
        events.erase(events.begin(), events.begin() + 64);
    events.push_back({c, wall, p, h, e});
}

void Arena::flash(std::string_view text) {
    notice = text;
    noticeAt = now;
}

void Arena::shower(V2 p, float h, int n) {
    clashAt = now;
    while (n-- > 0 && sparks.size() < 380) {
        float a = tau * rand01(), v = 1.6f + rand01() * 8.4f, vy = rand01() * 9 - 3;
        int life = 170 + int(460 * rand01());
        V2 velocity = forward(a) * v;
        // Impulse spans the edge at impact. A short initial spread gives the
        // first frozen pose a visible fan, before particles step under gravity.
        float start = .009f + .044f * rand01();
        sparks.push_back({p + velocity * start, velocity, h + vy * start, vy, life, life});
    }
}

void Arena::particles() {
    for (auto& part : armorPieces) {
        if (part.lostAt < 0 || part.settled)
            continue;
        part.pos += part.velocity * .001f;
        part.vy -= .014f;
        part.y += part.vy * .001f;
        if (part.y < .14f) {
            part.y = .14f;
            part.vy = std::abs(part.vy) * .32f;
            part.velocity = part.velocity * .51f;
            if (part.vy < .56f)
                part.settled = true;
        }
        contain(part.pos);
    }
    for (auto& p : sparks) {
        p.vel = p.vel * .9986f;
        p.pos += p.vel * .001f;
        p.vy -= .018f;
        p.y += p.vy * .001f;
        if (p.y < .018f) {
            p.y = .018f;
            p.vy = std::abs(p.vy) * .39f;
            p.vel = p.vel * .54f;
        }
        --p.life;
    }
    std::erase_if(sparks, [](const Spark& s) { return s.life <= 0; });
}

void Arena::detachArmor() {
    const int slot = index() - foe.armor;
    if (slot < 0 || slot >= int(armorPieces.size()))
        return;
    float side = slot == 0 ? -1.f : 1.f;
    V2 outward = forward(foe.yaw).right() * side;
    float size = kind == Enemy::Heavy ? 1.22f : .98f;
    auto& piece = armorPieces[slot];
    piece.pos = foe.pos + outward * (.29f * size) + forward(foe.yaw) * .11f;
    piece.velocity = outward * 2.7f + forward(hero.yaw) * 1.24f;
    piece.y = foe.y + 1.29f * size;
    piece.vy = 1.6f;
    piece.yaw = foe.yaw;
    piece.spin = side * 9.5f;
    piece.lostAt = now;
    --foe.armor;
}

void Arena::posture(Actor& a) {
    if (a.posture >= 100) {
        bool playerBreak = &a == &hero;
        a.posture = 0;
        a.set(Move::Stun, now, playerBreak ? 860 : 1540);
        if (!playerBreak) {
            openingEnd = now + 1540;
            nextAttack = openingEnd + 380;
            air = crush = punish = false;
        } else {
            guardAt = -9999;
            guardQ.clear();
            drawQ.clear();
        }
        emit(Cue::Shatter, a.pos, !playerBreak);
        flash(playerBreak ? "GUARD BROKEN" : "POSTURE BREAK");
        shower(a.pos, 1.3f, 56);
    } else if (a.posture > 0 && now - a.lastPosture > 1550 && (now - a.lastPosture) % 55 == 0)
        --a.posture;
}

void Arena::slash(bool charged, int dir) {
    hero.charged = charged;
    hero.sector = dir;
    combo = (now - lastSwing < 780) ? (combo % 3) + 1 : 1;
    repeat = (lastSector == dir && now - lastSwing < 1350) ? repeat + 1 : 1;
    lastSector = dir;
    lastSwing = now;
    hero.set(Move::Windup, now, charged ? 58 : std::array{125, 109, 158}[combo - 1]);
    slashQ.clear();
    guardQ.clear();
    if (charged)
        ++stats.draws;
}

void Arena::player(const Input& in, V2 direction) {
    auto& p = hero;
    if (p.duration && p.left(now) <= 0) {
        switch (p.state) {
            case Move::Windup:
                p.set(Move::Cut, now, p.charged ? 140 : 106);
                emit(Cue::Swing, p.pos);
                cutAt = now;
                trailDir = p.sector;
                trailOrigin = p.pos;
                trailYaw = p.yaw;
                drawTrail = p.charged;
                break;
            case Move::Cut:
                p.set(Move::Recover, now, p.charged ? 310 : (combo == 3 ? 292 : 182));
                break;
            case Move::Dash:
            case Move::Recover:
            case Move::Stun:
                p.set(Move::Idle, now);
                p.charged = false;
                break;
            default:
                break;
        }
    }
    if (p.free() || p.state == Move::Draw || p.state == Move::Dash)
        p.yaw = in.yaw;
    if (p.free() || p.state == Move::Draw)
        p.sector = in.sector;
    bool cancel = p.state == Move::Recover && p.left(now) <= 110;
    if (dashQ.pending(now) && now >= dashReady && (p.free() || p.state == Move::Draw || cancel)) {
        dashVector = dashQ.dir;
        p.set(Move::Dash, now, 205);
        dashReady = now + 535;
        dashQ.clear();
        guardQ.clear();
        drawQ.clear();
        slashQ.clear();
        guardAt = -9999;
        emit(Cue::Dash, p.pos);
    } else if (p.state == Move::Draw) {
        if (!in.draw) {
            slash(p.age(now) >= drawMs, p.sector);
        } else if (p.age(now) == drawMs) {
            emit(Cue::Ready, p.pos);
            flash("IAIJUTSU READY");
        }
    } else if (p.free() || cancel) {
        if (guardQ.pending(now) && now >= guardReady && (in.guard || guardQ.until == now + 165)) {
            p.set(Move::Guard, now);
            p.sector = guardDir = guardQ.sector;
            guardAt = now;
            guardReady = now + 235;
            guardAcceptedAt = wall;
            guardQ.clear();
            slashQ.clear();
            drawQ.clear();
        } else if (p.free() && drawQ.pending(now) && in.draw) {
            p.set(Move::Draw, now);
            guardQ.clear();
            drawQ.clear();
            slashQ.clear();
            emit(Cue::Charge, p.pos);
        } else if (p.free() && slashQ.pending(now)) {
            slash(false, slashQ.sector);
        } else if (p.free() && in.guard && p.state != Move::Guard) {
            p.set(Move::Guard, now);
            guardAt = -9999;
        } else if (p.state == Move::Guard && !in.guard && !activeGuard())
            p.set(Move::Idle, now);
    }
    if (p.state == Move::Guard && in.guard)
        heat = std::min(heatMax, heat + 40);
    else if (p.state != Move::Draw && now - lastParry > 300)
        heat = std::max(0, heat - 11);
    if (now - lastParry > 2350)
        chain = 0;
    float speed = p.state == Move::Idle                              ? 4.7f
                  : p.state == Move::Guard                           ? 2.45f
                  : p.state == Move::Draw                            ? 1.85f
                  : (p.state == Move::Stun || p.state == Move::Dead) ? 0.f
                                                                     : 1.55f;
    p.velocity = direction * speed;
    if (p.state == Move::Dash)
        p.velocity = dashVector * (21.f * (1 - p.progress(now)));
    if (p.state == Move::Windup)
        p.velocity += forward(p.yaw) * (p.charged ? 10.3f : 2.7f);
    if (p.state == Move::Cut && p.age(now) < 80)
        p.velocity += forward(p.yaw) * (p.charged ? 13.5f : 3.3f);
    p.pos += p.velocity * .001f;
    contain(p.pos);
}

void Arena::tell(bool counter) {
    auto& e = foe;
    static constexpr int sequences[3][8] = {
        {2, 7, 0, 5, 3, 6, 1, 4}, {7, 3, 1, 5, 6, 0, 4, 2}, {0, 6, 2, 4, 7, 1, 5, 3}};
    e.sector = counter ? ((hero.sector + 4) & 7) : sequences[index()][turn % 8];
    e.yaw = (hero.pos - e.pos).yaw();
    targetAxis = forward(e.yaw);
    punish = counter;
    air = false;
    crush = kind == Enemy::Heavy && turn % 2 == 0;
    dodgeSign = crush ? (turn % 4 == 0 ? 1 : -1) : 0;
    e.set(Move::Windup, now, counter ? 405 : crush ? 1040 : std::array{745, 565, 825}[index()]);
    ++turn;
    emit(Cue::Tell, e.pos, true);
}

void Arena::enemy() {
    auto& e = foe;
    V2 toward = hero.pos - e.pos;
    const float d = toward.len();
    e.velocity = {};
    if (e.duration && e.left(now) <= 0) {
        switch (e.state) {
            case Move::Stun:
            case Move::Recover:
                e.set(Move::Idle, now);
                air = punish = crush = false;
                dodgeSign = 0;
                break;
            case Move::RunWall:
                landing = hero.pos;
                targetAxis = (landing - e.pos).normal();
                e.yaw = targetAxis.yaw();
                e.set(Move::Dive, now, 655);
                e.sector = (turn % 4 == 1 ? 1 : 7);
                emit(Cue::Tell, e.pos, true);
                break;
            case Move::Windup:
            case Move::Dive:
                e.set(Move::Cut, now, crush ? 210 : 135);
                emit(Cue::Swing, e.pos, true);
                break;
            case Move::Cut:
                e.set(Move::Recover, now, crush ? 1220 : air ? 970 : std::array{690, 515, 870}[index()]);
                nextAttack = now + e.duration + std::array{365, 270, 515}[index()];
                break;
            default:
                break;
        }
    }
    if (e.state == Move::Idle) {
        e.yaw = toward.yaw();
        e.y = 0;
        if (kind == Enemy::Ronin) {
            if (mirrorSector != hero.sector) {
                mirrorSector = hero.sector;
                mirrorAt = now + 215;
            }
            if (now >= mirrorAt)
                e.sector = mirrorSector;
        }
        float reach = kind == Enemy::Heavy ? 2.9f : 2.38f;
        if (kind == Enemy::Mantis && now >= nextAttack && turn % 2 == 0) {
            air = true;
            takeoff = e.pos;
            wallPoint = {(e.pos.x > 0 ? 1.f : -1.f) * wallX,
                         std::clamp(hero.pos.z + 1.4f, -wallZ + 1.6f, wallZ - 1.6f)};
            e.set(Move::RunWall, now, 865);
            ++turn;
            ++stats.wallRuns;
        } else if (d <= reach && now >= nextAttack)
            tell();
        else {
            float speed = std::array{2.6f, 4.7f, 2.05f}[index()];
            V2 dir = toward.normal();
            float pace = (d > reach - .33f) ? speed : d < 1.38f ? -1.5f : 0;
            e.velocity = dir * pace +
                         dir.right() * (std::sin(now * .0021f + turn * 1.6f) * (d < reach ? .92f : .42f));
        }
    } else if (e.state == Move::RunWall) {
        float t = e.progress(now);
        e.pos = mix(takeoff, wallPoint, ease(t * 1.55f));
        e.pos.z += std::max(0.f, t - .58f) * 3.3f;
        e.y = 2.65f * ease(t * 1.3f);
        e.yaw = toward.yaw();
    } else if (e.state == Move::Dive) {
        float t = e.progress(now);
        V2 origin = wallPoint + V2{0, 1.386f};
        if (e.left(now) > 215) {
            landing = hero.pos;
            targetAxis = (landing - origin).normal();
            e.yaw = targetAxis.yaw();
        }
        e.pos = mix(origin, landing - targetAxis * 1.22f, ease(t));
        e.y = 2.65f * (1 - t * t) + std::sin(t * pi) * .48f;
    } else if (e.state == Move::Windup) {
        if (e.left(now) > 195) {
            e.yaw = toward.yaw();
            targetAxis = forward(e.yaw);
        }
        if (e.left(now) < 132 && d > 1.16f)
            e.velocity = targetAxis * (crush ? 5.8f : 4.3f);
    } else if (e.state == Move::Cut) {
        e.y = 0;
        if (d > 1.25f && e.age(now) < 65)
            e.velocity = targetAxis * 3.1f;
    } else if (e.state == Move::Stun)
        e.y = std::max(0.f, e.y - .008f);
    e.pos += e.velocity * .001f;
    contain(e.pos);
}

void Arena::playerContact() {
    auto& p = hero;
    auto& e = foe;
    if (p.state != Move::Cut || p.connected || p.age(now) < 25 || e.y > 1.5f || e.hp <= 0)
        return;
    V2 toward = e.pos - p.pos;
    if (toward.len() > (p.charged ? 3.02f : 2.37f) ||
        dot(toward.normal(), forward(p.yaw)) < (p.charged ? .1f : .38f))
        return;
    p.connected = true;
    V2 hit = mix(p.pos, e.pos, .78f);
    bool mirror = kind == Enemy::Ronin && !p.charged && e.state == Move::Idle && e.sector == p.sector;
    bool readable =
        kind == Enemy::Ronin && !p.charged && repeat >= 3 && e.state != Move::Stun && e.state != Move::Cut;
    if (readable || mirror) {
        bindPoint = mix(p.pos, e.pos, .51f);
        bindHeight = 1.37f;
        bindAt = now;
        hit = bindPoint;
        freeze = freezeMs;
        shower(hit, 1.42f, 44);
        emit(Cue::Block, hit, true);
        if (readable) {
            tell(true);
            p.strain(33, now);
            flash("PATTERN READ");
            ++stats.feints;
            repeat = 0;
        } else {
            e.strain(18, now);
            flash("MIRRORED");
        }
        return;
    }
    bool shield = e.armor > 0;
    bool open = now < openingEnd || e.state == Move::Stun;
    bool sealed = kind == Enemy::Heavy && e.armor == 1 && !flankEarned;
    bool armorCut = shield && !sealed && (overclock() || (p.charged && (kind != Enemy::Heavy || open)));
    if (armorCut) {
        detachArmor();
        ++stats.breaks;
        brokenAt = now;
        heat = std::max(0, heat - 26000);
        flash("ARMOR SEVERED");
        emit(Cue::Shatter, hit);
        shower(hit, 1.15f, 80);
    }
    int amount = p.charged ? 42 : (combo == 3 ? 24 : 16);
    if (overclock())
        amount += 8;
    if (open)
        amount += 10;
    if (shield && !armorCut) {
        amount = kind == Enemy::Heavy ? 0 : amount / 4;
        flash(sealed ? "DASH TO FLANK" : "ARMORED");
        emit(Cue::Block, hit);
        shower(hit, 1.1f, 28);
        freeze = freezeMs;
    } else {
        emit(Cue::Hit, hit);
        shower(hit, 1.2f, p.charged ? 56 : 23);
        if (!armorCut && p.charged)
            flash("IAIJUTSU");
        freeze = p.charged || armorCut ? freezeMs : 24;
    }
    ++stats.hits;
    e.hp = std::max(0, e.hp - amount);
    e.lastImpact = now;
    e.strain(p.charged ? 43 : armorCut ? 35 : 18, now);
    if ((p.charged || armorCut) && !crush && e.state != Move::Stun && (!shield || armorCut)) {
        e.set(Move::Stun, now, 520);
        nextAttack = now + 810;
        air = false;
    }
}

void Arena::enemyContact() {
    auto& p = hero;
    auto& e = foe;
    if (e.state != Move::Cut || e.connected || e.hp <= 0)
        return;
    // One contact decision per committed swing, including a miss or i-frame dodge.
    e.connected = true;
    V2 toPlayer = p.pos - e.pos;
    V2 hit = mix(e.pos, p.pos, .67f);
    float reach = crush ? 3.57f : kind == Enemy::Heavy ? 3.13f : air ? 2.74f : 2.55f;
    bool inArc = dot(toPlayer.normal(), targetAxis) > (crush ? .05f : .29f);
    bool side = crush && invulnerable() && dot(dashVector, (-targetAxis).right()) * dodgeSign > .52f;
    if (invulnerable() || side || toPlayer.len() > reach || !inArc) {
        if (side || invulnerable()) {
            ++stats.dodges;
            emit(Cue::Dodge, p.pos);
            if (side) {
                flankEarned = true;
                openingEnd = now + 1400;
                e.strain(42, now);
                flash("FLANK EXPOSED");
            } else
                flash("EVADE");
        }
        return;
    }
    bool facing = dot(-toPlayer.normal(), forward(p.yaw)) > .22f;
    bool aligned = facing && p.state == Move::Guard && matches(p.sector, e.sector);
    if (aligned && !crush) {
        bindAt = now;
        bindPoint = mix(e.pos, p.pos, .51f) + forward(p.yaw).right() * (.225f * sinf(e.sector * pi / 4));
        bindHeight = 1.32f + .22f * cosf(e.sector * pi / 4);
        hit = bindPoint;
    }
    if (aligned && activeGuard() && !crush) {
        chain = now - lastParry <= 2350 ? std::min(chain + 1, 5) : 1;
        lastParry = now;
        ++stats.parries;
        guardAt = -9999;
        heat = std::min(heatMax, heat + 21000 + chain * 3200);
        e.strain(32 + chain * 7 + (air ? 17 : 0), now);
        p.posture = std::max(0, p.posture - 32);
        e.set(Move::Stun, now, air ? 1000 : 735);
        nextAttack = now + e.duration + 410;
        air = punish = false;
        emit(Cue::Parry, hit);
        flash(chain > 1 ? "CHAIN PARRY" : "PERFECT PARRY");
        freeze = freezeMs;
        shower(hit, bindHeight, 88);
    } else if (aligned && !crush) {
        p.strain(air ? 100 : kind == Enemy::Heavy ? 66 : 34, now);
        ++stats.blocks;
        freeze = freezeMs;
        shower(hit, bindHeight, 44);
        flash("BLOCK");
        emit(Cue::Block, hit);
        p.pos += targetAxis * .26f;
    } else {
        int damage = crush ? 36 : punish ? 27 : air ? 24 : kind == Enemy::Heavy ? 28 : 17;
        stats.damage += std::min(damage, p.hp);
        p.hp = std::max(0, p.hp - damage);
        p.lastImpact = hitAt = now;
        p.strain(air ? 51 : crush ? 65 : 23, now);
        p.set(Move::Stun, now, crush ? 480 : 315);
        p.pos += targetAxis * (crush ? .79f : .38f);
        freeze = 32;
        shower(hit, 1.26f, 32);
        emit(Cue::Hit, hit, true);
        flash(crush ? "DODGE THE CLEAVER" : air ? "DIVE STRIKE" : "HIT");
    }
}

void Arena::settle() {
    V2 gap = foe.pos - hero.pos;
    float d = gap.len();
    const float minimum = kind == Enemy::Heavy ? 1.64f : 1.38f;
    if (d < minimum && foe.y < .85f) {
        V2 normal = d < .0001f ? forward(hero.yaw) : gap.normal();
        V2 push = normal * (minimum - d);
        hero.pos += push * -.42f;
        foe.pos += push * .58f;
    }
    contain(hero.pos);
    contain(foe.pos);
    posture(hero);
    posture(foe);
    if (hero.hp <= 0 || foe.hp <= 0) {
        bool loss = hero.hp <= 0;
        auto& victim = loss ? hero : foe;
        phase = loss ? Phase::Lost : kind == Enemy::Heavy ? Phase::Won : Phase::Cleared;
        endAt = now;
        victim.set(Move::Dead, now, 990);
        (loss ? foe : hero).set(Move::Idle, now);
        shower(victim.pos, 1.4f, 118);
        emit(Cue::Death, victim.pos, !loss);
        freeze = freezeMs;
    }
}

void Arena::tick(Input in) {
    ++wall;
    if (phase != Phase::Duel) {
        if (freeze > 0) {
            --freeze;
            return;
        }
        ++now;
        particles();
        return;
    }
    in.sector = std::clamp(in.sector, 0, 7);
    V2 f = forward(in.yaw);
    V2 m = (f * in.move.z + f.right() * in.move.x).normal();
    if (in.attack)
        slashQ.push(now, in.sector);
    if (in.dash)
        dashQ.push(now, in.sector, m.len2() > .1f ? m : -f);
    if (in.guardEdge || (in.guard && !heldGuard))
        guardQ.push(now, in.sector);
    if (in.drawEdge || (in.draw && !heldDraw))
        drawQ.push(now, in.sector);
    heldGuard = in.guard;
    heldDraw = in.draw;
    if (freeze > 0) {
        --freeze;
        return;
    }
    particles();
    player(in, m);
    enemy();
    // A perfectly timed defensive contact resolves before a simultaneous normal cut.
    enemyContact();
    playerContact();
    settle();
    ++now;
}
} // namespace ks
