// actions.inc's rules, without the game
#include <cstdio>
#include <cstdlib>
#include <random>
#include <deque>
#include <map>
#include "../src/actions_rules.h"
#include "../src/chipr_rules.h"
#include "../src/nudge_rules.h"
#include "../src/hold_rules.h"

static int fails = 0, checks = 0;
static void Check(bool ok, const char* what) {
    checks++;
    if (!ok) fails++, printf("FAIL %s\n", what);
    else printf("%s OK\n", what);
}

// A copy like the game's
struct FakeGun {
    ActState s;
    void Step(bool follower) {
        if (follower && s.hinge && !s.locked) s.angle *= 0.9f;  // its own spring
        if (follower && s.hinge && !s.locked && fabsf(s.angle) < 1.f) s.locked = true, s.angle = 0;  // latches itself
    }
    void Apply(const ActState& want) {
        ActPlan p = ActPlanFor(s, want);
        if (p.unlock) s.locked = false;
        if (p.lock) s.locked = true, s.angle = 0;
        if (p.angle) s.angle = want.angle;
        if (p.fb) s.fbOpen = want.fbOpen, s.fbPos = want.fbPos;
    }
};

static int Run(unsigned seed, int lossPct, bool off) {
    std::mt19937 rng(seed);
    FakeGun owner, follower;
    owner.s.hinge = follower.s.hinge = true;
    owner.s.fb = follower.s.fb = true;
    ActState sent, want;
    bool haveWant = false;
    double sentAt = -1e9, changedAt = -1e9, gotAt = -1e9;
    int bad = 0;
    double dt = 1.0 / 90;
    for (int f = 0; f < 90 * 60; f++) {
        double now = f * dt;
        // the owner opens and shuts it at random, and moves the lever
        if (rng() % 300 == 0) {
            if (owner.s.locked) owner.s.locked = false, owner.s.angle = 20.f + rng() % 40;
            else owner.s.locked = true, owner.s.angle = 0;
        }
        if (rng() % 200 == 0) {
            owner.s.fbOpen = !owner.s.fbOpen;
            owner.s.fbPos = owner.s.fbOpen ? 1.f : 0.f;
        }
        bool differs = ActDiffers(owner.s, sent);
        if (differs) changedAt = now;
        if (ActDue(now, sentAt, changedAt, differs, ActAtRest(owner.s))) {
            sent = owner.s, sentAt = now;
            if ((int)(rng() % 100) >= lossPct) want = owner.s, haveWant = true, gotAt = now;
        }
        follower.Step(true);
        if (!off && haveWant && now - gotAt < 30.0) follower.Apply(want);
        // 2 s after the owner's last change, the copy must be the same
        if (now - changedAt > 2.0 && (follower.s.locked != owner.s.locked || follower.s.fbOpen != owner.s.fbOpen ||
                                      (!owner.s.locked && fabsf(follower.s.angle - owner.s.angle) > 1.f)))
            bad++;
    }
    return bad;
}

