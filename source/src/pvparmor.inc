// pvparmor.inc: what players wear protects them from each other
// [V, hdog.py] The game has six
static bool PvpArmorOn() {
    static const bool off = TEST_SWITCH("PVPARMOR_OFF");
    return !off;
}
static const float kPvSoftPoint = 1.5f, kPvSoftEdge = 3.f;
static bool ArmorHard(const PvArmor& a) { return a.need > 0 && a.pass < 0.28f; }  // soft lets 30 % through, hard 25 or less
static struct {
    bool tried = false, hits = false, sums = false;
    size_t worn = 0, need = 0, less = 0, pass = 0, items = 0, count = 0;
    const MethodInfo *mSub = nullptr, *mBlow = nullptr, *mCalc = nullptr;  // PlayerHitbox.GetSubHitbox, Player.MeleeHit, DamageCalculator.CalculateBallisticPlayerDamage
    PvArmor mine[kPvPlaces];
    double at = -1e9;
    bool stopped = false;  // the hit you take just now
} PAR;
static void ArmorResolve() {
    PAR.tried = true;
    Il2CppClass *P = FindClass("Footlong", "Player"), *B = FindClass("Footlong", "PlayerHitbox"), *D = FindClass("Footlong.Content", "PlayerArmorDef"), *C = FindClass("Footlong", "DamageCalculator");
    if (P) PAR.worn = FieldOff(P, "_subhitboxArmor"), PAR.mBlow = FindMethod(P, "MeleeHit", 3);
    if (D) PAR.need = FieldOff(D, "_damagePenetrationThreshold"), PAR.less = FieldOff(D, "_damageReductionAfterPenetration"), PAR.pass = FieldOff(D, "_minimumDamagePassthrough");
    if (B) PAR.mSub = FindMethod(B, "GetSubHitbox", 1);
    if (C) PAR.mCalc = FindMethod(C, "CalculateBallisticPlayerDamage", 3);
    PAR.hits = PAR.mSub && PAR.mBlow, PAR.sums = PAR.mCalc != nullptr;
    LOG("PvP: armour: %s; a blow's place %s, a bullet's sums %s (17)", !PvpArmorOn() ? "as the game has it (PVPARMOR_OFF)" : PAR.worn && PAR.need && PAR.less && PAR.pass ? "what you wear is told" : "can't be read",
        PAR.hits ? "yes" : "no", PAR.sums ? "yes" : "no");
}
// PlayerHitbox/SubHitbox, as set in the game: the head's upper half is its top, below that it's the face before and the back behind
static int ArmorPlace(int part, Vec3 l) {
    if (part < 0 || part > kPvHead) return -1;  // hands have none
    if (part < kPvHead) return l.z >= 0 ? 0 : 1;
    return l.y > 0 ? 2 : l.z >= 0 ? 4 : 3;
}
static bool ArmorSane(const PvArmor& a) { return SaneF(a.need) && SaneF(a.less) && SaneF(a.pass) && a.need >= 0 && a.need <= 1000 && a.less >= 0 && a.less <= 1000 && a.pass >= 0 && a.pass <= 1; }
static void ArmorRead(PvArmor* to) {  // what protects you now
    for (int i = 0; i < kPvPlaces; i++) to[i] = PvArmor();
    Il2CppObject* worn = PvpArmorOn() && PAR.worn && PAR.need && PAR.less && PAR.pass && UAlive(g_netPlayer) ? RefAt(g_netPlayer, PAR.worn) : nullptr;
    if (!worn) return;
    if (!PAR.items) PAR.items = FieldOff(il2cpp_object_get_class(worn), "_entries"), PAR.count = FieldOff(il2cpp_object_get_class(worn), "_count");
    void* items = PAR.items && PAR.count ? (void*)RefAt(worn, PAR.items) : nullptr;
    const int n = items ? *(int32_t*)((char*)worn + PAR.count) : 0;
    for (int i = 0; i < n && i < 32 && i < (int)il2cpp_array_length(items); i++) {
        struct Entry { int32_t hash, next, key, gap; Il2CppObject* def; };  // Dictionary/Entry; next below -1: an empty one
        const Entry& e = ((Entry*)((char*)items + 0x20))[i];
        const int k = e.key == 1 ? 0 : e.key == 2 ? 1 : e.key == 10 ? 2 : e.key == 11 ? 3 : e.key == 12 ? 4 : -1;  // PlayerSubHitbox
        if (e.next < -1 || k < 0 || !UAlive(e.def)) continue;
        PvArmor a;
        a.need = *(float*)((char*)e.def + PAR.need), a.less = *(float*)((char*)e.def + PAR.less), a.pass = *(float*)((char*)e.def + PAR.pass);
        if (ArmorSane(a)) to[k] = a;
    }
}
static void ArmorMine(double now, bool fresh) {
    if (!fresh && now - PAR.at < 0.5) return;
    PAR.at = now;
    PvArmor is[kPvPlaces];
    ArmorRead(is);
    if (!memcmp(is, PAR.mine, sizeof(is))) return;
    memcpy(PAR.mine, is, sizeof(is));
    static int logs = 0;
    if (LogMore(logs, 20)) LOG("PvP: you're protected up to: front %.0f, back %.0f, top of the head %.0f, back of it %.0f, face %.0f (17)", is[0].need, is[1].need, is[2].need, is[3].need, is[4].need);
}
static void ArmorTell(double now) {  // g_who; PvpFrame
    if (!PvpArmorOn()) return;
    if (!PAR.tried) ArmorResolve();
    ArmorMine(now, false);
    if (!PeerLive() || !E.peerSession) return void(PF.armorTo = 0);
    const bool none = !PF.armorTo && [] { for (auto& a : PAR.mine) if (a.need > 0) return false; return true; }();
    if (none || (PF.armorTo == E.peerSession && PF.armorEpoch == M.epoch && !memcmp(PF.armorTold, PAR.mine, sizeof(PAR.mine)))) return;
    PF.armorTo = E.peerSession, PF.armorEpoch = M.epoch, memcpy(PF.armorTold, PAR.mine, sizeof(PAR.mine));
    Wr w;
    w.u8(kNmPvp), w.u8(PVK_ARMOR);
    for (auto& a : PAR.mine) w.f(a.need), w.f(a.less), w.f(a.pass);
    MsgSend(w.s);
}
static void OnArmor(Rd& r) {
    PvArmor is[kPvPlaces];
    for (auto& a : is) {
        a.need = r.f(), a.less = r.f(), a.pass = r.f();
        if (r.bad || !ArmorSane(a)) return;
    }
    memcpy(PF.armor, is, sizeof(is)), PF.armorFrom = M.inSession;
    static int logs = 0;
    if (LogMore(logs, 20)) LOG("PvP: your friend is protected up to: front %.0f, back %.0f, top of the head %.0f, back of it %.0f, face %.0f (17)", is[0].need, is[1].need, is[2].need, is[3].need, is[4].need);
}
static const PvArmor* ArmorAt(int part, Vec3 at) {  // what your friend (g_who) wears there; null: nothing
    if (!PvpArmorOn() || !PF.armorFrom || PF.armorFrom != M.inSession || part < 0 || part > kPvHead || !Alive(g_dog.skelBones[part])) return nullptr;
    const int k = ArmorPlace(part, PvpLocal(part, at));
    return k >= 0 && PF.armor[k].need > 0 ? &PF.armor[k] : nullptr;
}

