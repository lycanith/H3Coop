// ==== the game itself says where your hand goes on a friend's gun ====
// A copy doesn't know that

static struct {
    bool tried = false, ok = false, seat = false;
    const MethodInfo *mBest = nullptr, *mOn = nullptr, *mMods = nullptr, *mHeld = nullptr, *mEnable = nullptr, *mArea = nullptr, *mNoArea = nullptr, *mState = nullptr, *mWeigh = nullptr, *mGunWeigh = nullptr, *mMoves = nullptr, *mGunMoves = nullptr, *mStands = nullptr;
    size_t offAlone = 0, offVolume = 0, offHow = 0;
} GU;
static bool GameGripOn() { return GU.ok && PieceOn("GAMEGRIP_OFF"); }
static bool SeatedOn() { return GU.seat && PieceOn("MAGSEATED_OFF"); }
static void ResolveGameGrip() {
    GU.tried = true;
    Il2CppClass *IH = FindClass("Footlong", "InteractionHand"), *GP = FindClass("Footlong", "GrabPoint"), *B = FindClass("UnityEngine", "Behaviour"), *MZ = FindClass("Footlong", "Magazine"), *W = FindClass("Footlong", "MagazineWell");
    if (IH) GU.mBest = FindMethod(IH, "GetBestGrabPoint", 5);
    if (GP) GU.mMods = FindMethod(GP, "CheckGrabEnabledModifiers", 0), GU.mHeld = FindMethod(GP, "IsAnyParentBeingHeld", 1), GU.offAlone = FieldOff(GP, "CannotHoldObjectOnItsOwn");
    if (B) GU.mOn = FindMethod(B, "get_isActiveAndEnabled", 0), GU.mEnable = FindMethod(B, "set_enabled", 1);
    if (MZ) GU.mArea = FindMethod(MZ, "SetGrabVolume", 2), GU.mNoArea = FindMethod(MZ, "ResetGrabVolume", 0), GU.mState = FindMethod(MZ, "UpdateGrabPointState", 0), GU.mWeigh = FindMethod(MZ, "UpdateMomentOfInertia", 0), GU.mMoves = FindMethod(MZ, "UpdateVelocityEstimate", 1), GU.mStands = FindMethod(MZ, "UpdatePositionForVelocityEstimate", 0);
    if (W) GU.offVolume = FieldOff(W, "_magazineGrabVolume"), GU.offHow = FieldOff(W, "_insertionType"), GU.mGunWeigh = FindMethod(W, "UpdateGunMomentOfInertia", 0), GU.mGunMoves = FindMethod(W, "UpdateGunVelocityEstimate", 1);
    GU.ok = GG.ok && GU.mBest && GU.mOn && GU.mMods && GU.mEnable && GU.offAlone && GG.offArea && GG.offOwnArea && GG.offOutside && GripReachOn();
    GU.seat = MG.ok && GU.mArea && GU.mNoArea && GU.mState && GU.offVolume && MG.offInteg && MG.offPos && NA.offWellMag && NA.offMagWell && NA.offWellLocked;
    LOG("your hand on a friend's gun goes where the game itself puts it: %s; a magazine in their gun sits in its well here too: %s (120, 121)", !GU.ok ? "MISSING" : GameGripOn() ? "on" : "off", !GU.seat ? "MISSING" : SeatedOn() ? "on" : "off");
}

// ==== which grips can be taken now: told by the gun's owner ====

