// ==== the loot tubes (extraction) ====
// Included by world.inc
// Known by where they stand

enum { TM_HERE = 1, TM_GONE = 2, TM_INSIDE = 3 };  // a pod is there; it left; what the joiner has in it

struct TubeApi {
    bool tried = false, ok = false, payOk = false;
    Il2CppObject *type = nullptr, *grinderType = nullptr;
    Il2CppClass* Facility = nullptr;
    size_t offCan = 0, offBox = 0, offClosing = 0, offArriving = 0, offLeaving = 0, offLoot = 0, offGrinding = 0;
    size_t offThrottle = 0, offGrindVfx = 0, offGrindSound = 0, offGrindPlaying = 0;  // offGrindSound: the loop's event, a GUID
    // the dispenser players come out of at the top: its own particles and sound for a player
    Il2CppObject* extruderType = nullptr;
    size_t offSoGrindVfx = 0, offSoGrindFor = 0, offSoGrindEnd = 0, offGrindEdge = 0;  // the grinder's for a Sosig
    size_t offSoVfx = 0, offSoSound = 0;  // ...and those for a Sosig, which go on for as long as it's pressed out
    size_t offExVfx = 0, offExSound = 0, offExMouth = 0, offExLasts = 0, offExSosig = 0, offPressed = 0;
    const MethodInfo* mExtrude = nullptr;  // SosigExtruder.ExtrudePlayer
    const MethodInfo *mPlay = nullptr, *mStop = nullptr;  // ParticleSystem.Play, .Stop
    const MethodInfo *mPresent = nullptr, *mSummon = nullptr, *mLeave = nullptr, *mStored = nullptr;
    // the lever beside a pod: its handle runs from 0 to 1, past the far end it sends the pod away, but only while canActivate
    Il2CppObject* leverType = nullptr;
    size_t offLever = 0, offCanAct = 0, offHandlePos = 0, offHandleVel = 0;
} TB;

static void ResolveTubes() {
    TB.tried = true;
    Il2CppClass *P = FindClass("Footlong", "PneumaticStation"), *C = FindClass("Footlong", "PneumaticContainer"),
                *G = FindClass("Footlong", "SosigGrinder"), *GS = NestedIn("Footlong", "SosigGrinder", "PlayerGrindState");
    TB.Facility = FindClass("Footlong", "Facility");
    if (!P || !C) return;
    TB.type = TypeObj(P);
    TB.offCan = FieldOff(P, "canExtractLoot");
    TB.offBox = FieldOff(P, "<Container>k__BackingField");
    TB.offClosing = FieldOff(P, "closingAndLeaving");
    TB.offArriving = FieldOff(P, "arriving");
    TB.offLeaving = FieldOff(P, "leaving");
    TB.mPresent = FindMethod(P, "get_ContainerPresent", 0);
    TB.mSummon = FindMethod(P, "SummonContainer", 0);
    TB.mLeave = FindMethod(P, "ContainerLeave", 0);
    TB.mStored = FindMethod(C, "GetStored", 0);
    TB.ok = TB.offCan && TB.offBox && TB.offClosing && TB.offArriving && TB.offLeaving && TB.mPresent && TB.mSummon && TB.mLeave;
    if (TB.Facility) TB.offLoot = FieldOff(TB.Facility, "extractedLoot");
    Il2CppClass *L = FindClass("Footlong", "LeverAphysical"), *IA = FindClass("Footlong", "InteractionAphysical");
    if (L && IA) {
        TB.offLever = FieldOff(L, "lever");
        TB.offCanAct = FieldOff(L, "canActivate");
        TB.offHandlePos = FieldOff(IA, "position");
        TB.offHandleVel = FieldOff(IA, "velocity");
        if (TB.offLever && TB.offCanAct && TB.offHandlePos && TB.offHandleVel) TB.leverType = TypeObj(L);
    }
    if (G && GS) {
        size_t st = FieldOff(G, "playerState"), on = FieldOff(GS, "active");  // a struct's fields count from 0x10
        if (st && on >= 0x10) TB.offGrinding = st + on - 0x10, TB.grinderType = TypeObj(G);
        TB.offThrottle = FieldOff(G, "bladesThrottle");
        TB.offGrindVfx = FieldOff(G, "playerGrindVFX");
        TB.offSoGrindVfx = FieldOff(G, "sosigGrindVFX"), TB.offSoGrindFor = FieldOff(G, "sosigGrindDuration"), TB.offSoGrindEnd = FieldOff(G, "sosigEndHeightOffset"), TB.offGrindEdge = FieldOff(G, "grinderPosition");
        TB.offGrindSound = FieldOff(G, "grindSoundLoop");
        TB.offGrindPlaying = FieldOff(G, "playingGrindSound");
        if (Il2CppClass* PS = FindClass("UnityEngine", "ParticleSystem")) TB.mPlay = FindMethod(PS, "Play", 0), TB.mStop = FindMethod(PS, "Stop", 0);
    }
    if (Il2CppClass* X = FindClass("Footlong", "SosigExtruder")) {
        TB.offExVfx = FieldOff(X, "playerExtrudeVFX");
        TB.offExSound = FieldOff(X, "playerExtrudeSound");
        TB.offExMouth = FieldOff(X, "extruderPosition");
        TB.offSoVfx = FieldOff(X, "sosigExtrudeVFX"), TB.offSoSound = FieldOff(X, "extrudeSoundLoop");
        TB.offExLasts = FieldOff(X, "playerExtrudeDuration");
        TB.offExSosig = FieldOff(X, "sosigExtrudeDuration");
        TB.mExtrude = FindMethod(X, "ExtrudePlayer", 0);
        Il2CppClass* XS = NestedIn("Footlong", "SosigExtruder", "PlayerExtrudeState");
        size_t xs = FieldOff(X, "playerState"), xon = XS ? FieldOff(XS, "active") : 0;  // as the grinder's, above
        if (xs && xon >= 0x10) TB.offPressed = xs + xon - 0x10;
        if (TB.offExVfx && TB.offExSound) TB.extruderType = TypeObj(X);
    }
    TB.payOk = TB.ok && TB.mStored && TB.offLoot && TB.offGrinding && NA.mDeserialize;
    LOG("the grinder: %s", TB.offGrinding ? TB.offThrottle ? "shown to both" : "shown to both, without its blades" : "each game's own (something wasn't found)");
    LOG("loot tubes: %s, the joiner's loot in them: %s", TB.ok ? "shared" : "not shared", TB.payOk ? "paid by the host" : "NOT paid");
}

