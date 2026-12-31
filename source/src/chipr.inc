// ==== chip slots ====
// Issue 93
// So a chip in a slot is a shared item already (shareditems.inc: every chip a hand took is)

#include "chipr_rules.h"

static const uint8_t kNmChipr = 44;  // dispatched in shareditems.inc's ReadMessage, before the save's messages
static_assert(kNmChipr > EC_GRID, "that number is one of the shared save's messages");
static const int kChipSlots = 16;  // at most this many slots of one machine
static double g_chipSettle = 3.0;  // s a chip of the level's own has to be in only one of the games before anything is done

static struct {
    bool tried = false, ok = false, upOk = false;
    size_t offSockets = 0, offVendoLocked = 0;                                       // Vendo
    size_t offChip = 0, offPos = 0, offLockedIn = 0, offSockLocked = 0, offAxis = 0, offDist = 0;  // CHIPSocket
    size_t offVrb = 0, offStorable = 0, offBtn = 0, offPress = 0;                    // CHIP; ThumbSwitchModule, its button
    size_t offInterp = 0, offApplied = 0;                                            // CHIPSocket: how far a chip has eased in
    const MethodInfo *mUpdateChips = nullptr, *mInsert = nullptr, *mRemove = nullptr, *mLock = nullptr, *mEnable = nullptr, *mLight = nullptr;
    Il2CppObject *chipType = nullptr, *lightType = nullptr;
    // the ChipR app: its upload panel
    Il2CppObject* appType = nullptr;
    size_t offPanel = 0, offButton = 0, offText = 0, offBars = 0, offRun = 0;
    const MethodInfo *mReload = nullptr, *mSetText = nullptr, *mGetText = nullptr, *mInteractable = nullptr;
} CPR;

struct ChipSaidList {  // what one other game last said about one machine
    uint32_t from = 0;   // which of their games: a restarted one says it all again
    uint32_t level = 0;
    uint8_t player = 0;
    Vec3 pos;
    bool locked = false;
    int n = 0;
    struct Slot { uint32_t id; bool theirs; uint8_t at; } s[kChipSlots];  // at: how far out, in hundredths
};
struct ChipView { bool on = false; uint8_t bars = 0; std::string text; };  // the upload panel
static bool operator==(const ChipView& a, const ChipView& b) { return a.on == b.on && a.bars == b.bars && a.text == b.text; }
struct ChipMachine {
    Vec3 pos;
    std::string sent;          // the list as last said
    std::string sentWho;       // ...without how far each one is out
    double sentAt = -1e9;
    bool lockTold = false;
    uint32_t shut = 0;         // slots locked here only because the host keeps this machine to themselves
    double oddSince[kChipSlots] = {}, triedAt[kChipSlots] = {};
    bool lookTold[kChipSlots] = {}, twin[kChipSlots] = {};
    float shown[kChipSlots] = {};      // where the friend's chip is on its way, and which one that's about
    uint32_t shownId[kChipSlots] = {};
    double shownAt = 0;
    uint32_t gone[kChipSlots] = {};  // the chip whose object went while it sat there
    GcHandle app = 0;          // its ChipR
    double appAt = -1e9, viewAt = -1e9;
    ChipView viewSent;
    bool mirrored = false;     // the panel shows the friend's upload
    double offAt = 0;          // when the upload button goes dim (0: it has)
    Il2CppObject* runWas = nullptr;  // only compared: the panel's own coroutine as mirroring began
};
static struct {
    uint32_t level = 0, peer = 0;
    bool together = false, reload = false;
    std::vector<ChipMachine> m;
    std::vector<ChipSaidList> said;
    struct View { uint32_t level; Vec3 pos; ChipView v; double at; };
    std::vector<View> views;    // the friend's panel, not shown yet
    std::vector<uint32_t> in;   // the shared items in a slot here (ChipInSlot)
    int logs = 0;
} g_ch;

static bool ChipInSlot(uint32_t id) {
    for (uint32_t i : g_ch.in)
        if (i == id) return true;
    return false;
}
static void ChiprUploaded() { g_ch.reload = true; }  // economy.inc: the friend's uploads are in our copy of the save