// ==== bullets ====
static float ArmorSum(const char* hs, int n) {  // what the first n hits are worth without armour: the game's own sums
    alignas(16) char one[0x100];
    memcpy(one, hs, sizeof(one));
    PvArr a;
    memcpy(&a, one, sizeof(a)), a.n = n, memcpy(one, &a, sizeof(a));
    bool no = false;
    void* v[3] = {one, nullptr, &no};
    Il2CppObject* is = PAR.sums ? SafeInvoke(PAR.mCalc, nullptr, v, "what a bullet is worth") : nullptr;
    const float f = is ? *(float*)((char*)is + 0x10) : -1.f;
    return SaneF(f) ? f : -1.f;
}
// CalculateBallisticPlayerDamage: one bullet's worth and what it does to armour, against what the armour stops
static bool ArmorStopsShot(const char* hs, int n, float times, const PvArmor& a, float* more) {
    const float all = ArmorSum(hs, n);
    float set[3];
    memcpy(set, hs + PV.hsSet, 12);
    *more = 0;
    if (all < 0) return false;
    if (n < 2) *more = all - all * times;
    const float one = n < 2 ? all : ArmorSum(hs, 1) / fmaxf(0.01f, set[0]);  // of several only the first counts, without the multiplier
    return a.need > 0 && (one + set[2] < a.need || all * times < a.less);
}
// Where it's stopped: a dent and the thud, no hole and no blood
static void ArmorDent(int part, Vec3 at, Vec3 v, float strong) {
    static int logs = 0;
    if (LogMore(logs, 60)) LOG("PvP: your friend's armour stopped that, part %d (17)", part);
    if (!GoreOn() || !PW.ok || part < 0 || part > kPvHead) return;
    PlayerWound w;
    w.kind = PWK_CLUB, w.part = w.partB = (uint8_t)part, w.r = 0.08f, w.deform = fmaxf(0.1f, fminf(0.5f, strong));
    if (PieceOn("CLOTHAGAIN_OFF")) w.dmg = 0.2f;  // what's worn over it is torn all the same
    w.a = PwSurface(part, PwInto(g_dog.skelBones[part], at)), w.b = w.a;
    GoreGuess(w);
    if (Len2(v) > 9) GoreSound(4, at, fminf(1.f, sqrtf(Len2(v)) / 20.f));
}