// ==== chip slots (chipr_rules.h, 93): two games, each with the same 3 slots; both take, pull out ====
// put in and drop chips at random
static const int kSl = 3;
struct ChMsg { double at; int kind; uint32_t id, epoch; uint32_t s[kSl]; bool mine[kSl]; int slot; };  // kind: 0 list, 1 claim, 2 "I keep it", 3 the level's chip in a slot is this one now
struct ChItem { bool mine = false; uint32_t epoch = 0; };
struct ChGame {
    bool host;
    std::map<uint32_t, ChItem> items;
    uint32_t slot[kSl] = {}, hand = 0, sent[kSl] = {7, 7, 7}, nextId;
    bool sentMine[kSl] = {}, twin[kSl] = {}, known = false;
    ChMsg said = {};
    double odd[kSl] = {}, lastArrive = 0;
    std::deque<ChMsg> in;
};
static int g_chYields = 0;
static bool ChipsRun(unsigned seed, bool off) {
    std::mt19937 rng(seed);
    ChGame g[2];
    g[0].host = true, g[1].host = false, g[0].nextId = 100, g[1].nextId = 200;
    for (int k = 0; k < 2; k++) g[k].slot[0] = kChipUnshared;       // the level's, in both
    g[0].slot[1] = kChipUnshared;                                    // only in the host's
    for (uint32_t id = 1; id <= 4; id++) for (int k = 0; k < 2; k++) g[k].items[id].mine = (int)(id & 1) == k;
    double dt = 1 / 90.0;
    auto send = [&](int k, ChMsg m, double now) {
        ChGame& o = g[!k];
        double lag = 0.02 + (rng() % 100) / 1000.0 + (rng() % 10 < 3 ? 0.2 : 0);
        o.lastArrive = m.at = fmax(o.lastArrive, now + lag);
        o.in.push_back(m);
    };
    auto unslot = [](ChGame& a, uint32_t id) { for (auto& s : a.slot) if (s == id) s = 0; };
    for (int f = 0; f < 90 * 40; f++) {
        double now = f * dt;
        bool quiet = now > 32;
        for (int k = 0; k < 2; k++) {
            ChGame& a = g[k];
            while (!a.in.empty() && a.in.front().at <= now) {
                ChMsg m = a.in.front(); a.in.pop_front();
                if (m.kind == 0) a.said = m, a.known = true;
                else if (m.kind == 3) {
                    if (a.slot[m.slot] == kChipUnshared && rng() % 2) a.slot[m.slot] = 0;  // sometimes its double isn't found: the rules have to
                    a.items[m.id].mine = false, a.items[m.id].epoch = m.epoch;
                } else if (a.items.count(m.id)) {
                    ChItem& it = a.items[m.id];
                    if (m.kind == 2) { if (m.epoch >= it.epoch) { it.mine = false, it.epoch = m.epoch; if (a.hand == m.id) a.hand = 0; } continue; }
                    if (m.epoch < it.epoch) { if (it.mine) { ChMsg r = {}; r.kind = 2, r.id = m.id, r.epoch = it.epoch; send(k, r, now); } continue; }
                    if (it.mine && a.hand == m.id) { it.epoch = m.epoch + 1; ChMsg r = {}; r.kind = 2, r.id = m.id, r.epoch = it.epoch; send(k, r, now); continue; }
                    if (it.mine && m.epoch == it.epoch && a.host) continue;
                    it.mine = false, it.epoch = m.epoch;
                }
            }
            auto share = [&](int i) { uint32_t id = a.nextId++; a.items[id].mine = true; a.slot[i] = id; ChMsg m = {}; m.kind = 3, m.id = id, m.slot = i; send(k, m, now); return id; };
            if (!quiet && rng() % 25 == 0) {  // a hand does something
                int i = rng() % kSl;
                if (!a.hand) {
                    // the level's chip: only one of the two reaches for it
                    uint32_t id = 0;
                    if (rng() % 2) { auto it = a.items.begin(); std::advance(it, rng() % a.items.size()); id = it->first; }
                    else if (a.slot[i] == kChipUnshared) { if (k == (int)(seed & 1)) id = share(i); }
                    else id = a.slot[i];
                    if (id) { a.hand = id; ChItem& it = a.items[id]; if (!it.mine) { it.mine = true, it.epoch++; ChMsg m = {}; m.kind = 1, m.id = id, m.epoch = it.epoch; send(k, m, now); } }
                } else if (rng() % 2) {
                    bool in = false; for (auto s : a.slot) in |= s == a.hand;
                    if (in) unslot(a, a.hand); else if (!a.slot[i]) a.slot[i] = a.hand;
                } else a.hand = 0;
            }
            if (quiet) a.hand = 0;
            if (off) continue;
            // the rules, as chipr.inc plays them
            ChipSaid sd[kSl];
            for (int i = 0; i < kSl; i++) sd[i].known = a.known, sd[i].id = a.said.s[i], sd[i].theirs = a.said.mine[i], sd[i].ownedHere = a.items.count(a.said.s[i]) && a.items[a.said.s[i]].mine;
            for (int i = 0; i < kSl; i++) {
                ChipHere c; c.id = a.slot[i], c.mine = a.items.count(c.id) && a.items[c.id].mine;
                sd[i].twin = a.twin[i] = ChipTwin(a.twin[i], c, sd[i]);
                ChipDo w = ChipSlotRule(a.host, c, sd[i]);
                if (w != CD_DROP && w != CD_SHARE) a.odd[i] = 0;
                if (w == CD_OUT) a.slot[i] = 0;
                if (w == CD_YIELD) a.slot[i] = 0, g_chYields++;
                if (w == CD_DROP || w == CD_SHARE) {
                    if (!a.odd[i]) a.odd[i] = now;
                    if (now - a.odd[i] < (sd[i].twin ? 0.1 : 3.0)) continue;
                    a.odd[i] = 0;
                    if (w == CD_DROP) a.slot[i] = 0; else share(i);
                }
            }
            for (int i = 0; i < kSl; i++) {
                uint32_t w = ChipWanted(sd[i]); bool in = false; for (auto s : a.slot) in |= s == w;
                if (!a.slot[i] && w && a.items.count(w) && a.hand != w && !in) a.slot[i] = w;
            }
            ChMsg m = {}; bool news = false;
            for (int i = 0; i < kSl; i++) { m.s[i] = a.slot[i], m.mine[i] = a.items.count(a.slot[i]) && a.items[a.slot[i]].mine; news |= m.s[i] != a.sent[i] || m.mine[i] != a.sentMine[i]; }
            if (news) { for (int i = 0; i < kSl; i++) a.sent[i] = m.s[i], a.sentMine[i] = m.mine[i]; send(k, m, now); }
        }
    }
    bool ok = g[0].items.size() == g[1].items.size();                                       // none lost
    for (int i = 0; i < kSl; i++) {
        ok &= g[0].slot[i] == g[1].slot[i];                                                  // the same in each slot
        for (int j = 0; j < i; j++) ok &= !g[0].slot[i] || g[0].slot[i] == kChipUnshared || g[0].slot[i] != g[0].slot[j];  // none twice
    }
    for (auto& it : g[0].items) ok &= g[1].items.count(it.first) && it.second.mine != g[1].items[it.first].mine;  // each somebody's, once
    return ok;
}

