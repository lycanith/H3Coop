// ==== levers: one lever for both ====
// Included by world.inc, after tubes.inc
// What a lever does when it's pulled all the way happens only in the game of whoever pulled it

static const char kLeverMagic[4] = {'H', '3', 'A', '1'};

struct LeverApi {
    bool tried = false, ok = false;
    Il2CppObject *handleType = nullptr, *leverType = nullptr;
    const MethodInfo* mShow = nullptr;  // InteractionAphysical.OnUpdate: puts the handle where `position` says
    size_t offInter = 0, offRefT = 0, offPos = 0, offVel = 0, offRest = 0, offHands = 0, offLever = 0, offCan = 0;
} LV;

static void ResolveLevers() {
    LV.tried = true;
    Il2CppClass *A = FindClass("Footlong", "InteractionAphysical"), *I = FindClass("Footlong", "Interactable"),
                *L = FindClass("Footlong", "LeverAphysical");
    if (!A || !I) return;
    LV.offInter = FieldOff(A, "<Interactable>k__BackingField");
    LV.offRefT = FieldOff(A, "refT");
    LV.offPos = FieldOff(A, "position");
    LV.offVel = FieldOff(A, "velocity");
    LV.offRest = FieldOff(A, "restPos");
    LV.mShow = FindMethod(A, "OnUpdate", 0);
    LV.offHands = FieldOff(I, "holdingHands");
    if (L) LV.offLever = FieldOff(L, "lever"), LV.offCan = FieldOff(L, "canActivate");
    if (L && LV.offLever && LV.offCan) LV.leverType = TypeObj(L);
    if (!TB.offCanAct) TB.offCanAct = LV.offCan;  // HoldLeverOff, LeversFrame: also without loot tubes
    LV.ok = LV.offInter && LV.offPos && LV.offVel && LV.offRest && LV.offHands;
    if (LV.ok) LV.handleType = TypeObj(A);
    LOG("levers: %s", LV.ok ? (LV.leverType ? "shared, moving for both" : "shared, moving for both (what they set off: each game's own)") : "each game's own (something wasn't found)");
}

// The tippy machine, below; the levers need to know its two
static struct {
    bool tried = false, ok = false;
    Il2CppObject* type = nullptr;
    size_t offMetal = 0, offSpawn = 0, offFill = 0, offActive = 0;
    size_t offFillLever = 0, offSpawnLever = 0, offActivated = 0, offSpout = 0, offParticle = 0, offFollow = 0;
    size_t offLoadable = 0, dlGo = 0, dlLoad = 0, dlItems = 0, dlIndex = 0, offRoundItem = 0, offBodies = 0;
    size_t offKnob = 0, kPos = 0, kIndex = 0;
    const MethodInfo *mUi = nullptr, *mPlay = nullptr;
} TP;

struct SyncLever {
    GcHandle h = 0;      // the handle (InteractionAphysical)
    GcHandle lever = 0;  // its LeverAphysical, if it has one
    Vec3 at;             // where it stands
    double heldAt = -1e9, got = -1e9, sent = -1e9;
    float rpos = 0, rvel = 0;  // where the friend has it
    bool mine = false;         // our hand held it last
    double restAt = -1;        // back where it rests since (said a few more times, then nothing)
    double busy = -1e9;        // the friend's hand had it lately (sent quickly: held, or let go < 1 s ago)
    GcHandle blocked = 0;      // its Interactable, while it can't be grabbed here
    bool grabWas = true;       // ...and what its grabAllowed was
    double dropped = -1e9;
    int part = 0;              // a tippy machine's: 1 the one that fills, 2 the one that makes a round (`at`: the machine)
    int who = 1;               // whose word it follows
    int hand = 0, side = 0;    // the friend's hand on it: 1 left, 2 right (0: none); the last one that was
    Pose rel = {0, 0, 0, 0, 0, 0, 1};  // ...how it sits on the handle
    float shown = 0, glue = 0; // where the handle is drawn; how much their hand is held onto it
    double shownAt = -1e9;
};
// While the friend's hand has it, yours can't take hold of it
static void BlockLever(SyncLever& l, Il2CppObject* inter, bool block) {
    if (!NA.offGrabAllowed || TEST_SWITCH("LEVERGRAB_OFF")) return;
    if (block && !l.blocked && UAlive(inter)) {
        bool* f = (bool*)((char*)inter + NA.offGrabAllowed);
        l.grabWas = *f;
        *f = false;
        l.blocked = il2cpp_gchandle_new(inter, false);
        static int logs = 0;
        if (LogMore(logs, 10)) LOG("your friend holds the lever at (%.1f, %.1f, %.1f): it can't be grabbed here meanwhile", l.at.x, l.at.y, l.at.z);
    } else if (!block && l.blocked) {
        Il2CppObject* o = il2cpp_gchandle_get_target(l.blocked);
        if (UAlive(o)) *(bool*)((char*)o + NA.offGrabAllowed) = l.grabWas;
        il2cpp_gchandle_free(l.blocked);
        l.blocked = 0;
    }
}
static std::vector<SyncLever> g_syncLevers;
static uint32_t g_leverLevel = 0;
static double g_leverScanAt = 0;
static int g_leverScans = 0;
static uint32_t g_leverNews = 0;  // NewsOf at the last search; the same for the tippy machines, ATMs and alarm buttons below
static std::vector<GcHandle> g_leversFound;  // the first half of a look: the LeverAphysicals; their handles are next frame's search
static bool g_leverHalf = false;

static void ForgetLeversFound() {
    for (GcHandle h : g_leversFound) il2cpp_gchandle_free(h);
    g_leversFound.clear();
    g_leverHalf = false;
}
static void ForgetLevers() {
    ForgetLeversFound();
    for (auto& l : g_syncLevers) {
        BlockLever(l, nullptr, false);
        il2cpp_gchandle_free(l.h);
        if (l.lever) il2cpp_gchandle_free(l.lever);
    }
    g_syncLevers.clear();
    g_leverScans = 0;
}

static Vec3 LeverPlace(Il2CppObject* handle) {
    Il2CppObject* ref = LV.offRefT ? RefAt(handle, LV.offRefT) : nullptr;  // the part that stays put
    Il2CppObject* tr = UAlive(ref) ? ref : CallObj0(H.mCompTransform, handle);
    return Alive(tr) ? GetPos(tr) : Vec3{1e9f, 1e9f, 1e9f};
}
static bool LeverHeld(Il2CppObject* handle) {
    Il2CppObject* inter = RefAt(handle, LV.offInter);
    int n = 0;
    if (UAlive(inter)) ListAt(RefAt(inter, LV.offHands), 0, &n);
    return n > 0;
}

