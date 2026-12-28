// ==== rounds into each other's guns and magazines ====
// The game loads a round when it touches a gun's, a magazine's or a speedloader's trigger

struct LoadApi {
    bool ok = false;
    Il2CppObject *type = nullptr, *roundType = nullptr;
    size_t offMulti = 0, offData = 0;
    const MethodInfo *mGetRounds = nullptr, *mTryLoad = nullptr, *mMakeRound = nullptr;
    // only for the log: what a trigger loads into, and whether a magazine is out of reach or won't take it
    size_t offTarget = 0;
    Il2CppClass* Mag = nullptr;
    const MethodInfo *mMagBlocked = nullptr, *mMagCan = nullptr;
    size_t offUnder = 0;                              // InterfaceReference.underlyingValue
    size_t offMagSlide = 0, offSlidePlaying = 0;      // Magazine.insertAnimator, RoundInsertAnimator.playing
    Il2CppClass* Clip = nullptr;
    size_t offClipSlide = 0;                          // StripperClip._insertAnimator
} LD;
// (68/99) The other way round: a hand takes a round out of the copy of the friend's gun
enum { LOAD_ASK = 0, LOAD_YES = 1, LOAD_NO = 2, LOAD_TAKE = 3, LOAD_PUT = 4 };  // PUT, 0.59: a round of your speedloader is in chamber k, speedload.inc
static bool SpeedAnswer(uint32_t no, bool yes);
static bool SpeedPutDo(NetItem& n, uint32_t k, uint32_t def, bool fired);
static void SpeedFrame(double now);
struct LoadAsk { uint32_t no; GcHandle round; double at; bool take = false; uint32_t gun = 0, chamber = 0; };
enum { LW_IN = 0, LW_GONE, LW_TRIGGER, LW_KIND, LW_BLOCKED, LW_REFUSED, LW_GUN, LW_COUNT };
static const char* LoadWhy(uint8_t w) {
    static const char* t[LW_COUNT] = {"it's in", "the item isn't theirs or isn't there any more", "the place it touched wasn't found", "that kind of round isn't known there",
                                      "the magazine is too deep in the gun just now", "the magazine is full or takes another kind of round", "another kind of round, no room, or the action is shut"};
    return w < LW_COUNT ? t[w] : "?";
}
static bool LoadFix() {
    static const bool on = !TEST_SWITCH("LOADFIX_OFF");
    return on;
}
static const char* RoundName(uint32_t def, char* buf, size_t cap) {
    Il2CppObject* d = FindItemDefQuiet(def);
    return d ? DefName(d, buf, cap) : "a round";
}
static std::vector<LoadAsk> g_loadAsks;  // mine, not answered yet

// 66/67: rounds put in one after another
struct LoadWait { uint32_t id, no, name, def; uint8_t idx; Pose rel; double at; uint32_t round = 0; int who = 0; };  // round: which shared item, or 0
static std::vector<LoadWait> g_loadWaits;
// With three players the question went to everybody
static int LoadTo(int who) { static const bool off = TEST_SWITCH("LOADTO_OFF"); return off ? 0 : who; }
static constexpr double kLoadWait = 2.0;  // a slide is about half a second
static bool RoundWait() {
    static const bool on = !TEST_SWITCH("ROUNDWAIT_OFF");
    return on;
}
// Asked for and not answered: it may be in the friend's magazine any moment, so it doesn't go into yours too
static bool LoadAsked(Il2CppObject* round) {
    if (!RoundWait()) return false;
    for (auto& a : g_loadAsks)
        if (!a.take && NowSec() - a.at < kLoadWait + 0.5 && il2cpp_gchandle_get_target(a.round) == round) return true;
    return false;
}

typedef void (*LoadTriggerFn)(Il2CppObject*, Il2CppObject*, const MethodInfo*);
static LoadTriggerFn orig_LoadTrigger = nullptr;

