// ==== the friend's magazines are solid again (0.52, point 5) ====
// Since 0.48 a magazine in the friend's hand near your gun
static struct {
    bool tried = false;
    const MethodInfo *mIgnore = nullptr, *mTrigger = nullptr;  // Physics.IgnoreCollision(a, b, ignore), Collider.get_isTrigger
} MM;
struct MagMeet { uint32_t id = 0; GcHandle mag = 0, with = 0; double at = -1e9, wanted = 0, hot = -1e9; bool seated = false; std::vector<GcHandle> a, b; };  // a, b: the colliders that were let through each other
static std::vector<MagMeet> g_magMeet;
static void ResolveMagMeet() {  // from ResolveNudge
    MM.tried = true;
    Il2CppClass *P = FindClass("UnityEngine", "Physics"), *C = FindClass("UnityEngine", "Collider");
    if (P) MM.mIgnore = FindMethod(P, "IgnoreCollision", 3);
    if (C) MM.mTrigger = FindMethod(C, "get_isTrigger", 0);
    LOG("your friend's magazines are solid, but not to their gun and what you hold: %s (5)", !MM.mIgnore || !MM.mTrigger ? "missing, they go through everything near your hands" : TEST_SWITCH("MAGMEET_OFF") ? "off" : "on");
}
static bool MagMeetOn() { return MM.mIgnore && MM.mTrigger && U.colliderType && !TEST_SWITCH("MAGMEET_OFF"); }
static std::vector<Il2CppObject*> SolidsOf(Il2CppObject* key, uint32_t most) {  // the shapes of a thing and what's joined to it, without triggers
    std::vector<Il2CppObject*> out;
    Il2CppObject* group = CompoundOf(key);
    // [R] its own first
    for (Il2CppObject* go : {KeyGo(key), group ? KeyGo(group) : nullptr}) {
        void* arr = UAlive(go) ? GetComponentsDeep(go, U.colliderType) : nullptr;
        for (uint32_t i = 0, c = arr ? il2cpp_array_length(arr) : 0; i < c && out.size() < most; i++) {
            Il2CppObject* s = (Il2CppObject*)ArrayAt(arr, i);
            if (UAlive(s) && std::find(out.begin(), out.end(), s) == out.end() && !BoxedTrue(SafeInvoke(MM.mTrigger, s, nullptr, "looking at a collider"))) out.push_back(s);
        }
    }
    return out;
}
static int MagMeetSet(MagMeet& m, Il2CppObject* mag, Il2CppObject* with, bool pass) {  // how many pairs
    // Undone is exactly what was done: a magazine that has dropped out of the gun meanwhile would else go through this one for good
    auto note = [](std::vector<GcHandle>& l, const std::vector<Il2CppObject*>& now) {
        for (Il2CppObject* o : now) {
            bool in = false;
            for (GcHandle h : l) in |= il2cpp_gchandle_get_target(h) == o;
            if (!in && l.size() < 80) l.push_back(il2cpp_gchandle_new(o, false));
        }
    };
    if (pass) note(m.a, SolidsOf(mag, 12)), note(m.b, SolidsOf(with, 40));
    int n = 0;
    for (GcHandle x : m.a)
        for (GcHandle y : m.b) {
            Il2CppObject *a = il2cpp_gchandle_get_target(x), *b = il2cpp_gchandle_get_target(y);
            if (a == b || !UAlive(a) || !UAlive(b)) continue;
            void* v[3] = {a, b, &pass};
            SafeInvoke(MM.mIgnore, nullptr, v, "a magazine of your friend's and what it goes through");
            n++;
        }
    return n;
}
// When their game had said yes, the mod took your magazine out of the well of the copy that way, to go on as theirs
static bool MagSolidOn() { return PieceOn("MAGSOLID_OFF"); }
static void MagMeetWant(NetItem& n, Il2CppObject* with, bool seated, double now) {
    if (!UAlive(with) || KeyVrb(with) == KeyVrb(n.key)) return;
    MagMeet* m = nullptr;
    for (auto& x : g_magMeet) if (x.id == n.id && il2cpp_gchandle_get_target(x.mag) == n.key && il2cpp_gchandle_get_target(x.with) == with) m = &x;
    const bool fresh = !m;
    if (fresh) {
        g_magMeet.push_back({});
        m = &g_magMeet.back();
        m->id = n.id, m->mag = il2cpp_gchandle_new(n.key, false), m->with = il2cpp_gchandle_new(with, false);
    }
    m->wanted = now, m->seated = seated;
    if (now - m->at < 1.0 && now >= m->hot) return;  // said again: Unity forgets a pair when one of them was switched off
    m->at = now;
    const int pairs = MagMeetSet(*m, n.key, with, true);
    static int logs = 0;
    if (fresh && LogMore(logs, 40)) NLOG("%s %s is solid here, only not to %s: %d pairs (5)", n.mine ? "your" : "your friend's", NN(n), n.mine ? "their gun" : seated ? "the gun it's in" : "what you hold", pairs);
}
static void MagMeetAgain(uint32_t id, uint32_t gun) {  // just taken out of that gun's well by the game's own code: the two are let through each other all the same
    NetItem *n = MagMeetOn() && MagSolidOn() ? NetById(id) : nullptr, *g = n ? NetById(gun) : nullptr;
    if (!g || !UAlive(n->key) || !UAlive(g->key) || KeyVrb(n->key) == KeyVrb(g->key)) return;
    const double now = NowSec();
    MagMeetWant(*n, KeyVrb(g->key), true, now);
    for (auto& m : g_magMeet) if (m.id == id && il2cpp_gchandle_get_target(m.with) == KeyVrb(g->key)) m.hot = now + 0.15, m.at = -1e9;
    static int logs = 0;
    if (LogMore(logs, 20)) NLOG("%s is out of the well of %s by the game's own code: they stay let through each other (121)", NN(*n), NN(*g));
}
// NudgeKids: this one would have gone through everything
static bool KnockSolid(const NetItem& n, Il2CppObject* held);  // magknock.inc
static bool MagMeets(NetItem& n, double now) {
    if (n.mine || n.lookalike || n.kind == NK_WORLD || !UAlive(n.key) || KeyVrb(n.key) != n.key || !MagOf(n.key) || !MagMeetOn()) return false;
    NetItem* p = &n;
    for (int i = 0; i < 4 && p->kind == NK_ITEM; i++) {
        NetItem* up = NetById(p->parent);
        if (!up) break;
        p = up;
    }
    if (p != &n && UAlive(p->key)) MagMeetWant(n, KeyVrb(p->key), true, now);
    const Vec3 at = {n.cur.px, n.cur.py, n.cur.pz};
    for (int h = 0; h < 2; h++) {
        Il2CppObject* k = UAlive(g_held[h].vrb) ? KeyVrb(g_held[h].vrb) : nullptr;
        if (k && !(h && UAlive(g_held[0].vrb) && KeyVrb(g_held[0].vrb) == k) && Dist2(GetPos(KeyTransform(k)), at) < 1.5f * 1.5f && !KnockSolid(n, g_held[h].vrb)) MagMeetWant(n, k, false, now);
    }
    return true;
}
// The game finds a rail by triggers alone, so it needn't touch: the two go through each other for as long as they're near
static Il2CppObject* AttachmentOf(Il2CppObject* body);  // partattach.inc
static void AttachMeets(double now) {
    static const bool off = TEST_SWITCH("ATTACHMEET_OFF");
    if (!MagMeetOn() || off) return;
    auto held = [](const NetItem& n) { return !n.lookalike && UAlive(n.key) && (n.mine ? n.heldLocal : (n.kind == NK_LEFT || n.kind == NK_RIGHT) && HeldIsFree(n)); };
    for (auto& a : g_net) {
        if (!held(a) || KeyVrb(a.key) != a.key) continue;
        const Vec3 at = GetPos(KeyTransform(a.key));
        for (auto& g : g_net) {
            if (g.mine == a.mine || !held(g) || Dist2(GetPos(KeyTransform(g.key)), at) > 0.8f * 0.8f) continue;
            if (!UAlive(AttachmentOf(a.key)) || UAlive(AttachmentOf(g.key))) break;
            MagMeetWant(a, KeyVrb(g.key), false, now);
        }
    }
}
static void MagMeetFrame(double now) {  // the ones that are over
    for (size_t i = g_magMeet.size(); i-- > 0;) {
        MagMeet& m = g_magMeet[i];
        if (now < m.hot) {
            Il2CppObject *a = il2cpp_gchandle_get_target(m.mag), *b = il2cpp_gchandle_get_target(m.with);
            if (UAlive(a) && UAlive(b) && KeyVrb(a) != KeyVrb(b)) { MagMeetSet(m, a, b, true); continue; }
        }
        // MAGMEETONCE_OFF
        static const bool each = TEST_SWITCH("MAGMEETONCE_OFF");
        if (m.wanted == now || (!each && now - m.wanted < 0.1 && now >= m.wanted)) continue;
        Il2CppObject *a = il2cpp_gchandle_get_target(m.mag), *b = il2cpp_gchandle_get_target(m.with);
        if (UAlive(a) && UAlive(b)) {
            Il2CppObject* s = MagOf(a);
            if (!s && KeyVrb(a) == KeyVrb(b)) { m.wanted = now - 1e-6; continue; }  // a clip in its rifle: it comes out again, and the pair is undone then
            if (KeyVrb(a) != KeyVrb(b)) {
                if (s && NA.offMagWell && UAlive(RefAt(s, NA.offMagWell))) { m.wanted = now - 1e-6; continue; }  // in a well, on its way
                if (now - m.wanted < 2.0 && Dist2(GetPos(KeyTransform(a)), GetPos(KeyTransform(b))) < 0.5f * 0.5f) continue;
                MagMeetSet(m, a, b, false);
            }  // joined for good: one body, and the game's own code minds the pair from here on
        }
        FreeHandle(m.mag), FreeHandle(m.with);
        for (auto* l : {&m.a, &m.b}) for (GcHandle& h : *l) FreeHandle(h);
        g_magMeet.erase(g_magMeet.begin() + (long)i);
    }
}