static void ScanLevers() {
    std::vector<Il2CppObject*> levers;
    if (!g_leverHalf) {
        if (LV.leverType) levers = AllOf(LV.leverType);
    } else
        for (GcHandle h : g_leversFound)
            if (Il2CppObject* v = il2cpp_gchandle_get_target(h))
                if (UAlive(v)) levers.push_back(v);
    int added = 0;
    for (auto* o : AllOf(LV.handleType)) {
        bool have = false;
        for (auto& l : g_syncLevers) have |= il2cpp_gchandle_get_target(l.h) == o;
        if (have || g_syncLevers.size() >= 256) continue;
        SyncLever l;
        l.at = LeverPlace(o);
        if (l.at.x > 1e8f) continue;
        l.h = il2cpp_gchandle_new(o, false);
        for (auto* v : levers)
            if (RefAt(v, LV.offLever) == o) l.lever = il2cpp_gchandle_new(v, false);
        g_syncLevers.push_back(l);
        added++;
    }
    if (added && g_leverScans < 6) LOG("levers here: %d (%d new)", (int)g_syncLevers.size(), added);
}

#pragma pack(push, 1)
struct LeverEntry { float at[3]; float pos, vel; uint8_t part, hand; float rel[3]; int16_t rot[4]; };
#pragma pack(pop)

static bool SameMachine(const SyncLever& a, const SyncLever& b) {
    float x = a.at.x - b.at.x, y = a.at.y - b.at.y, z = a.at.z - b.at.z;
    return a.part && b.part && x * x + y * y + z * z < 0.5f * 0.5f;
}
// Your hand on it (1 left, 2 right) and how it sits on the handle, for the friend's game
static void LeverHandOut(Il2CppObject* handle, LeverEntry& e) {
    if (!UAlive(g_netPlayer) || TEST_SWITCH("LEVERHAND_OFF")) return;
    Il2CppObject* inter = RefAt(handle, LV.offInter);
    int n = 0;
    Il2CppObject* by = UAlive(inter) ? ListAt(RefAt(inter, LV.offHands), 0, &n) : nullptr;
    for (int h = 0; by && h < 2; h++) {
        if (HandOf(g_netPlayer, h) != by) continue;
        Pose p = DrawnRel(h, CallObj0(H.mCompTransform, handle));
        e.hand = (uint8_t)(h + 1);
        e.rel[0] = p.px, e.rel[1] = p.py, e.rel[2] = p.pz;
        e.rot[0] = Q16(p.qx), e.rot[1] = Q16(p.qy), e.rot[2] = Q16(p.qz), e.rot[3] = Q16(p.qw);
        return;
    }
}
// Before the friend's body is drawn: every lever they move goes on smoothly, and their hand sits on its handle
static void LeverHands(Pose* shown, float dt) {
    if (!LV.ok || !LV.mShow || TEST_SWITCH("LEVERHAND_OFF")) return;
    double now = NowSec();
    for (auto& l : g_syncLevers) {
        if (l.who != g_who) continue;
        bool theirs = now - l.got < 0.6, on = theirs && l.hand && now - l.got < 0.3;
        if (!theirs && l.glue <= 0) continue;
        Il2CppObject* o = il2cpp_gchandle_get_target(l.h);
        if (!UAlive(o) || LeverHeld(o)) { l.glue = 0; continue; }
        if (theirs) {
            float* pos = (float*)((char*)o + LV.offPos);
            if (now - l.shownAt > 0.3) l.shown = *pos;  // from where it is
            l.shown += (l.rpos - l.shown) * (1.f - expf(-dt * 25.f));
            l.shownAt = now;
            *pos = l.shown;
            SafeInvoke(LV.mShow, o, nullptr, "moving a lever");
        }
        l.glue = on ? fminf(1.f, l.glue + dt / (PieceOn("HANDNEARCLOCK_OFF") ? 0.04f : 0.08f)) : fmaxf(0.f, l.glue - dt / 0.1f);
        if (on) l.side = l.hand;  // kept while it lets go
        int side = l.side;
        if (l.glue <= 0 || side < 1 || side > 2) continue;
        Il2CppObject* tr = CallObj0(H.mCompTransform, o);
        Pose at = PoseMul(ReadPose(tr), l.rel), &s = shown[side];
        float x = at.px - s.px, y = at.py - s.py, z = at.pz - s.pz;
        if (x * x + y * y + z * z < 0.5f * 0.5f) s = GlueHand(side - 1, s, tr, l.rel, l.glue);
    }
}

