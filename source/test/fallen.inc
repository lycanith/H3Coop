// L1: who waits in the Hub, who's fetched (fallen_rules.h), played at random
#include "../src/fallen_rules.h"
#include <deque>
static void FallenChecks() {
    int stuck = 0, sameStage = 0, together = 0, waits = 0, fetched = 0, alone = 0, freed = 0;
    for (int round = 0; round < 4000; round++) {
        srand(round + 1);
        const int n = 2 + round % 3, seed = 100 + round;
        struct Msg { int at; bool died, live; uint32_t stage; };
        struct P { bool alive = true, ended = false; uint32_t stage = 0; FallenMe me; FallenPeer of[4]; std::deque<Msg> in[4]; int deciding = 0, idle = 0; } p[4];
        for (int i = 0; i < n; i++) for (int j = 0; j < n; j++) p[i].of[j] = {i != j, i != j, seed, 0, false, 0, ~0u};
        auto tell = [&](int who, int t, bool died) { for (int j = 0; j < n; j++) if (j != who) p[j].in[who].push_back({t + rand() % 7, died, p[who].alive && !p[who].ended, p[who].stage}); };
        for (int t = 0; t < 400; t++) {
            const bool quiet = t > 300;  // nothing new any more: it has to settle
            for (int i = 0; i < n; i++) for (int j = 0; j < n; j++) while (!p[i].in[j].empty() && p[i].in[j].front().at <= t) {
                Msg m = p[i].in[j].front(); p[i].in[j].pop_front(); FallenPeer& o = p[i].of[j];
                if (m.died) { o.down = true, o.downSeed = seed, o.downStage = m.stage; continue; }
                o.live = m.live, o.stage = m.stage, o.seed = seed; if (m.live) o.down = false; }
            int alive = 0; for (int i = 0; i < n; i++) alive += p[i].alive && !p[i].ended;
            for (int i = 0; i < n; i++) {
                P& a = p[i];
                if (a.alive && !a.ended && !quiet && rand() % 60 == 0) {  // dies
                    if (!FallenAnyAlive(a.of, n, seed)) { a.alive = false, a.ended = true, tell(i, t, false), alone++; continue; }
                    a.me = {true, seed, a.stage}, a.alive = false, a.deciding = 3, tell(i, t, true), tell(i, t, false); continue; }
                if (a.deciding && --a.deciding == 0) { uint32_t to; if (FallenNext(a.me, a.of, n, &to) == FALL_FREE) a.ended = true, a.me.down = false, together++; continue; }
                if (a.alive && !a.ended && !quiet && rand() % 50 == 0) { a.stage++; tell(i, t, false); continue; }
                if (a.alive && !a.ended) for (int j = 0; j < n; j++) if (a.of[j].live && a.of[j].stage > a.stage) { a.stage = a.of[j].stage; tell(i, t, false); break; }  // follows
                if (a.me.down && !a.deciding) {
                    uint32_t to = 0; int w = FallenNext(a.me, a.of, n, &to);
                    if (w == FALL_WAIT) waits++;
                    if (w == FALL_FETCH) { sameStage += to == a.me.stage; a.stage = to, a.alive = true, a.me.down = false, fetched++; tell(i, t, false); }
                    if (w == FALL_FREE) freed++;
                }
            }
        }
        int left = 0; for (int i = 0; i < n; i++) left += p[i].alive && !p[i].ended;
        for (int i = 0; i < n; i++) { uint32_t to = 0; if (p[i].me.down && !left && FallenNext(p[i].me, p[i].of, n, &to) != FALL_FREE) stuck++; }
    }
    printf("  L1, 4000 runs: fetched %d times, %d ended by the last one, %d by all at once, %d steps waited\n", fetched, alone, together, waits);
    Check(2400, fetched > 1000 && waits > 1000, "whoever dies waits, and is fetched at the next stage");
    Check(2401, !sameStage, "...never back into the stage they died in");
    Check(2402, !stuck && freed > 0, "nobody waits for a run nobody is in any more");
    Check(2403, together > 0 && alone > 100, "all at once, or the last one: the run is over");
    FallenPeer f = {true, true, 5, 0, true, 5, 0}; uint32_t to = 0;
    Check(2404, !FallenAlive(f, 5) && (f.stage = 1, FallenAlive(f, 5)) && !FallenAlive(f, 6) && FallenNext({true, 5, 0}, &f, 1, &to) == FALL_FETCH && to == 1 &&
          (f.here = false, FallenNext({true, 5, 0}, &f, 1, &to) == FALL_FREE), "dead there, alive a stage further, another run, gone");
}
