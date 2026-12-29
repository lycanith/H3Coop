// ==== your hand while your last shell goes into a friend's gun or magazine ====
// The game's rule [V

struct HandLoad {
    uint32_t no = 0, item = 0;
    int hand = 0;
    GcHandle round = 0, anim = 0, src = 0, disp = 0;
    uint32_t def = 0;
    bool plays = false, yes = false, hid = false, gives = false;  // gives: theirs is drawn from the next picture on
    int chamber = -1;               // which one; -1: a magazine or clip
    size_t slot = 0;                // where the magazine's drawings begin
    uint8_t shift = 0;              // NetItem::magShift before it
    int nth = 1;                    // the how manieth since then
    double at = 0, done = 0;
    Pose rel = {};                  // the drawn round, as the item sees it
};
static std::vector<HandLoad> g_handLoads;
static struct {
    bool tried = false, ok = false;
    Il2CppClass* K = nullptr;
    size_t grab = 0, align = 0, insert = 0, end = 0, round = 0, tr = 0, a = 0, b = 0, roll = 0, playing = 0, chamberAnim = 0, chamberTr = 0;
    const MethodInfo *mStart = nullptr, *mUpdate = nullptr, *mCancel = nullptr, *mCan = nullptr;
} HLD;
static bool LoadHandOn() {
    if (!HLD.tried) {
        HLD.tried = true;
        Il2CppClass *A = FindClass("Footlong", "RoundInsertAnimator"), *C = FindClass("Footlong.FirearmModules", "Chamber");
        if (A) {
            HLD.K = A, HLD.grab = FieldOff(A, "grabPoint"), HLD.align = FieldOff(A, "alignDuration"), HLD.insert = FieldOff(A, "insertDuration"), HLD.end = FieldOff(A, "endDuration");
            HLD.round = FieldOff(A, "cylindrical"), HLD.tr = FieldOff(A, "transform"), HLD.a = FieldOff(A, "getAlignPose"), HLD.b = FieldOff(A, "getInsertPose"), HLD.roll = FieldOff(A, "handRollOffset");
            HLD.playing = FieldOff(A, "<playing>k__BackingField");
            HLD.mStart = FindMethod(A, "StartAnimation", 3), HLD.mUpdate = FindMethod(A, "Update", 0), HLD.mCancel = FindMethod(A, "CancelAnimation", 0);
        }
        if (C) HLD.chamberAnim = FieldOff(C, "roundInsertAnimator"), HLD.chamberTr = FieldOff(C, "transform"), HLD.mCan = FindMethod(C, "CanLoadRound", 1);
        HLD.ok = HLD.grab && HLD.align && HLD.insert && HLD.end && HLD.round && HLD.tr && HLD.a && HLD.b && HLD.roll && HLD.playing && HLD.mStart && HLD.mUpdate && HLD.mCancel;
        LOG("your hand goes along with a round into a friend's gun: %s; chambers: %s (120)", !HLD.ok ? "something missing" : PieceOn("LOADHAND_OFF") ? "yes" : "switched off", HLD.chamberAnim && HLD.chamberTr && HLD.mCan ? "too" : "not");
    }
    return HLD.ok && NA.mirrorOk && PieceOn("LOADHAND_OFF");
}
static void ShowRound(Il2CppObject* round, bool show) {
    void* arr = UAlive(round) ? GetComponentsDeep(CallObj0(H.mCompGameObject, round), U.rendererType) : nullptr;
    for (uint32_t i = 0, c = arr ? il2cpp_array_length(arr) : 0; i < c && i < 32; i++) SetForceOff((Il2CppObject*)ArrayAt(arr, i), !show);
}
static Il2CppObject* HandAnim(int h) {
    Il2CppObject* ih = HandOf(g_netPlayer, h);
    return UAlive(ih) && PT.offAnimator ? RefAt(ih, PT.offAnimator) : nullptr;
}
static void HandOnto(int h, Il2CppObject* grip) {
    Il2CppObject* an = HandAnim(h);
    void* a[1] = {grip};
    if (UAlive(an) && UAlive(grip) && PT.mSetGrab && RefAt(an, PT.offOnGp) != grip) SafeCall(PT.mSetGrab, an, a, "a hand on a round that goes in");
}
static bool LoadPlaying(const HandLoad& l) {
    Il2CppObject* an = l.anim ? il2cpp_gchandle_get_target(l.anim) : nullptr;
    return an && *(bool*)((char*)an + HLD.playing);
}
static void HandLoadEnd(size_t i) {
    HandLoad l = g_handLoads[i];
    g_handLoads.erase(g_handLoads.begin() + (long)i);
    Il2CppObject* round = l.round ? il2cpp_gchandle_get_target(l.round) : nullptr;
    if (LoadPlaying(l)) SafeCall(HLD.mCancel, il2cpp_gchandle_get_target(l.anim), nullptr, "a round that doesn't go in");
    if (l.hid && !l.yes) ShowRound(round, true);
    DropDisplay(l.disp);
    for (GcHandle h : {l.round, l.anim, l.src}) FreeHandle(h);
}
static void HandLoadStart(HandLoad& l, NetItem& n) {
    Il2CppObject *src = l.src ? il2cpp_gchandle_get_target(l.src) : nullptr, *round = il2cpp_gchandle_get_target(l.round), *hand = HandOf(g_netPlayer, l.hand);
    if (l.plays || !src || !UAlive(round) || !UAlive(hand) || !UAlive(RefAt(src, HLD.tr))) return;
    if (!RefAt(src, HLD.a) || !RefAt(src, HLD.b)) return;  // a Glock's chamber: it was never told where a round lines up, so the game's own code failed on it
    Il2CppObject* an = il2cpp_object_new(HLD.K);
    if (!an) return;
    l.anim = il2cpp_gchandle_new(an, false);
    for (size_t off : {HLD.align, HLD.insert, HLD.end, HLD.roll}) *(float*)((char*)an + off) = FloatAt(src, off);
    *(bool*)((char*)an + HLD.round) = *(bool*)((char*)src + HLD.round);
    for (size_t off : {HLD.grab, HLD.tr, HLD.a, HLD.b}) StoreRef(an, (char*)an + off, RefAt(src, off));
    Pose from = ReadPose(CallObj0(H.mCompTransform, round));
    l.disp = NewRoundDisplay(l.def, false);
    Il2CppObject* d = l.disp ? il2cpp_gchandle_get_target(l.disp) : nullptr;
    void* a[3] = {&from, d, hand};
    if (!d || !SafeCall(HLD.mStart, an, a, "a round goes in, with your hand")) return DropDisplay(l.disp);
    PutDisplay(l.disp, from);
    l.plays = l.hid = true, l.at = NowSec(), l.rel = PoseRel(GoPose(KeyGo(n.key)), from);
    ShowRound(round, false);
    static int logs = 0;
    if (LogMore(logs, 40)) NLOG("your last round goes into your friend's %s, with your hand on it%s (120)", NN(n), l.yes ? ", after their yes" : "");
}
// It touched the place where it goes in, and the friend's game was asked (loading.inc)
static void LoadHandAsk(NetItem& n, Il2CppObject* trigger, Il2CppObject* round, uint32_t def, uint32_t no) {
    if (!LoadHandOn() || g_handLoads.size() > 7) return;
    Il2CppObject *v = StorableVrb(GetComponent(CallObj0(H.mCompGameObject, round), IT.storableType)), *to = LoadTarget(trigger);
    if (!UAlive(v) || BunchOf(v) || !to) return;  // one of a bunch: it slides in without the hand, as on your own gun
    HandLoad l;
    l.hand = -1;
    for (int h = 0; h < 2; h++) if (UAlive(g_held[h].vrb) && KeyVrb(g_held[h].vrb) == KeyVrb(v)) l.hand = h;
    if (l.hand < 0) return;
    Il2CppObject *src = nullptr, *rd = RefAt(round, LD.offData);
    bool sure = false;
    std::vector<Il2CppObject*> ds;
    RoundDisplaysOf(n, ds);
    l.slot = g_magDisplaysFrom;
    if (UAlive(to) && LD.Mag && IsKind(to, LD.Mag)) src = LD.offMagSlide ? RefAt(to, LD.offMagSlide) : nullptr, sure = WhyNot(trigger, rd) == LW_GUN;
    else if (UAlive(to) && LD.Clip && IsKind(to, LD.Clip)) src = LD.offClipSlide ? RefAt(to, LD.offClipSlide) : nullptr, sure = true;
    else if (HLD.chamberAnim && HLD.chamberTr && HLD.mCan) {  // the nearest free chamber, as the gun picks it
        void* barrels = BarrelsOf(n);
        const Vec3 at = GetPos(CallObj0(H.mCompTransform, round));
        float best = 1e9f;
        for (uint32_t k = 0; barrels && k < il2cpp_array_length(barrels) && k < (uint32_t)kMaxChambers; k++) {
            Il2CppObject *c = ChamberOf(barrels, k), *t = c ? RefAt(c, HLD.chamberTr) : nullptr;
            void* a[1] = {rd};
            if (!UAlive(t) || !BoxedTrue(SafeInvoke(HLD.mCan, c, a, "asking a chamber"))) continue;
            const float d = Dist2(GetPos(t), at);
            if (d < best) best = d, l.chamber = (int)k, src = RefAt(c, HLD.chamberAnim);
        }
        Il2CppObject* hinge = src && AC.hingeOk && AC.mLocked ? HingeOf(GunOf(n)) : nullptr;
        sure = UAlive(hinge) && !CallBool0(AC.mLocked, hinge);
    }
    if (!src) return;
    l.no = no, l.item = n.id, l.def = def, l.at = NowSec(), l.shift = n.magShift;
    for (auto& o : g_handLoads) if (o.item == n.id && o.chamber < 0 && l.chamber < 0) l.shift = o.shift, l.nth = o.nth + 1;
    l.round = il2cpp_gchandle_new(round, false), l.src = il2cpp_gchandle_new(src, false);
    if (sure) HandLoadStart(l, n);
    g_handLoads.push_back(l);
}
static void LoadHandAnswer(uint32_t no, bool yes) {
    for (size_t i = 0; i < g_handLoads.size(); i++) {
        HandLoad& l = g_handLoads[i];
        if (l.no != no) continue;
        NetItem* n = NetById(l.item);
        if (!yes || !n) return HandLoadEnd(i);
        l.yes = true, l.done = NowSec();
        return HandLoadStart(l, *n);
    }
}
static void LoadHandDropped(uint32_t no) {  // the round is out of the hand, and with it the hand came off the grip
    for (auto& l : g_handLoads) if (l.no == no && LoadPlaying(l)) HandOnto(l.hand, RefAt(il2cpp_gchandle_get_target(l.anim), HLD.grab));
}
static int TheirSlot(const HandLoad& l, const NetItem& n) {  // which of their drawings is this round (-1: not there yet)
    if (l.chamber >= 0) return l.chamber;
    const int put = -(int)(int8_t)(n.magShift - l.shift);
    return put >= l.nth ? (int)l.slot + put - l.nth : -1;
}
static bool LoadHandHides(const NetItem& n, size_t i) {
    for (auto& l : g_handLoads) if (l.plays && !l.gives && l.item == n.id && TheirSlot(l, n) == (int)i) return true;
    return false;
}
static void LoadHandFrame(double now) {
    for (size_t i = 0; i < g_handLoads.size();) {
        HandLoad& l = g_handLoads[i];
        NetItem* n = NetById(l.item);
        Il2CppObject *round = il2cpp_gchandle_get_target(l.round), *an = l.anim ? il2cpp_gchandle_get_target(l.anim) : nullptr, *src = il2cpp_gchandle_get_target(l.src);
        bool over = !n || n->mine || !UAlive(n->key) || !src || !UAlive(RefAt(src, HLD.tr)) || now - l.at > 10;
        if (!over && !l.yes) {  // dropped or put away before the answer: nothing goes in with the hand
            Il2CppObject* v = UAlive(round) ? StorableVrb(GetComponent(CallObj0(H.mCompGameObject, round), IT.storableType)) : nullptr;
            over = !UAlive(v) || !UAlive(g_held[l.hand].vrb) || KeyVrb(g_held[l.hand].vrb) != KeyVrb(v);
        }
        if (!over && l.plays) {
            const Pose gun = GoPose(KeyGo(n->key));
            Il2CppObject *d = l.disp ? il2cpp_gchandle_get_target(l.disp) : nullptr, *go = d ? DisplayGo0(d) : nullptr;
            const bool plays = LoadPlaying(l);
            if (plays && go && SafeCall(HLD.mUpdate, an, nullptr, "a round going in, with your hand")) l.rel = PoseRel(gun, ReadPose(CallObj0(U.mGoGetTransform, go)));
            else if (plays) over = true;
            else PutDisplay(l.disp, PoseMul(gun, l.rel));
            if (!plays && l.yes) {  // theirs is seen once it lies where this one does
                const int s = TheirSlot(l, *n);
                bool there = false;
                if (s >= 0 && s < (int)n->mirror.size() && n->mirror[s].on) {
                    const Pose at = MirrorIn(*n, n->mirror[s]);
                    there = Dist2({at.px, at.py, at.pz}, {l.rel.px, l.rel.py, l.rel.pz}) < 0.006f * 0.006f;
                }
                over = l.gives;
                l.gives = there || now - l.done > 0.8;
            }
        } else if (l.yes) over = true;
        if (over) HandLoadEnd(i);
        else i++;
    }
}
static void LoadHandLate() {  // the gun was put somewhere else since
    for (auto& l : g_handLoads) {
        NetItem* n = l.plays ? NetById(l.item) : nullptr;
        if (n && UAlive(n->key)) PutDisplay(l.disp, PoseMul(GoPose(KeyGo(n->key)), l.rel));
    }
}