static void LeverSyncFrame(double now, uint32_t level, bool together) {
    if (!LV.tried) ResolveLevers();
    if (!LV.ok) return;
    if (level != g_leverLevel) {
        ForgetLevers();
        g_leverLevel = level;
        g_leverScanAt = now + 1.0;
    }
    if ((g_leverHalf || SearchDue(now, g_leverScanAt, g_leverScans, 2, g_leverNews, NEW_LEVERS)) && SearchTurn()) {  // some turn up later: rooms, machines
        if (!g_leverHalf) g_leverNews = NewsOf(NEW_LEVERS);
        if (SpreadScans() && LV.leverType && !g_leverHalf) {
            for (auto* v : AllOf(LV.leverType)) g_leversFound.push_back(il2cpp_gchandle_new(v, false));
            g_leverHalf = true;
        } else {
            ScanLevers();
            ForgetLeversFound();
            g_leverScans++;
            g_leverScanAt = now + (g_leverScans < 4 ? 3.0 : 15.0);
        }
    }
    LeversFrame(false);  // tubes.inc: a lever that followed may fire again
    char buf[kNetMaxPlain];
    size_t len = 0;
    auto flush = [&]() {
        if (len > 12 && g_havePeer) NetSend(buf, len);
        len = 0;
    };
    bool anyPart = false;  // the friend's hand is on a tippy machine's lever
    for (auto& l : g_syncLevers) anyPart |= l.part && now - l.busy < 0.3;
    for (auto& l : g_syncLevers) {
        Il2CppObject* o = il2cpp_gchandle_get_target(l.h);
        if (!UAlive(o)) continue;
        float* pos = (float*)((char*)o + LV.offPos);
        float* vel = (float*)((char*)o + LV.offVel);
        Il2CppObject* lever = l.lever ? il2cpp_gchandle_get_target(l.lever) : nullptr;
        bool held = LeverHeld(o), theirs = together && now - l.got < 0.6;
        Il2CppObject* inter = RefAt(o, LV.offInter);
        bool busy = together && now - l.busy < 0.3;
        if (anyPart && l.part && together && !busy)  // 70: they use this machine: neither lever is free
            for (auto& m : g_syncLevers) busy |= now - m.busy < 0.3 && SameMachine(l, m);
        BlockLever(l, inter, busy && !(held && MineBefore(l.who)));
        if (busy && held && !MineBefore(l.who) && NA.mForceDrop && UAlive(inter) && now - l.dropped > 0.3 && !TEST_SWITCH("LEVERGRAB_OFF")) {
            l.dropped = now;
            SafeInvoke(NA.mForceDrop, inter, nullptr, "letting go of a lever");
            static int logs = 0;
            if (LogMore(logs, 10)) LOG("you and your friend took hold of the lever at (%.1f, %.1f, %.1f) at once: the host keeps it", l.at.x, l.at.y, l.at.z);
            held = LeverHeld(o);
        }
        if (held) {
            if (!l.mine) {
                static int logs = 0;
                if (LogMore(logs, 10)) LOG("you took hold of a lever at (%.1f, %.1f, %.1f)", l.at.x, l.at.y, l.at.z);
            }
            l.heldAt = now, l.mine = true;
        }
        // both hold it: the host's counts for what it sets off
        if (theirs && held && !MineBefore(l.who) && UAlive(lever)) HoldLeverOff(lever, 0.6);
        if (theirs && !held) {  // the friend moves it: ours follows, and doesn't fire
            if (l.mine) {
                static int logs = 0;
                if (LogMore(logs, 10)) LOG("your friend moves the lever at (%.1f, %.1f, %.1f): it moves here too", l.at.x, l.at.y, l.at.z);
            }
            l.mine = false;
            if (now - l.shownAt > 0.05) l.shown = l.rpos;  // else LeverHands moves it
            *pos = l.shown, *vel = l.rvel;
            if (UAlive(lever)) {
                HoldLeverOff(lever, 0.6);
                if (l.part && TP.offActivated) *(bool*)((char*)lever + TP.offActivated) = false;  // their machine does it
            }
            continue;
        }
        if (!together || !l.mine) continue;
        float rest = *(float*)((char*)o + LV.offRest);
        bool moving = held || now - l.heldAt < 1.0 || fabsf(*vel) > 0.01f, atRest = !moving && fabsf(*pos - rest) < 0.01f;
        if (!atRest) l.restAt = -1;
        else if (l.restAt < 0) l.restAt = now;
        if (atRest && now - l.restAt > 0.5) continue;  // back where it rests: said a few more times, then nothing
        if (now - l.sent < (moving ? 0.03 : 0.15)) continue;  // left down: slowly, for who comes later
        l.sent = now;
        LeverEntry e = {{l.at.x, l.at.y, l.at.z}, *pos, *vel, (uint8_t)l.part, 0, {0, 0, 0}, {0, 0, 0, 0}};
        if (held) LeverHandOut(o, e);
        if (len + sizeof(e) > sizeof(buf)) flush();
        if (!len) {
            memcpy(buf, kLeverMagic, 4);
            memcpy(buf + 4, &g_mySession, 4);
            memcpy(buf + 8, &g_leverLevel, 4);
            len = 12;
        }
        memcpy(buf + len, &e, sizeof(e));
        len += sizeof(e);
    }
    flush();
}

static void OnLeverPacket(const char* buf, size_t n) {
    uint32_t session, level;
    if (n < 12 || !LV.ok) return;
    memcpy(&session, buf + 4, 4);
    memcpy(&level, buf + 8, 4);
    if (!E.peerSession || session != E.peerSession || level != g_leverLevel) return;
    double now = NowSec();
    for (size_t o = 12; o + sizeof(LeverEntry) <= n; o += sizeof(LeverEntry)) {
        LeverEntry e;
        memcpy(&e, buf + o, sizeof(e));
        if (!SaneF(e.at[0]) || !SaneF(e.at[1]) || !SaneF(e.at[2]) || !SaneF(e.pos) || !SaneF(e.vel)) continue;
        SyncLever* best = nullptr;
        float bd = 0.3f * 0.3f;
        for (auto& l : g_syncLevers) {
            if (l.part != e.part) continue;
            float x = l.at.x - e.at[0], y = l.at.y - e.at[1], z = l.at.z - e.at[2], d = x * x + y * y + z * z;
            if (d < bd) bd = d, best = &l;
        }
        if (!best) continue;
        if (best->who != g_who && now - best->got < 0.6 && best->hand && (!e.hand || !TheirsBefore(best->who))) continue;  // another friend's hand is on it
        best->who = g_who;
        bool relOk = e.hand <= 2 && SaneF(e.rel[0]) && SaneF(e.rel[1]) && SaneF(e.rel[2]);
        if (relOk && e.hand) {
            Pose p = {e.rel[0], e.rel[1], e.rel[2], e.rot[0] / 32767.f, e.rot[1] / 32767.f, e.rot[2] / 32767.f, e.rot[3] / 32767.f};
            float q = sqrtf(p.qx * p.qx + p.qy * p.qy + p.qz * p.qz + p.qw * p.qw);
            if (q > 0.5f) {
                p.qx /= q, p.qy /= q, p.qz /= q, p.qw /= q;
                // it hardly changes while they hold on: evened out, so the hand doesn't tremble on it
                best->rel = best->hand == e.hand && now - best->got < 0.3 ? Lerp(best->rel, p, 0.3f) : p;
            } else relOk = false;
        }
        best->hand = relOk ? e.hand : 0;
        if (now - best->got < 0.1 || best->hand) best->busy = now;  // sent quickly: their hand has it
        best->got = now;
        best->rpos = e.pos < -2 ? -2 : e.pos > 2 ? 2 : e.pos;
        best->rvel = e.vel < -50 ? -50 : e.vel > 50 ? 50 : e.vel;
    }
}

// ==== the tippy machine: the machine that fills magazines and makes rounds ====

struct SyncTippy {
    GcHandle h = 0;
    Vec3 at;
    int metal = 0, knob = 0;
    float spawn = 0, fill = 0;
    double spawnAt = -1e9, claimAt = -1e9;
    bool haveKnob = false;
};
static std::vector<SyncTippy> g_tippies;
static uint32_t g_tippyLevel = 0;
static double g_tippyScanAt = 0;
static int g_tippyScans = 0;
static uint32_t g_tippyNews = 0;
static size_t g_tippyLinked = 0;  // levers there were when they were last matched to the machines
enum { TPF_SPAWN = 1, TPF_FILL = 2, TPF_PICK = 8, TPF_ASK = 16 };