// The places on an item where rounds go in: its own, then those of everything fixed to it
static Il2CppObject* OpenBarrelOf(uint32_t id);  // actions.inc
// An open barrel is a body of its own
static bool BarrelStaysOn() {
    static const bool off = TEST_SWITCH("BARRELISGUN_OFF");
    return !off;
}
static std::vector<Il2CppObject*> LoadTriggers(Il2CppObject* key, size_t* own) {
    std::vector<Il2CppObject*> out;
    Il2CppObject* stuck[16];
    int ns = KeyVrb(key) == key ? StuckBodies(key, stuck, 16) : 0;
    *own = 0;
    // 68: a break action's open barrel isn't part of the gun's body then: its chambers are looked for there too
    NetItem* it = NetByKey(key);
    Il2CppObject* bar = it ? OpenBarrelOf(it->id) : nullptr;
    if (bar && ns < 16) {
        bool have = false;
        for (int k = 0; k < ns; k++) have |= stuck[k] == bar;
        if (!have) stuck[ns++] = bar;
    }
    for (int b = -1; b < ns; b++) {
        if (b >= 0 && NetByKey(stuck[b]) && !(BarrelStaysOn() && stuck[b] == bar)) continue;  // an item of its own
        Il2CppObject* go = KeyGo(b < 0 ? key : stuck[b]);
        void* arr = UAlive(go) ? GetComponentsDeep(go, LD.type) : nullptr;
        for (uint32_t i = 0, c = arr ? il2cpp_array_length(arr) : 0; i < c; i++) {
            Il2CppObject* t = (Il2CppObject*)ArrayAt(arr, i);
            bool have = !UAlive(t);
            for (Il2CppObject* o : out) have |= o == t;
            if (!have) out.push_back(t);
        }
        if (b < 0) *own = out.size();
    }
    return out;
}
// Rounds that just appeared here (not the friend's): one of them may come out of a copy's chamber
struct FreshRound { GcHandle h; double at; };
static std::vector<FreshRound> g_freshRounds;
static void NoteFreshRound(Il2CppObject* storable) {
    if (!LD.ok || !NA.chambersOk || !NA.roundType || !NetOn() || g_net.empty() || g_freshRounds.size() >= 64) return;
    Il2CppObject* go = CallObj0(H.mCompGameObject, storable);
    Il2CppObject* r = UAlive(go) ? GetComponent(go, NA.roundType) : nullptr;
    if (UAlive(r) && !IsOurCopyObject(go)) g_freshRounds.push_back({il2cpp_gchandle_new(r, false), NowSec()});
}
// (68/99) Three ways a shell you took out could be missed, so that the friend's gun kept it too
static bool ShellLate() {
    static const bool on = !TEST_SWITCH("SHELLLATE_OFF");
    return on;
}
static void NoteFreshHull(Il2CppObject* round) {
    if (!ShellLate() || !LD.ok || !NA.chambersOk || !NetOn() || g_net.empty() || g_freshRounds.size() >= 64) return;
    if (!IsOurCopyObject(CallObj0(H.mCompGameObject, round))) g_freshRounds.push_back({il2cpp_gchandle_new(round, false), NowSec()});
}
// A round of its own that a hand has by now (asked of the game, g_held is a frame old), or that slides to one
static bool RoundComingToHand(Il2CppObject* vrb) {
    if (!ShellLate() || !UAlive(vrb)) return false;
    Il2CppObject* go = CallObj0(H.mCompGameObject, vrb);
    Il2CppObject* in = UAlive(go) && NA.interactableType ? GetComponent(go, NA.interactableType) : nullptr;
    return (UAlive(in) && NA.mIsHeld && CallBool0(NA.mIsHeld, in)) || GetVrbKinematic(vrb);
}

