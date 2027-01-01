// The level's loot nobody has taken yet, included by h3coop.cpp after shareditems.inc
// Both games make it from the same seed, in the same spots

struct LooseThing {
    GcHandle h;
    uint32_t def;
    Vec3 home, rest, last;  // where it appeared; where it lies as both know it; where it was when last looked at
    double movedAt = -1e9;  // when it was last seen moving
    double toldAt = -1e9;
    double putAt = -1e9;     // when it was put where the friend's lies
    bool slid = false;       // ...and it didn't stay there
    uint8_t heard = 0;       // a bit per player who has it lying there too (their whole list)
};
struct LooseWord { uint32_t def; Vec3 home; Pose at; double since; bool all; int who = 1; };  // what the friend said
static std::vector<LooseThing> g_loose;
static std::vector<LooseWord> g_looseWords;
static uint32_t g_looseLevel = 0, g_looseTold = 0;  // told: the friend's game that got the whole list
static size_t g_looseNext = 0, g_looseAllNext = 0;
static bool g_looseBuilt = false;
static int g_looseHeard = 0, g_looseFound = 0, g_loosePut = 0;
static double g_looseSaid = 0;
static struct { int who = 0, n = 0; uint32_t since = 0; double at = 0; } g_looseEnd;  // their whole list has been told: so many pieces, so long they've been here
static const float kLooseFar = 0.15f;      // less than this apart is the same place
static const double kLooseSettle = 6.0;    // loot appears over the first seconds, and falls into place

static bool LooseOn() {
    static const bool off = TEST_SWITCH("LOOSELOOT_OFF");
    return !off && NA.ok;
}
static void LooseForgetBoxed();
static void LootBumpsForget();
static void LooseForget() {
    LootBumpsForget();
    for (auto& t : g_loose) il2cpp_gchandle_free(t.h);
    g_loose.clear(), g_looseWords.clear();
    g_looseBuilt = false;
    g_looseTold = 0;
    g_looseNext = g_looseAllNext = 0;
    g_looseHeard = g_looseFound = g_loosePut = 0;
    g_looseSaid = 0, g_looseEnd = {};
    LooseForgetBoxed();
}
static Il2CppObject* LooseObj(const LooseThing& t) {
    Il2CppObject* st = il2cpp_gchandle_get_target(t.h);
    return UAlive(st) && NetFreeStanding(st) && !NetIsOurCopy(st) ? st : nullptr;
}
static Wr LooseMsg(bool all) {
    Wr w;
    w.u8(NM_LOOSE);
    w.u32(0), w.u32(all ? 1 : 0), w.u32(g_netLevel);
    return w;
}
static void PutLoose(Wr& w, const LooseThing& t, const Pose& at) {
    w.u32(t.def);
    w.f(t.home.x), w.f(t.home.y), w.f(t.home.z);
    w.pose(at);
}
static void OnBoxed(Rd& r);
static void OnLooseLoot(Rd& r, uint32_t flags) {
    if (!LooseOn()) return;
    if (flags & 2) return OnBoxed(r);
    if (flags & 4) {
        const uint32_t n = r.u32(), since = r.u32();
        if (!r.bad) g_looseEnd.who = g_who, g_looseEnd.n = (int)n, g_looseEnd.since = since, g_looseEnd.at = NowSec();
        return;
    }
    for (int n = r.u8(); n > 0 && !r.bad && g_looseWords.size() < 4000; n--) {
        LooseWord q;
        q.def = r.u32();
        q.home.x = r.f(), q.home.y = r.f(), q.home.z = r.f();
        q.at = r.pose();
        q.since = NowSec();
        q.all = flags & 1;
        q.who = g_who;
        if (!r.bad) g_looseWords.push_back(q);
    }
}

static bool GrabbedNow(Il2CppObject* st) {
    Il2CppObject* in = NA.offStorableInteractable ? RefAt(st, NA.offStorableInteractable) : nullptr;
    return Alive(in) && NA.mIsHeld && ((bool (*)(Il2CppObject*, const MethodInfo*))MethodPtr(NA.mIsHeld))(in, NA.mIsHeld);
}
static LooseThing* LooseByHome(uint32_t def, const Vec3& home) {
    LooseThing* best = nullptr;
    float bestD = kSameHome * kSameHome;
    for (auto& t : g_loose) {
        float d = t.def == def ? Dist2(t.home, home) : 1e9f;
        if (d < bestD) bestD = d, best = &t;
    }
    return best;
}

