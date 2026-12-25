// ==== Scanr ====
// Issue 15 (b): the friend's Scanr screen
// - Whoever owns the shared Scanr sends its state 10 times a second while it's on, and for a second after a change

static const char kScanrMagic[4] = {'H', '3', 'S', '1'};

static struct {
    bool tried = false, ok = false;
    Il2CppObject *type = nullptr, *scanType = nullptr;
    size_t sOn = 0, sBooting = 0, sBoot = 0, sDone = 0, sScan = 0, sWait = 0, sProg = 0;  // in the Scanr
    const MethodInfo *mBootUp = nullptr, *mDisplay = nullptr, *mScanPos = nullptr, *mUpdate = nullptr;
    const MethodInfo *mScanned = nullptr, *mFinish = nullptr;
    size_t offVfx = 0, vfxOn = 0;
} SR;

#pragma pack(push, 1)
struct ScanrEntry {
    uint32_t id;  // the shared item
    uint8_t bits; // 1 on, 2 booting, 4 booted, 8 waiting for the trigger's release, 16 scanning, 32+64 scans finished (counted)
    float boot, prog;
    float at[3];  // where the thing being scanned is
};
#pragma pack(pop)
static const size_t kScanrHead = 4 + 4 + 4 + 1;  // magic, session, level, player

struct ScanrSeen {
    GcHandle h = 0;
    uint32_t id = 0;
    uint8_t sentBits = 0, done = 0;
    double changed = -1e9, sent = -1e9;
    bool told = false;
};
struct ScanrIn {
    double got = -1e9;
    ScanrEntry e = {};
    int done = -1;  // finished scans shown (-1: none heard of yet)
    GcHandle target = 0;  // the Scannable here at e.at
    Vec3 targetAt = {1e9f, 0, 0};
};
static std::vector<ScanrSeen> g_scanrs;
static std::unordered_map<uint32_t, ScanrIn> g_scanrIn;
static double g_scanrLook = -10;
static bool g_scanrAsk = false;  // this frame every Scanr that runs and isn't known yet is asked whose it is
static int g_scanrLogs = 0;
// Which shared item a Scanr belongs to (0: none), and whether this game owns it, the friend, or nobody knows it (-1)
static uint32_t (*g_scanrIdOf)(Il2CppObject* scanr) = [](Il2CppObject* s) -> uint32_t {
    NetItem* n = NetItemAt(CallObj0(H.mCompTransform, s));
    return n && !n->lookalike ? n->id : 0;
};
static int (*g_scanrMine)(uint32_t id) = [](uint32_t id) -> int {
    NetItem* n = NetById(id);
    return !n || n->lookalike ? -1 : n->mine ? 1 : 0;
};

typedef void (*ScanrUpdateFn)(Il2CppObject*, const MethodInfo*);
static ScanrUpdateFn orig_ScanrUpdate = nullptr;
static void ScanrShow(Il2CppObject* self, uint32_t id);

// The one we know of; found here, when it runs, not by searching the scene
static ScanrSeen* ScanrKnown(Il2CppObject* self) {
    for (auto& s : g_scanrs)
        if (il2cpp_gchandle_get_target(s.h) == self) return &s;
    const uint32_t id = g_scanrAsk && g_scanrs.size() < 16 ? g_scanrIdOf(self) : 0;
    if (!id) return nullptr;
    ScanrSeen s;
    s.h = il2cpp_gchandle_new(self, false);
    s.id = id;
    g_scanrs.push_back(s);
    return &g_scanrs.back();
}
static void hk_ScanrUpdate(Il2CppObject* self, const MethodInfo* mi) {
    ScanrSeen* s = SR.ok ? ScanrKnown(self) : nullptr;
    if (!s) return orig_ScanrUpdate(self, mi);
    if (g_scanrMine(s->id) == 0) return ScanrShow(self, s->id);  // the friend's: only shown here
    Il2CppObject* was = *(Il2CppObject**)((char*)self + SR.sScan);
    orig_ScanrUpdate(self, mi);
    if (SR.mScanned && UAlive(was) && *(Il2CppObject**)((char*)self + SR.sScan) != was &&
        BoxedTrue(SafeInvoke(SR.mScanned, was, nullptr, "asking whether a scan finished"))) {
        s->done = (s->done + 1) & 3;
        if (LogMore(g_scanrLogs, 10)) LOG("Scanr: you finished a scan");
    }
}