enum { GB_USE = 1, GB_ALONE = 2, GB_INSIDE = 4, GB_THEIRS = 8 };  // can be taken; a gun hangs from it; only from inside its area; a hand of its owner's is on it
struct GripBits { uint32_t id = 0, session = 0, level = 0; std::string bits; double at = 0; };
static std::vector<GripBits> g_gripBitsSaid;                 // yours, as told last
static PerFriend<std::vector<GripBits>> g_gripBitsOf;        // theirs
static std::vector<Il2CppObject*> GripsIn(Il2CppObject* key) {  // in the same order in both games: the same prefab
    std::vector<Il2CppObject*> out;
    Il2CppObject* go = UAlive(key) ? KeyGo(key) : nullptr;
    void* arr = UAlive(go) ? GetComponentsDeep(go, GG.type) : nullptr;
    for (uint32_t i = 0, c = arr ? il2cpp_array_length(arr) : 0; i < c && i < 64; i++) out.push_back((Il2CppObject*)ArrayAt(arr, i));
    return out;
}
// The part a grip belongs to is switched on?
static bool GripPartOn(Il2CppObject* gp) {
    Il2CppObject* list = NA.offGpParents && PieceOn("PARTOFF_OFF") ? RefAt(gp, NA.offGpParents) : nullptr;
    int count = 0;
    if (!list || (ListAt(list, 0, &count), count < 1)) return true;  // not known: as before
    for (int i = 0; i < count && i < 8; i++) if (Il2CppObject* x = ListAt(list, i, &count); UAlive(x) && BoxedBool(SafeInvoke(GU.mOn, x, nullptr, "looking at a grip's part"))) return true;
    return false;
}
static bool FriendHandNear(Vec3 at, float r) {
    return AnyFriend([&] { return g_haveRemote && (Dist2(PosOf(g_remote.left), at) < r * r || Dist2(PosOf(g_remote.right), at) < r * r); });
}
// 0.74 [R]: the game's hand remembers the grip it was on after it let go
static Il2CppObject* GripOnNow(Il2CppObject* ih) {
    if (!UAlive(ih) || !NA.offGrabPoint) return nullptr;
    if (IT.offHoldInteractable && PieceOn("GRIPLETGO_OFF") && !UAlive(RefAt(ih, IT.offHoldInteractable))) return nullptr;
    return RefAt(ih, NA.offGrabPoint);
}
// : the grips of the copy are switched on and off as their owner says, and one with their hand on it was off
struct GripWas { GcHandle h = 0; uint32_t id = 0; bool on = true; };
static std::vector<GripWas> g_gripWas;
static void GripSet(Il2CppObject* gp, uint32_t id, bool on) {
    static const MethodInfo* get = nullptr;
    if (!get) get = FindMethod(FindClass("UnityEngine", "Behaviour"), "get_enabled", 0);
    bool had = false;
    for (auto& w : g_gripWas) had |= il2cpp_gchandle_get_target(w.h) == gp;
    if (!had && get && g_gripWas.size() < 512 && PieceOn("GRIPBACK_OFF")) {
        const bool was = BoxedBool(SafeInvoke(get, gp, nullptr, "looking at a grip"));
        if (was != on) g_gripWas.push_back({il2cpp_gchandle_new(gp, false), id, was});
    }
    SetOn(GU.mEnable, gp, on);
}
static void GripsBack() {
    int back = 0;
    for (size_t i = g_gripWas.size(); i-- > 0;) {
        GripWas& w = g_gripWas[i];
        Il2CppObject* gp = il2cpp_gchandle_get_target(w.h);
        NetItem* n = UAlive(gp) ? NetById(w.id) : nullptr;
        NetItem* in = n && n->kind == NK_ITEM ? NetById(n->parent) : nullptr;  // a magazine in their gun
        if (n && !n->mine && (GunInTheirHand(*n) || KeptByPeer(*n) || (in && !in->mine && KeptByPeer(*in)))) continue;
        if (UAlive(gp)) SetOn(GU.mEnable, gp, w.on), back++;
        il2cpp_gchandle_free(w.h);
        g_gripWas.erase(g_gripWas.begin() + (long)i);
    }
    static int logs = 0;
    if (back && LogMore(logs, 30)) LOG("%d grip(s) of a thing that was in your friend's hand can be taken as before again (120)", back);
}
static void GripBitsSay(double now) {
    static double next = 0;
    if (now < next) return;
    next = now + 0.05;
    GripsBack();
    const uint32_t session = GroupSession();
    for (auto& n : g_net) {
        if (!n.mine || !n.heldLocal || n.lookalike || !UAlive(n.key) || !FriendHandNear(GetPos(KeyTransform(n.key)), 1.2f)) continue;
        std::string b;
        Il2CppObject* on[2] = {};
        for (int h = 0; h < 2; h++) if (g_netPlayer) on[h] = GripOnNow(HandOf(g_netPlayer, h));
        for (Il2CppObject* gp : GripsIn(n.key)) {
            uint8_t v = gp && (gp == on[0] || gp == on[1]) ? GB_THEIRS : 0;
            if (UAlive(gp) && BoxedBool(SafeInvoke(GU.mOn, gp, nullptr, "looking at a grip")) && BoxedBool(SafeInvoke(GU.mMods, gp, nullptr, "looking at a grip")) && GripPartOn(gp)) v |= GB_USE;
            if (UAlive(gp) && !*(bool*)((char*)gp + GU.offAlone)) v |= GB_ALONE;
            bool joined = true;
            void* a[1] = {&joined};
            if (UAlive(gp) && GU.mHeld && *(bool*)((char*)gp + GG.offOwnArea) && *(int*)((char*)gp + GG.offOutside) == 2 && BoxedBool(SafeInvoke(GU.mHeld, gp, a, "looking at a grip"))) v |= GB_INSIDE;
            b += (char)v;
        }
        GripBits* s = nullptr;
        for (auto& x : g_gripBitsSaid) if (x.id == n.id) s = &x;
        if (!s) {
            if (g_gripBitsSaid.size() > 32) g_gripBitsSaid.erase(g_gripBitsSaid.begin());
            g_gripBitsSaid.push_back({}), s = &g_gripBitsSaid.back(), s->id = n.id;
        }
        if (s->bits == b && s->session == session && s->level == g_netLevel && now - s->at < 5) continue;
        s->bits = b, s->session = session, s->level = g_netLevel, s->at = now;
        Wr w;
        w.u8(62), w.u32(g_netLevel), w.u32(n.id), w.u8((uint8_t)b.size());
        for (size_t i = 0; i < b.size(); i += 2) w.u8((uint8_t)(b[i] | (i + 1 < b.size() ? b[i + 1] : 0) << 4));
        MsgSend(w.s);
    }
}
static void OnGripBits(const std::string& msg) {
    Rd r(msg);
    r.u8();
    GripBits x;
    x.level = r.u32(), x.id = r.u32();
    const int c = r.u8();
    for (int i = 0; i < c && !r.bad; i += 2) { const uint8_t v = r.u8(); x.bits += (char)(v & 15); if (i + 1 < c) x.bits += (char)(v >> 4); }
    if (r.bad || c > 64 || x.level != g_netLevel) return;
    x.at = NowSec();
    auto& l = g_gripBitsOf[g_who];
    for (auto& y : l) if (y.id == x.id) return void(y = x);
    if (l.size() > 32) l.erase(l.begin());
    l.push_back(x);
}
static const std::string* GripBitsFor(const NetItem& n) {
    for (auto& y : g_gripBitsOf[n.who]) if (y.id == n.id && y.level == g_netLevel) return &y.bits;
    return nullptr;
}
static int GripBit(NetItem& n, Il2CppObject* gp) {  // -1: they haven't said
    const std::string* b = GripBitsFor(n);
    if (!b) return -1;
    const std::vector<Il2CppObject*> l = GripsIn(n.key);
    for (size_t i = 0; i < l.size() && l.size() == b->size(); i++) if (l[i] == gp) return (uint8_t)(*b)[i];
    return -1;
}
// Is a hand of theirs on this grip? 1, 0, or -1: they haven't said
static int GripTheirs(const NetItem& gun, Il2CppObject* gp) {
    if (!GameGripOn() || !UAlive(gp)) return -1;
    NetItem* it = GpItem(const_cast<NetItem&>(gun), gp);
    const int b = it ? GripBit(*it, gp) : -1;
    return b < 0 ? -1 : (b & GB_THEIRS) != 0;
}
// A gun hangs from this place by itself?
static bool GunHangsFrom(NetItem& gun, Il2CppObject* gp) {
    if (!GameGripOn() || !UAlive(gp)) return true;
    NetItem* it = GpItem(gun, gp);
    const int b = it ? GripBit(*it, gp) : -1;
    return b >= 0 ? b & GB_ALONE : !*(bool*)((char*)gp + GU.offAlone);
}

