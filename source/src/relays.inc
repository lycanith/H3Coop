// ==== relay boxes ====
// Issue 44
// - The host's sockets count

static const uint8_t kNmRelay = 42;     // reserved for this; dispatched in shareditems.inc's ReadMessage
// NM 42 is read only once shareditems.inc's ReadMessage hands it here: set true together with that change
static const bool kRelayDispatched = true;
static double g_relaySettle = 8.0;  // s after the level is there: the joiner's boxes have filled themselves

static struct {
    bool tried = false, ok = false;
    Il2CppObject *socketType = nullptr, *plugType = nullptr, *plugColType = nullptr, *colliderType = nullptr;
    size_t offHasPlug = 0, offSockType = 0, offPlugCol = 0, offColPlug = 0, offColType = 0, offPlugged = 0;
    const MethodInfo *mEnter = nullptr, *mExit = nullptr;
} RL;

struct RelaySocket {
    GcHandle h = 0;
    Vec3 pos;
    bool plug = false;  // as last seen (or set) here
};
static struct {
    uint32_t level = 0;
    uint32_t peer = 0;  // the friend's game all this was agreed with
    double since = 0, lastScan = 0, lastPoll = 0, lastList = 0;
    int scans = 0;
    std::vector<RelaySocket> sockets;
    std::vector<GcHandle> hidden;  // relays hidden here: the friend has them
    uint32_t mySeq = 0;                 // joiner: my last change
    double mySentAt = -1e9;
    uint32_t theirSeq[kMaxPlayers] = {};  // host: each joiner's last change done here
    uint32_t sess[kMaxPlayers] = {};
    bool listDirty = false, gotList = false;
} g_rl;

static bool RelaysOff() { return TEST_SWITCH("RELAY44_OFF"); }

static void ResolveRelays() {
    RL.tried = true;
    if (RelaysOff()) {
        LOG("relay boxes: off (RELAY44_OFF)");
        return;
    }
    Il2CppClass* S = FindClass("", "DetachablePlugSocket");
    Il2CppClass* P = FindClass("", "DetachablePlug");
    Il2CppClass* C = FindClass("", "DetachablePlugCollider");
    if (!S || !P || !C || !U.Collider) {
        LOG("relay boxes support: missing (a class)");
        return;
    }
    RL.socketType = TypeObj(S), RL.plugType = TypeObj(P), RL.plugColType = TypeObj(C), RL.colliderType = TypeObj(U.Collider);
    RL.offHasPlug = FieldOff(S, "hasPlug"), RL.offSockType = FieldOff(S, "socketType"), RL.offPlugCol = FieldOff(S, "plugCollider");
    RL.offColPlug = FieldOff(C, "plug"), RL.offColType = FieldOff(C, "plugType"), RL.offPlugged = FieldOff(P, "isPluggedIn");
    RL.mEnter = FindMethod(S, "OnTriggerEnter", 1), RL.mExit = FindMethod(S, "OnTriggerExit", 1);
    RL.ok = RL.socketType && RL.plugType && RL.plugColType && RL.colliderType && RL.offHasPlug && RL.offSockType && RL.offPlugCol &&
            RL.offColPlug && RL.offColType && RL.offPlugged && RL.mEnter && RL.mExit;
    LOG("relay boxes support: %s", RL.ok ? "available" : "missing");
}

static Il2CppObject* SocketOf(const RelaySocket& s) {
    Il2CppObject* o = s.h ? il2cpp_gchandle_get_target(s.h) : nullptr;
    return UAlive(o) ? o : nullptr;
}
static bool SocketHasPlug(Il2CppObject* so) { return *(bool*)((char*)so + RL.offHasPlug); }
static int SocketKind(Il2CppObject* so) { return *(int*)((char*)so + RL.offSockType); }
static Il2CppObject* SocketPlugCol(Il2CppObject* so) {
    Il2CppObject* c = *(Il2CppObject**)((char*)so + RL.offPlugCol);
    return UAlive(c) ? c : nullptr;
}
static Il2CppObject* PlugColOf(Il2CppObject* plug) {  // the plug's DetachablePlugCollider (on the plug or a child)
    Il2CppObject* go = UAlive(plug) ? CallObj0(H.mCompGameObject, plug) : nullptr;
    void* arr = UAlive(go) ? GetComponentsDeep(go, RL.plugColType) : nullptr;
    for (uint32_t i = 0, n = arr ? il2cpp_array_length(arr) : 0; i < n; i++) {
        Il2CppObject* c = (Il2CppObject*)ArrayAt(arr, i);
        if (UAlive(c) && *(Il2CppObject**)((char*)c + RL.offColPlug) == plug) return c;
    }
    return nullptr;
}
static Il2CppObject* ColliderOf(Il2CppObject* plugCol) {  // what OnTriggerEnter/Exit are handed
    Il2CppObject* go = UAlive(plugCol) ? CallObj0(H.mCompGameObject, plugCol) : nullptr;
    Il2CppObject* c = UAlive(go) ? GetComponent(go, RL.colliderType) : nullptr;
    return UAlive(c) ? c : nullptr;
}
static float Dist(Vec3 a, Vec3 b) {
    float x = a.x - b.x, y = a.y - b.y, z = a.z - b.z;
    return sqrtf(x * x + y * y + z * z);
}