// Follower: chamber k of this copy held a round and is empty, though the friend's still has it
static bool RoundTakenOut(NetItem& n, uint32_t k, double now, bool force) {
    static const bool off = TEST_SWITCH("SHELLTAKE_OFF");
    if (off || !LD.ok || !PeerLive()) return false;
    const NetItem::ChamberState want = n.chambers[k];
    NetItem::Take& t = n.takes[k];
    bool coming = false;
    for (size_t i = 0; i < g_freshRounds.size(); i++) {
        Il2CppObject* r = il2cpp_gchandle_get_target(g_freshRounds[i].h);
        Il2CppObject* rd = UAlive(r) ? *(Il2CppObject**)((char*)r + LD.offData) : nullptr;
        if (!rd || DefHashCached(*(Il2CppObject**)((char*)rd + NA.offRoundDef)) != want.defHash ||
            *(bool*)((char*)rd + NA.offRoundFired) != want.fired) continue;
        Il2CppObject* v = GetComponent(CallObj0(H.mCompGameObject, r), NA.vrbType);
        if (!UAlive(v)) continue;
        if (!(InAHand(v) || InAHand(KeyVrb(v)))) {
            coming |= RoundComingToHand(v);
            continue;
        }
        static uint32_t nos = 0x80000000u;
        uint32_t no = ++nos;
        g_loadAsks.push_back({no, g_freshRounds[i].h, now, true, n.id, k});
        g_freshRounds.erase(g_freshRounds.begin() + i);
        Wr w;
        w.u8(NM_LOAD);
        w.u32(n.id);
        w.u32(0);
        w.u32(g_netLevel);
        w.u8(LOAD_TAKE);
        w.u32(no);
        w.u8((uint8_t)k);
        w.u32(want.defHash);
        w.u8(want.fired);
        { To to(LoadTo(n.who)); MsgSend(w.s); }
        n.chambers[k].has = false;  // also what the gun has should you take it this moment
        t = NetItem::Take{};
        t.until = now + 5.0;
        LOG("you took a round out of your friend's %s: theirs is told to empty that chamber (68/99)", NN(n));
        return false;  // written empty, and drawn so
    }
    if (force || (!ShellLate() && HeldByPeer(n))) return false;
    if (!t.emptyAt) t.emptyAt = now;
    return now - t.emptyAt < (coming ? 1.0 : 0.3);  // it may be a moment before it's in the hand
}
// Owner: the friend took it out
static bool TakeOutForFriend(NetItem& n, uint32_t k, uint32_t def, bool fired) {
    void* barrels = BarrelsOf(n);
    Il2CppObject* ch = ChamberOf(barrels, k);
    Il2CppObject* holder = ch ? *(Il2CppObject**)((char*)ch + NA.offChamberHolder) : nullptr;
    NetItem::ChamberState c = ReadChamber(holder);
    if (!holder || !c.has || c.defHash != def || c.fired != fired || !WriteHolder(holder, {})) return false;
    if (NA.mChamberVisuals) SafeInvoke(NA.mChamberVisuals, ch, nullptr, "showing an emptied chamber");
    return true;
}
static uint32_t TriggerName(Il2CppObject* t) { return ObjNameHash(CallObj0(H.mCompGameObject, t)); }

static void LoadHandAsk(NetItem& n, Il2CppObject* trigger, Il2CppObject* round, uint32_t def, uint32_t no);  // loadhand.inc
static void LoadHandAnswer(uint32_t no, bool yes);
static void LoadHandDropped(uint32_t no);
static void LoadHandFrame(double now);
static bool AskToLoad(NetItem& to, Il2CppObject* trigger, Il2CppObject* round) {
    Il2CppObject* rd = *(Il2CppObject**)((char*)round + LD.offData);
    uint32_t def = rd ? DefHashCached(*(Il2CppObject**)((char*)rd + NA.offRoundDef)) : 0;
    if (!def || *(bool*)((char*)rd + NA.offRoundFired)) return false;
    for (auto& a : g_loadAsks)
        if (il2cpp_gchandle_get_target(a.round) == round) return true;  // on its way already
    size_t own;
    std::vector<Il2CppObject*> all = LoadTriggers(to.key, &own);
    size_t idx = 0;
    while (idx < all.size() && all[idx] != trigger) idx++;
    static uint32_t no = 0;
    g_loadAsks.push_back({++no, il2cpp_gchandle_new(round, false), NowSec()});
    Wr w;
    w.u8(NM_LOAD);
    w.u32(to.id);
    w.u32(0);
    w.u32(g_netLevel);
    w.u8(LOAD_ASK);
    w.u32(no);
    w.u8((uint8_t)(idx < 255 ? idx : 255));
    w.u32(TriggerName(trigger));
    w.u32(def);
    // where it is, seen from the trigger
    Pose at = PoseRel(ReadPose(CallObj0(H.mCompTransform, trigger)), ReadPose(CallObj0(H.mCompTransform, round)));
    w.pose(LoadFix() ? at : kNoPose);
    NetItem* shared = NetByKey(GetComponent(CallObj0(H.mCompGameObject, round), NA.vrbType));  // 68: which one, so that it's gone from your hand there at once
    w.u32(shared && shared->mine ? shared->id : 0);
    { To owner(LoadTo(to.who)); MsgSend(w.s); }
    LoadHandAsk(to, trigger, round, def, no);
    return true;
}