// The friend's word on one piece
static bool ApplyLoose(const LooseWord& q, double now) {
    LooseThing* t = LooseByHome(q.def, q.home);
    if (q.all) g_looseHeard++, g_looseFound += t != nullptr;
    if (q.all && t) t->heard |= (uint8_t)(1 << q.who);
    if (!t && now - q.since < 60.0)  // ours is still in its closed container: somebody came later, W1
        for (auto& b : g_boxed)
            if (b.def == q.def && Dist2(b.home, q.home) < kSameHome * kSameHome) return false;
    Il2CppObject* st = t ? LooseObj(*t) : nullptr;
    if (!st) return true;  // taken here, or never was here
    Il2CppObject* vrb = StorableVrb(st);
    Il2CppObject* tr = KeyTransform(vrb);
    if (!Alive(tr)) return true;
    Vec3 to = {q.at.px, q.at.py, q.at.pz}, is = GetPos(tr);
    // Ours moved as well just now: the host's counts, and the joiner hears it (again)
    if (MineBefore(q.who) && (now - t->movedAt < 1.0 || now - t->toldAt < 1.0)) {
        t->rest = to;  // so that ours is told once more when it lies still
        return true;
    }
    t->rest = to;
    if (Dist2(is, to) < kLooseFar * kLooseFar) return true;
    if (GrabbedNow(st)) return true;
    SetPosRot(tr, to, {q.at.qx, q.at.qy, q.at.qz, q.at.qw});
    Il2CppObject* rb = VrbBody(vrb);
    if (Alive(rb) && H.mRbLinVel && H.mRbAngVel && !(NA.mRbGetKin && CallBool0(NA.mRbGetKin, rb))) {
        Vec3 none = {0, 0, 0};
        ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(H.mRbLinVel))(rb, none, H.mRbLinVel);
        ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(H.mRbAngVel))(rb, none, H.mRbAngVel);
    }
    if (SI.ok) KeepInSight(GetComponent(CallObj0(H.mCompGameObject, st), SI.type));  // it may be in another room now
    t->last = to;
    t->movedAt = -1e9;
    t->putAt = now, t->slid = false;
    g_loosePut++;
    static int logs = 0;
    if (LogMore(logs, 60)) LOG("loot: one lay %.2f m from where your friend has it: put there", sqrtf(Dist2(is, to)));
    return true;
}

// What lies in this level but hasn't started: in a closed container (106, NetNoteStorableStart)
static void FindBoxed() {
    static const bool off = TEST_SWITCH("BOXEDLOOT_OFF");
    if (off) return;
    ForgetBoxed();
    std::unordered_set<Il2CppObject*> started;
    for (auto& r : g_storables) started.insert(il2cpp_gchandle_get_target(r.h));
    for (Il2CppObject* st : AllOf(IT.storableType, true)) {
        if (g_boxed.size() >= 500) break;
        if (started.count(st) || !NetFreeStanding(st) || NetIsOurCopy(st) || KitThing(st)) continue;  // in a pocket or a tube: somebody's own
        uint32_t def = 0, o = 0;
        ItemIdentity(st, &def, &o, nullptr, 0);
        if (def) g_boxed.push_back({il2cpp_gchandle_new(st, false), def, GetPos(CallObj0(H.mCompTransform, st))});
    }
    LOG("loot: %d more pieces of it lie in closed containers", (int)g_boxed.size());
}