static void ResolveScanr() {
    SR.tried = true;
    if (TEST_SWITCH("SCANR_OFF")) { LOG("Scanr support: off (SCANR_OFF)"); return; }
    Il2CppClass* K = FindClass("Footlong", "Scanr");
    Il2CppClass* St = NestedIn("Footlong", "Scanr", "State");
    Il2CppClass* Sc = FindClass("Footlong", "Scannable");
    if (!K || !St || !Sc) { LOG("Scanr support: missing"); return; }
    size_t st = FieldOff(K, "state");
    auto sub = [&](const char* f) -> size_t {  // a field of the state struct, from the Scanr (boxed offsets start at 0x10)
        size_t o = FieldOff(St, f);
        return st && o >= 0x10 ? st + o - 0x10 : 0;
    };
    SR.sOn = sub("isOn"), SR.sBooting = sub("bootingUp"), SR.sBoot = sub("bootUpProgress"), SR.sDone = sub("finishedBootingUp");
    SR.sScan = sub("scanning"), SR.sWait = sub("waitingForTriggerRelease"), SR.sProg = sub("scanProgress");
    SR.mBootUp = FindMethod(K, "UpdateBootUp", 0);
    SR.mDisplay = FindMethod(K, "UpdateDisplay", 0);
    SR.mUpdate = FindMethod(K, "Update", 0);
    SR.mScanPos = FindMethod(Sc, "get_Position", 0);
    SR.type = TypeObj(K), SR.scanType = TypeObj(Sc);
    if (Il2CppClass* V = TEST_SWITCH("SCANRDONE_OFF") ? nullptr : NestedIn("Footlong", "Scanr", "ScanVFX")) {
        SR.offVfx = FieldOff(K, "scanVFX"), SR.vfxOn = FieldOff(V, "<Active>k__BackingField");
        SR.mFinish = FindMethod(V, "Finish", 0), SR.mScanned = FindMethod(Sc, "HasBeenScanned", 0);
    }
    SR.ok = SR.sOn && SR.sBooting && SR.sBoot && SR.sDone && SR.sScan && SR.sWait && SR.sProg && SR.mBootUp && SR.mDisplay &&
            SR.mUpdate && MethodPtr(SR.mUpdate) && SR.mScanPos && SR.type && SR.scanType && H.mFindByType;
    if (SR.ok) SwapMethodPtr(SR.mUpdate, (void*)hk_ScanrUpdate, (void**)&orig_ScanrUpdate);
    SR.ok = SR.ok && orig_ScanrUpdate;
    LOG("Scanr support: the friend's Scanr screen %s", SR.ok ? "available" : "missing");
}

template <class T> static T& SRF(Il2CppObject* o, size_t off) { return *(T*)((char*)o + off); }

static Vec3 ScanrPosOf(Il2CppObject* scannable) {
    return ((Vec3(*)(Il2CppObject*, const MethodInfo*))MethodPtr(SR.mScanPos))(scannable, SR.mScanPos);
}