// ==== pushing one thing (nudge_rules.h, 120): two games, one hand each; both walk up to it at random and ====
// push it, also at once and against each other
struct NudgeSim { int pushes = 0, moved = 0, bad = 0, loose = 0; };
static NudgeSim NudgeRun(unsigned seed, int loss, bool off) {
    struct Msg { double at; int kind; uint32_t epoch; float x; };  // 0 a pose, 1 a claim
    struct Game { bool mine; uint32_t epoch = 1; float x = 0, target = 0, hand = 1, to = 1, handV = 0; bool pushing = false; Nudge n; double still = 0, sent = 0, looseAlone = 0; std::vector<Msg> in; float lastSent = 0; } g[2];
    g[0].mine = true, g[1].mine = false;
    srand(seed);
    NudgeSim r;
    double two = 0;
    for (int f = 0; f < 90 * 40; f++) {
        double t = 10 + f / 90.0;
        bool quiet = f > 90 * 34;  // the last 6 s nobody touches anything
        for (int k = 0; k < 2; k++) {
            Game &a = g[k], &b = g[1 - k];
            auto tell = [&](int kind, float x) { if (kind || rand() % 100 >= loss) b.in.push_back({t + 0.05 + (rand() % 30) / 1000.0, kind, a.epoch, x}); };
            for (size_t i = 0; i < a.in.size();) {
                Msg m = a.in[i];
                if (m.at > t) { i++; continue; }
                a.in.erase(a.in.begin() + i);
                if (m.kind == 1) {
                    if (m.epoch < a.epoch || (a.mine && m.epoch == a.epoch && k == 0)) continue;  // a tie: the host keeps it
                    if (a.mine) NudgeOwner(a.n, t);
                    a.mine = false, a.epoch = m.epoch, a.target = m.x, a.still = t;
                } else if (!a.mine && m.epoch >= a.epoch) {
                    a.epoch = m.epoch;
                    if (fabsf(m.x - a.target) > 0.004f) a.still = t;
                    a.target = m.x;
                }
            }
            float was = a.hand;
            if (rand() % 60 == 0) a.to = quiet ? a.x + 3 : a.x + (rand() % 200 - 100) / 100.0f, a.handV = 0.2f + (rand() % 150) / 100.0f;
            if (quiet && fabsf(a.to - a.x) < 1) a.to = a.x + 3;
            float step = a.handV / 90, d = a.to - a.hand;
            a.hand += d > step ? step : d < -step ? -step : d;
            bool touch = (was - a.x) * (a.hand - a.x) <= 0 && a.hand != was;  // the hand goes through where it lies: it takes it along
            if (quiet) touch = false;
            r.pushes += touch && !a.mine;
            if (touch && (a.mine || a.n.free)) a.x = a.hand + (a.hand > was ? 0.02f : -0.02f), r.moved += !a.mine;
            if (a.mine) {
                bool moved = fabsf(a.x - a.lastSent) > 0.001f;
                if (t - a.sent > (moved ? 1 / 30.0 : 0.1)) a.sent = t, a.lastSent = a.x, tell(0, a.x);
                continue;
            }
            if (!off) {
                NudgeIn i;
                i.now = t, i.may = true, i.still = t - a.still >= kNudgeRest, i.reach = fabsf(a.hand - a.x), i.pushing = fabsf(a.hand - was) * 90;
                i.soon = i.pushing > 0.5f ? i.reach / i.pushing : 1e9f, i.off = fabsf(a.x - a.target), i.touched = touch;
                if (NudgeStep(a.n, i) == NU_TAKE) a.mine = true, a.epoch++, NudgeOwner(a.n, t), tell(1, a.x), a.sent = t, a.lastSent = a.x;
                a.looseAlone = a.n.free && i.reach > 0.6f ? a.looseAlone + 1 / 90.0 : 0;
                if (a.looseAlone > 0.6) r.loose++;
            }
            if (!a.mine && !a.n.free) a.x += (a.target - a.x) * 0.28f;
        }
        two = g[0].mine == g[1].mine ? two + 1 / 90.0 : 0;
        if (two > 0.5) r.bad++;
    }
    if (g[0].mine == g[1].mine || g[0].n.free || g[1].n.free || fabsf(g[0].x - g[1].x) > 0.005f) r.bad += 1000;
    return r;
}
static void NudgeRules() {
    Nudge s;
    NudgeIn i;
    i.now = 10, i.may = true, i.still = true, i.reach = 1;
    Check(NudgeStep(s, i) == NU_NOTHING, "a thing of the friend's nobody is near stays held still (120)");
    i.reach = 0.2f, i.may = false;
    Check(NudgeStep(s, i) == NU_NOTHING, "...one they hold or wear too, however near your hand is (120)");
    i.may = true;
    Check(NudgeStep(s, i) == NU_FREE && s.free, "...one that lies still near your hand is let loose before you touch it (120)");
    i.now += 0.1, i.touched = true;
    Check(NudgeStep(s, i) == NU_NOTHING && s.free, "...touching it alone doesn't take it (120)");
    i.touched = false, i.now += 0.1, i.reach = 0, i.pushing = 0.3f, i.off = 0.015f;
    Check(NudgeStep(s, i) == NU_TAKE && !s.free, "...moving it does (120)");
    NudgeOwner(s, i.now), i.off = 0, i.now += 0.2;
    Check(NudgeStep(s, i) == NU_NOTHING, "...it changed owner just now: a touch doesn't take it back at once (120)");
    i.now += 0.3;
    Check(NudgeStep(s, i) == NU_FREE, "...0.4 s later it may (120)");
    i.reach = 0.3f, i.pushing = 0, i.off = 0.03f, i.now += 1;
    Check(NudgeStep(s, i) == NU_HOLD && s.againAt > i.now + 1, "one that moved with nobody at it goes back, and isn't let loose again at once (120)");
    s = Nudge(), i.off = 0, i.reach = 0.1f;
    NudgeStep(s, i), i.still = false;
    Check(NudgeStep(s, i) == NU_HOLD, "the friend moves theirs: ours follows it again (120)");
    int bad = 0, loose = 0, pushes = 0, moved = 0;
    for (unsigned k = 1; k <= 40; k++) {
        NudgeSim r = NudgeRun(k, 30, false);
        bad += r.bad != 0, loose += r.loose, pushes += r.pushes, moved += r.moved;
    }
    printf("  (nudge: %d pushes at the friend's thing, %d moved it; %d runs went wrong, loose with nobody near for %d frames)\n", pushes, moved, bad, loose);
    Check(!bad && !loose, "both push one thing at random, 40 runs with 30 % loss: one owner, the same place in the end, never loose for good (120)");
    NudgeSim was = NudgeRun(1, 0, true);
    Check(moved > 100 && was.pushes > 0 && was.moved == 0, "...and what's pushed moves at once; without it (NUDGE_OFF) never (120)");
}