static void ResolveTippy() {
    TP.tried = true;
    Il2CppClass *T = FindClass("Footlong", "TippyTerminal"), *D = T ? NestedIn("Footlong", "TippyTerminal", "DetectedLoadable") : nullptr;
    if (!T || TEST_SWITCH("TIPPY_OFF")) return;
    TP.offMetal = FieldOff(T, "metalRemaining");
    TP.offSpawn = FieldOff(T, "spawnFlash");
    TP.offFill = FieldOff(T, "fillFlash");
    TP.offActive = FieldOff(T, "activeSound");
    TP.offFillLever = FieldOff(T, "_leverFillContainer");
    TP.offSpawnLever = FieldOff(T, "_leverSpawnRound");
    TP.offSpout = FieldOff(T, "_roundSpawnPoint");
    TP.offParticle = FieldOff(T, "fillParticle");
    TP.offFollow = FieldOff(T, "fillParticleFollow");
    TP.offKnob = FieldOff(T, "_knobRoundSelection");
    TP.offBodies = FieldOff(T, "bodiesInSensor");
    if (Il2CppClass* L = FindClass("Footlong", "LeverAphysical")) TP.offActivated = FieldOff(L, "<activated>k__BackingField");
    if (Il2CppClass* K = FindClass("Footlong", "RotaryKnobAphysical")) TP.kPos = FieldOff(K, "_indexPos"), TP.kIndex = FieldOff(K, "_index");
    if (D) {
        TP.offLoadable = FieldOff(T, "selectedLoadable");
        TP.dlGo = FieldOff(D, "gameObject"), TP.dlLoad = FieldOff(D, "Loadable");
        TP.dlItems = FieldOff(D, "RoundItems"), TP.dlIndex = FieldOff(D, "SelectedRoundIndex");
    }
    if (Il2CppClass* R = FindClass("Footlong.Content", "ItemDefProperty")) TP.offRoundItem = FieldOff(R, "<Item>k__BackingField");
    if (Il2CppClass* PS = FindClass("UnityEngine", "ParticleSystem")) TP.mPlay = FindMethod(PS, "Play", 0);
    TP.mUi = FindMethod(T, "UpdateUi", 0);
    TP.ok = TP.offMetal && TP.offSpawn && TP.offFill;
    if (TP.ok) TP.type = TypeObj(T);
    LOG("tippy machines: %s; levers %s, rounds out of the side %s, filling %s, knob %s", TP.ok ? "shared, each pays with their own metal" : "each game's own (something wasn't found)",
        TP.offFillLever && TP.offSpawnLever && TP.offActivated ? "yes" : "no", TP.offSpout ? "yes" : "no",
        TP.offLoadable && TP.dlGo && TP.dlLoad && TP.offParticle && TP.mPlay ? "yes" : "no", TP.offKnob && TP.kPos && TP.kIndex ? "yes" : "no");
}
static void ForgetTippies() {
    for (auto& t : g_tippies) FreeHandle(t.h);
    g_tippies.clear();
    g_tippyLinked = 0;
}
static void ReadTippy(Il2CppObject* o, SyncTippy& t) {
    t.metal = *(int*)((char*)o + TP.offMetal);
    t.spawn = *(float*)((char*)o + TP.offSpawn);
    t.fill = *(float*)((char*)o + TP.offFill);
}
static void ScanTippies() {
    for (auto* o : AllOf(TP.type)) {
        bool have = false;
        for (auto& t : g_tippies) have |= il2cpp_gchandle_get_target(t.h) == o;
        Il2CppObject* tr = have ? nullptr : CallObj0(H.mCompTransform, o);
        if (!Alive(tr) || g_tippies.size() >= 32) continue;
        SyncTippy t;
        t.h = il2cpp_gchandle_new(o, false);
        t.at = GetPos(tr);
        ReadTippy(o, t);
        g_tippies.push_back(t);
        g_tippyLinked = 0;
        LOG("a tippy machine at (%.1f, %.1f, %.1f), %d metal", t.at.x, t.at.y, t.at.z, t.metal);
    }
}
// Which levers are the machines' (looked at when there's a new one of either)
static void LinkTippyLevers() {
    if (g_tippyLinked == g_syncLevers.size() || !LV.offLever || !TP.offFillLever || !TP.offSpawnLever || TEST_SWITCH("TIPPYLEVER_OFF")) return;
    g_tippyLinked = g_syncLevers.size();
    for (auto& t : g_tippies) {
        Il2CppObject* o = il2cpp_gchandle_get_target(t.h);
        if (!UAlive(o)) continue;
        for (int part = 1; part <= 2; part++) {
            Il2CppObject* lever = RefAt(o, part == 1 ? TP.offFillLever : TP.offSpawnLever);
            Il2CppObject* handle = UAlive(lever) ? RefAt(lever, LV.offLever) : nullptr;
            for (auto& l : g_syncLevers)
                if (UAlive(handle) && il2cpp_gchandle_get_target(l.h) == handle) l.part = part, l.at = t.at;
        }
    }
}
// A sound from a tippy machine (fx.inc sends it to the friend)
static bool TippyTransform(Il2CppObject* t, uint64_t g0, uint64_t g1) {
    for (auto& s : g_tippies) {
        Il2CppObject* o = il2cpp_gchandle_get_target(s.h);
        if (!UAlive(o)) continue;
        if (TP.offSpout && RefAt(o, TP.offSpout) == t) return true;  // a round made: it sounds from the side
        if (CallObj0(H.mCompTransform, o) != t) continue;
        uint64_t hum[2] = {0, 0};
        if (TP.offActive) memcpy(hum, (char*)o + TP.offActive, 16);
        return !(hum[0] == g0 && hum[1] == g1);
    }
    return false;
}
// A thing that turned up here is the round this game's machine made just now
static bool TippyRound(Vec3 p, double now) {
    for (auto& t : g_tippies) {
        if (now - t.spawnAt > 0.6 || !TP.offSpout) continue;
        Il2CppObject* o = il2cpp_gchandle_get_target(t.h);
        Il2CppObject* out = UAlive(o) ? RefAt(o, TP.offSpout) : nullptr;
        if (!UAlive(out)) continue;
        Vec3 s = GetPos(out);
        float x = p.x - s.x, y = p.y - s.y, z = p.z - s.z;
        if (x * x + y * y + z * z < 1.f) return true;
    }
    return false;
}
// The shared item in the machine's bay that it fills
static NetItem* TippyItem(Il2CppObject* o) {
    Il2CppObject* d = TP.offLoadable && TP.dlGo ? RefAt(o, TP.offLoadable) : nullptr;
    Il2CppObject* go = d ? RefAt(d, TP.dlGo) : nullptr;
    return UAlive(go) ? NetItemAt(CallObj0(U.mGoGetTransform, go)) : nullptr;
}
// ILoadable.TryLoad on whatever is in the bay (a magazine, a speedloader, a revolver...)
static bool TippyLoad(Il2CppObject* o, uint32_t def) {
    Il2CppObject* d = TP.offLoadable && TP.dlLoad ? RefAt(o, TP.offLoadable) : nullptr;
    Il2CppObject* what = d ? RefAt(d, TP.dlLoad) : nullptr;
    if (!UAlive(what)) return false;
    const MethodInfo* m = nullptr;
    for (Il2CppClass* k = il2cpp_object_get_class(what); k && !m; k = il2cpp_class_get_parent(k)) {
        m = FindMethod(k, "TryLoad", 3);
        if (!m) m = FindMethod(k, "Footlong.ILoadable.TryLoad", 3);
    }
    Il2CppObject* rd = m ? MakeRound(def, false) : nullptr;
    void* a[3] = {rd, nullptr, nullptr};
    return rd && BoxedTrue(SafeInvoke(m, what, a, "a round your friend's tippy machine made"));
}
// The kind of round picked (its ItemDef's name)
static uint32_t TippyRoundDef(Il2CppObject* o) {
    Il2CppObject* d = TP.offLoadable && TP.dlItems && TP.offRoundItem ? RefAt(o, TP.offLoadable) : nullptr;
    int n = 0, i = d ? *(int*)((char*)d + TP.dlIndex) : -1;
    Il2CppObject* r = i >= 0 ? ListAt(RefAt(d, TP.dlItems), i, &n) : nullptr;
    return r ? DefHashCached(RefAt(r, TP.offRoundItem)) : 0;
}