static void ScanRelays() {
    for (Il2CppObject* so : AllOf(RL.socketType)) {
        Vec3 p = GetPos(CallObj0(H.mCompTransform, so));
        bool have = false;
        for (auto& s : g_rl.sockets) have = have || SocketOf(s) == so;
        if (have || g_rl.sockets.size() >= 64) continue;
        RelaySocket s;
        s.h = il2cpp_gchandle_new(so, false);
        s.pos = p;
        s.plug = SocketHasPlug(so);
        g_rl.sockets.push_back(s);
    }
}

static void GiveRelaysBack() {
    for (GcHandle h : g_rl.hidden) {  // a level that's gone takes them along; one that's still here gets them back
        Il2CppObject* p = il2cpp_gchandle_get_target(h);
        Il2CppObject* go = UAlive(p) ? CallObj0(H.mCompGameObject, p) : nullptr;
        if (UAlive(go)) SetActive(go, true);
        il2cpp_gchandle_free(h);
    }
    g_rl.hidden.clear();
}
static void ForgetRelays() {
    for (auto& s : g_rl.sockets)
        if (s.h) il2cpp_gchandle_free(s.h);
    g_rl.sockets.clear();
    GiveRelaysBack();
}

static bool HeldHere(Il2CppObject* plug) {  // in one of our hands
    Il2CppObject* go = CallObj0(H.mCompGameObject, plug);
    for (int h = 0; h < 2; h++) {
        Il2CppObject* st = g_held[h].storable;
        if (UAlive(st) && CallObj0(H.mCompGameObject, st) == go) return true;
    }
    return false;
}

// Pull the plug out of this socket here, and hide it: the friend has it
static void RelayOut(RelaySocket& s, Il2CppObject* so) {
    Il2CppObject* pc = SocketPlugCol(so);
    Il2CppObject* plug = pc ? *(Il2CppObject**)((char*)pc + RL.offColPlug) : nullptr;
    Il2CppObject* col = ColliderOf(pc);
    if (col) {
        void* a[1] = {col};
        SafeInvoke(RL.mExit, so, a, "pulling a relay out of its socket");
    }
    if (SocketHasPlug(so)) *(bool*)((char*)so + RL.offHasPlug) = false;  // no collider found: at least the box knows
    Il2CppObject* go = UAlive(plug) ? CallObj0(H.mCompGameObject, plug) : nullptr;
    if (UAlive(go) && !HeldHere(plug)) {
        SetActive(go, false);
        g_rl.hidden.push_back(il2cpp_gchandle_new(plug, false));
    }
    s.plug = false;
}