// The Scannable here at that place (looked for only when the place changes)
static Il2CppObject* ScanrTarget(ScanrIn& in) {
    Vec3 p = {in.e.at[0], in.e.at[1], in.e.at[2]};
    float dx = p.x - in.targetAt.x, dy = p.y - in.targetAt.y, dz = p.z - in.targetAt.z;
    if (dx * dx + dy * dy + dz * dz > 0.01f * 0.01f) {
        in.targetAt = p;
        FreeHandle(in.target);
        void* arr = ((void* (*)(Il2CppObject*, int, int, const MethodInfo*))MethodPtr(H.mFindByType))(SR.scanType, 0, 0, H.mFindByType);
        uint32_t n = arr ? il2cpp_array_length(arr) : 0;
        Il2CppObject* best = nullptr;
        float bestD = 0.5f * 0.5f;  // the same thing in both games: well within half a metre
        for (uint32_t i = 0; i < n; i++) {
            Il2CppObject* s = (Il2CppObject*)ArrayAt(arr, i);
            if (!UAlive(s)) continue;
            Vec3 q = ScanrPosOf(s);
            float d = (q.x - p.x) * (q.x - p.x) + (q.y - p.y) * (q.y - p.y) + (q.z - p.z) * (q.z - p.z);
            if (d < bestD) bestD = d, best = s;
        }
        in.target = best ? il2cpp_gchandle_new(best, false) : 0;
        if (!best && LogMore(g_scanrLogs, 10)) LOG("Scanr: your friend scans something that isn't here (%.1f, %.1f, %.1f)", p.x, p.y, p.z);
    }
    Il2CppObject* t = in.target ? il2cpp_gchandle_get_target(in.target) : nullptr;
    return UAlive(t) ? t : nullptr;
}

// A copy of the friend's Scanr, in place of its Update: shows what the owner's does
static void ScanrShow(Il2CppObject* self, uint32_t id) {
    auto it = g_scanrIn.find(id);
    ScanrIn* in = it == g_scanrIn.end() ? nullptr : &it->second;
    bool fresh = in && NowSec() - in->got < 1.5;
    uint8_t bits = fresh ? in->e.bits : 0;
    bool on = bits & 1;
    if (!on && !SRF<bool>(self, SR.sOn) && !SRF<bool>(self, SR.sBooting) && !SRF<bool>(self, SR.sDone) && !SRF<Il2CppObject*>(self, SR.sScan))
        return;  // off, and drawn off already
    SRF<bool>(self, SR.sOn) = on;
    SafeCall(SR.mBootUp, self, nullptr, "the friend's Scanr booting");  // its sounds; off: resets the state
    if (on) {
        float& boot = SRF<float>(self, SR.sBoot);
        if ((bits & 4) && !SRF<bool>(self, SR.sDone)) {
            SRF<bool>(self, SR.sBooting) = false, SRF<bool>(self, SR.sDone) = true, boot = 1;
        } else if ((bits & 2) && in->e.boot > boot + 0.15f) {
            boot = in->e.boot;
        }
    }
    Il2CppObject* target = on && (bits & 16) ? ScanrTarget(*in) : nullptr;
    if (fresh) {
        int done = (bits >> 5) & 3;
        if (in->done >= 0 && done != in->done && SR.mFinish && SR.offVfx && SR.vfxOn) {  // before it stops showing what it scanned
            Il2CppObject* vfx = SRF<Il2CppObject*>(self, SR.offVfx);
            bool shows = vfx && SRF<bool>(vfx, SR.vfxOn) && UAlive(SRF<Il2CppObject*>(self, SR.sScan));
            if (shows) SafeInvoke(SR.mFinish, vfx, nullptr, "the friend's finished scan");
            if (LogMore(g_scanrLogs, 10)) LOG("Scanr: your friend finished a scan%s", shows ? "" : " (nothing to show it on here)");
        }
        in->done = done;
    }
    StoreRef(self, (char*)self + SR.sScan, target);
    SRF<bool>(self, SR.sWait) = on && (bits & 8);
    SRF<float>(self, SR.sProg) = target ? in->e.prog : 0.f;
    SafeCall(SR.mDisplay, self, nullptr, "the friend's Scanr screen");
}

