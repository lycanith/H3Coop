// leaks.inc: what nanites have broken, and the gate at a level's end
// Nanites
struct Infected { GcHandle h = 0, atm = 0; Vec3 at = {}; uint8_t is = 0, told = 255; uint32_t gone = 0, toldGone = 0; };
struct EndGate { GcHandle h = 0; Vec3 at = {}; bool runs = false, theirs = false; };
static std::vector<Infected> g_infected;
static std::vector<EndGate> g_endGates;
static struct {
    bool tried = false, ok = false, gateOk = false;
    Il2CppObject *type = nullptr, *atmType = nullptr, *gateType = nullptr;
    size_t offCubes = 0, offBroken = 0, offAtmInf = 0, offErr = 0, offMain = 0, offErrUi = 0, offSlot = 0;
    size_t offFront = 0, offBack = 0, offRuns = 0, offAnim = 0, offDone = 0, offGlow = 0;
    const MethodInfo *mShatter = nullptr, *mClose = nullptr;
    uint32_t level = 0, with = 0;
    double scanAt = 0, lookAt = 0, sayAt = 0;
    int scans = 0;
} LK;
static void LeaksResolve() {
    LK.tried = true;
    Il2CppClass *I = FindClass("Footlong", "InfectedHardware"), *N = FindClass("Footlong", "NaniteCube"), *A = FindClass("Footlong", "ATM"), *G = FindClass("Footlong", "ItemDestroyerGate"), *D = FindClass("Footlong", "Door");
    if (I) LK.type = TypeObj(I), LK.offCubes = FieldOff(I, "cubes");
    if (N) LK.offBroken = FieldOff(N, "isShattered"), LK.mShatter = FindMethod(N, "Shatter", 0);
    if (A) LK.atmType = TypeObj(A), LK.offAtmInf = FieldOff(A, "infected"), LK.offErr = FieldOff(A, "error"), LK.offMain = FieldOff(A, "mainUI"), LK.offErrUi = FieldOff(A, "errorUI"), LK.offSlot = FieldOff(A, "depositSlot");
    if (G) LK.gateType = TypeObj(G), LK.offFront = FieldOff(G, "frontDoor"), LK.offBack = FieldOff(G, "backDoor"), LK.offRuns = FieldOff(G, "destroying"), LK.offAnim = FieldOff(G, "destroyAnim"), LK.offDone = FieldOff(G, "hasDestroyed"), LK.offGlow = FieldOff(G, "destroyerGlow");
    if (D) LK.mClose = FindMethod(D, "Close", 0);
    LK.ok = LK.type && LK.offCubes && LK.offBroken && LK.mShatter;
    LK.gateOk = LK.gateType && LK.offFront && LK.offBack && LK.offRuns && LK.offAnim && LK.offDone && LK.mClose;
    LOG("machines nanites have broken: %s; the gate at a level's end: %s (176)", LK.ok ? "the same for all" : "each game's own", LK.gateOk ? "shuts for all" : "each game's own");
}
static bool NanitesOn() { return LK.ok && PieceOn("NANITES_OFF"); }
static bool GateShareOn() { return LK.gateOk && PieceOn("GATESHARE_OFF"); }
static bool EndGateDoor(Il2CppObject* door) {  // world.inc: is it one of a gate's two?
    if (!GateShareOn()) return false;
    for (auto& g : g_endGates) if (Il2CppObject* o = il2cpp_gchandle_get_target(g.h); UAlive(o) && (RefAt(o, LK.offFront) == door || RefAt(o, LK.offBack) == door)) return true;
    return false;
}
static void LeaksForget() {
    for (auto& x : g_infected) FreeHandle(x.h), FreeHandle(x.atm);
    for (auto& g : g_endGates) FreeHandle(g.h);
    g_infected.clear(), g_endGates.clear();
}
static uint32_t CubesGone(Il2CppObject* inf) {
    void* cubes = *(void**)((char*)inf + LK.offCubes);
    uint32_t gone = 0;
    for (uint32_t i = 0, n = cubes ? il2cpp_array_length(cubes) : 0; i < n && i < 32; i++)
        if (Il2CppObject* c = (Il2CppObject*)ArrayAt(cubes, i); !UAlive(c) || *(bool*)((char*)c + LK.offBroken)) gone |= 1u << i;
    return gone;
}
static uint8_t LeakIs(const Infected& x, Il2CppObject* inf) {
    Il2CppObject* a = x.atm ? il2cpp_gchandle_get_target(x.atm) : nullptr;
    return (GoActive(CallObj0(H.mCompGameObject, inf)) ? 1 : 0) | (UAlive(a) && LK.offErr && *(bool*)((char*)a + LK.offErr) ? 2 : 0);
}
static void LeaksScan() {
    if (LK.ok) {
        std::vector<Il2CppObject*> atms = LK.atmType && LK.offAtmInf ? AllOf(LK.atmType, true) : std::vector<Il2CppObject*>();
        for (Il2CppObject* o : AllOf(LK.type, true)) {
            bool have = false;
            for (auto& x : g_infected) have |= il2cpp_gchandle_get_target(x.h) == o;
            Il2CppObject* tr = have ? nullptr : CallObj0(H.mCompTransform, o);
            if (!Alive(tr) || g_infected.size() >= 64) continue;
            Infected x;
            x.h = il2cpp_gchandle_new(o, false), x.at = GetPos(tr);
            for (Il2CppObject* a : atms) if (RefAt(a, LK.offAtmInf) == o) x.atm = il2cpp_gchandle_new(a, false);
            x.is = LeakIs(x, o), x.gone = x.toldGone = CubesGone(o);
            g_infected.push_back(x);
        }
    }
    if (LK.gateOk) for (Il2CppObject* o : AllOf(LK.gateType, true)) {
        bool have = false;
        for (auto& g : g_endGates) have |= il2cpp_gchandle_get_target(g.h) == o;
        Il2CppObject* tr = have ? nullptr : CallObj0(H.mCompTransform, o);
        if (!Alive(tr) || g_endGates.size() >= 16) continue;
        g_endGates.push_back({il2cpp_gchandle_new(o, false), GetPos(tr), *(bool*)((char*)o + LK.offRuns), false});
    }
}
static void LeakSet(Infected& x, uint8_t want) {
    Il2CppObject *inf = il2cpp_gchandle_get_target(x.h), *a = x.atm ? il2cpp_gchandle_get_target(x.atm) : nullptr;
    if (!UAlive(inf)) return;
    if (Il2CppObject* go = CallObj0(H.mCompGameObject, inf); UAlive(go) && GoActive(go) != ((want & 1) != 0)) SetActive(go, want & 1);
    if (UAlive(a) && LK.offErr && LK.offMain && LK.offErrUi) {
        const bool err = want & 2;
        *(bool*)((char*)a + LK.offErr) = err;
        if (Il2CppObject* u = RefAt(a, LK.offMain); UAlive(u)) SetActive(u, !err);
        if (Il2CppObject* u = RefAt(a, LK.offErrUi); UAlive(u)) SetActive(u, err);
        if (Il2CppObject* s = LK.offSlot ? RefAt(a, LK.offSlot) : nullptr; UAlive(s)) SetOn(H.mBehaviourEnabled, s, !err);
    }
    x.is = LeakIs(x, inf);
    static int logs = 0;
    if (LogMore(logs, 20)) LOG("a machine at (%.1f, %.1f, %.1f) is %s, as in your friend's game (176)", x.at.x, x.at.y, x.at.z, want ? "broken by nanites" : "whole");
}
static void CubesGo(Infected& x, uint32_t gone) {
    Il2CppObject* inf = il2cpp_gchandle_get_target(x.h);
    void* cubes = UAlive(inf) ? *(void**)((char*)inf + LK.offCubes) : nullptr;
    int n = 0;
    for (uint32_t i = 0, c = cubes ? il2cpp_array_length(cubes) : 0; i < c && i < 32; i++)
        if (Il2CppObject* q = (Il2CppObject*)ArrayAt(cubes, i); (gone >> i & 1) && UAlive(q) && !*(bool*)((char*)q + LK.offBroken)) SafeCall(LK.mShatter, q, nullptr, "nanites your friend shot off"), n++;
    if (UAlive(inf)) x.gone = x.toldGone = CubesGone(inf);
    static int logs = 0;
    if (n && LogMore(logs, 30)) LOG("your friend shot %d nanite cube(s) off a machine at (%.1f, %.1f, %.1f): here too (176)", n, x.at.x, x.at.y, x.at.z);
}
static bool SwellOk();  // below
static void OnSwell(uint32_t id, uint8_t what);
static void SwellsFrame(double now, bool together);
static void OnLeaksMsg(const std::string& msg) {
    Rd r(msg);
    r.u8();
    const uint8_t kind = r.u8();
    if (kind == 4) return OnHomeMsg(r);  // 177: home.inc
    if (r.u32() != LK.level || r.bad) return;  // another place: said again when we're there
    if (kind == 1 && NanitesOn()) {
        for (int n = r.u8(); n > 0 && !r.bad; n--) {
            const Vec3 at = {r.f(), r.f(), r.f()};
            const uint8_t is = r.u8();
            const uint32_t gone = r.u32();
            if (r.bad) return;
            for (auto& x : g_infected) if (Dist2(x.at, at) < 0.3f * 0.3f) {
                Il2CppObject* inf = il2cpp_gchandle_get_target(x.h);
                if (UAlive(inf) && is < 4 && is != LeakIs(x, inf) && MineCounts() == false) LeakSet(x, is);
                if (gone & ~x.gone) CubesGo(x, gone);
                break;
            }
        }
    } else if (kind == 3 && SwellOk()) {
        const uint32_t id = r.u32();
        const uint8_t what = r.u8();
        if (!r.bad && what < 3 && !LeadsHere()) OnSwell(id, what);
    } else if (kind == 2 && GateShareOn()) {
        const Vec3 at = {r.f(), r.f(), r.f()};
        for (auto& g : g_endGates) if (!r.bad && Dist2(g.at, at) < 0.5f * 0.5f) {
            Il2CppObject *o = il2cpp_gchandle_get_target(g.h), *front = UAlive(o) ? RefAt(o, LK.offFront) : nullptr;
            if (!UAlive(front) || *(bool*)((char*)o + LK.offRuns)) return;
            SafeCall(LK.mClose, front, nullptr, "the gate shuts behind your friend");
            *(float*)((char*)o + LK.offAnim) = 0, *(bool*)((char*)o + LK.offDone) = false, *(bool*)((char*)o + LK.offRuns) = true;
            if (Il2CppObject* glow = LK.offGlow ? RefAt(o, LK.offGlow) : nullptr; UAlive(glow)) SetActive(glow, true);
            g.runs = g.theirs = true;
            LOG("the gate at (%.1f, %.1f, %.1f) shuts and burns, as in your friend's game (176)", at.x, at.y, at.z);
            return;
        }
    }
}
static void LeaksTell(bool all) {  // to everybody here
    std::vector<const Infected*> say;
    for (auto& x : g_infected) if (all || x.told != x.is || x.toldGone != x.gone) say.push_back(&x);
    if (say.empty()) return;
    Wr w;
    w.u8(kNmLeaks), w.u8(1), w.u32(LK.level), w.u8((uint8_t)say.size());
    for (auto* x : say) w.f(x->at.x), w.f(x->at.y), w.f(x->at.z), w.u8(x->is), w.u32(x->gone);
    EachFriend([&] { if (PeerLive() && FriendHere()) { To to(g_who); MsgSend(w.s); } });
    for (auto& x : g_infected) x.told = x.is, x.toldGone = x.gone;
}
static void LeaksFrame(double now, uint32_t level, bool together) {
    if (!LK.tried) LeaksResolve();
    if (level != LK.level) LeaksForget(), LK.level = level, LK.scanAt = now + 2.0, LK.scans = 0, LK.with = 0;
    if (now >= LK.scanAt && LK.scans < 4 && SearchTurn()) LeaksScan(), LK.scans++, LK.scanAt = now + 6.0;
    for (auto& g : g_endGates) {
        Il2CppObject* o = il2cpp_gchandle_get_target(g.h);
        if (!UAlive(o)) continue;
        const bool runs = *(bool*)((char*)o + LK.offRuns);
        if (runs && !g.runs && !g.theirs && together && GateShareOn()) {
            Wr w;
            w.u8(kNmLeaks), w.u8(2), w.u32(LK.level), w.f(g.at.x), w.f(g.at.y), w.f(g.at.z);
            EachFriend([&] { if (PeerLive() && FriendHere()) { To to(g_who); MsgSend(w.s); } });
            LOG("the gate at (%.1f, %.1f, %.1f) shuts behind you: told your friends (176)", g.at.x, g.at.y, g.at.z);
        }
        if (!runs) g.theirs = false;
        g.runs = runs;
    }
    SwellsFrame(now, together);
    if (!NanitesOn() || g_infected.empty() || now < LK.lookAt) return;
    LK.lookAt = now + 0.2;
    for (auto& x : g_infected) if (Il2CppObject* inf = il2cpp_gchandle_get_target(x.h); UAlive(inf)) x.is = LeakIs(x, inf), x.gone = CubesGone(inf);
    if (!together) return void(LK.with = 0);
    const bool anew = SessionsHere() != LK.with && LK.scans > 0;
    if (LeadsHere()) {
        if (anew) LK.with = SessionsHere(), LK.sayAt = now + 3;
        const bool again = LK.sayAt > 0 && now >= LK.sayAt;  // once more, when whoever came has found theirs
        if (again) LK.sayAt = 0;
        LeaksTell(anew || again);
    } else {
        bool news = false;
        for (auto& x : g_infected) news |= x.gone != x.toldGone, x.told = x.is;
        if (news) LeaksTell(false);
    }
}

