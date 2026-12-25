// ==== what blows up when it's shot: one for both ====
// Included by h3coop.cpp after lids.inc
// They have a Rigidbody and an Interactable, but no Storable, so nothing that shares items ever saw them

static const char kPropMagic[4] = {'H', '3', 'Z', '1'};
enum { EV_PROP = 35 };
enum { PV_HIT = 0, PV_BROKE = 1, PV_GONE = 2, PV_HEALTH = 3 };  // GONE, HEALTH: how it is, for somebody who came later
enum { PF2_MOVES = 1, PF2_FREE = 2 };
static const float kPropFar = 0.15f;

static struct {
    bool tried = false, ok = false;
    Il2CppObject *type = nullptr, *interType = nullptr;
    size_t rb = 0, health = 0, broken = 0, source = 0, hands = 0;
    const MethodInfo *mDestruct = nullptr, *mIgnore = nullptr;
} PR;

struct SyncProp {
    GcHandle h = 0, rb = 0, inter = 0;
    uint32_t kind = 0;
    Vec3 home = {0, 0, 0}, rest = {0, 0, 0}, last = {0, 0, 0};  // where the level put it; where both know it lies; when last looked at
    float health = 0, full = 0;         // as last seen; when it was found
    bool broke = false, quiet = false;  // it's breaking here; ...because it did in the friend's game: harmless
    bool hurts = false;                 // ...but it hurts you, PvP or not: an enemy's doing, or yours too
    uint16_t epoch = 0;                 // goes up each time somebody takes it over; the higher one counts
    bool mine = false, held = false;
    bool follows = false, still = false, kinWas = false, free = true;
    int who = 1;                        // who had it last, if not you
    uint8_t tries = 0, hand = 0;        // hand: the friend's that has it, 1 left, 2 right
    Pose want = {0, 0, 0, 0, 0, 0, 1}, shown = {0, 0, 0, 0, 0, 0, 1};  // want: in the hand's space if there's one
    float glue = 0;
    double brokeAt = -1e9;
    double got = -1e9, sent = -1e9, movedAt = -1e9, lookAt = 0, ended = -1e9, dropped = -1e9, roomAt = 0;
    bool blocked = false, grabWas = true;
    std::vector<GcHandle> pass[2];      // shapes that pass through each other just now: its own, and those of what you hold
    const void* passOf[2] = {nullptr, nullptr};  // what you hold; only compared
    double passAt = 0;
    WordOrder word;                     // lids.inc
    LooseTrack track;                   // 0.49 (W4): lying or flying, moment by moment (loose_rules.h)
    bool even = false;                  // ...and shown by that in the last frame
};
struct GoneProp { uint32_t kind; Vec3 home; };
static std::vector<SyncProp> g_props;
static std::vector<GoneProp> g_propsGone;     // broken in this level
static std::vector<Ev> g_propsEarly;          // heard of before ours was found
static uint32_t g_propLevel = 0, g_propPeer = 0;
static double g_propScanAt = 0;
static int g_propScans = 0;
static uint32_t g_propNews = 0;
static double g_propFrameAt = 0;
static void (*g_propOut)(const void*, size_t) = NetSend;  // the tests listen here

#pragma pack(push, 1)
struct PropEntry { uint32_t kind; float home[3]; uint16_t epoch; uint8_t flags, hand; float pos[3]; int16_t rot[4]; };
#pragma pack(pop)