// 66/67: is that round in a hand of yours, by itself or in a bunch?
static bool RoundInHand(Il2CppObject* round) {
    static const bool off = TEST_SWITCH("LOADHELD_OFF");
    if (off) return true;
    Il2CppObject* v = StorableVrb(GetComponent(CallObj0(H.mCompGameObject, round), IT.storableType));
    if (!UAlive(v)) return true;  // can't tell: it counts as held
    Il2CppObject* bunch = BunchOf(v);
    for (int h = 0; h < 2; h++) {
        Il2CppObject* mine = g_held[h].vrb;
        if (UAlive(mine) && (KeyVrb(mine) == KeyVrb(v) || (bunch && BunchOf(mine) == bunch))) return true;
    }
    Il2CppObject* in = NA.interactableType ? GetComponent(CallObj0(H.mCompGameObject, round), NA.interactableType) : nullptr;  // grabbed since the last look at your hands
    return UAlive(in) && NA.mIsHeld && CallBool0(NA.mIsHeld, in);
}
static void hk_LoadTrigger(Il2CppObject* self, Il2CppObject* other, const MethodInfo* mi) {
    if (!LD.ok || !NA.chambersOk || !NA.offRoundLoaded || !NetOn() || g_net.empty() || !PeerLive() || !UAlive(self) || !UAlive(other)) return orig_LoadTrigger(self, other, mi);
    void* a[1] = {other};
    Il2CppObject* list = SafeInvoke(LD.mGetRounds, self, a, "looking at a round");
    int n = 0;
    ListAt(list, 0, &n);
    if (!n) return;
    NetItem* to = NetItemAt(CallObj0(H.mCompTransform, self));
    bool theirs = to && !to->mine, multi = *(bool*)((char*)self + LD.offMulti), any = false;  // any: one that isn't for this game to load
    std::vector<Il2CppObject*> mine;
    for (int i = 0; i < n; i++) {
        Il2CppObject* r = ListAt(list, i, &n);
        if (!UAlive(r)) continue;
        Il2CppObject* go = CallObj0(H.mCompGameObject, r);
        if (NetIsOurCopy(GetComponent(go, IT.storableType))) any = true;
        else if (!theirs && LoadAsked(r)) any = true;
        else if (!*(bool*)((char*)r + NA.offRoundLoaded)) mine.push_back(r);
    }
    if (!theirs && !any) return orig_LoadTrigger(self, other, mi);
    if (!theirs) {  // a round of theirs: their game does it; mine among them go in as always
        for (Il2CppObject* r : mine) {
            void* a1[1] = {r};
            if (LoadFix() && UAlive(r) && BoxedTrue(SafeInvoke(LD.mTryLoad, self, a1, "loading a round")) && !multi) break;
        }
        return;
    }
    uint32_t id = to->id;
    for (Il2CppObject* r : mine) {
        if (!(to = NetById(id))) return;
        if (!UAlive(r)) continue;
        if (!RoundInHand(r)) {
            static int logs = 0;
            if (LogMore(logs, 20)) LOG("a loose round of yours touched your friend's %s: it stays yours, no hand holds it (66)", NN(*to));
            continue;
        }
        bool asked = AskToLoad(*to, self, r);
        if (!multi && (asked || !LoadFix())) break;
    }
}