int main() {
    int chBad = 0, chOff = 0;
    for (unsigned s = 1; s <= 400; s++) if (!ChipsRun(s, false)) { if (!chBad++) printf("chips: seed %u ends differently\n", s); }
    for (unsigned s = 1; s <= 20; s++) chOff += !ChipsRun(s, true);
    Check(!chBad, "chip slots: 400 random games, both at once, late messages: the same chips in the same slots, none lost, none twice (93)");
    Check(g_chYields > 20, "...and both did put chips into one slot at once now and then");
    Check(chOff > 10, "without (CHIPR_OFF) they end differently (shows the test can fail)");
    {   // 108: a chip that locks and slides in: their word 15 times a second, ours 90 frames a second
        float shown = 0.6f, said = 0.6f, theirs = 0.6f, back = 0, jump = 0;
        for (int f = 0; f < 120; f++) {
            theirs = theirs > 2 / 90.f ? theirs - 2 / 90.f : 0;
            if (f % 6 == 0) said = theirs;
            float was = shown;
            shown = ChipGlide(shown, said, 1 / 90.f);
            if (shown - was > back) back = shown - was;
            if (was - shown > jump) jump = was - shown;
        }
        Check(back <= 0 && jump < 0.05f && shown == 0, "the friend's chip glides in: never back, no jumps, all the way in (108)");
    }
    // the rules
    ActState shut;
    shut.hinge = true;
    ActState open = shut;
    open.locked = false, open.angle = 35;
    Check(ActAtRest(shut) && !ActAtRest(open), "shut is at rest, open isn't");
    ActPlan p = ActPlanFor(shut, open);
    Check(p.unlock && p.angle && !p.lock, "a shut copy of an open gun: unlatched and its hinge set");
    p = ActPlanFor(open, shut);
    Check(p.lock && !p.unlock, "an open copy of a shut gun: latched");
    ActState lever;
    lever.fb = true;
    ActState leverOpen = lever;
    leverOpen.fbOpen = true, leverOpen.fbPos = 1;
    Check(ActPlanFor(lever, leverOpen).fb && !ActAtRest(leverOpen), "a lever open for the owner: the copy's lever state set (101)");
    Check(!ActPlanFor(leverOpen, leverOpen).fb, "nothing to do when the same");
    Check(ActDue(10.0, 9.0, 9.5, false, true) && !ActDue(10.0, 9.9, 9.5, false, true), "just shut: said again for 1.5 s");
    Check(!ActDue(20.0, 19.0, 5.0, false, true) && ActDue(20.0, 16.9, 5.0, false, true), "at rest: every 3 s");
    // 101: whose lever it is, and the lever moved by a hand
    Check(OpensByLever(BT_FALLING) && !OpensByHinge(BT_FALLING) && OpensByHinge(BT_BREAK) && OpensByHinge(BT_DERRINGER), "the Martini-Henry opens by a lever, a coach gun by its hinge");
    ActState reset = leverOpen;
    reset.fbReset = true;
    Check(ActPlanFor(leverOpen, reset).fb && ActDiffers(leverOpen, reset), "a round put in while it's open: known to the copy as well (101)");
    {
        float ax[3] = {1, 0, 0}, from[3] = {0.3f, 0, -1}, to[3] = {-0.2f, sinf(0.5f), -cosf(0.5f)};
        Check(fabsf(TurnAbout(ax, from, to) - 28.65f) < 0.1f && fabsf(TurnAbout(ax, to, from) + 28.65f) < 0.1f, "how far a hand is ahead of the lever, about its axis only");
    }
    for (int sign = 1; sign >= -1; sign -= 2) {  // some levers go the other way round
        LeverCfg c;
        c.range = 60.f * sign, c.resist = 15, c.ejectAt = 0.7f, c.ejectResist = 10, c.loaded = true;
        ActState s;
        s.fb = true;
        int thrown = 0, shut = 0;
        auto pull = [&](float to, int frames) { for (int i = 0; i < frames; i++) { LeverMove m = LeverStep(s, (to - s.fbPos * 60) * sign, c); thrown += m.eject, shut += m.shut; if (m.eject) c.loaded = false; } };
        pull(12, 90);
        bool tight = !s.fbOpen;
        pull(45, 90);
        bool stops = s.fbOpen && fabsf(s.fbPos - 0.7f) < 0.01f && !thrown;
        pull(75, 90);
        bool out = s.fbPos == 1 && thrown == 1;
        c.loaded = true;  // a new one is put in
        pull(-10, 90);
        Check(tight && stops && out && !s.fbOpen && s.fbPos == 0 && thrown == 1 && shut == 1, sign > 0 ? "a lever: a small tug doesn't open it, it stops at the hull, a good pull throws it out once, a new round stays in, shut" : "...the same for one that turns the other way");
        LeverStep(s, NAN, c);
        Check(s.fbPos == 0 && !s.fbOpen, "...nonsense from the network does nothing");
    }
    PartSaid said;
    said.hand = 1, said.at = 10;
    Check(!PartHandTakes(said, 2, 10.1) && PartHandTakes(said, 1, 10.1) && PartHandTakes(said, 2, 10.5), "one hand at a time on it");
    NudgeRules();
    // 1210: how their gun sits in their hand (hold_rules.h): the hand moves, what it says is 1 cm off, now ahead, now behind
    {
        auto shake = [](bool steady) {
            HoldSteady s;
            float at = 0, said = 0, was = 0, sum = 0;
            for (int i = 0; i < 1200; i++) {
                if (i % 4 == 0) said = (i / 4) % 2 ? 0.01f : -0.01f;
                const float off[6] = {said - at, 0, 0, 0, 0, 0}, r = steady ? HoldRate(s, off, 1 / 120.f) : 40.f;
                at += (said - at) * (1 - expf(-r / 120.f));
                if (i > 240) sum += fabsf(at - was);
                was = at;
            }
            return sum / 960 * 1000;
        };
        const float with = shake(true), without = shake(false);
        printf("  (it moves %.2f mm a frame, %.2f without)\n", with, without);
        Check(with < 0.2f * without && without > 1, "their gun doesn't tremble in their hand while it moves (120, 1210)");
        HoldSteady s;
        float at = 0;
        for (int i = 0; i < 48; i++) {
            const float off[6] = {0.05f - at, 0, 0, 0, 0, 0};
            at += off[0] * (1 - expf(-HoldRate(s, off, 1 / 120.f) / 120.f));
        }
        printf("  (gripped 50 mm further on: %.1f mm after 0.4 s)\n", at * 1000);
        Check(at > 0.042f, "...they take it differently: it's there within 0.4 s (120, 1211)");
    }
    // played at random, with lost packets
    int worst = 0;
    for (unsigned s = 1; s <= 20; s++) {
        int b = Run(s, 30, false);
        if (b > worst) worst = b;
    }
    Check(worst == 0, "30 % loss, 20 runs of a minute: the copy is like the owner's 2 s after each change");
    int without = 0;
    for (unsigned s = 1; s <= 5; s++) without += Run(s, 0, true);
    Check(without > 0, "without (BREAK68_OFF): the copy's own spring shuts it again (shows the test can fail)");
    printf("actions: %d checks, %d failed (frames out of step without the fix: %d)\n", checks, fails, without);
    return fails ? 1 : 0;
}