// Put a relay into this socket here: one hidden before, else the nearest free one of its kind
static bool RelayIn(RelaySocket& s, Il2CppObject* so) {
    int kind = SocketKind(so);
    Il2CppObject *plug = nullptr, *pc = nullptr;
    for (size_t i = 0; i < g_rl.hidden.size() && !plug; i++) {
        Il2CppObject* p = il2cpp_gchandle_get_target(g_rl.hidden[i]);
        Il2CppObject* c = UAlive(p) ? PlugColOf(p) : nullptr;
        if (!c || *(int*)((char*)c + RL.offColType) != kind) continue;
        plug = p, pc = c;
        il2cpp_gchandle_free(g_rl.hidden[i]);
        g_rl.hidden.erase(g_rl.hidden.begin() + i);
        SetActive(CallObj0(H.mCompGameObject, plug), true);
    }
    if (!plug) {
        float best = 1e9f;
        for (Il2CppObject* p : AllOf(RL.plugType)) {
            if (*(bool*)((char*)p + RL.offPlugged) || HeldHere(p)) continue;
            Il2CppObject* c = PlugColOf(p);
            if (!c || *(int*)((char*)c + RL.offColType) != kind) continue;
            float d = Dist(GetPos(CallObj0(H.mCompTransform, p)), s.pos);
            if (d < best) best = d, plug = p, pc = c;
        }
    }
    Il2CppObject* col = ColliderOf(pc);
    if (!col) {
        static int logs = 0;
        if (LogMore(logs, 5)) LOG("relay box: your friend plugged a relay in at (%.1f, %.1f, %.1f), but there's no free relay here to put in", s.pos.x, s.pos.y, s.pos.z);
        return false;
    }
    Il2CppObject* t = CallObj0(H.mCompTransform, plug);
    SetPosRot(t, s.pos, GetRot(t));
    void* a[1] = {col};
    SafeInvoke(RL.mEnter, so, a, "plugging a relay into its socket");
    s.plug = SocketHasPlug(so);
    return s.plug;
}

static void ApplyRelay(RelaySocket& s, bool want, const char* who) {
    Il2CppObject* so = SocketOf(s);
    if (!so || SocketHasPlug(so) == want) {
        if (so) s.plug = want;
        return;
    }
    if (want ? RelayIn(s, so) : (RelayOut(s, so), true)) {
        static int logs = 0;
        if (LogMore(logs, 20))
            LOG("relay box: %s %s a relay at (%.1f, %.1f, %.1f): the same here", who, want ? "plugged in" : "pulled out", s.pos.x, s.pos.y, s.pos.z);
    }
}

static RelaySocket* RelayAt(Vec3 p) {
    RelaySocket* best = nullptr;
    float bd = 0.3f;
    for (auto& s : g_rl.sockets) {
        float d = Dist(s.pos, p);
        if (d < bd) bd = d, best = &s;
    }
    return best;
}

static void SendRelayList() {
    Wr m;
    m.u8(kNmRelay), m.u32(0), m.u32(0), m.u32(g_netLevel);
    m.u32(g_rl.level), m.u8(0), m.u32(g_rl.theirSeq[g_who]);
    uint8_t n = 0;
    for (auto& s : g_rl.sockets) n += SocketOf(s) != nullptr;
    m.u8(n);
    for (auto& s : g_rl.sockets)
        if (SocketOf(s)) m.f(s.pos.x), m.f(s.pos.y), m.f(s.pos.z), m.u8(s.plug ? 1 : 0);
    MsgSend(m.s);
}
static void SendRelayChange(const RelaySocket& s) {
    Wr m;
    m.u8(kNmRelay), m.u32(0), m.u32(0), m.u32(g_netLevel);
    m.u32(g_rl.level), m.u8(1), m.u32(++g_rl.mySeq);
    m.u8(1);
    m.f(s.pos.x), m.f(s.pos.y), m.f(s.pos.z), m.u8(s.plug ? 1 : 0);
    MsgSend(m.s);
    g_rl.mySentAt = NowSec();
    static int logs = 0;
    if (LogMore(logs, 10)) LOG("relay box: you %s a relay at (%.1f, %.1f, %.1f): told the host", s.plug ? "plugged in" : "pulled out", s.pos.x, s.pos.y, s.pos.z);
}