// Their round goes into my gun, the way the game does it
static Il2CppObject* LoadTarget(Il2CppObject* t) {
    Il2CppObject* ref = LD.offTarget ? RefAt(t, LD.offTarget) : nullptr;  // an InterfaceReference: the object is in it
    if (ref && !LD.offUnder) LD.offUnder = FieldOff(il2cpp_object_get_class(ref), "underlyingValue");
    return ref && LD.offUnder ? RefAt(ref, LD.offUnder) : nullptr;
}
// Does the round before this one still slide into that magazine or clip?
static bool RoundSliding(Il2CppObject* t) {
    Il2CppObject* to = RoundWait() && t && LD.offSlidePlaying ? LoadTarget(t) : nullptr;
    if (!UAlive(to)) return false;
    const size_t off = IsKind(to, LD.Mag) ? LD.offMagSlide : IsKind(to, LD.Clip) ? LD.offClipSlide : 0;
    Il2CppObject* slide = off ? RefAt(to, off) : nullptr;
    return slide && *(bool*)((char*)slide + LD.offSlidePlaying);
}
// Why the trigger didn't take it (LW_)
static uint8_t WhyNot(Il2CppObject* t, Il2CppObject* rd) {
    Il2CppObject* to = LoadTarget(t);
    if (!UAlive(to) || !LD.Mag || !IsKind(to, LD.Mag)) return LW_GUN;
    if (LD.mMagBlocked && BoxedTrue(SafeInvoke(LD.mMagBlocked, to, nullptr, "asking a magazine"))) return LW_BLOCKED;
    void* a[1] = {rd};
    return LD.mMagCan && !BoxedTrue(SafeInvoke(LD.mMagCan, to, a, "asking a magazine")) ? LW_REFUSED : LW_GUN;
}
static Il2CppObject* TriggerFor(NetItem& n, uint32_t idx, uint32_t name) {
    size_t own;
    std::vector<Il2CppObject*> all = LoadTriggers(n.key, &own);
    Il2CppObject* t = idx < all.size() && ((idx < own && !LoadFix()) || TriggerName(all[idx]) == name) ? all[idx] : nullptr;
    for (size_t i = 0; i < all.size() && !t; i++)
        if (TriggerName(all[i]) == name) t = all[i];
    if (!t && idx < own) t = all[idx];
    return t;
}
// So with a magazine in it nothing ever goes in by hand, not on one's own gun either
struct MagAside { void* slot; Il2CppObject *breech, *mag; };
static struct { bool tried = false; size_t off[2] = {}; } HO;
static size_t HolderOff(int which) {  // CyclicBolt.Breech.connectedRoundHolder's magazine, or carrier
    size_t* off = HO.off;
    if (!HO.tried) {
        HO.tried = true;
        Il2CppClass *bolt = NA.SelfLoading ? FieldClass(FieldClass(NA.SelfLoading, "bolts"), "singleBolt") : nullptr, *all = bolt ? FieldClass(bolt, "breeches") : nullptr, *B = all ? FieldClass(all, "singleBreech") : nullptr,
                    *Ho = B ? FieldClass(B, "connectedRoundHolder") : nullptr;
        const size_t at = Ho ? FieldOff(B, "connectedRoundHolder") : 0, mag = Ho ? FieldOff(Ho, "magazine") : 0, car = Ho ? FieldOff(Ho, "roundCarrier") : 0;
        if (at && mag >= 0x10 && car >= 0x10) off[0] = at + mag - 0x10, off[1] = at + car - 0x10;  // a struct's fields count from its boxed form
        LOG("your friend's round into a chamber with a magazine in the gun: %s (120)", off[0] ? "it goes in" : "it doesn't, as in the game");
    }
    return off[which];
}
static int MagsAside(Il2CppObject* gun, MagAside* out, int most) {
    static const bool off = TEST_SWITCH("ROUNDMAG_OFF");
    if (off || !UAlive(gun) || !IsKind(gun, NA.SelfLoading) || !NA.offSlfBolts || !NA.offCbBreeches || !NA.offSingleBreech || !HolderOff(0)) return 0;
    int n = 0;
    auto breech = [&](Il2CppObject* b) {
        Il2CppObject* mag = b ? RefAt(b, HolderOff(0)) : nullptr;
        if (!mag || RefAt(b, HolderOff(1)) || n >= most) return;
        out[n++] = {(char*)b + HolderOff(0), b, mag};
        StoreRef(b, (char*)b + HolderOff(0), nullptr);
    };
    auto bolt = [&](Il2CppObject* b) {
        Il2CppObject* all = b ? RefAt(b, NA.offCbBreeches) : nullptr;
        if (!all) return;
        void* many = NA.offMultiBreech ? RefAt(all, NA.offMultiBreech) : nullptr;
        const uint32_t c = many ? il2cpp_array_length(many) : 0;
        if (!c) breech(RefAt(all, NA.offSingleBreech));
        for (uint32_t i = 0; i < c && i < 8; i++) breech((Il2CppObject*)ArrayAt(many, i));
    };
    Il2CppObject* all = RefAt(gun, NA.offSlfBolts);
    void* many = all && NA.offMultiBolts ? RefAt(all, NA.offMultiBolts) : nullptr;
    const uint32_t c = many ? il2cpp_array_length(many) : 0;
    if (all && !c && NA.offSingleBolt) bolt(RefAt(all, NA.offSingleBolt));
    for (uint32_t i = 0; i < c && i < 8; i++) bolt((Il2CppObject*)ArrayAt(many, i));
    return n;
}
static Il2CppObject* TryLoadTheirs(Il2CppObject* t, void** a) {
    MagAside m[8];
    const int n = MagsAside(LoadTarget(t), m, 8);
    Il2CppObject* r = SafeInvoke(LD.mTryLoad, t, a, "loading your friend's round");  // what it throws ends in there
    for (int i = 0; i < n; i++) if (!*(void**)m[i].slot) StoreRef(m[i].breech, m[i].slot, m[i].mag);
    static int logs = 0;
    if (n && BoxedTrue(r) && LogMore(logs, 20)) LOG("your friend's round went into the chamber, with a magazine in the gun (120)");
    return r;
}
static uint8_t LoadForFriend(NetItem& n, uint32_t idx, uint32_t name, uint32_t def, const Pose& rel) {
    Il2CppObject* t = TriggerFor(n, idx, name);
    if (!t) return LW_TRIGGER;
    Il2CppObject* rd = MakeRound(def, false);
    if (!rd) return LW_KIND;
    const Pose p0 = ReadPose(CallObj0(H.mCompTransform, t));
    // further than that it didn't touch it: the trigger's own place
    const bool placed = LoadFix() && rel.px * rel.px + rel.py * rel.py + rel.pz * rel.pz < 0.4f * 0.4f;
    const Pose p = placed ? PoseMul(p0, rel) : p0;
    Vec3 at = {p.px, p.py, p.pz};
    Quat q = {p.qx, p.qy, p.qz, p.qw};
    void* a[3] = {rd, &at, &q};
    Il2CppObject* r = SafeInvoke(LD.mMakeRound, nullptr, a, "making your friend's round");
    if (!UAlive(r)) return LW_KIND;
    void* a2[1] = {r};
    bool in = BoxedTrue(TryLoadTheirs(t, a2));
    if (!in && placed && UAlive(r) && !*(bool*)((char*)r + NA.offRoundLoaded)) {  // once more, at the trigger's own place
        SetPosRot(CallObj0(H.mCompTransform, r), {p0.px, p0.py, p0.pz}, {p0.qx, p0.qy, p0.qz, p0.qw});
        in = BoxedTrue(TryLoadTheirs(t, a2));
    }
    const uint8_t why = in ? LW_IN : WhyNot(t, rd);
    if (!in && UAlive(r)) {  // else the game destroys it itself
        *(bool*)((char*)r + NA.offRoundLoaded) = true;  // nobody's, for the moment it's still there
        DestroyLater(CallObj0(H.mCompGameObject, r));
    }
    return why;
}