// So what's gone is taken out of both; the game then finds the new one by itself (UpdateLoadable, FindNewLoadable)
static bool TippyDeadMissing() { return TP.ok && !(TP.offLoadable && TP.dlGo && TP.offBodies); }  // FeaturesOff
static void TippyForgetDead(Il2CppObject* o) {
    static const bool off = TEST_SWITCH("TIPPYDEAD_OFF");
    if (off || TippyDeadMissing()) return;
    Il2CppObject* d = RefAt(o, TP.offLoadable);
    const bool gone = d && !UAlive(RefAt(d, TP.dlGo));
    if (gone) StoreRef(o, (char*)o + TP.offLoadable, nullptr);
    int dead = 0;
    if (Il2CppObject* list = RefAt(o, TP.offBodies)) {  // a List: _items 0x10, _size 0x18
        void* arr = *(void**)((char*)list + 0x10);
        int& size = *(int*)((char*)list + 0x18);
        if (arr && size > 0 && (uint32_t)size <= il2cpp_array_length(arr)) {
            int kept = 0;
            for (int i = 0; i < size; i++) {
                Il2CppObject* v = (Il2CppObject*)ArrayAt(arr, (uint32_t)i);
                if (!UAlive(v)) continue;
                if (kept != i) StoreRef(arr, (char*)arr + 0x20 + (size_t)kept * 8, v);
                kept++;
            }
            dead = size - kept;
            for (int i = kept; i < size; i++) StoreRef(arr, (char*)arr + 0x20 + (size_t)i * 8, nullptr);
            size = kept;
        }
    }
    static int logs = 0;
    if ((gone || dead) && LogMore(logs, 30)) LOG("tippy machine: what lay in it was made anew or is gone (%s%d of its bodies): it looks again (70)", gone ? "the one it fills, " : "", dead);
}

static void TippyFrame(double now, uint32_t level, bool together) {
    if (!TP.tried) ResolveTippy();
    if (!TP.ok) return;
    if (level != g_tippyLevel) {
        ForgetTippies();
        g_tippyLevel = level;
        g_tippyScanAt = now + 1.0;
        g_tippyScans = 0;
    }
    if (SearchDue(now, g_tippyScanAt, g_tippyScans, 2, g_tippyNews, NEW_LEVERS) && SearchTurn()) {  // it has two levers
        g_tippyNews = NewsOf(NEW_LEVERS);
        ScanTippies();
        g_tippyScans++;
        g_tippyScanAt = now + (g_tippyScans < 3 ? 5.0 : 30.0);
    }
    LinkTippyLevers();
    for (auto& t : g_tippies)
        if (Il2CppObject* o = il2cpp_gchandle_get_target(t.h))
            if (UAlive(o)) TippyForgetDead(o);
    if (together)  // your hand on the lever that fills: what's in the bay is yours from now on
        for (auto& l : g_syncLevers) {
            if (l.part != 1 || now - l.heldAt > 0.1) continue;
            for (auto& t : g_tippies) {
                float x = t.at.x - l.at.x, y = t.at.y - l.at.y, z = t.at.z - l.at.z;
                if (x * x + y * y + z * z > 0.25f || now - t.claimAt < 0.5) continue;
                t.claimAt = now;
                Il2CppObject* o = il2cpp_gchandle_get_target(t.h);
                NetItem* n = UAlive(o) ? TippyItem(o) : nullptr;
                for (int i = 0; i < 4 && n && n->kind == NK_ITEM && !n->mine && NetById(n->parent); i++) n = NetById(n->parent);
                if (!n || n->mine || n->lookalike || KeptByPeer(*n)) continue;
                NLOG("tippy machine: you fill %s: it's yours now", NN(*n));
                MakeMine(n->id);
            }
        }
    for (auto& t : g_tippies) {
        Il2CppObject* o = il2cpp_gchandle_get_target(t.h);
        if (!UAlive(o)) continue;
        SyncTippy was = t;
        ReadTippy(o, t);
        // the flashes only fade by themselves, and jump to 1 with every round, however fast they come
        bool made = t.spawn > was.spawn + 0.001f, filled = t.fill > was.fill + 0.001f;
        if (made) t.spawnAt = now;
        Il2CppObject* knob = TP.offKnob && TP.kPos && TP.kIndex ? RefAt(o, TP.offKnob) : nullptr;
        bool turned = false;
        if (UAlive(knob)) {
            t.knob = *(int*)((char*)knob + TP.kIndex);
            turned = t.haveKnob && t.knob != was.knob;
            t.haveKnob = true;
        }
        if (!together) continue;
        static int logs = 0;
        if (made) {
            QueueEvent(EV_TIPPY, 0, TPF_SPAWN, t.at.x, t.at.y, t.at.z);
            if (LogMore(logs, 20)) LOG("tippy machine: you made a round; %d metal left", t.metal);
        }
        if (filled) {
            NetItem* n = TippyItem(o);
            bool ask = n && !n->mine;
            float def = 0;
            uint32_t dh = TippyRoundDef(o);
            memcpy(&def, &dh, 4);
            if (n && n->mine) n->fed = now;
            if (ask) n->roundsDirty = true, n->roundsAt = n->roundsFirst = now;  // the one put in here comes out again: theirs counts
            QueueEvent(EV_TIPPY, n ? n->id : 0, TPF_FILL | (ask ? TPF_ASK : 0), t.at.x, t.at.y, t.at.z, def);
            if (LogMore(logs, 20)) LOG("tippy machine: you put a round into %s%s; %d metal left", n ? NN(*n) : "something your friend doesn't see", ask ? " your friend holds" : "", t.metal);
        }
        if (turned) {
            Il2CppObject* d = TP.offLoadable && TP.dlIndex ? RefAt(o, TP.offLoadable) : nullptr;
            QueueEvent(EV_TIPPY, d ? *(uint32_t*)((char*)d + TP.dlIndex) : 0xffffffffu, TPF_PICK | ((uint32_t)(t.knob & 0xffff) << 16),
                       t.at.x, t.at.y, t.at.z, *(float*)((char*)knob + TP.kPos));
        }
    }
}

