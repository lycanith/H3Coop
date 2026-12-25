// The rules alone, without any game call; played at random by several players in fallen.inc (held_test)
#pragma once
#include <stdint.h>
#include <vector>

struct FallenPeer {              // another player, as they last said
    bool here = false;           // connected
    bool live = false;           // alive in a level, or between two of them
    int32_t seed = 0;            // ...of this run
    uint32_t stage = ~0u;        // ...in this stage
    bool down = false;           // they said they died...
    int32_t downSeed = 0;        // ...in this run
    uint32_t downStage = ~0u;    // ...in this stage
    bool over = false;           // the level they're alive in is over for them (the scoreboard)
};
struct FallenMe {
    bool down = false;
    int32_t seed = 0;
    uint32_t stage = ~0u;
};
enum { FALL_FREE, FALL_WAIT, FALL_FETCH };

static bool FallenAlive(const FallenPeer& p, int32_t seed) {
    return p.here && p.live && p.seed == seed && !(p.down && p.downSeed == seed && p.downStage == p.stage);
}
static bool FallenAnyAlive(const FallenPeer* p, int n, int32_t seed) {
    for (int i = 0; i < n; i++)
        if (FallenAlive(p[i], seed)) return true;
    return false;
}
// Somebody who's out of a run: nothing holds them, they wait, or they may go into `*to`
static int FallenNext(const FallenMe& me, const FallenPeer* p, int n, uint32_t* to) {
    if (!me.down) return FALL_FREE;
    int what = FALL_FREE;
    for (int i = 0; i < n; i++) {
        if (!FallenAlive(p[i], me.seed)) continue;
        if (p[i].stage != me.stage && !p[i].over) {
            *to = p[i].stage;
            return FALL_FETCH;
        }
        what = FALL_WAIT;
    }
    return what;
}

// For the menu: not waiting; it's not possible yet; it is once a class is picked; it is
enum { RB_NONE, RB_WAIT, RB_CLASS, RB_READY };
static int FallenMay(int next, bool needsClass) { return next == FALL_FREE ? RB_NONE : next == FALL_WAIT ? RB_WAIT : needsClass ? RB_CLASS : RB_READY; }

// The level is loaded and you stand in it: is anybody there still?
enum { ARR_STAY, ARR_AGAIN, ARR_OVER };
static int FallenArrive(const FallenPeer* p, int n, int32_t seed, uint32_t stage) {
    int what = ARR_OVER;
    for (int i = 0; i < n; i++) {
        if (!FallenAlive(p[i], seed)) continue;
        if (p[i].stage == stage && !p[i].over) return ARR_STAY;
        what = ARR_AGAIN;
    }
    return what;
}

struct FallenXp { uint32_t stage; int paid; bool own, told; };
static int FallenXpDue(std::vector<FallenXp>& rows, uint32_t stage, int xp, bool own) {
    FallenXp* r = nullptr;
    for (auto& x : rows)
        if (x.stage == stage) r = &x;
    if (!r) rows.push_back({stage, 0, false, false}), r = &rows.back();
    if (own ? r->own : r->told) return own ? xp : 0;  // a second own one is something else the game gives, not the scoreboard's
    (own ? r->own : r->told) = true;
    const int due = xp > r->paid ? xp - r->paid : 0;
    r->paid += due;
    return due;
}