// The friend's round goes in now, or not; they're told
static void AnswerLoad(NetItem* n, const LoadWait& a, double waited) {
    const uint8_t why = LD.ok && n && n->mine && UAlive(n->key) ? LoadForFriend(*n, a.idx, a.name, a.def, a.rel) : (uint8_t)LW_GONE;
    const bool in = why == LW_IN;
    char nm[96], w8[96] = "";
    if (waited > 0) snprintf(w8, sizeof(w8), " (it waited %.2f s for the one before it to slide in)", waited);
    if (n) NLOG("your friend put a round (%s) into your %s%s%s%s", RoundName(a.def, nm, sizeof(nm)), NN(*n), in ? "" : ": it doesn't go in, ", in ? "" : LoadWhy(why), w8);
    if (in) n->fed = NowSec(), n->lastRoundsLook = -1e9, n->dirty |= !n->heldLocal;  // told at once
    // 68: the round is in your gun now, and their hand shows it until the answer has been there and back
    NetItem* r = in && a.round && SlideInOn() ? NetById(a.round) : nullptr;
    if (r && !r->mine) r->eatenAt = NowSec();
    Wr w;
    w.u8(NM_LOAD);
    w.u32(a.id);
    w.u32(0);
    w.u32(g_netLevel);
    w.u8(in ? LOAD_YES : LOAD_NO);
    w.u32(a.no);
    w.u8(why);
    To to(LoadTo(a.who));
    MsgSend(w.s);
}
static void LoadWaitsFrame(double now) {
    if (g_loadWaits.empty()) return;
    if (!PeerLive()) return g_loadWaits.clear();
    std::vector<uint32_t> busy;  // first come, first served
    for (size_t i = 0; i < g_loadWaits.size();) {
        const LoadWait a = g_loadWaits[i];
        NetItem* n = NetById(a.id);
        bool wait = std::find(busy.begin(), busy.end(), a.id) != busy.end();
        if (!wait && n && n->mine && UAlive(n->key) && now - a.at < kLoadWait) wait = RoundSliding(TriggerFor(*n, a.idx, a.name));
        if (wait && now - a.at < kLoadWait) {
            busy.push_back(a.id);
            i++;
            continue;
        }
        busy.push_back(a.id);
        g_loadWaits.erase(g_loadWaits.begin() + i);
        AnswerLoad(n, a, now - a.at);
    }
}