static void GrinderSound(Il2CppObject* grinder, bool on);  // fx.inc
static uint64_t g_grindGuid[2];
static bool PlayEventAt(Il2CppObject* comp, const uint8_t* guid, const char* what);  // fx.inc

struct Tube {
    GcHandle h;
    Vec3 pos;
    uint8_t state, want;  // TM_: as last seen; what the friend's is, and ours isn't yet
    double tried, since;
    uint64_t inside;      // joiner: which objects were in it when it was told
    bool final;           // joiner: told for the last time
    uint8_t paid;         // host: whose is counted already, a bit per friend
    std::vector<std::string> loot[kMaxPlayers];  // host: what each joiner has in it
};
static std::vector<Tube> g_tubes;
static std::vector<GcHandle> g_grinders, g_dispensers;
static double g_grindersAt = 0;  // when they were found: a scene's first second decides nothing, 69
struct TubeMsg {
    uint8_t what;
    Vec3 pos;
    bool final;
    std::vector<std::string> loot;
    double at;
    int who;
};
static std::vector<TubeMsg> g_tubeMsgs;

// Each player's own starting kit
static std::vector<Vec3> g_kitAt;
static uint32_t g_kitLevel = 0;
static bool AtKit(const Vec3& p) {
    if (g_kitLevel != g_netLevel) return false;
    for (auto& k : g_kitAt)
        if ((p.x - k.x) * (p.x - k.x) + (p.z - k.z) * (p.z - k.z) < 0.8f * 0.8f && p.y > k.y - 1.f && p.y < k.y + 8.f) return true;
    return false;
}
static bool KitThing(Il2CppObject* st) { return !g_kitAt.empty() && UAlive(st) && AtKit(GetPos(CallObj0(H.mCompTransform, st))); }
static void NoteKit(const Vec3& at) {
    static const bool off = TEST_SWITCH("KITOWN_OFF");
    if (off || !g_levelSeedNow) return;
    if (g_kitLevel != g_netLevel) g_kitAt.clear(), g_kitLevel = g_netLevel;
    for (auto& k : g_kitAt) if (Dist2(k, at) < 0.25f) return;
    if (g_kitAt.size() >= 16) return;
    g_kitAt.push_back(at);
    int n = 0;
    for (auto& r : g_storables) {  // what started before the tube was found
        Il2CppObject* st = il2cpp_gchandle_get_target(r.h);
        if (UAlive(st) && r.since >= g_levelSince - 60.0 && AtKit(r.home)) NoteDynamic(st), n++;
    }
    LOG("the tube with your starting kit at (%.1f, %.1f, %.1f): what's in it is your own, %d things so far (19)", at.x, at.y, at.z, n);
}