static uint32_t PropKey(uint32_t kind) { return kind ^ g_propLevel * 2654435761u; }
static void ResolveProps() {
    PR.tried = true;
    static const bool off = TEST_SWITCH("PROPS_OFF");
    Il2CppClass *D = FindClass("Footlong", "SimpleDestructible"), *I = FindClass("Footlong", "Interactable");
    if (off || !D || !I) return;
    PR.rb = FieldOff(D, "RB"), PR.health = FieldOff(D, "health"), PR.broken = FieldOff(D, "_isDestroyed"), PR.source = FieldOff(D, "lastHitSource");
    PR.hands = FieldOff(I, "holdingHands"), PR.mDestruct = FindMethod(D, "Destruct", 2);
    PR.ok = PR.rb && PR.health && PR.broken && PR.source && PR.hands && PR.mDestruct && H.mRbKinematic && NA.mRbGetKin;
    if (PR.ok) PR.type = TypeObj(D), PR.interType = TypeObj(I);
    if (Il2CppClass* C = FindClass("UnityEngine", "Physics")) PR.mIgnore = FindMethod(C, "IgnoreCollision", 3);
    if (PR.ok) LOG("...the friend's go through what you hold instead of shoving it: %s (W3)", PR.mIgnore && U.colliderType ? "yes" : "no (something wasn't found)");
    LOG("things that blow up when they're shot: %s", !PR.ok ? "each game's own (something wasn't found)" : NG.boomOk ? "shared" : "shared, but their explosions are only seen in the game that made them");
}
static bool PropBroken(Il2CppObject* o) { return *(bool*)((char*)o + PR.broken); }
static float& PropHealth(Il2CppObject* o) { return *(float*)((char*)o + PR.health); }
static Il2CppObject* PropTr(Il2CppObject* o) { return CallObj0(H.mCompTransform, o); }
static int PropHands(const SyncProp& p, Il2CppObject** by = nullptr) {
    int n = 0;
    Il2CppObject *in = Held(p.inter), *first = in ? ListAt(RefAt(in, PR.hands), 0, &n) : nullptr;
    if (by) *by = first;
    return n;
}
static bool PropDecides(const SyncProp& p) { return p.epoch ? p.mine : LeadsHere(); }
static void PropStill(SyncProp& p, bool on) {
    Il2CppObject* rb = Held(p.rb);
    if (!rb || p.still == on) return;
    if (on) p.kinWas = CallBool0(NA.mRbGetKin, rb);
    p.still = on;
    LidStill(rb, on || (p.kinWas && !p.free));
    if (on || !H.mRbLinVel || !H.mRbAngVel || (p.kinWas && !p.free)) return;
    Vec3 none = {0, 0, 0};
    ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(H.mRbLinVel))(rb, none, H.mRbLinVel);
    ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(H.mRbAngVel))(rb, none, H.mRbAngVel);
}
static void PropBlock(SyncProp& p, bool on) {  // in the friend's hand: it can't be taken out of it
    Il2CppObject* in = NA.offGrabAllowed ? Held(p.inter) : nullptr;
    if (!in || p.blocked == on) return;
    bool* f = (bool*)((char*)in + NA.offGrabAllowed);
    if (on) p.grabWas = *f, *f = false;
    else *f = p.grabWas;
    p.blocked = on;
}
// While it follows the friend it's held still and put from place to place
static void PropPassEnd(SyncProp& p) {
    if (p.pass[0].empty() && p.pass[1].empty()) return;
    bool on = false;
    for (GcHandle a : p.pass[0])
        for (GcHandle b : p.pass[1]) {
            Il2CppObject *x = il2cpp_gchandle_get_target(a), *y = il2cpp_gchandle_get_target(b);
            void* v[3] = {x, y, &on};
            if (UAlive(x) && UAlive(y)) SafeInvoke(PR.mIgnore, nullptr, v, "a thing of your friend's is solid to what you hold again");
        }
    for (auto& s : p.pass) {
        for (GcHandle h : s) il2cpp_gchandle_free(h);
        s.clear();
    }
    p.passOf[0] = p.passOf[1] = nullptr;
}
static void PropPass(SyncProp& p, Il2CppObject* o, double now) {  // while it follows, after it was placed
    static const bool off = TEST_SWITCH("PROPWALL_OFF");
    if (off || !PR.mIgnore || !U.colliderType) return;
    Il2CppObject* mine[2] = {nullptr, nullptr};
    const float reach = p.pass[0].empty() ? 1.5f : 1.8f;
    for (int h = 0; h < 2; h++) {
        Il2CppObject* k = UAlive(g_held[h].vrb) ? KeyVrb(g_held[h].vrb) : nullptr;
        if (k && Dist2(GetPos(KeyTransform(k)), {p.shown.px, p.shown.py, p.shown.pz}) < reach * reach) mine[h] = k;
    }
    const bool same = mine[0] == p.passOf[0] && mine[1] == p.passOf[1];
    if (same && (!(mine[0] || mine[1]) || now - p.passAt < 1.0)) return;  // looked at again now and then: a magazine went in
    p.passAt = now;
    std::vector<Il2CppObject*> all;
    auto shapes = [&](Il2CppObject* go, size_t most) {
        void* arr = UAlive(go) ? GetComponentsDeep(go, U.colliderType) : nullptr;
        for (uint32_t i = 0, c = arr ? il2cpp_array_length(arr) : 0; i < c && all.size() < most; i++)
            if (Il2CppObject* s = (Il2CppObject*)ArrayAt(arr, i); UAlive(s)) all.push_back(s);
    };
    auto keep = [&](std::vector<GcHandle>& to) {
        for (Il2CppObject* s : all) to.push_back(il2cpp_gchandle_new(s, false));
        all.clear();
    };
    for (int h = 0; h < 2; h++)
        if (mine[h] && !(h && mine[1] == mine[0])) {
            Il2CppObject* group = CompoundOf(mine[h]);
            shapes(KeyGo(group ? group : mine[h]), 40);
        }
    if (same && all.size() == p.pass[1].size()) return;
    PropPassEnd(p);
    p.passOf[0] = mine[0], p.passOf[1] = mine[1];
    if (all.empty()) return;
    keep(p.pass[1]);
    shapes(CallObj0(H.mCompGameObject, o), 6);
    keep(p.pass[0]);
    bool on = true;
    for (GcHandle a : p.pass[0])
        for (GcHandle b : p.pass[1]) {
            void* v[3] = {il2cpp_gchandle_get_target(a), il2cpp_gchandle_get_target(b), &on};
            SafeInvoke(PR.mIgnore, nullptr, v, "a thing of your friend's goes through what you hold");
        }
    static int logs = 0;
    if (!same && LogMore(logs, 20)) LOG("your friend's thing from (%.1f, %.1f, %.1f) comes near what you hold: it goes through it, %d shapes and %d (W3)", p.home.x, p.home.y, p.home.z, (int)p.pass[0].size(), (int)p.pass[1].size());
}
static void PropLetGo(SyncProp& p, double now) {  // it's physics' again
    PropPassEnd(p);
    if (p.follows) p.ended = now;
    p.follows = false, p.hand = 0, p.glue = 0;
    PropBlock(p, false);
    PropStill(p, false);
}
static void FreeProp(SyncProp& p) {
    PropLetGo(p, NowSec());
    for (GcHandle* h : {&p.h, &p.rb, &p.inter})
        if (*h) il2cpp_gchandle_free(*h), *h = 0;
}
static void ForgetProps() {
    for (auto& p : g_props) FreeProp(p);
    g_props.clear(), g_propsGone.clear();  // not g_propsEarly: your friend may have told of this level before you were in it
    g_propScans = 0;
}
static const uint32_t kPropEnemys = 1u << 16;
static void TellProp(const SyncProp& p, int what, float f, bool enemys = false) {
    QueueEvent(EV_PROP, PropKey(p.kind), (uint32_t)what | (uint32_t)MyNumber() << 8 | (enemys ? kPropEnemys : 0), p.home.x, p.home.y, p.home.z, f);
}