static void OnLoadMsg(Rd& r, NetItem* n, uint32_t id) {
    uint8_t what = r.u8();
    uint32_t no = r.u32();
    if (what == LOAD_ASK) {
        uint8_t idx = r.u8();
        uint32_t name = r.u32(), def = r.u32();
        Pose rel = r.pose();
        uint32_t round = r.u32();
        if (r.bad) return;
        LoadWait a{id, no, name, def, idx, rel, NowSec(), round, g_who};
        bool wait = false;
        if (RoundWait() && LD.ok && n && n->mine && UAlive(n->key) && g_loadWaits.size() < 32) {
            for (auto& b : g_loadWaits) wait |= b.id == id;
            wait = wait || RoundSliding(TriggerFor(*n, idx, name));
        }
        if (wait) g_loadWaits.push_back(a);
        else AnswerLoad(n, a, 0);
        return;
    }
    if (what == LOAD_PUT) {
        const uint32_t k = r.u8(), def = r.u32();
        const bool fired = r.u8();
        if (r.bad || k >= (uint32_t)kMaxChambers) return;
        const bool in = n && n->mine && UAlive(n->key) && SpeedPutDo(*n, k, def, fired);
        if (n) NLOG("your friend's speedloader, chamber %u of your %s: %s (120)", k, NN(*n), in ? "it's in" : "it doesn't go in");
        if (in) n->fed = NowSec(), n->lastChamberRead = n->lastChamberSent = -1e9, n->dirty |= !n->heldLocal;
        Wr w;
        w.u8(NM_LOAD), w.u32(id), w.u32(0), w.u32(g_netLevel), w.u8(in ? LOAD_YES : LOAD_NO), w.u32(no), w.u8(in ? LW_IN : LW_GUN);
        To to(LoadTo(g_who));
        MsgSend(w.s);
        return;
    }
    if (what == LOAD_TAKE) {
        uint32_t k = r.u8(), def = r.u32();
        bool fired = r.u8();
        if (r.bad || k >= (uint32_t)kMaxChambers) return;
        // not mine any more: they have the gun too by now, and their own word on it counts
        bool out = !n || !n->mine || !NA.chambersOk || !UAlive(n->key) || TakeOutForFriend(*n, k, def, fired);
        if (n) LOG("your friend took a round out of your %s: %s (68/99)", NN(*n), out ? "its chamber is empty here too" : "it was out already, so theirs goes");
        if (n && n->mine) n->fed = NowSec(), n->lastChamberRead = n->lastChamberSent = -1e9, n->dirty |= !n->heldLocal;
        Wr w;
        w.u8(NM_LOAD);
        w.u32(id);
        w.u32(0);
        w.u32(g_netLevel);
        w.u8(out ? LOAD_YES : LOAD_NO);
        w.u32(no);
        w.u8(LW_IN);  // every answer says why: read below
        To to(LoadTo(g_who));
        MsgSend(w.s);
        return;
    }
    const uint8_t why = r.u8();
    if (r.bad || SpeedAnswer(no, what == LOAD_YES)) return;
    for (size_t i = 0; i < g_loadAsks.size(); i++) {
        if (g_loadAsks[i].no != no) continue;
        Il2CppObject* round = il2cpp_gchandle_get_target(g_loadAsks[i].round);
        il2cpp_gchandle_free(g_loadAsks[i].round);
        LoadAsk ask = g_loadAsks[i];
        g_loadAsks.erase(g_loadAsks.begin() + i);
        if (ask.take) {
            if (n && !n->mine && ask.chamber < n->takes.size()) n->takes[ask.chamber].until = NowSec() + (what == LOAD_YES ? 1.0 : 0.0);
            if (what == LOAD_YES) return;
            LOG("the round you took out of your friend's %s was out already: yours goes (68/99)", n ? NN(*n) : "item");
            what = LOAD_YES;  // used up, like one that went in
        } else {
            char nm[96];
            Il2CppObject* rd = UAlive(round) ? RefAt(round, LD.offData) : nullptr;
            NLOG("you put a round (%s) into your friend's %s%s%s", RoundName(rd ? DefHashCached(RefAt(rd, NA.offRoundDef)) : 0, nm, sizeof(nm)), n ? NN(*n) : "item",
                 what == LOAD_YES ? "" : ": it doesn't go in, ", what == LOAD_YES ? "" : LoadWhy(why));
        }
        if (!ask.take) LoadHandAnswer(ask.no, what == LOAD_YES && UAlive(round));
        if (what != LOAD_YES || !UAlive(round)) return;
        Il2CppObject* go = CallObj0(H.mCompGameObject, round);
        Il2CppObject* v = UAlive(go) ? GetComponent(go, NA.vrbType) : nullptr;
        *(bool*)((char*)round + NA.offRoundLoaded) = true;
        if (UAlive(v) && !InBundle(v)) ForceDropKey(v);
        LoadHandDropped(ask.no);
        DestroyLater(go);
        return;
    }
}