static void OnTippyEvent(const Ev& e) {
    SyncTippy* best = nullptr;
    float bd = 0.5f * 0.5f;
    for (auto& t : g_tippies) {
        float x = t.at.x - e.f[0], y = t.at.y - e.f[1], z = t.at.z - e.f[2], d = x * x + y * y + z * z;
        if (d < bd) bd = d, best = &t;
    }
    Il2CppObject* o = best ? il2cpp_gchandle_get_target(best->h) : nullptr;
    if (!UAlive(o)) return;
    static int logs = 0;
    if (e.b & TPF_SPAWN) {
        *(float*)((char*)o + TP.offSpawn) = 1.f;
        if (LogMore(logs, 20)) LOG("tippy machine: your friend made a round");
    }
    if (e.b & TPF_FILL) {
        NetItem* n = NetById(e.a);
        uint32_t def;
        memcpy(&def, &e.f[3], 4);
        bool in = false;
        if ((e.b & TPF_ASK) && n && n->mine) {
            in = TippyItem(o) == n && TippyLoad(o, def);
            if (in) n->fed = NowSec(), n->lastRoundsLook = -1e9;
        }
        *(float*)((char*)o + TP.offFill) = 1.f;
        Il2CppObject* go = n && !n->lookalike && UAlive(n->key) ? KeyGo(n->key) : nullptr;
        Il2CppObject* tr = UAlive(go) ? CallObj0(U.mGoGetTransform, go) : nullptr;
        Il2CppObject* ps = TP.offParticle && TP.mPlay ? RefAt(o, TP.offParticle) : nullptr;
        if (UAlive(ps) && UAlive(tr)) {
            Pose p = ReadPose(tr);
            Il2CppObject* pt = CallObj0(H.mCompTransform, ps);
            if (Alive(pt)) SetPosRot(pt, {p.px, p.py, p.pz}, GetRot(pt));
            if (TP.offFollow) StoreRef(o, (char*)o + TP.offFollow, tr);
            SafeInvoke(TP.mPlay, ps, nullptr, "a tippy machine's particles");
        }
        if (LogMore(logs, 20)) LOG("tippy machine: your friend put a round into %s%s", n ? NN(*n) : "something that isn't here",
                             e.b & TPF_ASK ? (in ? ", which you have: it's in" : ", which you have: it doesn't go in") : "");
    }
    if ((e.b & TPF_PICK) && TP.offKnob && TP.kPos && TP.kIndex) {
        Il2CppObject* knob = RefAt(o, TP.offKnob);
        int idx = (int16_t)(e.b >> 16);
        if (UAlive(knob) && SaneF(e.f[3]) && fabsf(e.f[3] - idx) <= 1.f) {
            *(int*)((char*)knob + TP.kIndex) = idx;  // both at once: the knob turns without counting as turned here
            *(float*)((char*)knob + TP.kPos) = e.f[3];
            best->knob = idx, best->haveKnob = true;
        }
        Il2CppObject* d = TP.offLoadable && TP.dlItems && TP.dlIndex ? RefAt(o, TP.offLoadable) : nullptr;
        int n = 0;
        if (d) ListAt(RefAt(d, TP.dlItems), 0, &n);
        if (d && e.a < (uint32_t)n) {
            *(int*)((char*)d + TP.dlIndex) = (int)e.a;
            if (TP.mUi) SafeInvoke(TP.mUi, o, nullptr, "showing a tippy machine's screen");
        }
        if (LogMore(logs, 20)) LOG("tippy machine: your friend turned the knob");
    }
    ReadTippy(o, *best);  // not news to send back
}

// ==== the ATM: its withdraw menu open or shut for both; the coin that comes out is shared ====
// at once (items.inc, `NearAtm`)

struct AtmApi {
    bool tried = false, ok = false;
    Il2CppObject* type = nullptr;
    size_t offMenu = 0, offOut = 0;
    const MethodInfo *mOpen = nullptr, *mClose = nullptr;
} AT;
struct SyncAtm {
    GcHandle h = 0;
    Vec3 at, out;  // where it stands; where its coins come out
    bool open = false, told = false;
};
static std::vector<SyncAtm> g_atms;
static uint32_t g_atmLevel = 0;
static double g_atmScanAt = 0;
static int g_atmScans = 0;
static uint32_t g_atmNews = 0;

static void ResolveAtm() {
    AT.tried = true;
    Il2CppClass* A = FindClass("Footlong", "ATM");
    if (!A) return;
    AT.offMenu = FieldOff(A, "withdrawMenu");
    AT.offOut = FieldOff(A, "withdrawTransform");
    AT.mOpen = FindMethod(A, "OpenWithdrawMenu", 0);
    AT.mClose = FindMethod(A, "CloseWithdrawMenu", 0);
    AT.ok = AT.offMenu && AT.offOut && AT.mOpen && AT.mClose;
    if (AT.ok) AT.type = TypeObj(A);
    LOG("ATMs: %s", AT.ok ? "menu and coins shared" : "each game's own (something wasn't found)");
}
static void ForgetAtms() {
    for (auto& a : g_atms) FreeHandle(a.h);
    g_atms.clear();
}
static bool AtmOpen(Il2CppObject* o) {
    Il2CppObject* m = RefAt(o, AT.offMenu);
    return UAlive(m) && GoActive(m);
}
static void ScanAtms() {
    for (auto* o : AllOf(AT.type)) {
        bool have = false;
        for (auto& a : g_atms) have |= il2cpp_gchandle_get_target(a.h) == o;
        Il2CppObject* tr = have ? nullptr : CallObj0(H.mCompTransform, o);
        if (!Alive(tr) || g_atms.size() >= 32) continue;
        SyncAtm a;
        a.h = il2cpp_gchandle_new(o, false);
        a.at = GetPos(tr);
        Il2CppObject* out = RefAt(o, AT.offOut);
        a.out = UAlive(out) ? GetPos(out) : a.at;
        a.open = AtmOpen(o);
        g_atms.push_back(a);
        LOG("an ATM at (%.1f, %.1f, %.1f)", a.at.x, a.at.y, a.at.z);
    }
}
static bool NearAtm(Vec3 p) {  // where an ATM's coins come out
    for (auto& a : g_atms) {
        float x = p.x - a.out.x, y = p.y - a.out.y, z = p.z - a.out.z;
        if (x * x + y * y + z * z < 0.6f * 0.6f) return true;
    }
    return false;
}