// ==== the choice ====

// The items that are the gun, for a hand: itself, what's stuck to it, the magazine in it
static void GameGripBodies(NetItem& gun, std::vector<std::pair<Il2CppObject*, NetItem*>>& out) {
    for (Il2CppObject* b : GripBodies(gun)) { NetItem* it = NetByKey(b); out.push_back({b, it ? it : &gun}); }
    for (auto& c : g_net) if (!c.mine && !c.lookalike && c.kind == NK_ITEM && c.parent == gun.id && UAlive(c.key) && (MagOf(c.key) || (ClipOf(c) && PieceOn("CLIPGRAB_OFF")))) {  // 0.71: the clip in their rifle too
        bool had = false;
        for (auto& o : out) had |= o.first == c.key;
        if (!had) out.push_back({c.key, &c});
    }
}
static bool GameGripPick(int h, NetItem& gun, PartSpot& s, float* far) {
    Il2CppObject *ih = g_netPlayer ? HandOf(g_netPlayer, h) : nullptr, *hp = UAlive(ih) ? RefAt(ih, PT.offHover) : nullptr;
    if (!UAlive(hp)) return false;
    const Vec3 at = GetPos(hp);
    std::vector<std::pair<Il2CppObject*, NetItem*>> bodies;
    GameGripBodies(gun, bodies);
    std::vector<Il2CppObject*> only;
    for (auto& b : bodies) only.push_back(b.first);
    if (!HandTouches(only, at)) return false;  // UpdateHovering: something solid of it within hoverRadius
    float weight = -1e30f;
    Il2CppObject *in = nullptr, *gp = nullptr;
    std::vector<std::pair<Il2CppObject*, int>> hard;
    const bool parts = PieceOn("PARTBODY_OFF");
    bool busy = false;  // one of the grips has a hand of theirs on it where yours may be too
    auto look = [&](bool shared) {
    weight = -1e30f, in = gp = nullptr;
    for (auto& b : bodies) {
        const std::string* bits = GripBitsFor(*b.second);
        const std::vector<Il2CppObject*> l = GripsIn(b.first);
        const bool known = bits && bits->size() == l.size();
        for (size_t i = 0; i < l.size(); i++) {
            Il2CppObject* g = l[i];
            if (!UAlive(g)) continue;
            bool on = !known || ((*bits)[i] & GB_USE);
            if (on && UnderTheirHand(gun, g)) {  // their hand is on it
                const bool may = BothMay(gun, g);
                busy |= may, on = shared && may;
            }
            for (auto& o : g_partHold) if (o.entry >= 0 && o.gp && il2cpp_gchandle_get_target(o.gp) == g) on = false;  // your other hand's
            if (on && PuppetRefuses(g)) on = false;
            if (!known && !on) {} else if (known || !on) GripSet(g, b.second->id, on);
            if (known && ((*bits)[i] & GB_INSIDE) && *(int*)((char*)g + GG.offOutside) == 2) hard.push_back({g, 2}), *(int*)((char*)g + GG.offOutside) = 0;
        }
        void* arr = NA.interactableType ? GetComponentsDeep(KeyGo(b.first), NA.interactableType) : nullptr;
        bool areas = true;
        for (uint32_t i = 0, c = arr ? il2cpp_array_length(arr) : 0; i < c && i < 8; i++) {
            Il2CppObject* x = (Il2CppObject*)ArrayAt(arr, i);
            if (!UAlive(x)) continue;
            // another body of it has its own turn. [R] What belongs to none of them is a part with a body of its own
            bool skip = false;
            if (Il2CppObject* v = RefAt(x, NA.offInteractableVrb); v != b.first) {
                skip = !parts;
                for (auto& o : bodies) skip |= o.first == v;
            }
            if (skip) continue;
            void* a[5] = {x, &weight, &in, &gp, &areas};
            SafeInvoke(GU.mBest, ih, a, "the game's own choice of a grip");
        }
    }
    for (auto& x : hard) *(int*)((char*)x.first + GG.offOutside) = x.second;
    hard.clear();
    };
    look(false);
    if (busy) {  // a grip with a hand on it counts as twice as far away: the free one next to it goes first, as with your own two hands
        const float w = weight;
        Il2CppObject *g = gp, *i = in;
        look(true);
        if (UAlive(g) && !(-weight * 2 < -w)) gp = g, in = i, weight = w;
    }
    if (!UAlive(gp) || !UAlive(in)) return false;
    s.part = in, s.at = CallObj0(H.mCompTransform, gp), s.gp = gp, s.where = GripSpot(gp, at), s.reached = true;
    *far = -weight;
    return UAlive(s.at);
}
// Your hand pushed the friend's gun 4 to 20 cm away while it reached for it, in both games
static uint32_t ReachesGun(int h, double now) {
    static struct { uint32_t gun = 0; double look = 0, at = -1e9; } r[2];
    if (!GameGripOn() || !PT.ok || !PieceOn("REACHPASS_OFF") || PartnerHolding(h)) return r[h].gun = 0;
    if (now >= r[h].look) {
        r[h].look = now + 0.05;
        Il2CppObject *ih = HandOf(g_netPlayer, h), *hp = UAlive(ih) && !UAlive(RefAt(ih, IT.offHoldInteractable)) ? RefAt(ih, PT.offHover) : nullptr;
        if (UAlive(hp)) for (size_t i = 0; i < g_net.size(); i++) {
            if (!GunInTheirHand(g_net[i]) || RoundInTheirHand(g_net[i]) || Dist2(GetPos(KeyTransform(g_net[i].key)), GetPos(hp)) > 1.f) continue;
            // [R] any grip, not only the one it would take from here
            const Vec3 at = GetPos(hp);
            bool near = false;
            std::vector<std::pair<Il2CppObject*, NetItem*>> bodies;
            GameGripBodies(g_net[i], bodies);
            for (auto& b : bodies) for (Il2CppObject* g : GripsIn(b.first)) near = near || (UAlive(g) && Dist2(GripSpot(g, at), at) < 0.15f * 0.15f);
            if (near) { r[h].gun = g_net[i].id, r[h].at = now; break; }
        }
    }
    return now - r[h].at < 0.25 ? r[h].gun : 0;
}
// Which piece of the mod works what the game chose (its slide, bolt, magazine...)
static int GameGripPiece(NetItem& gun, PartSpot& s) {
    struct Only { ~Only() { g_reachOnly = nullptr; } } only;
    g_reachOnly = PieceOn("REACHONLY_OFF") ? s.gp : nullptr;
    for (size_t k = 0; k < g_partnerParts.size(); k++) {
        PartnerPart& e = g_partnerParts[k];
        PartSpot t;
        if ((int)k == kGripPart || !e.reach || !PieceOn(e.off) || !e.reach(gun, s.where, t) || t.gp != s.gp || !UAlive(t.part) || !UAlive(t.at)) continue;
        t.reached = true, t.where = s.where, s = t;
        return (int)k;
    }
    return kGripPart;
}