static void OnPropEvent(const Ev& e);
static void ScanProps(double now) {
    int added = 0;
    for (Il2CppObject* o : AllOf(PR.type, true)) {
        bool have = false;
        for (auto& p : g_props) have |= il2cpp_gchandle_get_target(p.h) == o;
        Il2CppObject* tr = have || g_props.size() >= 512 || !UAlive(o) || PropBroken(o) ? nullptr : PropTr(o);
        if (!Alive(tr)) continue;
        SyncProp p;
        Il2CppObject *go = CallObj0(H.mCompGameObject, o), *rb = RefAt(o, PR.rb), *in = GetComponent(go, PR.interType);
        p.kind = ObjNameHash(go);
        p.home = p.rest = p.last = GetPos(tr);
        p.health = p.full = PropHealth(o);
        p.h = il2cpp_gchandle_new(o, false);
        if (UAlive(rb)) p.rb = il2cpp_gchandle_new(rb, false);
        if (UAlive(in)) p.inter = il2cpp_gchandle_new(in, false);
        p.movedAt = now;  // it may still be falling into place
        g_props.push_back(p);
        added++;
    }
    if (added) LOG("things that blow up when they're shot, in this level: %d (%d new)", (int)g_props.size(), added);
    std::vector<Ev> q;
    q.swap(g_propsEarly);
    for (auto& e : q) OnPropEvent(e);
}