static void AtmFrame(double now, uint32_t level, bool together) {
    if (!AT.tried) ResolveAtm();
    if (!AT.ok) return;
    if (level != g_atmLevel) {
        ForgetAtms();
        g_atmLevel = level;
        g_atmScanAt = now + 1.0;
        g_atmScans = 0;
    }
    if (SearchDue(now, g_atmScanAt, g_atmScans, 3, g_atmNews, NEW_ANY, 90.0) && SearchTurn()) {
        g_atmNews = NewsOf(NEW_ANY);
        ScanAtms();
        g_atmScans++;
        g_atmScanAt = now + (g_atmScans < 3 ? 5.0 : 30.0);
    }
    static uint32_t with = 0;
    const bool anew = SessionsHere() != with;
    with = SessionsHere();
    for (auto& a : g_atms) {
        Il2CppObject* o = il2cpp_gchandle_get_target(a.h);
        if (!UAlive(o)) continue;
        bool open = AtmOpen(o), changed = open != a.open;
        a.open = open;
        if (!together) {
            a.told = false;
            continue;
        }
        if (!changed && ((a.told && !anew) || !LeadsHere())) continue;  // a friend who just came: how it is with whoever has the lowest number here
        a.told = true;
        QueueEvent(EV_ATM, open ? 1u : 0u, 0, a.at.x, a.at.y, a.at.z);
        static int logs = 0;
        if (changed && LogMore(logs, 10)) LOG("ATM: you %s its withdraw menu", open ? "opened" : "closed");
    }
}

static void OnAtmEvent(const Ev& e) {
    SyncAtm* best = nullptr;
    float bd = 0.5f * 0.5f;
    for (auto& a : g_atms) {
        float x = a.at.x - e.f[0], y = a.at.y - e.f[1], z = a.at.z - e.f[2], d = x * x + y * y + z * z;
        if (d < bd) bd = d, best = &a;
    }
    Il2CppObject* o = best ? il2cpp_gchandle_get_target(best->h) : nullptr;
    if (!UAlive(o)) return;
    bool open = e.a != 0;
    if (AtmOpen(o) != open) SafeInvoke(open ? AT.mOpen : AT.mClose, o, nullptr, "turning an ATM's menu");
    best->open = AtmOpen(o);  // not news to send back
    static int logs = 0;
    if (LogMore(logs, 10)) LOG("ATM: your friend %s its withdraw menu%s", open ? "opened" : "closed", best->open == open ? "" : " (it didn't change here)");
}

// ==== coins: a coin slot takes any coin that touches it, held or not, and pays its worth into ====
// the save
typedef void (*CoinSlotFn)(Il2CppObject*, Il2CppObject*, const MethodInfo*);
static CoinSlotFn orig_CoinSlot = nullptr;
static void hk_CoinSlot(Il2CppObject* self, Il2CppObject* col, const MethodInfo* mi) {
    static const bool off = TEST_SWITCH("COINGUARD_OFF");
    if (!off && NetOn() && PeerLive() && Alive(col))
        if (NetItem* n = NetItemAt(CallObj0(H.mCompTransform, col)))
            if (!n->mine) {
                static int logs = 0;
                static double last = -1e9;
                if (NowSec() - last > 2 && LogMore(logs, 20)) LOG("a coin of your friend's in the slot: it's paid in their game only");
                last = NowSec();
                return;
            }
    orig_CoinSlot(self, col, mi);
}
static void InstallCoinHook() {
    Il2CppClass* C = FindClass("Footlong", "CoinSlot");
    const MethodInfo* m = C ? FindMethod(C, "OnTriggerStay", 1) : nullptr;
    if (m && MethodPtr(m)) SwapMethodPtr(m, (void*)hk_CoinSlot, (void**)&orig_CoinSlot);
    LOG("coin slots: %s", orig_CoinSlot ? "each coin paid once, by whoever's it is" : "each game's own (something wasn't found)");
}

// ==== the alarm buttons on the walls ====
struct AlarmBtnApi {
    bool tried = false, ok = false;
    Il2CppObject *type = nullptr, *rbType = nullptr;
    size_t offButton = 0, offAgent = 0, offProg = 0, offPart = 0, offAxis = 0, offPressed = 0;
} AB;
struct AlarmBtn {
    GcHandle h = 0;
    Vec3 at;
    bool was = false, follow = false;
    double sent = -1e9, got = -1e9, quiet = -1e9;
    float rpos = 0, rprog = 0;
    int who = 1;                         // whose hand
    bool gap = false;                    // the friend's hasn't been heard of for a moment (N4)
    bool rin = false, out = false;       // the friend's counts as pressed; ours isn't at rest (last frame)
    float shown = 0, rest = 0, told = 0; // where it's drawn on its way to rpos; where it stands untouched; last sent
};
static bool AlarmGlide() {
    static const bool off = TEST_SWITCH("ALARMGLIDE_OFF");
    return !off;
}
// N4: how long the friend's hand counts as on it without a word of it
static double BtnHoldSecs() {
    static const bool off = TEST_SWITCH("BTNHOLD_OFF");
    return off ? 0.3 : 1.5;
}
static std::vector<AlarmBtn> g_alarmBtns;
static uint32_t g_alarmBtnLevel = 0;
static double g_alarmBtnScanAt = 0;
static int g_alarmBtnScans = 0;
static uint32_t g_alarmBtnNews = 0;