static void ScanTubes(int part = -1) {  // part: one search only, 0 grinders, 1 dispensers, 2 pods; 7
    if ((part < 0 || part == 0) && TB.grinderType && g_grinders.empty())
        for (auto* o : AllOf(TB.grinderType, true)) g_grinders.push_back(il2cpp_gchandle_new(o, false)), g_grindersAt = NowSec();
    if ((part < 0 || part == 1) && TB.extruderType && g_dispensers.empty())
        for (auto* o : AllOf(TB.extruderType, true)) g_dispensers.push_back(il2cpp_gchandle_new(o, false));
    if (!TB.ok || part == 0 || part == 1) return;
    for (auto* o : AllOf(TB.type, true)) {
        bool have = !*(bool*)((char*)o + TB.offCan);  // the one that brings your first gun: each game its own
        if (have)
            if (Il2CppObject* kt = CallObj0(H.mCompTransform, o); Alive(kt)) NoteKit(GetPos(kt));
        for (auto& t : g_tubes) have |= il2cpp_gchandle_get_target(t.h) == o;
        Il2CppObject* tr = have ? nullptr : CallObj0(H.mCompTransform, o);
        if (!Alive(tr) || g_tubes.size() >= 32) continue;
        Tube t = {};
        t.h = il2cpp_gchandle_new(o, false);
        t.pos = GetPos(tr);
        g_tubes.push_back(t);
        LOG("a loot tube at (%.1f, %.1f, %.1f)", t.pos.x, t.pos.y, t.pos.z);
    }
}
// The friend sent a pod away: the lever beside it swings over here too
struct LeverSwung { GcHandle h; bool could; double until; };
static std::vector<LeverSwung> g_leversSwung;
// A lever whose own pull is off for a while (it follows the friend's): put back afterwards (LeversFrame)
static void HoldLeverOff(Il2CppObject* lever, double secs) {
    if (!TB.offCanAct) return;
    bool* can = (bool*)((char*)lever + TB.offCanAct);
    bool known = false;
    for (auto& s : g_leversSwung)
        if (il2cpp_gchandle_get_target(s.h) == lever) s.until = fmax(s.until, NowSec() + secs), known = true;
    if (!known) g_leversSwung.push_back({il2cpp_gchandle_new(lever, false), *can, NowSec() + secs});
    *can = false;
}
static void SwingLever(Vec3 at) {
    if (!TB.leverType) return;
    Il2CppObject* best = nullptr;
    float bd = 4.f * 4.f;
    for (auto* l : AllOf(TB.leverType)) {
        Il2CppObject* tr = CallObj0(H.mCompTransform, l);
        if (!Alive(tr)) continue;
        Vec3 p = GetPos(tr);
        float d = (p.x - at.x) * (p.x - at.x) + (p.y - at.y) * (p.y - at.y) + (p.z - at.z) * (p.z - at.z);
        if (d < bd) bd = d, best = l;
    }
    static int logs = 0;
    Il2CppObject* handle = best ? *(Il2CppObject**)((char*)best + TB.offLever) : nullptr;
    if (!UAlive(handle)) {
        if (LogMore(logs, 5)) LOG("the loot tube's lever: none within 4 m here");
        return;
    }
    HoldLeverOff(best, 1.5);
    *(float*)((char*)handle + TB.offHandlePos) = 1.f;
    *(float*)((char*)handle + TB.offHandleVel) = 0.f;
    if (LogMore(logs, 5)) LOG("the loot tube's lever swings over here too (%.1f m from the tube)", sqrtf(bd));
}
static void LeversFrame(bool all) {
    for (size_t i = 0; i < g_leversSwung.size();) {
        LeverSwung& s = g_leversSwung[i];
        if (!all && NowSec() < s.until) { i++; continue; }
        Il2CppObject* l = il2cpp_gchandle_get_target(s.h);
        if (UAlive(l)) *(bool*)((char*)l + TB.offCanAct) = s.could;
        il2cpp_gchandle_free(s.h);
        g_leversSwung.erase(g_leversSwung.begin() + i);
    }
}