// ==== Sosigs that blow themselves up (the mutated Greydogs) ====
static struct { bool tried = false, ok = false; Il2CppObject* type = nullptr; const MethodInfo *mStart = nullptr, *mStop = nullptr; size_t offOn = 0, offTimer = 0, offFull = 0, offDone = 0; double at = 0; } SWL;
struct Swell { GcHandle h = 0; bool on = false, done = false, has = false; double self = 0, seen = 0; };
static std::unordered_map<uint32_t, Swell> g_swells;
static void SwellSay(uint32_t id, uint8_t what) {
    Wr w;
    w.u8(kNmLeaks), w.u8(3), w.u32(LK.level), w.u32(id), w.u8(what);
    EachFriend([&] { if (PeerLive() && FriendHere()) { To to(g_who); MsgSend(w.s); } });
    static int logs = 0;
    if (LogMore(logs, 20)) LOG("a Sosig (%08x) %s: your friends' games are told (176)", id, what == 2 ? "blows itself up" : what ? "swells up to burst" : "stops swelling");
}
static void OnSwell(uint32_t id, uint8_t what) {
    auto it = g_swells.find(id);
    Il2CppObject* x = it != g_swells.end() && it->second.h ? il2cpp_gchandle_get_target(it->second.h) : nullptr;
    if (!UAlive(x) || *(bool*)((char*)x + SWL.offDone)) return;
    const bool on = *(bool*)((char*)x + SWL.offOn);
    if (what && !on) SafeCall(SWL.mStart, x, nullptr, "a Sosig swells as in your friend's game");
    if (what == 2) *(float*)((char*)x + SWL.offTimer) = *(float*)((char*)x + SWL.offFull);
    if (!what && on) SafeCall(SWL.mStop, x, nullptr, "a Sosig stops swelling");
    it->second.on = what != 0, it->second.self = 0;
}
static bool SwellOk() { return SWL.ok && PieceOn("SWELL_OFF"); }
static void SwellsFrame(double now, bool together) {
    if (!SWL.tried) {
        SWL.tried = true;
        if (Il2CppClass* K = FindClass("Footlong", "ExplodingSosig")) SWL.type = TypeObj(K), SWL.mStart = FindMethod(K, "StartExploding", 0), SWL.mStop = FindMethod(K, "CancelExplode", 0), SWL.offOn = FieldOff(K, "chargingUp"), SWL.offTimer = FieldOff(K, "chargeUpTimer"), SWL.offFull = FieldOff(K, "chargeUpDuration"), SWL.offDone = FieldOff(K, "exploded");
        SWL.ok = SWL.type && SWL.mStart && SWL.mStop && SWL.offOn && SWL.offTimer && SWL.offFull && SWL.offDone;
        LOG("Sosigs that blow themselves up: %s (176)", SWL.ok ? "at once for all" : "each game's own");
    }
    if (!SWL.ok || now < SWL.at || !PieceOn("SWELL_OFF")) return;
    SWL.at = now + 0.05;
    const bool lead = LeadsHere();
    for (auto& e : g_enemies) {
        if (!e.netId || e.fallen || !Alive(e.sosig)) continue;
        Swell& s = g_swells[e.netId];
        if (!s.seen) {
            Il2CppObject* x = GetComponent(CallObj0(H.mCompGameObject, e.sosig), SWL.type);
            if (UAlive(x)) s.h = il2cpp_gchandle_new(x, false), s.has = true;
        }
        s.seen = now;
        Il2CppObject* x = s.has ? il2cpp_gchandle_get_target(s.h) : nullptr;
        if (!UAlive(x)) continue;
        const bool on = *(bool*)((char*)x + SWL.offOn), done = *(bool*)((char*)x + SWL.offDone), dead = BodyDead(SosigBodyOf(e.sosig));
        if (lead) {
            if (together && !dead && done && !s.done) SwellSay(e.netId, 2);
            else if (together && !dead && on != s.on) SwellSay(e.netId, on);
            s.on = on;
        } else if (together && on && !s.on && !dead) {  // it began by itself here: it has no say
            if (!s.self) s.self = now;
            else if (now - s.self > 0.4) SafeCall(SWL.mStop, x, nullptr, "a Sosig stops swelling"), s.self = 0;
        }
        s.done = done;
    }
    static double tidy = 0;
    if (now > tidy) {
        tidy = now + 5;
        for (auto it = g_swells.begin(); it != g_swells.end();) if (now - it->second.seen > 5) { if (it->second.h) il2cpp_gchandle_free(it->second.h); it = g_swells.erase(it); } else ++it;
    }
}