// ==== a magazine in their gun sits in the well of your copy too ====

static void SeatOff(size_t i) {
    Seat s = g_seats[i];
    g_seats.erase(g_seats.begin() + (long)i);
    Il2CppObject *w = il2cpp_gchandle_get_target(s.well), *m = il2cpp_gchandle_get_target(s.m);
    if (UAlive(w) && RefAt(w, NA.offWellMag) == m) {
        StoreRef(w, (char*)w + NA.offWellMag, nullptr), *(bool*)((char*)w + NA.offWellLocked) = false;
        if (Il2CppObject* g = RefAt(w, MG.offInteg)) *(float*)((char*)g + MG.offPos) = 0;
    }
    if (UAlive(m) && RefAt(m, NA.offMagWell) == w) {
        StoreRef(m, (char*)m + NA.offMagWell, nullptr);
        SafeInvoke(GU.mNoArea, m, nullptr, "a magazine is out of a friend's gun"), SafeInvoke(GU.mState, m, nullptr, "a magazine is out of a friend's gun");
    }
    FreeHandle(s.well), FreeHandle(s.m);
}
static void SeatLeave(const NetItem& n) {  // UnguardCopy: it becomes yours, or goes
    for (size_t i = g_seats.size(); i-- > 0;) if (g_seats[i].mag == n.id || g_seats[i].gun == n.id) SeatOff(i);
}
static bool SeatIn(Il2CppObject* well, bool out) {  // is that one of these? out: it has to go
    for (size_t i = 0; i < g_seats.size(); i++) if (il2cpp_gchandle_get_target(g_seats[i].well) == well) return out ? (SeatOff(i), true) : true;
    return false;
}
// How hard it is to swing
static bool SeatHinged(Il2CppObject* w, Il2CppObject* m) {
    return GU.mWeigh && GU.mGunWeigh && GU.mMoves && GU.mGunMoves && GU.mStands && GU.offHow && UAlive(w) && UAlive(m) && *(int*)((char*)w + GU.offHow) == 2 && PieceOn("SEATWEIGHT_OFF");
}
static void SeatMoves(Il2CppObject* w, Il2CppObject* m) {  // once a frame, as MagazineWell.Update does it
    static struct { double at = 0; float dt = 0; } t;
    const double now = g_time.frames;
    if (now > t.at) t.dt = (float)fmin(now - t.at, 0.1), t.at = now;
    void* a[1] = {&t.dt};
    if (t.dt > 0 && SeatHinged(w, m)) SafeInvoke(GU.mMoves, m, a, "how a magazine moves"), SafeInvoke(GU.mGunMoves, w, a, "how a gun moves");
}
static void SeatStands(Il2CppObject* w, Il2CppObject* m) { if (SeatHinged(w, m)) SafeInvoke(GU.mStands, m, nullptr, "where a magazine is now"); }
static void SeatWeighs(Il2CppObject* w, Il2CppObject* m) {
    if (!SeatHinged(w, m)) return;
    SafeInvoke(GU.mWeigh, m, nullptr, "how hard a magazine is to swing"), SafeInvoke(GU.mGunWeigh, w, nullptr, "how hard a gun is to swing");
}
static float MagShownDepth(uint32_t mag) {  // how deep it's drawn just now: 1 seated, 0 at the mouth
    for (auto& r : g_magShow) if (r.mag == mag && r.n && r.shown >= 0) return r.shown;
    return 1;
}
static void SeatFrame() {
    if (!SeatedOn()) return;
    for (size_t i = g_seats.size(); i-- > 0;) {
        NetItem *c = NetById(g_seats[i].mag), *g = NetById(g_seats[i].gun);
        Il2CppObject *w = il2cpp_gchandle_get_target(g_seats[i].well), *m = il2cpp_gchandle_get_target(g_seats[i].m);
        if (!c || !g || c->mine || g->mine || c->kind != NK_ITEM || c->parent != g->id || !UAlive(w) || !UAlive(m) || RefAt(w, NA.offWellMag) != m || (HostOf(*c) && !PalmSeatHas(c->id) && !PalmMateItem(*c))) SeatOff(i);  // just palmed: PalmSeated says so a moment later in this frame
    }
    for (auto& c : g_net) {
        if (c.mine || c.lookalike || c.kind != NK_ITEM || !UAlive(c.key) || !MagOf(c.key) || PalmMateItem(c)) continue;
        // So it was never seated here
        if (NetItem* host = HostOf(c)) {
            if (!PieceOn("SEATJOINED_OFF") || host->mine || host->id != c.parent || !host->guarded || !PlainMag(c) || !DetachBody(c.key)) continue;
            const uint32_t gun = host->id, mag = c.id;
            MakeFollower(c), HeldSwap(*host), MagMeetAgain(mag, gun);
            static int logs = 0;
            if (LogMore(logs, 20)) NLOG("%s was built into %s, which is your friend's now: a body of its own again (121)", NN(c), NN(*host));
        }
        NetItem* g = NetById(c.parent);
        if (!g || g->mine || g->lookalike || !g->guarded || !UAlive(g->key)) continue;
        // [R] palmed with yours it's one body with that
        if (PalmSeatHas(c.id) || LoosedHas(c.id)) continue;
        for (Il2CppObject* m : MagScripts(c.key)) {
            Seat* s = nullptr;
            for (auto& x : g_seats) if (x.mag == c.id && il2cpp_gchandle_get_target(x.m) == m) s = &x;
            if (!s) {
                Il2CppObject* w = nullptr;
                float bd = 0.08f * 0.08f;
                const Vec3 at = PosOf(GoPose(CallObj0(H.mCompGameObject, m)));
                Pose seat;
                for (Il2CppObject* x : WellsOf(*g)) if (MagPoseAt(x, 1, &seat) && Dist2(PosOf(seat), at) < bd && WellTakes(x, m)) bd = Dist2(PosOf(seat), at), w = x;
                if (!w || UAlive(RefAt(m, NA.offMagWell))) continue;
                bool busy = false;
                for (auto& y : g_magNat) busy |= y.mag && il2cpp_gchandle_get_target(y.well) == w;
                if (busy || (UAlive(RefAt(w, NA.offWellMag)) && !MagWellFree(*g, w, true, true)) || UAlive(RefAt(w, NA.offWellMag))) continue;
                StoreRef(w, (char*)w + NA.offWellMag, m), StoreRef(m, (char*)m + NA.offMagWell, w);
                Il2CppObject* v = RefAt(w, GU.offVolume);
                int inside = 0;  // [R] TryInsertMagazine: GrabVolumeFilter.Hard
                void* a[2] = {v, &inside};
                if (UAlive(v)) SafeInvoke(GU.mArea, m, a, "a magazine is in a friend's gun");
                SeatWeighs(w, m);
                g_seats.push_back({c.id, g->id, il2cpp_gchandle_new(w, false), il2cpp_gchandle_new(m, false), -1}), s = &g_seats.back();
                static int logs = 0;
                if (LogMore(logs, 20)) NLOG("%s sits in the well of your copy of %s, as in theirs (121)", NN(c), NN(*g));
            }
            Il2CppObject *w = il2cpp_gchandle_get_target(s->well), *in = RefAt(w, MG.offInteg);
            const float d = MagShownDepth(c.id);
            if (in) *(float*)((char*)in + MG.offPos) = d;
            *(bool*)((char*)w + NA.offWellLocked) = d > 0.995f;
            s->depth = d;
            SeatMoves(w, m);
        }
    }
}
static void GameGripFrame(double now) {  // after PuppetFrame
    if (!PartnerOn() || !NetOn()) return;
    if (!GU.tried && MG.tried && PT.tried) ResolveGameGrip();
    if (!GU.ok) return;
    if (PartnerTogether() && PieceOn("GAMEGRIP_OFF")) GripBitsSay(now);
    SeatFrame();
    PalmSeatFrame(now);
}