static SyncProp* PropAt(uint32_t kind, const Vec3& home) {
    SyncProp* best = nullptr;
    float bd = kSameHome * kSameHome;
    for (auto& p : g_props) {
        const float d = p.kind == kind ? Dist2(p.home, home) : 1e9f;
        if (d < bd) bd = d, best = &p;
    }
    return best;
}
static void PropQuiet(Il2CppObject* o, bool hurts) { if (NG.boomOk) MarkHarmless(o, PR.source, hurts); }

// What the friend's game says about one of them
static void OnPropEvent(const Ev& e) {
    if (!PR.ok || !SaneF(e.f[0]) || !SaneF(e.f[1]) || !SaneF(e.f[2]) || !SaneF(e.f[3])) return;
    const Vec3 home = {e.f[0], e.f[1], e.f[2]};
    const uint32_t kind = PropKey(e.a);  // mixing twice gives back what it was
    SyncProp* p = PropAt(kind, home);
    const int what = e.b & 0xff;
    if (!p) {
        for (auto& g : g_propsGone) if (g.kind == kind && Dist2(g.home, home) < kSameHome * kSameHome) return;
        if (g_propScans < 4 && g_propsEarly.size() < 500) g_propsEarly.push_back(e);  // not looked for yet
        return;
    }
    Il2CppObject* o = Held(p->h);
    if (!o) return;
    static int logs = 0;
    if (what == PV_BROKE || what == PV_GONE) {
        if (PropBroken(o)) {  // both at once: the host's explosion is the real one
            if (MineCounts() || p->quiet) return;
            p->broke = p->quiet = p->hurts = true;  // you broke it as well
            PropQuiet(o, true);
            if (LogMore(logs, 60)) LOG("both of you broke the same thing at (%.1f, %.1f, %.1f) at once: the host's explosion counts", home.x, home.y, home.z);
            return;
        }
        if (what == PV_GONE) {  // long before you came
            g_propsGone.push_back({p->kind, p->home});
            Il2CppObject* go = CallObj0(H.mCompGameObject, o);
            FreeProp(*p);
            g_props.erase(g_props.begin() + (p - g_props.data()));
            DestroyLater(go);
            return;
        }
        if (PropHands(*p) && NA.mForceDrop) SafeInvoke(NA.mForceDrop, Held(p->inter), nullptr, "letting go of what blew up");
        PropLetGo(*p, NowSec());
        p->broke = p->quiet = true, p->hurts = e.b & kPropEnemys, p->brokeAt = NowSec();
        if (NG.boomOk) {
            g_boomSourceSet = NG.srcSize <= sizeof(g_boomSource);
            if (g_boomSourceSet) memcpy(g_boomSource, (char*)o + PR.source, NG.srcSize);
            PropQuiet(o, p->hurts);
            Vec3 up = {0, 1, 0};
            float how = 1.f;
            void* a[2] = {&up, &how};
            SafeInvoke(PR.mDestruct, o, a, "breaking what your friend's game broke");
        } else {  // its explosion couldn't be made harmless: it only goes
            PropHealth(o) = 0;
            DestroyLater(CallObj0(H.mCompGameObject, o));
        }
        if (LogMore(logs, 60)) LOG("your friend's game broke the thing at (%.1f, %.1f, %.1f): it breaks here too, harmless", home.x, home.y, home.z);
        return;
    }
    if (PropBroken(o)) return;
    const float unsaid = fmaxf(0, p->health - PropHealth(o));  // a hit of yours that PropsFrame hasn't seen yet: it still tells it
    const float left = what == PV_HEALTH ? fminf(PropHealth(o), e.f[3]) : PropHealth(o) - fmaxf(0, e.f[3]);
    if (left <= 0 && PropDecides(*p) && what == PV_HIT) {  // the hits of both add up to it: your game breaks it, for real
        PropHealth(o) = p->health = 0;
        Vec3 up = {0, 1, 0};
        float how = 1.f;
        void* a[2] = {&up, &how};
        SafeInvoke(PR.mDestruct, o, a, "breaking what you both hit");
        return;  // told by PropsFrame
    }
    PropHealth(o) = fmaxf(left, 0.01f);
    p->health = PropHealth(o) + unsaid;
}