static void ResolveChipr() {
    CPR.tried = true;
    if (TEST_SWITCH("CHIPR_OFF")) {
        LOG("chip slots: off (CHIPR_OFF)");
        return;
    }
    Il2CppClass *V = FindClass("Footlong", "Vendo"), *S = FindClass("Footlong", "CHIPSocket"), *C = FindClass("Footlong", "CHIP"),
                *Li = FindClass("Footlong", "CHIPSocketLight"), *Be = FindClass("UnityEngine", "Behaviour");
    if (!V || !S || !C || !Be) {
        LOG("chip slots support: missing (a class)");
        return;
    }
    CPR.offSockets = FieldOff(V, "_chipSockets"), CPR.offVendoLocked = FieldOff(V, "_chipSocketLocked");
    CPR.mUpdateChips = FindMethod(V, "UpdateChips", 1);
    CPR.offChip = FieldOff(S, "_currentChip"), CPR.offPos = FieldOff(S, "_posNrm"), CPR.offLockedIn = FieldOff(S, "_lockedIn");
    CPR.offSockLocked = FieldOff(S, "_socketLocked"), CPR.offAxis = FieldOff(S, "_insertionAxis"), CPR.offDist = FieldOff(S, "_insertionDistance");
    CPR.mInsert = FindMethod(S, "InsertChip", 2), CPR.mRemove = FindMethod(S, "RemoveChip", 0), CPR.mLock = FindMethod(S, "set_SocketLocked", 1);
    CPR.offVrb = FieldOff(C, "_virtualRigidbody"), CPR.offStorable = FieldOff(C, "_storable");
    CPR.chipType = TypeObj(C);
    CPR.offInterp = FieldOff(S, "_insertInterp"), CPR.offApplied = FieldOff(S, "_posNrmApplied");
    Il2CppClass* TS = FindClass("Footlong", "ThumbSwitchModule");
    CPR.offBtn = FieldOff(C, "_lockButton"), CPR.offPress = TS ? FieldOff(TS, "pressPosNrm") : 0;
    CPR.mEnable = FindMethod(Be, "set_enabled", 1);
    if (Li) CPR.lightType = TypeObj(Li), CPR.mLight = FindMethod(Li, "UpdateMaterial", 0);
    CPR.ok = CPR.offSockets && CPR.offVendoLocked && CPR.mUpdateChips && CPR.offChip && CPR.offPos && CPR.offLockedIn && CPR.offSockLocked &&
            CPR.offAxis && CPR.offDist && CPR.mInsert && CPR.mRemove && CPR.mLock && CPR.offVrb && CPR.offStorable && CPR.chipType && CPR.mEnable;
    Il2CppClass *A = FindClass("Footlong.VendOS.ChipR", "ChipR"), *P = FindClass("Footlong.VendOS.ChipR", "UploadPanel"),
                *T = FindClass("TMPro", "TMP_Text"), *Se = FindClass("UnityEngine.UI", "Selectable");
    if (A && P && T && Se) {
        CPR.appType = TypeObj(A);
        CPR.offPanel = FieldOff(A, "_uploadPanel"), CPR.offButton = FieldOff(A, "_uploadButton");
        CPR.offText = FieldOff(P, "_uploadingItemText"), CPR.offBars = FieldOff(P, "_loadingBars"), CPR.offRun = FieldOff(P, "_uploadCoroutine");
        CPR.mReload = FindMethod(A, "UpdateSockets", 0);
        CPR.mSetText = FindMethod(T, "set_text", 1), CPR.mGetText = FindMethod(T, "get_text", 0);
        CPR.mInteractable = FindMethod(Se, "set_interactable", 1);
        CPR.upOk = CPR.ok && CPR.appType && CPR.offPanel && CPR.offButton && CPR.offText && CPR.offBars && CPR.offRun && CPR.mReload && CPR.mSetText &&
                  CPR.mGetText && CPR.mInteractable && H.mActiveSelf;
    }
    LOG("chip slots support: %s; ChipR's upload shown to the other: %s; a chip eases in: %s; its button: %s", CPR.ok ? "available" : "missing", CPR.upOk ? "yes" : "no",
        CPR.offInterp && CPR.offApplied ? "yes" : "no", CPR.offBtn && CPR.offPress ? "yes" : "no");
}

// ==== one slot ====

static Il2CppObject* ChipSock(Il2CppObject* vendo, int i, int* n) {
    Il2CppObject* arr = RefAt(vendo, CPR.offSockets);
    *n = arr ? (int)il2cpp_array_length(arr) : 0;
    if (*n > kChipSlots) *n = kChipSlots;
    Il2CppObject* s = i < *n ? (Il2CppObject*)ArrayAt(arr, i) : nullptr;
    return UAlive(s) ? s : nullptr;
}
static float& SockPos(Il2CppObject* so) { return *(float*)((char*)so + CPR.offPos); }
static bool& SockLocked(Il2CppObject* so) { return *(bool*)((char*)so + CPR.offSockLocked); }
static Il2CppObject* SockChip(Il2CppObject* so) {
    Il2CppObject* c = RefAt(so, CPR.offChip);
    return UAlive(c) ? c : nullptr;
}
static Il2CppObject* ChipBody(Il2CppObject* chip) {
    Il2CppObject* v = RefAt(chip, CPR.offVrb);
    if (UAlive(v)) return v;
    Il2CppObject* go = CallObj0(H.mCompGameObject, chip);
    v = UAlive(go) ? GetComponent(go, NA.vrbType) : nullptr;
    return UAlive(v) ? v : nullptr;
}
static ChipHere ReadSlot(Il2CppObject* so) {
    ChipHere c;
    Il2CppObject* chip = SockChip(so);
    if (!chip) return c;
    Il2CppObject* v = ChipBody(chip);
    NetItem* n = v ? NetByKey(v) : nullptr;
    if (!n && v) n = NetByKey(KeyVrb(v));
    c.id = n ? n->id : kChipUnshared;
    c.mine = n && n->mine;
    return c;
}
static void ChipLog(const char* fmt, const char* name, int slot, Vec3 p) {
    if (LogMore(g_ch.logs, 60)) LOG(fmt, name, slot + 1, p.x, p.y, p.z);
}