// A piece out of a container just opened (W1)
static void LooseAdd(Il2CppObject* st, uint32_t def, const Vec3& home) {
    static const bool off = TEST_SWITCH("BOXMOVES_OFF");
    if (off || !LooseOn() || !g_looseBuilt || !def || g_loose.size() >= 1500 || LooseByHome(def, home)) return;
    LooseThing t;
    t.h = il2cpp_gchandle_new(st, false);
    t.def = def, t.home = home;
    t.rest = t.last = home;
    g_loose.push_back(t);
}
// What lies in the containers still closed, told by the host once the two of you are together: is it the same in both games?
static bool g_boxedTold = false;
static void TellBoxed() {
    Wr list;
    int n = 0;
    for (auto& b : g_boxed) {
        if (n == 255) break;
        list.u32(b.def), list.f(b.home.x), list.f(b.home.y), list.f(b.home.z), n++;
    }
    Wr w;
    w.u8(NM_LOOSE);
    w.u32(0), w.u32(2), w.u32(g_netLevel);
    w.u8((uint8_t)n);
    w.s += list.s;
    MsgSend(w.s);
}
struct BoxedWord { uint32_t def; Vec3 home; };
static std::vector<BoxedWord> g_boxedTheirs;
static bool g_boxedHeard = false;
static void OnBoxed(Rd& r) {
    g_boxedTheirs.clear();
    for (int n = r.u8(); n > 0 && !r.bad; n--) {
        BoxedWord b;
        b.def = r.u32();
        b.home.x = r.f(), b.home.y = r.f(), b.home.z = r.f();
        if (!r.bad) g_boxedTheirs.push_back(b);
    }
    g_boxedHeard = !r.bad;
}
static void LooseForgetBoxed() { g_boxedTheirs.clear(), g_boxedHeard = g_boxedTold = false; }
static int CompareBoxed() {  // how many of the host's pieces aren't here
    int lack = 0;
    for (auto& t : g_boxedTheirs) {
        bool here = LooseByHome(t.def, t.home) != nullptr;  // or out of it already
        for (auto& b : g_boxed) here |= b.def == t.def && Dist2(b.home, t.home) < kSameHome * kSameHome;
        if (here) continue;
        static int logs = 0;
        if (lack++ < 5 && LogMore(logs, 20)) LOG("loot: the host has %08x in a closed container at (%.1f, %.1f, %.1f), and it isn't here (W1)", t.def, t.home.x, t.home.y, t.home.z);
    }
    LOG("loot: in closed containers: %d pieces in the host's game, %d here; %d of the host's aren't here (W1)", (int)g_boxedTheirs.size(), (int)g_boxed.size(), lack);
    return lack;
}

// A piece you push with a hand, or with what's in it, went its way here only
struct LootBump { GcHandle h; Pose at; double since; };
static std::vector<LootBump> g_lootBumps;  // touched, not moved yet
static void LootBumpsForget() {
    for (auto& b : g_lootBumps) il2cpp_gchandle_free(b.h);
    g_lootBumps.clear();
}
static bool LootPushOn() {
    static const bool off = TEST_SWITCH("LOOTPUSH_OFF");
    return !off && !g_loose.empty() && LooseOn();
}
static void LootBumped(Il2CppObject* self, Il2CppObject* collision) {
    if (!LootPushOn() || !NU.mOther || !collision || g_lootBumps.size() >= 24) return;
    Il2CppObject* rb = CallObj0(NU.mOther, collision);
    bool yours = false;
    for (auto& p : g_pushBodies) yours |= UAlive(rb) && p == rb;
    Il2CppObject* st = yours ? GetComponent(CallObj0(H.mCompGameObject, self), IT.storableType) : nullptr;
    if (!UAlive(st)) return;
    for (auto& b : g_lootBumps)
        if (il2cpp_gchandle_get_target(b.h) == st) return void(b.since = NowSec());
    for (auto& t : g_loose)
        if (il2cpp_gchandle_get_target(t.h) == st) {
            Il2CppObject* tr = LooseObj(t) ? KeyTransform(StorableVrb(st)) : nullptr;
            if (Alive(tr)) g_lootBumps.push_back({il2cpp_gchandle_new(st, false), ReadPose(tr), NowSec()});
            return;
        }
}
static void LootBumpsFrame(double now) {
    bool one = false;  // a frame: each is saved and sent whole
    for (size_t i = 0; i < g_lootBumps.size();) {
        LootBump& b = g_lootBumps[i];
        Il2CppObject* st = il2cpp_gchandle_get_target(b.h);
        const bool free = UAlive(st) && NetFreeStanding(st) && !NetIsOurCopy(st) && !GrabbedNow(st);
        const bool moved = free && LooseFar(ReadPose(KeyTransform(StorableVrb(st))), b.at) > 0.02f;
        if (free && now - b.since < 1.5 && (!moved || one)) {
            i++;
            continue;
        }
        if (moved && !one) {
            one = true;
            static int logs = 0;
            if (LogMore(logs, 40)) LOG("loot: you pushed one that nobody had taken: your friend sees it go (W5)");
            NetRegister(StorableVrb(st), &b.at, "pushed");
        }
        il2cpp_gchandle_free(b.h);
        g_lootBumps.erase(g_lootBumps.begin() + (long)i);
    }
}