// 0.49 (W4): 15 words a second, each run after as soon as it was there: a thrown bottle went fast, slow, fast, slow
static bool PropEven() {
    static const bool off = TEST_SWITCH("PROPEVEN_OFF");
    return !off && LooseEven();
}
static Pose PropTarget(const SyncProp& p) {
    Who who(p.who);
    return p.hand ? PoseMul(g_smooth[p.hand], p.want) : p.want;
}
static void PropFollow(SyncProp& p, Il2CppObject* o, float dt, double now) {
    Who who(p.who);
    Il2CppObject* tr = PropTr(o);
    if (!p.still) p.shown = ReadPose(tr), PropStill(p, true), p.even = false;
    const Pose to = PropTarget(p);
    const bool moving = now - p.got < 0.6;
    p.glue = p.hand ? fminf(1.f, p.glue + dt / 0.15f) : 0.f;
    const bool even = !p.hand && p.track.n && PropEven() && g_track.pace >= 0 && g_time.frames - g_track.pace < 0.05 && (moving || g_track.play < p.track.t[p.track.n - 1] + 0.1);
    if (even) {
        static int logs = 0;
        if (!p.even && LogMore(logs, 20)) LOG("your friend's thing from (%.1f, %.1f, %.1f) moves by itself: shown evenly, moment by moment (W4)", p.home.x, p.home.y, p.home.z);
        if (!p.even) LooseFrom(p.track, p.shown, g_track.play);  // out of their hand, or it lay here: on from there
        p.shown = LooseLook(p.track, g_track.play);
    } else {
        p.shown = p.glue >= 1.f ? to : Lerp(p.shown, to, fmaxf(p.glue, 1.f - expf(-dt * 14.f)));  // in a hand: exactly on it, as it's drawn here
    }
    p.even = even;
    const bool there = Dist2({p.shown.px, p.shown.py, p.shown.pz}, {to.px, to.py, to.pz}) < 0.01f * 0.01f;
    if (there && !moving) p.shown = to;
    SetPosRot(tr, {p.shown.px, p.shown.py, p.shown.pz}, {p.shown.qx, p.shown.qy, p.shown.qz, p.shown.qw});
    p.rest = p.last = {p.shown.px, p.shown.py, p.shown.pz};
    PropPass(p, o, now);
    if (SI.ok && now - p.roomAt > 0.5) p.roomAt = now, KeepInSight(GetComponent(CallObj0(H.mCompGameObject, o), SI.type));  // it may be in another room now
    if (there && !moving) PropLetGo(p, now);
}