static void ForgetTubes() {
    LeversFrame(true);
    for (auto& t : g_tubes) il2cpp_gchandle_free(t.h);
    for (GcHandle h : g_grinders) il2cpp_gchandle_free(h);
    for (GcHandle h : g_dispensers) il2cpp_gchandle_free(h);
    g_dispensers.clear();
    g_tubes.clear();
    GrinderSound(nullptr, false);
    g_grinders.clear();
    g_localGrinding = false;
}

static Wr TubeHead(const Tube& t, uint8_t what) {
    Wr w;
    w.u8(NM_TUBE);
    w.u32(0);
    w.u32(0);
    w.u32(g_netLevel);
    w.u8(what);
    w.f(t.pos.x), w.f(t.pos.y), w.f(t.pos.z);
    return w;
}
static void OnTubeMsg(Rd& r) {
    TubeMsg m = {};
    m.what = r.u8();
    m.pos.x = r.f(), m.pos.y = r.f(), m.pos.z = r.f();
    if (m.what == TM_INSIDE) {
        m.final = r.u8();
        for (int n = r.u8(); n > 0 && !r.bad; n--) m.loot.push_back(r.str());
    }
    m.at = NowSec(), m.who = g_who;
    if (r.bad || !SaneF(m.pos.x) || !SaneF(m.pos.y) || !SaneF(m.pos.z) || g_tubeMsgs.size() > 200) return;
    g_tubeMsgs.push_back(m);
}

static bool PodIsShared(Il2CppObject* box);  // grids.inc

// Joiner (only for pods whose contents aren't shown to both): what's in the pod here, if it changed (always when it leaves)
static void TellInside(Tube& t, Il2CppObject* station, bool final) {
    Il2CppObject* box = RefAt(station, TB.offBox);
    if (!UAlive(box) || t.final || PodIsShared(box)) return;
    Il2CppObject* list = SafeInvoke(TB.mStored, box, nullptr, "looking into a loot tube");
    if (!list) return;
    int n = 0;
    ListAt(list, 0, &n);
    uint64_t sum = 0;
    for (int i = 0; i < n; i++) sum = sum * 1099511628211ull + (uint64_t)(uintptr_t)ListAt(list, i, &n) + 1;
    if (sum == t.inside && !final) return;
    GcHandle keep = il2cpp_gchandle_new(list, false);  // saving makes objects
    std::vector<std::string> loot;
    for (int i = 0; i < n && loot.size() < 200; i++) {
        Il2CppObject* st = ListAt(list, i, &n);
        Il2CppObject* vrb = UAlive(st) ? StorableVrb(st) : nullptr;
        std::string json;
        Pose p;
        if (UAlive(vrb) && !NetIsOurCopy(st) && SaveItem(vrb, &json, &p, false)) loot.push_back(json);
    }
    il2cpp_gchandle_free(keep);
    t.inside = sum;
    t.final = final;
    Wr w = TubeHead(t, TM_INSIDE);
    w.u8(final);
    w.u8((uint8_t)loot.size());
    for (auto& s : loot) w.str(s);
    MsgSend(w.s);
    LOG("loot tube: told the host about %d thing(s) of yours in it%s", (int)loot.size(), final ? "; it's leaving" : "");
}