// The game's own way out of a slot: sound, lights, the apps, and in a level the alarm and the other slots' locks
static void ChipOutByGame(Il2CppObject* so) {
    Il2CppObject *chip = SockChip(so), *v = chip ? ChipBody(chip) : nullptr;
    bool was = SockLocked(so);
    SockLocked(so) = false;  // it's out in the friend's game: a lock that came down here first doesn't keep it
    SafeInvoke(CPR.mRemove, so, nullptr, "taking your friend's chip out of its slot");
    if (was) SockLocked(so) = true;
    if (v) SetVrbKinematic(v, true);  // still the friend's to move
}
// Out without anything the game does when somebody pulls one out: no alarm, no sound
static void ChipOutQuietly(Il2CppObject* vendo, Il2CppObject* so, bool destroy) {
    Il2CppObject *chip = SockChip(so), *v = chip ? ChipBody(chip) : nullptr;
    StoreRef(so, (char*)so + CPR.offChip, nullptr);
    *(bool*)((char*)so + CPR.offLockedIn) = false;
    if (chip && destroy) {
        DestroyLater(CallObj0(H.mCompGameObject, chip));
    } else if (chip) {
        bool on = true;
        void* a[1] = {&on};
        if (UAlive(RefAt(chip, CPR.offStorable))) SafeCall(CPR.mEnable, RefAt(chip, CPR.offStorable), a, "a chip out of its slot");
        if (v) SetVrbKinematic(v, false);
        if (v && !InAHand(v)) {  // a little in front of the slot: the other chip is in it now
            Il2CppObject *t = CallObj0(H.mCompTransform, so), *ct = KeyTransform(v);
            Vec3 ax = *(Vec3*)((char*)so + CPR.offAxis);
            float d = fmaxf(0.12f, fabsf(*(float*)((char*)so + CPR.offDist)) * 1.5f);
            Quat q = GetRot(t);
            Pose out = PoseMul({0, 0, 0, q.x, q.y, q.z, q.w}, {ax.x * d, ax.y * d, ax.z * d, 0, 0, 0, 1});
            Vec3 p = GetPos(ct);
            SetPosRot(ct, {p.x + out.px, p.y + out.py, p.z + out.pz}, GetRot(ct));
        }
    }
    bool removed = false;
    void* a[1] = {&removed};
    SafeCall(CPR.mUpdateChips, vendo, a, "a vending machine looking at its chips");
    Il2CppObject* go = CPR.lightType && CPR.mLight ? VendoGo(vendo) : nullptr;
    void* arr = UAlive(go) ? GetComponentsDeep(go, CPR.lightType) : nullptr;
    for (uint32_t i = 0, n = arr ? il2cpp_array_length(arr) : 0; i < n; i++)
        if (UAlive((Il2CppObject*)ArrayAt(arr, i))) SafeCall(CPR.mLight, ArrayAt(arr, i), nullptr, "a chip slot's light");
}
static bool ChipIn(Il2CppObject* so, NetItem& n, float at) {
    Il2CppObject* go = KeyGo(n.key);
    Il2CppObject* chip = UAlive(go) ? GetComponent(go, CPR.chipType) : nullptr;
    if (!UAlive(chip)) return false;
    // Nullable<float>: with a place, the game puts it there without a hand holding it
    struct { bool has; float v; } where = {true, at};
    void* a[2] = {chip, &where};
    bool was = SockLocked(so);
    SockLocked(so) = false;
    Il2CppObject* tr = CallObj0(H.mCompTransform, chip);
    const Pose before = ReadPose(tr);
    SafeInvoke(CPR.mInsert, so, a, "putting your friend's chip into its slot");
    if (was) SockLocked(so) = true;
    if (SockChip(so) != chip) return false;
    // 108: with a place given, the game puts it there at once; from a hand it eases from where it was while _insertInterp goes to 1
    static const bool ease = !TEST_SWITCH("CHIPEASE_OFF");
    const Pose after = ReadPose(tr);
    if (ease && CPR.offInterp && CPR.offApplied && Dist({before.px, before.py, before.pz}, {after.px, after.py, after.pz}) < 0.4f) {
        *(float*)((char*)so + CPR.offInterp) = 0;
        *(float*)((char*)so + CPR.offApplied) = SockPos(so);
        SetPosRot(tr, {before.px, before.py, before.pz}, {before.qx, before.qy, before.qz, before.qw});
    }
    return true;
}