static double g_propPeerAt = -1e9;  // when your friend came into this level
static void PropsFrame(double now, uint32_t level, bool together) {
    if (!PR.tried) ResolveProps();
    if (!PR.ok) return;
    if (level != g_propLevel) {
        ForgetProps();
        g_propLevel = level;
        g_propScanAt = now + 1.5;
    }
    if (SearchDue(now, g_propScanAt, g_propScans, 4, g_propNews, NEW_ANY, 90.0) && SearchTurn()) {
        g_propNews = NewsOf(NEW_ANY);
        ScanProps(now);
        g_propScans++;
        g_propScanAt = now + (g_propScans < 4 ? 3.0 : 15.0);
    }
    const uint32_t with = together ? SessionsHere() : 0;
    if (with != g_propPeer) {  // they've come into this level, or back: they know none of it
        g_propPeer = with, g_propPeerAt = now;
        if (g_propPeer) {
            for (auto& g : g_propsGone) QueueEvent(EV_PROP, PropKey(g.kind), PV_GONE | (uint32_t)MyNumber() << 8, g.home.x, g.home.y, g.home.z, 0);
            for (auto& p : g_props) {
                p.mine |= p.epoch > 0 && !StillThere(p.who, p.word.session), p.sent = -1e9, p.tries = 0;
                if (p.health > 0 && p.health < p.full) TellProp(p, PV_HEALTH, p.health);
            }
        }
    }
    const float dt = fminf(0.1f, (float)(now - g_propFrameAt));
    g_propFrameAt = now;
    char buf[kNetMaxPlain];
    size_t len = 0;
    auto flush = [&]() {
        if (len > kWordHead && g_havePeer) g_propOut(buf, len);
        len = 0;
    };
    for (size_t i = 0; i < g_props.size();) {
        SyncProp& p = g_props[i];
        Il2CppObject* o = il2cpp_gchandle_get_target(p.h);  // its script can still be read when it's gone
        const bool alive = UAlive(o), broken = o && PropBroken(o);
        if (broken && !p.broke) {
            p.broke = true;
            TellProp(p, PV_BROKE, 0, EnemysDoing(o, PR.source));
            static int logs = 0;
            if (GroupSession() && LogMore(logs, 60)) LOG("the thing at (%.1f, %.1f, %.1f) broke in your game: your friend's breaks too", p.home.x, p.home.y, p.home.z);
        }
        if (!alive) {
            if (broken) g_propsGone.push_back({p.kind, p.home});
            FreeProp(p);
            g_props.erase(g_props.begin() + (long)i);
            continue;
        }
        i++;
        if (broken) {
            if (p.quiet) PropQuiet(o, p.hurts);  // each hit writes the source anew, and the explosion reads it a moment later
            if (p.quiet && p.brokeAt > 0 && now - p.brokeAt > 1.5) p.brokeAt = -1e9, DestroyLater(CallObj0(H.mCompGameObject, o));  // its room is switched off: nothing runs in it
            continue;
        }
        const float health = PropHealth(o);
        if (health < p.health) TellProp(p, PV_HIT, p.health - health);
        p.health = health;
        Il2CppObject* by = nullptr;
        bool held = PropHands(p, &by) > 0;
        const bool theirs = together && p.follows && p.hand && now - p.got < 0.6;
        PropBlock(p, theirs && !(held && MineBefore(p.who)));
        if (theirs && held && !MineBefore(p.who) && now - p.dropped > 0.3 && NA.mForceDrop) {  // both took it at once: the host keeps it
            p.dropped = now;
            SafeInvoke(NA.mForceDrop, Held(p.inter), nullptr, "letting go of what your friend has");
            held = PropHands(p, &by) > 0;
        }
        const bool take = held && !p.held && !(theirs && !MineBefore(p.who));
        p.held = held;
        if (p.follows && !take) {
            if (!together || now - p.got > 5.0) PropLetGo(p, now);
            else { PropFollow(p, o, dt, now); continue; }
        }
        // Yours, or nobody's: looked at every frame while it moves, else about ten times a second
        const bool busy = held || take || now - p.movedAt < 0.3;
        if (!busy && now < p.lookAt) continue;
        p.lookAt = now + 0.1;
        const Pose at = ReadPose(PropTr(o));
        const Vec3 is = {at.px, at.py, at.pz};
        const bool moved = Dist2(is, p.last) > (busy ? 0.002f * 0.002f : 0.02f * 0.02f);
        if (moved || held) p.movedAt = now;
        if (moved || !PropEven()) p.last = is;  // one that rolls slowly moves less than that from picture to picture: it adds up
        const bool settling = now - p.ended < 3.0 || !p.rb || (!p.epoch && g_propScans < 3);  // falling into place, or off where it was put
        const bool pushed = !p.mine && !settling && Dist2(is, p.rest) > kPropFar * kPropFar;
        if (settling && !held && !p.mine) p.rest = is;
        if ((take || pushed) && !p.mine) {
            p.mine = true, p.epoch++, p.sent = -1e9;
            static int logs = 0;
            if (GroupSession() && LogMore(logs, 60)) LOG("you %s the thing at (%.1f, %.1f, %.1f): your friend sees it", take ? "took" : "(or something here) pushed", p.home.x, p.home.y, p.home.z);
        }
        if (take) PropLetGo(p, now), p.ended = -1e9;
        if (!p.mine) continue;
        p.rest = is;
        const bool moving = now - p.movedAt < 0.3, fresh = now - p.movedAt < 1.5;
        static const bool slow = TEST_SWITCH("PROPLATER_OFF");
        const bool anew = !slow && now - g_propPeerAt < 10;    // they've just come: they look for these things in the first seconds, and a word can get lost
        if (!together || now - p.sent < (held || (moving && PropEven()) ? 0.03 : moving ? 0.066 : fresh ? 0.3 : anew ? 0.5 : 3.0)) continue;
        p.sent = now;
        PropEntry e = {};
        e.kind = p.kind, e.epoch = p.epoch;
        e.home[0] = p.home.x, e.home[1] = p.home.y, e.home[2] = p.home.z;
        Il2CppObject* rb = Held(p.rb);
        e.flags = (uint8_t)((moving ? PF2_MOVES : 0) | (rb && !CallBool0(NA.mRbGetKin, rb) ? PF2_FREE : 0));
        Pose say = at;
        for (int h = 0; held && by && UAlive(g_netPlayer) && h < 2; h++)
            if (HandOf(g_netPlayer, h) == by) say = DrawnInHand(h, PropTr(o)), e.hand = (uint8_t)(h + 1);
        e.pos[0] = say.px, e.pos[1] = say.py, e.pos[2] = say.pz;
        e.rot[0] = Q16(say.qx), e.rot[1] = Q16(say.qy), e.rot[2] = Q16(say.qz), e.rot[3] = Q16(say.qw);
        if (len + sizeof(e) > sizeof(buf)) flush();
        if (!len) len = PutWordHead(buf, kPropMagic, g_propLevel);
        memcpy(buf + len, &e, sizeof(e));
        len += sizeof(e);
    }
    flush();
}