// Whoever comes later builds the level as it was at the start: what the others had taken and used up by then lay there again
static void LateLoot(double now) {
    static const bool off = TEST_SWITCH("LATELOOT_OFF");
    if (!g_looseEnd.at || now - g_looseEnd.at < 3.0) return;
    for (auto& q : g_looseWords) if (q.all && now - g_looseEnd.at < 20.0) return;  // some of it is still being looked at
    const auto end = g_looseEnd;
    g_looseEnd = {};
    const double mine = now - g_levelSince;
    if (off || end.n <= 0 || end.since < mine + 12.0 + 3.0) return;  // we came together: it's all as it should be
    std::vector<size_t> gone;
    int heard = 0;
    for (size_t i = 0; i < g_loose.size(); i++) {
        LooseThing& t = g_loose[i];
        if (t.heard >> end.who & 1) { heard++; continue; }
        Il2CppObject* st = LooseObj(t);
        if (!st || GrabbedNow(st) || KitThing(st) || t.movedAt > 0) continue;
        bool boxed = false;
        for (auto& b : g_boxedTheirs) boxed |= b.def == t.def && Dist2(b.home, t.home) < kSameHome * kSameHome;
        if (!boxed) gone.push_back(i);
    }
    if (heard < end.n * 8 / 10) {  // their list and ours don't fit: hands off
        LOG("loot: only %d of the %d pieces they have lie here: what they lack stays", heard, end.n);
        return;
    }
    for (size_t k = gone.size(); k-- > 0;) {
        LooseThing& t = g_loose[gone[k]];
        DestroyObj(CallObj0(H.mCompGameObject, il2cpp_gchandle_get_target(t.h)));
    }
    if (!gone.empty()) LOG("loot: %d piece(s) here had been taken before you came: gone here too", (int)gone.size());
}