// 108: the friend takes hold of the level's own chip in a slot: it's shared from then on
static bool ChipAdopt(NetItem& n, Il2CppObject* twin) {
    static const bool off = TEST_SWITCH("CHIPADOPT_OFF");
    if (off || !CPR.ok || !UAlive(twin) || InAHand(twin) || NetByKey(twin)) return false;
    for (auto& v : g_vendos) {
        Il2CppObject* vendo = il2cpp_gchandle_get_target(v.h);
        for (int i = 0, many = 1; UAlive(vendo) && i < many; i++) {
            Il2CppObject* so = ChipSock(vendo, i, &many);
            Il2CppObject *chip = so ? SockChip(so) : nullptr, *body = chip ? ChipBody(chip) : nullptr;
            if (!body || (body != twin && KeyVrb(body) != twin)) continue;
            n.key = twin;
            n.handle = il2cpp_gchandle_new(twin, false);
            n.lookalike = n.following = false;
            n.restored.push_back(il2cpp_gchandle_new(KeyGo(twin), false));
            n.lastReplace = NowSec();
            g_ch.in.push_back(n.id);
            ChipLog("chip slots: your friend took hold of %s in slot %d at (%.1f, %.1f, %.1f): ours is theirs now, where it sits (108)", NN(n), i, v.pos);
            return true;
        }
    }
    return false;
}

// 93: the button on a chip that lets it out of the slot
struct ChipBtn { uint32_t id; uintptr_t key; GcHandle mod; };
static std::vector<ChipBtn> g_chipBtns;
static bool ChipBtnOn() { static const bool off = TEST_SWITCH("CHIPBTN_OFF"); return !off && CPR.offBtn && CPR.offPress; }
static void ChipButtonsFrame() {
    if (!ChipBtnOn()) return;
    auto run = [](GcHandle h, bool on) {
        Il2CppObject* m = il2cpp_gchandle_get_target(h);
        void* a[1] = {&on};
        if (UAlive(m)) SafeCall(CPR.mEnable, m, a, "a chip's button");
    };
    for (size_t i = 0; i < g_chipBtns.size();) {
        ChipBtn& b = g_chipBtns[i];
        NetItem* n = NetById(b.id);
        if (n && !n->mine && (uintptr_t)n->key == b.key) { i++; continue; }
        if (b.mod) run(b.mod, true);  // yours now
        FreeHandle(b.mod);
        g_chipBtns.erase(g_chipBtns.begin() + i);
    }
    for (auto& n : g_net) {
        if (n.mine || n.lookalike || !UAlive(n.key) || (Crowded() && PlainRound(n.key))) continue;
        bool known = false;
        for (auto& b : g_chipBtns) known |= b.id == n.id;
        if (known) continue;
        Il2CppObject* go = KeyGo(n.key);
        Il2CppObject* chip = UAlive(go) ? GetComponent(go, CPR.chipType) : nullptr;
        Il2CppObject* mod = UAlive(chip) ? RefAt(chip, CPR.offBtn) : nullptr;
        g_chipBtns.push_back({n.id, (uintptr_t)n.key, UAlive(mod) ? il2cpp_gchandle_new(mod, false) : 0});  // 0: no chip, not looked at again
        if (UAlive(mod)) run(g_chipBtns.back().mod, false);
    }
}

// ==== what goes to the friend ====