// Host: what the joiner has in a pod is extracted now
static void PayTube(Tube& t) {  // g_who's
    auto& loot = t.loot[g_who];
    if ((t.paid >> g_who & 1) || !TB.payOk) return;
    Il2CppObject* fac = SingletonOf(TB.Facility);
    Il2CppObject* list = fac ? RefAt(fac, TB.offLoot) : nullptr;
    const MethodInfo* add = list ? FindMethod(il2cpp_object_get_class(list), "Add", 1) : nullptr;
    if (!add) {
        if (!loot.empty()) LOG("loot tube: couldn't count your friend's %d thing(s)", (int)loot.size());
        return;
    }
    t.paid |= 1 << g_who;
    int n = 0;
    for (auto& s : loot) {
        void* a[3] = {il2cpp_string_new(s.c_str()), NA.compoundStateType, JsonSettings()};
        Il2CppObject* state = SafeInvoke(NA.mDeserialize, nullptr, a, "reading extracted loot");
        void* b[1] = {state};
        if (state && SafeCall(add, list, b, "counting extracted loot")) n++;
    }
    if (!loot.empty()) LOG("loot tube: %d of your friend's %d thing(s) extracted", n, (int)loot.size());
    loot.clear();
}
// Host, right before the level ends (the game's own tubes do it in Facility.onExtract)
static void TubesLevelEnds() {
    if (IsHost())
        for (auto& t : g_tubes)
            for (int s = 1; s < kMaxPlayers; s++) {
                Who who(s);
                PayTube(t);
            }
}

static void BurstOver();  // burst.inc
// 0.70 For a Sosig the dispenser has a spray and a looped sound of its own, from its first part to its last
static PerFriend<Pin> g_pressFxOf;
static PerFriend<double> g_pressFxTillOf;
static void PressFxFrame(double now) {
    Pin& fx = g_pressFxOf[g_who];
    if (!fx || now < g_pressFxTillOf[g_who]) return;
    if (UAlive(fx) && TB.mStop) SafeInvoke(TB.mStop, fx, nullptr, "the dispenser has done its work");
    fx = nullptr;
}
static bool PressSound(Il2CppObject* near, const uint8_t* guid, double secs);  // fx.inc
static bool PressWhole(Il2CppObject* near) {  // once it's known how long it takes
    Il2CppObject* vfx = TB.offSoVfx ? RefAt(near, TB.offSoVfx) : nullptr;
    if (!TB.offSoSound || !UAlive(vfx) || !TB.mPlay || !TB.mStop || !PieceOn("PRESSWHOLE_OFF")) return false;
    const uint8_t* guid = (const uint8_t*)near + TB.offSoSound;
    SafeInvoke(TB.mPlay, vfx, nullptr, "showing the dispenser at work");
    g_pressFxOf[g_who] = vfx, g_pressFxTillOf[g_who] = NowSec() + g_pressFor;
    PressSound(near, guid, g_pressFor);
    static int logs = 0;
    if (LogMore(logs, 20)) LOG("your friend is pressed out with a Sosig's spray and sound, all of its %.1f s (61)", g_pressFor);
    return true;
}
static void FriendArrives() {
    BurstOver();  // they died and are back: drawn again
    Il2CppObject* near = nullptr;
    float best = 3.f * 3.f;
    for (GcHandle h : g_dispensers) {
        Il2CppObject* x = il2cpp_gchandle_get_target(h);
        Il2CppObject* tr = UAlive(x) ? CallObj0(H.mCompTransform, x) : nullptr;
        if (!Alive(tr)) continue;
        Vec3 p = GetPos(tr);
        float dx = p.x - g_remote.head.px, dz = p.z - g_remote.head.pz;
        if (dx * dx + dz * dz < best) best = dx * dx + dz * dz, near = x;
    }
    if (!near) return;
    // Their game only talks to this one once it has loaded, when the dispenser has pushed them partly out already
    Il2CppObject* mouth = TB.offExMouth ? RefAt(near, TB.offExMouth) : nullptr;
    if (Alive(mouth) && !TEST_SWITCH("ARRIVESLIDE_OFF") && !TEST_SWITCH("ARRIVETOP_OFF")) {
        g_pressMouth = GetPos(mouth), g_pressAt = -1, g_pressFor = 0.8;
        if (TB.offExLasts) {
            float lasts = *(float*)((char*)near + TB.offExLasts);
            if (lasts > 0.5f && lasts < 2.f) g_pressFor = lasts;
        }
        // Whoever comes out sees black for those 0.8 s and is put on the floor at once
        if (!TEST_SWITCH("PRESSSLOW_OFF")) {
            float slow = TB.offExSosig ? *(float*)((char*)near + TB.offExSosig) : 2.f;
            g_pressFor = slow > 1.f && slow < 4.f ? slow : 2.f;
        }
        g_arriveMouth = GetPos(mouth).y, g_arriveIn = true, g_arriveAt = NowSec(), g_arriveFrom = 0;  // FriendInDispenser, h3coop.cpp
    } else if (Alive(mouth) && !TEST_SWITCH("ARRIVESLIDE_OFF")) {
        float up = GetPos(mouth).y - g_remote.head.py + 0.3f;
        if (up > 0.05f) {
            g_arriveFrom = up > 2.5f ? 2.5f : up, g_arriveAt = NowSec();
            static int said = 0;
            if (LogMore(said, 3)) LOG("your friend slides out of the dispenser (from %.1f m above their head)", g_arriveFrom);
        }
    }
    bool sound = g_arriveIn && PressWhole(near);
    if (!sound) {
        Il2CppObject* vfx = RefAt(near, TB.offExVfx);
        if (UAlive(vfx) && TB.mPlay) SafeInvoke(TB.mPlay, vfx, nullptr, "showing the dispenser at work");
        sound = PlayEventAt(near, (const uint8_t*)near + TB.offExSound, "the dispenser's sound");
    }
    static int logs = 0;
    if (LogMore(logs, 5)) LOG("your friend comes out of the dispenser above the grinder: its effects%s play here too", sound ? " and sound" : "");
}