static void LoadingFrame(double now) {  // no answer: the friend is gone
    LoadWaitsFrame(now);
    LoadHandFrame(now);
    SpeedFrame(now);
    for (size_t i = 0; i < g_freshRounds.size();) {
        if (now - g_freshRounds[i].at < 1.0 && UAlive(il2cpp_gchandle_get_target(g_freshRounds[i].h))) { i++; continue; }
        il2cpp_gchandle_free(g_freshRounds[i].h);
        g_freshRounds.erase(g_freshRounds.begin() + i);
    }
    for (size_t i = 0; i < g_loadAsks.size();) {
        if (now - g_loadAsks[i].at < 10.0 && UAlive(il2cpp_gchandle_get_target(g_loadAsks[i].round))) {
            i++;
            continue;
        }
        il2cpp_gchandle_free(g_loadAsks[i].round);
        g_loadAsks.erase(g_loadAsks.begin() + i);
    }
}

static void InstallLoadHook() {
    Il2CppClass *T = FindClass("Footlong", "RoundLoadTrigger"), *Round = FindClass("Footlong", "Round"),
                *Holder = FindClass("Footlong", "RoundHolder");
    const MethodInfo* enter = T ? FindMethod(T, "OnTriggerEnter", 1) : nullptr;
    if (T && Round && Holder) {
        LD.type = TypeObj(T);
        LD.offMulti = FieldOff(T, "canMultiLoad");
        LD.offData = FieldOff(Round, "roundData");
        LD.mGetRounds = FindMethod(T, "GetRounds", 1);
        LD.mTryLoad = FindMethod(T, "TryLoad", 1);
        LD.mMakeRound = FindMethod(Holder, "InstantiateRound", 3);
        LD.offTarget = FieldOff(T, "target");
        if ((LD.Mag = FindClass("Footlong", "Magazine"))) LD.mMagBlocked = FindMethod(LD.Mag, "BlockedFromLoading", 0), LD.mMagCan = FindMethod(LD.Mag, "CanLoadRound", 1);
        Il2CppClass* Slide = FindClass("Footlong", "RoundInsertAnimator");
        if (LD.Mag && Slide) LD.offMagSlide = FieldOff(LD.Mag, "insertAnimator"), LD.offSlidePlaying = FieldOff(Slide, "<playing>k__BackingField");
        if ((LD.Clip = FindClass("Footlong", "StripperClip"))) LD.offClipSlide = FieldOff(LD.Clip, "_insertAnimator");
    }
    LD.ok = enter && MethodPtr(enter) && LD.offMulti && LD.offData && LD.mGetRounds && LD.mTryLoad && LD.mMakeRound;
    if (LD.ok) SwapMethodPtr(enter, (void*)hk_LoadTrigger, (void**)&orig_LoadTrigger);
    LD.ok = LD.ok && orig_LoadTrigger;
    LOG("rounds into each other's guns: %s; while the one before still slides in: %s", LD.ok ? "asked for and used up" : "not shared (something wasn't found)",
        !RoundWait() ? "refused (ROUNDWAIT_OFF)" : !LD.offMagSlide || !LD.offSlidePlaying ? "refused (something wasn't found)" : LD.offClipSlide ? "it waits (66/67)" : "it waits, but not at a stripper clip (66/67)");
}