static void ChipHead(Wr& m, uint8_t kind, Vec3 p) {
    m.u8(kNmChipr), m.u32(0), m.u32(0), m.u32(g_netLevel);
    m.u32(g_netLevel), m.u8(kind), m.u8((uint8_t)MyNumber());
    m.f(p.x), m.f(p.y), m.f(p.z);
}
static uint8_t PosByte(float p) { return (uint8_t)(p <= 0 ? 0 : p >= 2 ? 200 : p * 100 + 0.5f); }
static bool AnyLocked(const ChipMachine& cm, Il2CppObject* vendo) {  // by a chip pulled out of it (not by ShutChips)
    bool l = false;
    for (int i = 0, n = 1; i < n; i++)
        if (Il2CppObject* so = ChipSock(vendo, i, &n)) l |= SockLocked(so) && !(cm.shut >> i & 1);
    return l;
}
// Guest: the chips of the Hub's vendos are the host's too while they keep storage and money to themselves
static void ShutChips(ChipMachine& cm, Il2CppObject* vendo) {
    const bool on = VendoGuestOn() && VendoShutForYou();
    if (!on && !cm.shut) return;
    const uint32_t was = cm.shut;
    for (int i = 0, n = 1; i < n; i++) {
        Il2CppObject* so = ChipSock(vendo, i, &n);
        if (!so) continue;
        if (on && !SockLocked(so)) SockLocked(so) = true, cm.shut |= 1u << i;
        else if (!on && (cm.shut >> i & 1)) SockLocked(so) = false;
    }
    if (!on) cm.shut = 0;
    if (!was != !cm.shut) LOG("134: the chip slots of the vendo at (%.1f, %.1f, %.1f) are %s for you", cm.pos.x, cm.pos.y, cm.pos.z, on ? "locked: the host keeps them to themselves" : "open again");
}
// Its slots as they are now, if that's news
static void SayChips(ChipMachine& cm, Il2CppObject* vendo, double now) {
    int n = 0;
    ChipSock(vendo, 0, &n);
    if (!n) return;
    Wr who, all;
    who.u8(AnyLocked(cm, vendo)), who.u8((uint8_t)n);
    all.s = who.s;
    for (int i = 0; i < n; i++) {
        Il2CppObject* so = ChipSock(vendo, i, &n);
        ChipHere c;
        if (so) c = ReadSlot(so);
        who.u32(c.id), who.u8(c.mine);
        all.u32(c.id), all.u8(c.mine), all.u8(c.mine ? PosByte(SockPos(so)) : 0);
    }
    if (all.s == cm.sent || (who.s == cm.sentWho && now - cm.sentAt < 1 / 15.0)) return;
    cm.sent = all.s, cm.sentWho = who.s, cm.sentAt = now;
    Wr m;
    ChipHead(m, 0, cm.pos);
    m.s += all.s;
    MsgSend(m.s);
}

// NM 44 (after the head ReadMessage has read)
static void OnChiprMsg(Rd& r) {
    uint32_t level = r.u32();
    uint8_t kind = r.u8(), player = r.u8();
    Vec3 p;
    p.x = r.f(), p.y = r.f(), p.z = r.f();
    if (r.bad || !SaneF(p.x) || !SaneF(p.y) || !SaneF(p.z)) return;
    if (kind == 1) {
        ChipView v;
        v.on = r.u8() & 1, v.bars = r.u8(), v.text = r.str();
        if (!r.bad && v.text.size() < 2000 && g_ch.views.size() < 64) g_ch.views.push_back({level, p, v, NowSec()});
        return;
    }
    if (kind) return;
    ChipSaidList l;
    l.from = M.inSession, l.level = level, l.player = player = (uint8_t)TheirNumber(), l.pos = p;
    l.locked = r.u8() & 1, l.n = r.u8();
    if (l.n > kChipSlots) return;
    for (int i = 0; i < l.n; i++) l.s[i].id = r.u32(), l.s[i].theirs = r.u8() & 1, l.s[i].at = r.u8();
    if (r.bad) return;
    for (auto& o : g_ch.said)
        if (o.level == level && o.player == player && Dist(o.pos, p) < 0.5f) {
            o = l;
            return;
        }
    if (g_ch.said.size() < 256) g_ch.said.push_back(l);
}

// ==== the friend's word, done here ====