static bool GnawStart(Il2CppObject* grinder, double now) {  // 165: h3coop.cpp
    Il2CppObject *edge = TB.offGrindEdge ? RefAt(grinder, TB.offGrindEdge) : nullptr, *vfx = TB.offSoGrindVfx ? RefAt(grinder, TB.offSoGrindVfx) : nullptr;
    if (!TB.offSoGrindFor || !TB.offSoGrindEnd || !Alive(edge) || !UAlive(vfx) || !PieceOn("GRINDWHOLE_OFF")) return false;
    Gnaw g;
    const float secs = *(float*)((char*)grinder + TB.offSoGrindFor), end = *(float*)((char*)grinder + TB.offSoGrindEnd);
    if (secs > 0.5f && secs < 6) g.secs = secs;
    if (end > -1 && end <= 0) g.end = end;
    g.at = now, g.edge = GetPos(edge), g.high = fmaxf(0.6f, fminf(1.9f, g_smooth[0].py - g.edge.y));
    g_gnaw = g;
    static int logs = 0;
    if (LogMore(logs, 20)) LOG("your friend goes through the grinder as a Sosig does: %.1f s, part by part, their head %.2f m over its edge (165)", g.secs, g.high);
    return true;
}
static void FriendGrinds(bool together) {  // per friend
    PressFxFrame(NowSec());
    PER_FRIEND(bool, was, false);
    // For their first 3 s here it's an arrival, not a departure
    PER_FRIEND(double, togetherSince, -1);
    double nowT = NowSec();
    PER_FRIEND(double, apartAt, -1e9);  // when the friend was last connected and in another scene
    if (PeerLive() && g_remote.sceneHash != g_runScene) apartAt = nowT;
    if (!together) togetherSince = -1;
    else if (togetherSince < 0) {
        togetherSince = nowT;
        // FriendArrives looks whether there's a dispenser near them
        const bool first = apartAt < 0 && PieceOn("FIRSTPRESS_OFF");
        if (nowT - g_sceneSince > 2.0 && (nowT - apartAt < 5.0 || first) && !TEST_SWITCH("EXTRUDE_OFF")) FriendArrives();
        apartAt = fmax(apartAt, 0.0);
    }
    bool arriving = together && nowT - togetherSince < 3.0 && !TEST_SWITCH("ARRIVE_OFF");
    g_grindArrives[g_who] = arriving;
    // They come out of it again without having been elsewhere (put back into the game after dying)
    PER_FRIEND(bool, wasPressed, false);
    PER_FRIEND(double, pressedAt, -1e9);
    bool pressed = together && (g_remote.flags & 8);
    if (pressed && !wasPressed && !arriving && nowT - pressedAt > 2.0 && !TEST_SWITCH("EXTRUDE_OFF")) pressedAt = nowT, FriendArrives();
    wasPressed = pressed;
    bool friendIn = together && (g_remote.flags & 4) && !arriving;
    Il2CppObject* near = nullptr;
    float best = 3.f * 3.f;
    for (GcHandle h : g_grinders) {
        Il2CppObject* g = il2cpp_gchandle_get_target(h);
        if (!UAlive(g)) continue;
        Il2CppObject* tr = friendIn ? CallObj0(H.mCompTransform, g) : nullptr;
        if (!Alive(tr)) continue;
        Vec3 p = GetPos(tr);
        float x = p.x - g_remote.head.px, z = p.z - g_remote.head.pz;
        if (x * x + z * z < best) best = x * x + z * z, near = g;
    }
    PER_FRIEND(bool, quiet, false);   // they're out of sight: the grinder stops for them
    PER_FRIEND(GcHandle, vfxOn, 0);   // the particles started for them
    static const bool vfxStop = !TEST_SWITCH("GRINDVFX_OFF");
    PER_FRIEND(double, vfxEnd, -1);   // when they stop: 0.3 s after the sound was told to, for it fades out
    if (near && TB.offThrottle && !(quiet && friendIn && vfxStop && nowT >= vfxEnd)) *(float*)((char*)near + TB.offThrottle) = 1.f;  // it slows down again by itself
    if (friendIn && !was) {
        LOG("your friend is going through the grinder%s", near ? "" : " (there's none here where they are)");
        const bool whole = near && GnawStart(near, nowT);
        Il2CppObject* vfx = near && TB.offGrindVfx ? RefAt(near, whole ? TB.offSoGrindVfx : TB.offGrindVfx) : nullptr;
        if (UAlive(vfx) && TB.mPlay) {
            SafeInvoke(TB.mPlay, vfx, nullptr, "showing the grinder at work");
            FreeHandle(vfxOn);
            vfxOn = il2cpp_gchandle_new(vfx, false), vfxEnd = -1;
        }
        if (near) GrinderSound(near, true);
        if (near) NoteGrinderUsed(near, false);
    }
    static PerFriend<bool> loud;  // one sound for all: it ends with the last of them
    auto hush = [&] {
        loud[g_who] = false;
        for (int s = 1; s < kMaxPlayers; s++)
            if (loud[s]) return;
        GrinderSound(nullptr, false);
    };
    if (friendIn && !was) loud[g_who] = true;
    if (!friendIn && was) hush();
    // It stops once they've sunk out of sight now, as the game's own does at the bottom
    if (!friendIn) quiet = false;
    else if (!quiet && g_grindHidden && !TEST_SWITCH("GRINDQUIET_OFF")) {
        hush();
        quiet = true;
        static int said = 0;
        if (LogMore(said, 3)) LOG("the grinder's sound stops: your friend is out of sight");
    }
    // GRINDFADE_OFF: at once
    if (vfxOn && vfxStop && vfxEnd < 0 && (quiet || !friendIn)) vfxEnd = nowT + (TEST_SWITCH("GRINDFADE_OFF") ? 0.0 : 0.3);
    if (vfxOn && vfxStop && vfxEnd >= 0 && nowT >= vfxEnd) {
        Il2CppObject* vfx = il2cpp_gchandle_get_target(vfxOn);
        if (UAlive(vfx) && TB.mStop) SafeInvoke(TB.mStop, vfx, nullptr, "stopping the grinder's particles");
        FreeHandle(vfxOn);
        static int said = 0;
        if (LogMore(said, 3)) LOG("the grinder's spinning stops, %.1f s after its sound was told to: your friend is out of sight", nowT - vfxEnd + (TEST_SWITCH("GRINDFADE_OFF") ? 0.0 : 0.3));
    }
    was = friendIn;
}
static void GrinderFrame(bool together) {
    g_localPressed = false;
    if (TB.offPressed)
        for (GcHandle h : g_dispensers) {
            Il2CppObject* x = il2cpp_gchandle_get_target(h);
            if (UAlive(x)) g_localPressed |= *(bool*)((char*)x + TB.offPressed);
        }
    bool me = false;
    for (GcHandle h : g_grinders) {
        Il2CppObject* g = il2cpp_gchandle_get_target(h);
        if (!UAlive(g)) continue;
        bool in = *(bool*)((char*)g + TB.offGrinding);
        if (TB.offGrindSound) memcpy(g_grindGuid, (char*)g + TB.offGrindSound, 16);  // LOOPS, fx.inc
        if (in && !g_localGrinding) NoteGrinderUsed(g, true);
        me |= in;
        if (NowSec() - g_grindersAt > 1.0 || TEST_SWITCH("HUBWAIT_OFF")) GrindersKeepNothingOutsideHub(g);
    }
    if (me != g_localGrinding) LOG(me ? "you're going through the grinder" : "you're out of the grinder");
    g_localGrinding = me;
    for (int s = 1; s < kMaxPlayers; s++)
        if (g_slotsUsed >> s & 1 || s == 1) {
            Who who(s);
            FriendGrinds(together && FriendHere());
        }
}