static void OnScanrPacket(const char* buf, size_t n) {
    uint32_t session;
    if (n < kScanrHead || !SR.ok) return;
    uint32_t level;
    memcpy(&session, buf + 4, 4);
    memcpy(&level, buf + 8, 4);
    if (!E.peerSession || session != E.peerSession || level != g_netLevel) return;  // item numbers count in one place
    double now = NowSec();
    for (size_t o = kScanrHead; o + sizeof(ScanrEntry) <= n && o + sizeof(ScanrEntry) <= kScanrHead + 32 * sizeof(ScanrEntry); o += sizeof(ScanrEntry)) {
        ScanrEntry e;
        memcpy(&e, buf + o, sizeof(e));
        if (!isfinite(e.boot) || !isfinite(e.prog) || !isfinite(e.at[0]) || !isfinite(e.at[1]) || !isfinite(e.at[2])) continue;
        if (g_scanrIn.size() > 64 && !g_scanrIn.count(e.id)) continue;
        ScanrIn& in = g_scanrIn[e.id];
        if ((e.bits & 1) && !(in.e.bits & 1) && LogMore(g_scanrLogs, 10)) LOG("Scanr: your friend's is on; its screen shows here too");
        in.e = e;
        in.got = now;
    }
}

// Each frame: once a second the Scanrs that run are asked for, and sends the state of this game's own
static void ScanrFrame(double now) {
    if (g_cfg.mode == Config::OFF || !g_cfg.shareItems) return;
    if (!SR.tried) {
        if (!NetOn()) return;
        ResolveScanr();
    }
    if (!SR.ok) return;
    g_scanrAsk = now - g_scanrLook > 1.0;
    if (g_scanrAsk) {
        g_scanrLook = now;
        for (size_t i = 0; i < g_scanrs.size();) {  // gone: a level change, or destroyed
            Il2CppObject* o = il2cpp_gchandle_get_target(g_scanrs[i].h);
            uint32_t id = UAlive(o) ? g_scanrIdOf(o) : 0;
            if (id) { g_scanrs[i++].id = id; continue; }
            il2cpp_gchandle_free(g_scanrs[i].h);
            g_scanrs.erase(g_scanrs.begin() + i);
        }
        for (auto it = g_scanrIn.begin(); it != g_scanrIn.end();)  // forgotten after a while
            if (now - it->second.got > 30) FreeHandle(it->second.target), it = g_scanrIn.erase(it);
            else ++it;
    }
    if (!g_havePeer || !GroupSession()) return;
    char buf[kScanrHead + 16 * sizeof(ScanrEntry)];
    size_t len = kScanrHead;
    for (auto& s : g_scanrs) {
        Il2CppObject* o = il2cpp_gchandle_get_target(s.h);
        if (!UAlive(o) || g_scanrMine(s.id) != 1) continue;
        ScanrEntry e = {};
        e.id = s.id;
        bool on = SRF<bool>(o, SR.sOn);
        Il2CppObject* scan = SRF<Il2CppObject*>(o, SR.sScan);
        e.bits = (on ? 1 : 0) | (SRF<bool>(o, SR.sBooting) ? 2 : 0) | (SRF<bool>(o, SR.sDone) ? 4 : 0) |
                 (SRF<bool>(o, SR.sWait) ? 8 : 0) | (UAlive(scan) ? 16 : 0) | (s.done << 5);
        e.boot = SRF<float>(o, SR.sBoot);
        e.prog = SRF<float>(o, SR.sProg);
        if (UAlive(scan)) {
            Vec3 p = ScanrPosOf(scan);
            e.at[0] = p.x, e.at[1] = p.y, e.at[2] = p.z;
        }
        if (e.bits != s.sentBits) s.changed = now, s.sentBits = e.bits;
        if (!on && now - s.changed > 1.0) continue;  // off a while: nothing to tell
        if (now - s.sent < 0.1) continue;
        s.sent = now;
        if (on && !s.told) s.told = true, LOG("Scanr: yours is on; your friend sees its screen");
        memcpy(buf + len, &e, sizeof(e));
        len += sizeof(e);
    }
    if (len == kScanrHead) return;
    memcpy(buf, kScanrMagic, 4);
    memcpy(buf + 4, &g_mySession, 4);
    memcpy(buf + 8, &g_netLevel, 4);
    buf[12] = (char)MyNumber();
    NetSend(buf, len);
}