static const ChipSaidList* SaidOf(const ChipMachine& cm) {  // what g_who said about it
    for (auto& l : g_ch.said)
        if (l.level == g_netLevel && l.from == E.peerSession && l.player == TheirNumber() && Dist(l.pos, cm.pos) < 0.5f) return &l;
    return nullptr;
}
// Of several friends the one whose word counts for this slot
static const ChipSaidList* SaidOfSlot(const ChipMachine& cm, int i, const ChipHere& c, int* who) {
    const ChipSaidList* best = nullptr;
    int least = 99;
    NetItem* it = c.id && c.id != kChipUnshared ? NetById(c.id) : nullptr;
    EachFriend([&] {
        const ChipSaidList* l = FriendHere() ? SaidOf(cm) : nullptr;
        if (!l || i >= l->n) return;
        const bool chip = l->s[i].id && l->s[i].id != kChipUnshared && l->s[i].theirs;
        const int rank = (it && !it->mine && it->who == g_who ? 0 : chip ? 10 : l->s[i].id != kChipUnshared ? 20 : 30) + TheirNumber();
        if (rank < least) least = rank, best = l, *who = g_who;
    });
    return best;
}
static void ApplyChips(ChipMachine& cm, Il2CppObject* vendo, double now) {
    static const bool glide = !TEST_SWITCH("CHIPGLIDE_OFF");  // 108; off: set to the friend's word
    const float dt = (float)fmin(fmax(now - cm.shownAt, 0.0), 0.1);
    cm.shownAt = now;
    int n = 0;
    ChipSock(vendo, 0, &n);
    ChipSaid said[kChipSlots];
    const ChipSaidList* word[kChipSlots] = {};
    int whose[kChipSlots];
    for (int i = 0; g_ch.together && i < n && i < kChipSlots; i++) {
        Il2CppObject* so = ChipSock(vendo, i, &n);
        whose[i] = g_who;
        const ChipSaidList* l = word[i] = SaidOfSlot(cm, i, so ? ReadSlot(so) : ChipHere(), &whose[i]);
        if (!l) continue;
        NetItem* it = l->s[i].id && l->s[i].id != kChipUnshared ? NetById(l->s[i].id) : nullptr;
        said[i].known = true, said[i].id = l->s[i].id, said[i].theirs = l->s[i].theirs, said[i].ownedHere = it && it->mine;
    }
    // out first: one that moved from slot to slot comes free before it goes in again
    for (int i = 0; i < n; i++) {
        Il2CppObject* so = ChipSock(vendo, i, &n);
        if (!so) continue;
        ChipHere c = ReadSlot(so);
        said[i].twin = cm.twin[i] = ChipTwin(cm.twin[i], c, said[i]);
        ChipDo what = ChipSlotRule(!word[i] ? IsHost() : c.id == kChipUnshared ? LeadsHere() : MineBefore(whose[i]), c, said[i]);
        if (what != CD_DROP && what != CD_SHARE) cm.oddSince[i] = 0;
        NetItem* it = c.id && c.id != kChipUnshared ? NetById(c.id) : nullptr;
        if (what == CD_OUT) {
            ChipLog("chip slots: your friend took %s out of slot %d at (%.1f, %.1f, %.1f): out here too", it ? NN(*it) : "a chip", i, cm.pos);
            ChipOutByGame(so);
            if (AnyLocked(cm, vendo) && !cm.lockTold) {
                cm.lockTold = true;
                LOG("chip slots: in a level the game locks a machine's other slots once a chip is pulled out: what's left in them stays");
            }
        } else if (what == CD_YIELD) {
            ChipLog("chip slots: both of you put a chip into one slot; %s comes out of slot %d at (%.1f, %.1f, %.1f), the host's stays", it ? NN(*it) : "yours", i, cm.pos);
            ChipOutQuietly(vendo, so, false);
        } else if (what == CD_DROP || what == CD_SHARE) {
            if (!cm.oddSince[i]) cm.oddSince[i] = now;
            if (now - cm.oddSince[i] < (said[i].twin ? 0.1 : g_chipSettle)) continue;  // 0.1: normally the item's own message has it removed already, FindTwin
            cm.oddSince[i] = 0;
            Il2CppObject* chip = SockChip(so);
            if (what == CD_DROP) {
                ChipLog("chip slots: %s in slot %d at (%.1f, %.1f, %.1f) is your friend's now, or the host hasn't got it: gone here", "the level's chip", i, cm.pos);
                ChipOutQuietly(vendo, so, true);
            } else if (Il2CppObject* v = ChipBody(chip)) {
                ChipLog("chip slots: %s in slot %d at (%.1f, %.1f, %.1f) is only here: shared now", "the level's chip", i, cm.pos);
                NetRegister(v, nullptr, "in a chip slot, and your friend hasn't got it");
            }
        }
    }
    for (int i = 0; i < n; i++) {
        Il2CppObject* so = ChipSock(vendo, i, &n);
        if (!so) continue;
        uint32_t want = ChipWanted(said[i]);
        Il2CppObject* chip = SockChip(so);
        const ChipSaidList* l = word[i];
        float at = l ? fminf(l->s[i].at / 100.0f, 0.98f) : 0;  // below 1: only the friend's word takes it out
        if (!chip && want && now - cm.triedAt[i] > 0.5) {
            NetItem* it = NetById(want);
            if (it && it->lookalike && !cm.lookTold[i]) {
                cm.lookTold[i] = true;
                ChipLog("chip slots: your friend's %s is only a look-alike here: slot %d at (%.1f, %.1f, %.1f) stays empty", NN(*it), i, cm.pos);
            }
            if (it && !it->lookalike && UAlive(it->key) && !InAHand(it->key) && !ChipInSlot(want)) {
                if (ChipIn(so, *it, at)) {
                    ChipLog(cm.gone[i] == want ? "chip slots: your friend's %s was made anew here: back in slot %d at (%.1f, %.1f, %.1f)"
                                               : "chip slots: your friend's %s is in slot %d at (%.1f, %.1f, %.1f): here too", NN(*it), i, cm.pos);
                    cm.gone[i] = 0;
                    g_ch.in.push_back(want);
                } else {
                    cm.triedAt[i] = now;
                    static int logs = 0;
                    if (LogMore(logs, 5)) LOG("chip slots: %s didn't go into slot %d here", NN(*it), i + 1);
                }
                continue;
            }
        }
        if (!chip && RefAt(so, CPR.offChip)) {  // its object is gone: destroyed, or the friend's copy was made anew
            ChipOutQuietly(vendo, so, false);
            cm.gone[i] = want;
            continue;
        }
        ChipHere c = ReadSlot(so);
        // where the friend's hand has it on its way in or out (a locked one slides in by itself)
        if (chip && !c.mine && c.id == want && want) {
            if (glide) {
                if (cm.shownId[i] != want) cm.shownId[i] = want, cm.shown[i] = SockPos(so);
                bool there = cm.shown[i] == at;
                cm.shown[i] = ChipGlide(cm.shown[i], at, dt);
                // a chip pushed in and not held, with its button not pressed, slides on in by itself every frame
                Il2CppObject* btn = ChipBtnOn() ? RefAt(chip, CPR.offBtn) : nullptr;
                if (UAlive(btn)) *(float*)((char*)btn + CPR.offPress) = at > 0.005f ? 1.f : 0.f;
                if (!there || btn || fabsf(SockPos(so) - at) > 0.03f) SockPos(so) = cm.shown[i];
            } else if (fabsf(SockPos(so) - at) > 0.03f) SockPos(so) = at;
        } else cm.shownId[i] = 0;
        // ours by now (you took the friend's out of the slot, or they left): still held by the slot
        if (chip && c.mine)
            if (Il2CppObject* v = ChipBody(chip))
                if (!GetVrbKinematic(v)) SetVrbKinematic(v, true);
    }
    // a stolen chip locks what's left, in both games
    bool locked = false;
    if (g_ch.together) EachFriend([&] { const ChipSaidList* l = FriendHere() ? SaidOf(cm) : nullptr; locked |= l && l->locked; });
    if (locked && !AnyLocked(cm, vendo)) {
        cm.shut = 0;  // for good now
        bool on = true;
        void* a[1] = {&on};
        for (int i = 0; i < n; i++)
            if (Il2CppObject* so = ChipSock(vendo, i, &n)) SafeCall(CPR.mLock, so, a, "locking a chip slot");
        *(bool*)((char*)vendo + CPR.offVendoLocked) = true;
        ChipLog("chip slots: %s, all %d slots at (%.1f, %.1f, %.1f): locked here too", "locked in your friend's game", n - 1, cm.pos);
    }
}