static uint8_t TubeState(Il2CppObject* o) {
    const char* c = (const char*)o;
    if (*(bool*)(c + TB.offClosing) || *(bool*)(c + TB.offLeaving)) return TM_GONE;
    if (*(bool*)(c + TB.offArriving)) return TM_HERE;
    return UAlive(RefAt(o, TB.offBox)) && ((bool (*)(Il2CppObject*, const MethodInfo*))MethodPtr(TB.mPresent))(o, TB.mPresent) ? TM_HERE : 0;
}

static void TubeFrame(double now, bool together) {
    if (!TB.ok) return;
    for (size_t i = 0; i < g_tubeMsgs.size();) {
        TubeMsg& m = g_tubeMsgs[i];
        Tube* best = nullptr;
        for (auto& t : g_tubes) {
            float x = t.pos.x - m.pos.x, y = t.pos.y - m.pos.y, z = t.pos.z - m.pos.z;
            if (x * x + y * y + z * z < 0.5f * 0.5f) best = &t;
        }
        if (!best && now - m.at < 20.0) {  // not looked for yet
            i++;
            continue;
        }
        if (best && m.what == TM_INSIDE) {
            Who who(m.who);
            if (IsHost() && !(best->paid >> g_who & 1)) {
                best->loot[g_who].swap(m.loot);
                if (m.final) PayTube(*best);
            }
        } else if (best && best->state != m.what) {
            best->want = m.what;
            best->since = now;
            best->tried = -1e9;
        }
        g_tubeMsgs.erase(g_tubeMsgs.begin() + i);
    }
    if (!g_leversSwung.empty()) LeversFrame(false);
    static bool wasTogether = false;
    static uint32_t with = 0;
    const uint32_t here = together ? SessionsHere() : 0;
    bool fresh = together && (!wasTogether || here != with);
    wasTogether = together, with = here;
    static double lastLook = 0;
    bool look = now - lastLook > 0.5;
    if (look) lastLook = now;
    for (auto& t : g_tubes) {
        Il2CppObject* o = il2cpp_gchandle_get_target(t.h);
        if (!UAlive(o)) continue;
        if (fresh) t.inside = 0;
        uint8_t s = TubeState(o);
        if (s && s != t.state) {
            if (s == TM_HERE && t.state == TM_GONE) {  // a new pod
                t.final = false, t.inside = 0, t.paid = 0;
                for (auto& l : t.loot) l.clear();
            }
            if (s == TM_HERE) LOG("a loot tube is here (%.1f, %.1f, %.1f)%s", t.pos.x, t.pos.y, t.pos.z, t.want == s ? ": your friend's came" : "");
            t.state = s;
            if (t.want != s && GroupSession()) MsgSend(TubeHead(t, s).s);
            if (t.want == s && s == TM_GONE) SwingLever(t.pos);  // sent away by the friend
            t.want = 0;
            if (s == TM_GONE) {
                LOG("a loot tube leaves");
                if (TB.payOk && !IsHost()) TellInside(t, o, true);
            }
        } else if (fresh && t.state == TM_GONE) {
            MsgSend(TubeHead(t, TM_GONE).s);
        }
        if (t.want && now - t.tried > 0.5) {  // it may still be arriving here
            t.tried = now;
            if (now - t.since > 20.0) t.want = 0;
            else SafeInvoke(t.want == TM_GONE ? TB.mLeave : TB.mSummon, o, nullptr, "moving a loot tube");
        }
        if (look && together && !IsHost() && TB.payOk && s == TM_HERE) TellInside(t, o, false);
    }
    if (IsHost() && TB.payOk)
        for (GcHandle h : g_grinders) {  // you're going through the grinder: the level is about to end
            Il2CppObject* g = il2cpp_gchandle_get_target(h);
            if (UAlive(g) && *(bool*)((char*)g + TB.offGrinding)) TubesLevelEnds();
        }
}