static void ResolveAlarmBtns() {
    AB.tried = true;
    Il2CppClass *A = FindClass("Footlong", "SecurityAlarmButton"), *P = FindClass("Footlong", "PhysicsButton");
    if (!A || !P || TEST_SWITCH("ALARMBTN_OFF")) return;
    if (!ST.tried) ResolveStates();
    AB.offButton = FieldOff(A, "button");
    AB.offAgent = FieldOff(A, "agentPressing");
    AB.offProg = FieldOff(A, "pressProgress");
    AB.offPart = FieldOff(P, "button");
    AB.offAxis = FieldOff(P, "axis");
    AB.offPressed = FieldOff(P, "pressed");
    AB.ok = AB.offButton && AB.offAgent && AB.offProg && AB.offPart && AB.offAxis && AB.offPressed && H.mGetLocalPos && H.mSetLocalPos;
    if (AB.ok) AB.type = TypeObj(A), AB.rbType = H.Rigidbody ? TypeObj(H.Rigidbody) : nullptr;
    LOG("alarm buttons on walls: %s", AB.ok ? "pressed for both" : "each game's own (something wasn't found)");
}
static float BtnAxisPos(Il2CppObject* pb, const float* set) {  // where its moving part is on its axis; put there with set
    Il2CppObject* t = RefAt(pb, AB.offPart);
    int ax = *(int32_t*)((char*)pb + AB.offAxis);
    if (!UAlive(t) || ax < 0 || ax > 5) return 0;
    Vec3 p = ((Vec3(*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mGetLocalPos))(t, H.mGetLocalPos);
    float *v = &p.x + ax % 3, sign = ax > 2 ? -1.f : 1.f;
    if (set) {
        *v = *set * sign;
        ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(H.mSetLocalPos))(t, p, H.mSetLocalPos);
    }
    return *v * sign;
}
static void BtnHold(AlarmBtn& b, Il2CppObject* pb, bool on) {  // held by the friend's hand: ours doesn't spring back meanwhile
    if (b.follow == on) return;
    b.follow = on;
    Il2CppObject *t = UAlive(pb) ? RefAt(pb, AB.offPart) : nullptr, *go = UAlive(t) ? CallObj0(H.mCompGameObject, t) : nullptr;
    Il2CppObject* rb = UAlive(go) && AB.rbType ? GetComponent(go, AB.rbType) : nullptr;
    if (UAlive(rb) && H.mRbKinematic) ((void (*)(Il2CppObject*, bool, const MethodInfo*))MethodPtr(H.mRbKinematic))(rb, on, H.mRbKinematic);
}
static void AlarmBtnFrame(double now, uint32_t level, bool together) {
    if (!AB.tried) ResolveAlarmBtns();
    if (!AB.ok) return;
    static double last = now;
    const float dt = (float)fmin(fmax(now - last, 0.0), 0.1);
    last = now;
    if (level != g_alarmBtnLevel) {
        for (auto& b : g_alarmBtns) FreeHandle(b.h);
        g_alarmBtns.clear();
        g_alarmBtnLevel = level, g_alarmBtnScanAt = now + 1.0, g_alarmBtnScans = 0;
    }
    if (SearchDue(now, g_alarmBtnScanAt, g_alarmBtnScans, 2, g_alarmBtnNews, NEW_ALARMS) && SearchTurn()) {
        g_alarmBtnNews = NewsOf(NEW_ALARMS);
        int added = 0;
        for (auto* o : AllOf(AB.type)) {
            bool have = false;
            for (auto& b : g_alarmBtns) have |= il2cpp_gchandle_get_target(b.h) == o;
            Il2CppObject* tr = have ? nullptr : CallObj0(H.mCompTransform, o);
            if (!Alive(tr) || g_alarmBtns.size() >= 128) continue;
            AlarmBtn b;
            b.h = il2cpp_gchandle_new(o, false);
            b.at = GetPos(tr);
            if (Il2CppObject* p = RefAt(o, AB.offButton)) b.rest = BtnAxisPos(p, nullptr);
            g_alarmBtns.push_back(b);
            if (LogMore(added, 8)) LOG("an alarm button at (%.1f, %.1f, %.1f)", b.at.x, b.at.y, b.at.z);
        }
        g_alarmBtnScans++;
        g_alarmBtnScanAt = now + (g_alarmBtnScans < 3 ? 5.0 : 30.0);
    }
    for (auto& b : g_alarmBtns) {
        Il2CppObject* o = il2cpp_gchandle_get_target(b.h);
        Il2CppObject* pb = UAlive(o) ? RefAt(o, AB.offButton) : nullptr;
        if (!UAlive(pb)) continue;
        bool in = *(bool*)((char*)pb + AB.offPressed);
        float* prog = (float*)((char*)o + AB.offProg);
        bool theirs = together && now - b.got < BtnHoldSecs() && !(MineBefore(b.who) && b.was && in);  // both press it: the host's own counts there
        if (theirs) {
            if (now - b.got > 0.3 && !b.gap) {
                b.gap = true;
                static int logs = 0;
                if (LogMore(logs, 20)) LOG("an alarm button: nothing heard of your friend's hand for 0.3 s, still held (N4)");
            }
            if (b.out && BtnHoldSecs() > 1) {  // yours was on it as well: theirs leads now, yours has ended, or it'd wait for that
                QueueEvent(EV_ALARMBTN, 0, 0, b.at.x, b.at.y, b.at.z);
                b.was = false;
            }
            if (b.rin && !b.follow) *prog = fmaxf(*prog, fminf(b.rprog, 0.9f));
            if (!b.follow) b.shown = BtnAxisPos(pb, nullptr);
            BtnHold(b, pb, true);
            b.shown = AlarmGlide() ? b.shown + (b.rpos - b.shown) * (1.f - expf(-dt * 25.f)) : b.rpos;
            BtnAxisPos(pb, &b.shown);
            b.out = false;
            if (!b.rin) { b.quiet = now + 0.5; continue; }  // on its way in or out: it moves, and does nothing
            float* until = (float*)((char*)o + AB.offAgent);  // BoolTimer: when it ends; in unscaled time?
            if (ST.mTime && !((bool*)until)[4]) *until = fmaxf(*until, ((float (*)(const MethodInfo*))MethodPtr(ST.mTime))(ST.mTime) + 0.1f);
            if (*prog > 0.9f) *prog = 0.9f;  // not full even after a long frame: the game of whoever presses sets it off
            b.quiet = now + 0.5;
            continue;
        }
        BtnHold(b, pb, false);
        if (!together || now < b.quiet) {  // springing back isn't news, and mustn't fill the last bit of the ring
            if (together && *prog > 0.9f) *prog = 0.9f;
            b.was = together ? false : in;
            b.out = false;
            continue;
        }
        float pos = BtnAxisPos(pb, nullptr);
        bool out = in || (AlarmGlide() && fabsf(pos - b.rest) > 0.001f);  // 1 mm
        double every = AlarmGlide() && fabsf(pos - b.told) > 0.0003f ? 0.05 : 0.1;
        if (in != b.was || out != b.out || (out && now - b.sent > every)) {
            b.told = pos;
            uint32_t bits;
            memcpy(&bits, &pos, 4);
            QueueEvent(EV_ALARMBTN, bits, (in ? 1u << 16 : 0u) | (out ? 1u << 17 : 0u) | (uint32_t)(fmaxf(0, fminf(1, *prog)) * 1000), b.at.x, b.at.y, b.at.z);
            b.sent = now;
            static int logs = 0;
            if (in != b.was && LogMore(logs, 20)) LOG("an alarm button: you %s", in ? "press it" : "let go of it");
        }
        b.was = in;
        b.out = out;
    }
}
static void OnAlarmBtnEvent(const Ev& e) {
    AlarmBtn* best = nullptr;
    float bd = 0.5f * 0.5f;
    for (auto& b : g_alarmBtns) {
        float d = Len2(Minus(b.at, {e.f[0], e.f[1], e.f[2]}));
        if (d < bd) bd = d, best = &b;
    }
    if (!best) return;
    float pos;
    memcpy(&pos, &e.a, 4);
    bool in = e.b & (1u << 16), out = e.b & (3u << 16);  // out: not at rest, pressed far enough to count or not
    if (best->who != g_who && best->rin && NowSec() - best->got < 0.3 && (!in || !TheirsBefore(best->who))) return;  // another friend presses it
    best->who = g_who;
    static int logs = 0;
    if (in != (best->rin && NowSec() - best->got < BtnHoldSecs()) && LogMore(logs, 20)) LOG("an alarm button: your friend %s", in ? "presses it" : "let go of it");
    best->rin = in;
    best->gap = false;
    if (out && SaneF(pos) && fabsf(pos) < 1.f) best->got = NowSec(), best->rpos = pos, best->rprog = (e.b & 0xffff) / 1000.f;
    else best->got = -1e9, best->quiet = NowSec() + 0.5;
}