// NM 42 (after the five bytes ReadMessage has read: type, id, epoch, level)
static void OnRelayMsg(Rd& r) {
    uint32_t level = r.u32();
    uint8_t kind = r.u8();
    uint32_t seq = r.u32();
    uint8_t n = r.u8();
    if (r.bad || !RL.ok || level != g_rl.level || !g_rl.since) return;
    if (kind == 2) {  // the joiner asks for the list (it has found its sockets)
        if (Leads()) g_rl.listDirty = true;
        return;
    }
    bool fromHost = kind == 0;
    if (fromHost == Leads() || (fromHost && !FromLead()) || g_rl.sockets.empty()) return;  // only the host sends lists, only the joiner changes
    if (fromHost && seq < g_rl.mySeq && NowSec() - g_rl.mySentAt < 3.0) return;  // doesn't know our last change yet
    if (!fromHost) {
        g_rl.theirSeq[g_who] = seq;  // the channel is reliable and in order: nothing comes twice
        g_rl.listDirty = true;  // says it's done, even if nothing changes here
    }
    std::vector<std::pair<RelaySocket*, bool>> todo;
    for (int i = 0; i < n; i++) {
        Vec3 p;
        p.x = r.f(), p.y = r.f(), p.z = r.f();
        bool want = r.u8() & 1;
        if (r.bad) return;
        if (RelaySocket* s = RelayAt(p)) todo.push_back({s, want});
    }
    for (int pass = 0; pass < 2; pass++)  // out first: a relay that comes free here can go in elsewhere
        for (auto& d : todo)
            if (d.second == (pass == 1)) ApplyRelay(*d.first, d.second, fromHost ? "the host" : "your friend");
    if (fromHost && !g_rl.gotList) {
        g_rl.gotList = true;
        LOG("relay box: the host's %d sockets are here: relays put where the host's are", n);
    }
}

static void RelaysFrame(uint32_t scene) {
    if (!g_cfg.syncEnemies || g_cfg.mode == Config::OFF) return;
    if (!RL.tried) ResolveRelays();
    if (!RL.ok || !kRelayDispatched) return;
    double now = NowSec();
    if (g_w.level != g_rl.level) {  // world.inc's level: the scene and its seed
        ForgetRelays();
        uint32_t keep = g_w.level;
        g_rl = {};
        g_rl.level = keep;
    }
    // the friend left, or their game started again
    bool gone = false;
    EachFriend([&] { gone |= g_rl.sess[g_who] && g_rl.sess[g_who] != E.peerSession; });
    for (int s = 1; s < kMaxPlayers; s++) {
        Who who(s);
        gone |= FriendsIn() && g_rl.sess[s] && !E.peerSession;
    }
    if (g_rl.peer != GroupSession() || gone) {
        gone |= FriendsIn() < 2;
        for (int s = 1; s < kMaxPlayers; s++) { Who who(s); g_rl.sess[s] = E.peerSession; }
        if (gone && !g_rl.hidden.empty()) LOG("relay box: your friend's game is gone, and %d relay(s) they had taken are back here", (int)g_rl.hidden.size());
        if (gone) GiveRelaysBack();
        g_rl.peer = GroupSession();
        memset(g_rl.theirSeq, 0, sizeof(g_rl.theirSeq)), g_rl.mySeq = 0, g_rl.mySentAt = -1e9;
        g_rl.gotList = false, g_rl.listDirty = true;
    }
    if (!g_w.since) return;  // the level isn't ready yet
    if (!g_rl.since) g_rl.since = now;
    static const double kScanAt[3] = {1, 4, 10};
    if (g_rl.scans < 3 && now - g_rl.since >= kScanAt[g_rl.scans] && SearchTurn()) {
        g_rl.scans++;
        size_t was = g_rl.sockets.size();
        ScanRelays();
        if (g_rl.sockets.size() != was) {
            LOG("relay box: %d sockets for relays in this level", (int)g_rl.sockets.size());
            g_rl.listDirty = true;
        }
    }
    if (now - g_rl.lastPoll < 0.1 || g_rl.sockets.empty()) return;
    g_rl.lastPoll = now;
    bool together = PeerLive() && GroupSession() && g_remote.sceneHash == scene;
    bool settled = now - g_rl.since > g_relaySettle;
    for (auto& s : g_rl.sockets) {
        Il2CppObject* so = SocketOf(s);
        if (!so || SocketHasPlug(so) == s.plug) continue;
        s.plug = !s.plug;
        if (Leads()) g_rl.listDirty = true;
        else if (together && settled && g_rl.gotList) SendRelayChange(s);
    }
    if (!Leads() && together && !g_rl.gotList && now - g_rl.lastList > 2.0) {  // ask for the host's list until it comes
        g_rl.lastList = now;
        Wr m;
        m.u8(kNmRelay), m.u32(0), m.u32(0), m.u32(g_netLevel);
        m.u32(g_rl.level), m.u8(2), m.u32(0), m.u8(0);
        MsgSend(m.s);
    }
    if (Leads() && together && (g_rl.listDirty || now - g_rl.lastList > 4.0)) {
        g_rl.listDirty = false;
        g_rl.lastList = now;
        EachFriend([&] {
            To to(g_who);
            if (FriendHere()) SendRelayList();
        });
    }
}