// ==== ChipR's upload panel ====

static Il2CppObject* ChiprApp(ChipMachine& cm, Il2CppObject* vendo, double now) {
    Il2CppObject* a = cm.app ? il2cpp_gchandle_get_target(cm.app) : nullptr;
    if (UAlive(a)) return a;
    if (now - cm.appAt < 5.0 || !VendoLookTurn(now)) return nullptr;
    cm.appAt = now;
    FreeHandle(cm.app);
    Il2CppObject* go = VendoGo(vendo);
    void* arr = UAlive(go) ? GetComponentsDeep(go, CPR.appType) : nullptr;
    a = arr && il2cpp_array_length(arr) ? (Il2CppObject*)ArrayAt(arr, 0) : nullptr;
    if (!UAlive(a)) return nullptr;
    cm.app = il2cpp_gchandle_new(a, false);
    return a;
}
static ChipView ReadPanel(Il2CppObject* panel) {
    ChipView v;
    v.on = true;
    Il2CppObject *t = RefAt(panel, CPR.offText), *bars = RefAt(panel, CPR.offBars);
    if (UAlive(t)) v.text = ManagedToUtf8((Il2CppString*)CallObj0(CPR.mGetText, t));
    for (int i = 0, n = 1; bars && i < n; i++) {
        Il2CppObject* b = ListAt(bars, i, &n);
        if (i < n && UAlive(b) && GoActive(b)) v.bars++;
    }
    return v;
}
static void EndMirror(ChipMachine& cm, Il2CppObject* app) {
    if (!cm.mirrored) return;
    cm.mirrored = false;
    Il2CppObject* go = VendoGo(RefAt(app, CPR.offPanel));
    if (UAlive(go)) SetActive(go, false);
    g_ch.reload = true;
}
static void ChipPanelFrame(ChipMachine& cm, Il2CppObject* vendo, double now, bool together, bool reload) {
    Il2CppObject* app = ChiprApp(cm, vendo, now);
    Il2CppObject* panel = RefAt(app, CPR.offPanel);
    Il2CppObject* go = VendoGo(panel);
    if (!UAlive(go)) return;
    Il2CppObject* run = RefAt(panel, CPR.offRun);
    if (cm.mirrored && run && run != cm.runWas) cm.mirrored = false;  // you pressed upload here meanwhile: that's your own now
    if (cm.mirrored && !together) EndMirror(cm, app);
    bool own = !cm.mirrored && run && GoActive(go);
    for (size_t i = 0; i < g_ch.views.size();) {
        auto& w = g_ch.views[i];
        if (w.level != g_netLevel || Dist(w.pos, cm.pos) > 0.5f) {
            i++;
            continue;
        }
        ChipView v = w.v;
        g_ch.views.erase(g_ch.views.begin() + i);
        if (own || !together) continue;
        if (!v.on) {
            EndMirror(cm, app);
            continue;
        }
        if (!cm.mirrored) {
            cm.mirrored = true, cm.runWas = run;
            if (LogMore(g_ch.logs, 60)) LOG("chip slots: your friend uploads what's on the chips: shown on ChipR here too");
            // 93: not at once: dim, it never showed being pressed
            static const bool late = !TEST_SWITCH("CHIPPRESS_OFF");
            cm.offAt = late ? now + 0.25 : now;
        }
        if (!GoActive(go)) SetActive(go, true);
        void* a[1] = {il2cpp_string_new(v.text.c_str())};
        if (UAlive(RefAt(panel, CPR.offText))) SafeCall(CPR.mSetText, RefAt(panel, CPR.offText), a, "ChipR's upload text");
        Il2CppObject* bars = RefAt(panel, CPR.offBars);
        for (int k = 0, n = 1; bars && k < n; k++) {
            Il2CppObject* b = ListAt(bars, k, &n);
            if (k < n && UAlive(b) && GoActive(b) != (k < v.bars)) SetActive(b, k < v.bars);
        }
    }
    if (cm.offAt && (now >= cm.offAt || !cm.mirrored)) {
        cm.offAt = 0;
        bool off = false;
        void* a[1] = {&off};
        if (cm.mirrored && UAlive(RefAt(app, CPR.offButton))) SafeCall(CPR.mInteractable, RefAt(app, CPR.offButton), a, "ChipR's upload button");
    }
    if (together && now - cm.viewAt > 0.1) {
        cm.viewAt = now;
        ChipView v;
        if (own) v = ReadPanel(panel);
        if (!(v == cm.viewSent)) {
            cm.viewSent = v;
            Wr m;
            ChipHead(m, 1, cm.pos);
            m.u8(v.on), m.u8(v.bars), m.str(v.text);
            MsgSend(m.s);
        }
    }
    if (reload && !own && !cm.mirrored) SafeCall(CPR.mReload, app, nullptr, "ChipR reading its chips again");  // only does something while it's the open app
}