static void LooseLootFrame(uint32_t scene, double now) {
    if (!LooseOn()) return;
    if (g_looseLevel != g_netLevel) g_looseLevel = g_netLevel, LooseForget();
    if (!g_levelSeedNow || g_levelSince <= 0 || now - g_levelSince < kLooseSettle) return;  // only levels of a run
    if (!g_looseBuilt) {
        g_looseBuilt = true;
        TIMED_D("items: the level's loot");
        LookMany many;
        for (auto& r : g_storables) {
            Il2CppObject* st = il2cpp_gchandle_get_target(r.h);
            if (!UAlive(st) || r.since < g_levelSince - 60.0 || NetIsDynamic(st)) continue;
            if (!r.known) LookUpStorable(r);
            if (!r.def || !NetFreeStanding(st) || NetIsOurCopy(st) || g_loose.size() >= 1500) continue;
            LooseThing t;
            t.h = il2cpp_gchandle_new(st, false);
            t.def = r.def, t.home = r.home;
            t.rest = t.last = GetPos(KeyTransform(StorableVrb(st)));
            g_loose.push_back(t);
        }
        LOG("loot: %d pieces of this level lie here untaken", (int)g_loose.size());
        FindBoxed();
    }
    bool together = PeerLive() && GroupSession() && g_remote.sceneHash == scene;
    if (!together) {
        g_looseTold = 0, g_looseAllNext = 0, g_boxedTold = false;
        return;
    }
    LootBumpsFrame(now);
    static uint32_t with = 0;
    if (with != SessionsHere()) with = SessionsHere(), g_looseAllNext = 0, g_boxedTold = false;  // somebody came or went
    if (Leads() && !g_boxedTold) g_boxedTold = true, TellBoxed();
    if (g_boxedHeard) g_boxedHeard = false, CompareBoxed();
    for (int i = 0; i < 10 && !g_looseWords.empty(); i++) {
        LooseWord q = g_looseWords.front();
        g_looseWords.erase(g_looseWords.begin());
        if (!ApplyLoose(q, now)) q.all = false, g_looseWords.push_back(q);  // counted already
        else g_looseSaid = now;
    }
    if (g_looseSaid > 0 && now - g_looseSaid > 2.0 && g_looseHeard) {
        LOG("loot: your friend's list had %d pieces, %d of them are here too, %d were put where theirs lie", g_looseHeard, g_looseFound, g_loosePut);
        g_looseHeard = g_looseFound = g_loosePut = 0;
        g_looseSaid = 0;
    }
    LateLoot(now);
    static double lastAll = 0;
    if (Leads() && g_looseTold != with && now - lastAll > 0.1) {  // everything, once, 16 at a time
        lastAll = now;
        Wr list;
        int n = 0;
        for (; g_looseAllNext < g_loose.size() && n < 16; g_looseAllNext++) {
            LooseThing& t = g_loose[g_looseAllNext];
            Il2CppObject* st = LooseObj(t);
            if (!st) continue;
            PutLoose(list, t, ReadPose(KeyTransform(StorableVrb(st)))), n++;
        }
        if (n) {
            Wr w = LooseMsg(true);
            w.u8((uint8_t)n);
            w.s += list.s;
            MsgSend(w.s);
        }
        if (g_looseAllNext >= g_loose.size()) {
            g_looseTold = with, g_looseAllNext = 0;
            uint32_t lie = 0;
            for (auto& t : g_loose) lie += LooseObj(t) != nullptr;
            Wr w;
            w.u8(NM_LOOSE);
            w.u32(0), w.u32(4), w.u32(g_netLevel);
            w.u32(lie), w.u32((uint32_t)(now - g_levelSince));
            MsgSend(w.s);
        }
    }
    // What came to rest somewhere else: a few looked at each frame (each about four times a second)
    size_t many = std::min<size_t>(g_loose.size(), g_loose.size() / 22 + 1);
    Wr list;
    int n = 0;
    for (size_t i = 0; i < many && n < 8; i++) {
        if (g_looseNext >= g_loose.size()) g_looseNext = 0;
        LooseThing& t = g_loose[g_looseNext];
        Il2CppObject* st = il2cpp_gchandle_get_target(t.h);
        if (!UAlive(st)) {  // gone for good
            il2cpp_gchandle_free(t.h);
            t = g_loose.back();
            g_loose.pop_back();
            if (g_looseAllNext > g_loose.size()) g_looseAllNext = g_loose.size();
            if (g_loose.empty()) break;
            continue;
        }
        g_looseNext++;
        Il2CppObject* tr = KeyTransform(StorableVrb(st));
        if (!Alive(tr)) continue;
        Vec3 p = GetPos(tr);
        bool moving = Dist2(p, t.last) > 0.02f * 0.02f;
        t.last = p;
        if (moving) t.movedAt = now;
        if (moving && now - t.putAt < 1.5) t.slid = true;
        if (moving || now - t.movedAt < 0.5 || Dist2(p, t.rest) < kLooseFar * kLooseFar || !LooseObj(t) || GrabbedNow(st)) continue;
        static const bool slipOff = TEST_SWITCH("LOOSESLIP_OFF");
        if (t.slid && !slipOff) {
            static int logs = 0;
            if (LogMore(logs, 40)) LOG("loot: one didn't stay where your friend's lies, it's %.2f m off: left there, nobody is told (106)", sqrtf(Dist2(p, t.rest)));
            t.rest = p, t.slid = false;
            continue;
        }
        t.rest = p;
        t.toldAt = now;
        PutLoose(list, t, ReadPose(tr)), n++;
    }
    if (n) {
        Wr w = LooseMsg(false);
        w.u8((uint8_t)n);
        w.s += list.s;
        MsgSend(w.s);
        static int logs = 0;
        if (LogMore(logs, 60)) LOG("loot: %d piece(s) lie somewhere else now: your friend is told", n);
    }
}

// The friend took a piece of the level's loot and there was nothing for it here
static void NoTwin(const NetItem& n, const Taken& was) {
    static int logs = 0;
    if (!was.def || logs >= 80 || !g_levelSeedNow) return;
    float at = 1e9f, home = 1e9f;
    int kinds = 0;
    for (auto& r : g_storables) {
        if (r.def != was.def) continue;
        Il2CppObject* st = il2cpp_gchandle_get_target(r.h);
        if (!UAlive(st) || NetSharedAlready(st)) continue;
        kinds++;
        at = std::min(at, Dist2(GetPos(CallObj0(H.mCompTransform, st)), was.at));
        if (was.homed) home = std::min(home, Dist2(r.home, was.home));
    }
    logs++;
    if (!kinds) LOG("loot: your friend took %s; no other of its kind lies here", n.name);
    else LOG("loot: your friend took %s; none of the %d here is the same one (the nearest lies %.2f m away, appeared %.2f m away)", n.name, kinds, sqrtf(at), was.homed ? sqrtf(home) : -1.f);
}