static void HearProp(SyncProp& p, const PropEntry& e, double now, double when) {  // when: on their clock
    Il2CppObject* o = Held(p.h);
    Quat rot;
    if (!o || p.broke || PropBroken(o) || !UnQ16(e.rot, &rot) || e.hand > 2 || !SaneF(e.pos[0]) || !SaneF(e.pos[1]) || !SaneF(e.pos[2])) return;
    const bool newer = (int16_t)(e.epoch - p.epoch) > 0;
    if (!newer && (e.epoch != p.epoch || (p.mine ? MineCounts() : !TheirsBefore(p.who)))) return;  // older; or both at once: the host's counts
    if (newer && MineCounts() && PropHands(p)) {  // your hand has it now: it stays yours
        p.epoch = e.epoch + 1, p.mine = true;
        return;
    }
    if (newer || p.mine) {
        static int logs = 0;
        if (LogMore(logs, 60)) LOG("your friend moves the thing at (%.1f, %.1f, %.1f): it moves here too", p.home.x, p.home.y, p.home.z);
    }
    const bool moves = e.flags & PF2_MOVES || e.hand;
    if (newer || moves) p.tries = 0;
    if (newer || p.mine || p.hand || p.who != g_who) p.track = LooseTrack(), p.even = false;  // it wasn't loose, or not theirs: what it did before doesn't count
    p.epoch = e.epoch, p.mine = false, p.who = g_who, p.free = e.flags & PF2_FREE;
    const Pose want = {e.pos[0], e.pos[1], e.pos[2], rot.x, rot.y, rot.z, rot.w};
    const bool same = p.follows && p.hand && p.hand == e.hand;
    p.want = same ? Lerp(p.want, want, 0.5f) : want;
    if (p.hand != e.hand) p.glue = 0;
    p.hand = e.hand;
    if (!e.hand) LooseHear(p.track, when, want, g_track.pace >= 0 ? g_track.play : -1);
    if (moves) p.got = now, p.follows = true;
    else if (p.follows) p.got = fmin(p.got, now - 0.7);  // at rest there: there, then let go
    else {
        const Vec3 is = GetPos(PropTr(o)), to = {want.px, want.py, want.pz};
        p.hand = 0;
        static const bool forever = TEST_SWITCH("PROPAGAIN_OFF");
        const bool right = Dist2(is, to) < kPropFar * kPropFar;
        if (right && now - p.ended > 10 && !forever) p.tries = 0;  // it does stay where it was put: the next time counts anew
        if (right || p.tries >= 2) return;
        p.tries++, p.follows = true;
        p.got = now - 0.7;
    }
}
static void OnPropPacket(const char* buf, size_t n) {
    uint32_t session, level, at;
    if (n < kWordHead || !PR.ok) return;
    memcpy(&session, buf + 4, 4);
    memcpy(&level, buf + 8, 4);
    memcpy(&at, buf + 12, 4);
    if (!E.peerSession || session != E.peerSession || level != g_propLevel) return;
    const double now = NowSec();
    for (size_t o = kWordHead; o + sizeof(PropEntry) <= n; o += sizeof(PropEntry)) {
        PropEntry e;
        memcpy(&e, buf + o, sizeof(e));
        if (!SaneF(e.home[0]) || !SaneF(e.home[1]) || !SaneF(e.home[2])) continue;
        SyncProp* p = PropAt(e.kind, {e.home[0], e.home[1], e.home[2]});
        if (p && !LateWord(p->word, session, at, "a thing that blows up")) HearProp(*p, e, now, g_trackBase + (int32_t)(at - g_trackWas) * 1e-4);
    }
}