static void ForgetChips() {
    for (auto& m : g_ch.m) FreeHandle(m.app);
    g_ch.m.clear();
    g_ch.in.clear();
    g_ch.reload = false;
}

static void ChiprFrame(uint32_t scene) {
    if (!g_cfg.syncEnemies || !NetOn()) return;
    if (!CPR.tried) ResolveChipr();
    if (!CPR.ok) return;
    double now = NowSec();
    ChipButtonsFrame();
    if (g_ch.level != g_netLevel) {  // what the friend said about the new place, being there first, stays
        ForgetChips();
        g_ch.level = g_netLevel;
        for (size_t i = g_ch.said.size(); i-- > 0;)
            if (g_ch.said[i].level != g_netLevel) g_ch.said.erase(g_ch.said.begin() + (long)i);
    }
    for (size_t i = g_ch.views.size(); i-- > 0;)
        if (now - g_ch.views[i].at > 10.0) g_ch.views.erase(g_ch.views.begin() + (long)i);
    bool together = PeerLive() && GroupSession() && g_remote.sceneHash == scene;
    const uint32_t with = together ? SessionsHere() : GroupSession();
    bool anew = g_ch.peer != with;
    // what they said counts only while they're here, and from their present game: SaidOf
    if (anew || (together && !g_ch.together))
        for (auto& m : g_ch.m) m.sent.clear(), m.sentWho.clear(), m.viewSent = ChipView();
    g_ch.peer = with, g_ch.together = together;
    if (g_vendos.empty()) return;
    bool reload = g_ch.reload;
    g_ch.reload = false;
    g_ch.in.clear();
    std::vector<std::pair<ChipMachine*, Il2CppObject*>> here;
    for (auto& v : g_vendos) {
        bool have = false;
        for (auto& m : g_ch.m) have |= Dist(m.pos, v.pos) < 0.5f;
        if (have) continue;
        ChipMachine m;
        m.pos = v.pos;
        g_ch.m.push_back(m);
    }
    for (auto& v : g_vendos) {
        Il2CppObject* o = il2cpp_gchandle_get_target(v.h);
        if (!UAlive(o)) continue;
        for (auto& m : g_ch.m)
            if (Dist(m.pos, v.pos) < 0.5f) {
                here.push_back({&m, o});
                break;
            }
    }
    auto look = [&]() {  // which shared items are in a slot now
        g_ch.in.clear();
        for (auto& h : here)
            for (int i = 0, n = 1; i < n; i++)
                if (Il2CppObject* so = ChipSock(h.second, i, &n)) {
                    ChipHere c = ReadSlot(so);
                    if (c.id && c.id != kChipUnshared) g_ch.in.push_back(c.id);
                }
    };
    look();
    for (auto& h : here) ShutChips(*h.first, h.second), ApplyChips(*h.first, h.second, now);
    look();
    for (auto& h : here) {
        if (together) SayChips(*h.first, h.second, now);
        if (CPR.upOk) ChipPanelFrame(*h.first, h.second, now, together, reload);
    }
}