// ==== blades: may the game let it in there? ====
typedef void (*TryCutFn)(Il2CppObject*, Il2CppObject*, Vec3, Vec3, Vec3, Vec3, const MethodInfo*);
static TryCutFn orig_TryCut = nullptr;
static Vec3 ArmorPush(Vec3 force, Vec3 ahead) {  // through soft armour: a point needs 1.5 times the push, an edge 3 times
    const float f = VDot(force, ahead);
    const Vec3 side = VAdd(force, ahead, -f);
    return VAdd({side.x / kPvSoftEdge, side.y / kPvSoftEdge, side.z / kPvSoftEdge}, ahead, f / kPvSoftPoint);
}
static bool ArmorLets(Il2CppObject* blade, Il2CppObject* col, Vec3 at, Vec3* force) {
    if (!PvpArmorOn() || !col || !PV.ok || !UAlive(blade) || !UAlive(col)) return true;
    bool lets = true;
    int32_t id = 0;
    EachFriend([&] {
        if (!PF.on || !PF.real || !PF.armorFrom || !lets) return;
        if (!id) id = PvId(col);
        for (int i = 0; i <= kPvHead; i++) {
            if (PF.ids[i] != id) continue;
            const PvArmor* a = ArmorAt(i, at);
            if (!a) return;
            Il2CppObject* tr = CallObj0(H.mCompTransform, blade);
            if (ArmorHard(*a)) lets = false;
            else if (UAlive(tr)) *force = ArmorPush(*force, QRot(GetRot(tr), {0, 0, 1}));
            static int logs = 0;
            if (LogMore(logs, 40)) LOG("PvP: a blade against your friend's armour, part %d: %s (17)", i, lets ? "soft, it takes more of a push" : "hard, it doesn't go in");
            return;
        }
    });
    return lets;
}
static void hk_TryCut(Il2CppObject* self, Il2CppObject* col, Vec3 at, Vec3 normal, Vec3 force, Vec3 v, const MethodInfo* mi) {
    if (ArmorLets(self, col, at, &force)) orig_TryCut(self, col, at, normal, force, v, mi);
}
// A blade the game hasn't let in, but that would count as a stab or a slash all the same (PvpWeaponFrame): through this?
static bool ArmorLetsByHand(int part, Vec3 at, bool stab, float speed) {
    const PvArmor* a = ArmorAt(part, at);
    return !a || (!ArmorHard(*a) && speed >= (stab ? kPvStab * kPvSoftPoint : kPvBlow * kPvSoftEdge));
}

// ==== being hit ====
static bool PvpStopped() { return PV.taking && PAR.stopped; }  // playerwounds.inc
static bool ArmorBlow(Il2CppObject* hb, Vec3 local, void* sum) {  // the game's own way, with the place where it hit
    if (!PvpArmorOn() || !PAR.hits) return false;
    void* l[1] = {&local};
    Il2CppObject* sub = SafeInvoke(PAR.mSub, hb, l, "where a blow hit you");
    void* a[3] = {hb, sum, sub};
    return SafeCall(PAR.mBlow, g_netPlayer, a, "your friend's blow hitting you");
}
