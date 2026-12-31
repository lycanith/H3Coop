// ==== fists ====
// HandCollider.OnCollisionEnter is the game's punch: it works out how hard your hand hit and hands that to whatever can be hit
static struct {
    bool tried = false, ok = false;
    const MethodInfo *mCol = nullptr, *mContact = nullptr, *mRel = nullptr, *mEst = nullptr;
    size_t offHand = 0, offTimes = 0, offFist = 0, offEst = 0;
    double at[2] = {-1e9, -1e9};
    int sent = 0, got = 0;
    float last = 0, lastSpeed = 0;
} PN;
static void (*orig_HandHit)(Il2CppObject*, Il2CppObject*, const MethodInfo*) = nullptr;
static bool PunchOn() { return PieceOn("PUNCH_OFF"); }
static float PunchStrength(float into, float times, float fist) { return into > 0.5f ? 2.f * (sqrtf(into + 0.5f) - 1.f) * times * fist : 0; }
static const float kPunchCosts = 0.4f;  // health for each of it (a Sosig: 0.2)
static void PunchSeen(int part, Vec3 v, float strong) {  // g_who's drawn body, in this game
    DogHurt(part, v, fminf(1.f, strong / 14.f));
    if (part == kPvHead) HeadKick(v, fminf(1.2f, 0.09f * strong));
}
static void PunchLands(int h, int part, Vec3 at, Vec3 v, float strong) {  // yours, on g_who
    const double now = NowSec();
    PN.last = strong, PN.lastSpeed = sqrtf(Len2(v)), PN.sent++;
    PunchSeen(part, v, strong);
    CorpseHit(part, HrMost({v.x * 0.35f, v.y * 0.35f, v.z * 0.35f}, 3.f));
    if (GoreOn() && PW.ok) {  // without PvP nobody confirms it: the dent goes again after a moment
        PlayerWound w;
        w.kind = PWK_CLUB, w.part = w.partB = (uint8_t)part, w.r = 0.08f, w.deform = fmaxf(0.1f, fminf(0.8f, strong / 20.f));
        w.a = PwSurface(part, PwInto(g_dog.skelBones[part], at)), w.b = w.a;
        GoreGuess(w);
        if (strong > 5) PwSplashNow(at, VNorm({-v.x, -v.y, -v.z}), fminf(1.f, strong / 20.f));
        if (strong > 3) GoreSound(5, at, strong / 20.f);
    }
    if (PV.mBuzz) BuzzHand(h, fminf(1.f, 0.25f + strong / 16.f), 0.06f);
    const Vec3 local = PvpLocal(part, at);
    const int whom = TheirNumber();
    EachFriend([&] {
        if (!PeerLive()) return;
        Wr m;
        m.u8(kNmPvp), m.u8(PVK_PUNCH), m.u8((uint8_t)part), PvV(m, local), PvV(m, v), m.f(strong), m.u8((uint8_t)whom);
        To to(g_who);
        MsgSend(m.s);
    });
    const bool hurts = PvpOn() && strong * kPunchCosts >= 0.3f;
    if (hurts) {
        const float amount = strong * kPunchCosts;
        const PvArmor* worn = ArmorAt(part, at);
        if (!(worn && amount < worn->need)) PvpSendBlow(part, false, at, v, amount);
    }
    static int logs = 0;
    if (LogMore(logs, 60)) LOG("you punched your friend, part %d, at %.1f m/s, strength %.1f: %s (166)", part, PN.lastSpeed, strong, hurts ? "it hurts them" : PvpOn() ? "too weak to hurt" : "PvP is off, it doesn't hurt");
    PN.at[h] = now;
}
static void hk_HandHit(Il2CppObject* self, Il2CppObject* hit, const MethodInfo* mi) {
    if (orig_HandHit) orig_HandHit(self, hit, mi);
    if (!PN.ok || !hit || !PunchOn() || !TouchOn() || !UAlive(self) || !UAlive(g_netPlayer)) return;
    Il2CppObject* col = ((Il2CppObject * (*)(Il2CppObject*, const MethodInfo*))MethodPtr(PN.mCol))(hit, PN.mCol);
    if (!UAlive(col)) return;
    const int32_t id = PvId(col);
    int part = -1, whose = 0;
    EachFriend([&] { for (int i = 0; i <= kPvHead && PF.made && PF.on; i++) if (PF.ids[i] == id) part = i, whose = g_who; });
    if (part < 0) return;
    Who who(whose);
    const int h = *(int*)((char*)self + PN.offHand) & 1;
    if (NowSec() - PN.at[h] < 0.3 ||  // the body swings back against the same fist [R]: that's no second punch
         TouchHolding(h) || InHand(h)) return;
    int first = 0;
    void* a[1] = {&first};
    Il2CppObject *cp = SafeInvoke(PN.mContact, hit, a, "where your fist landed"), *ih = HandOf(g_netPlayer, h), *est = UAlive(ih) ? RefAt(ih, PN.offEst) : nullptr;
    if (!cp || !UAlive(est)) return;
    Vec3 at, n;
    memcpy(&at, (char*)cp + 0x10, 12), memcpy(&n, (char*)cp + 0x1c, 12);  // ContactPoint: m_Point, m_Normal
    const Vec3 rel = ((Vec3(*)(Il2CppObject*, const MethodInfo*))MethodPtr(PN.mRel))(hit, PN.mRel), arm = ((Vec3(*)(Il2CppObject*, const MethodInfo*))MethodPtr(PN.mEst))(est, PN.mEst);
    const float into = fabsf(VDot(n, rel)), own = sqrtf(Len2(arm));
    if (!SaneF(into) || !SaneF(own) || !(into > 0.5f) || !(own > 0.6f)) return;
    const bool fist = BoxedBool(SafeInvoke(PT.mGrip, ih, nullptr, "is it a fist"));
    // as fast as the hand itself at most: walking into somebody with a hand out is no punch, 17
    const float full = PunchStrength(fminf(into, fmaxf(own * 1.25f, 0.6f)), *(float*)((char*)self + PN.offTimes), fist ? *(float*)((char*)self + PN.offFist) : 1.f);
    // : a hand that only moved past them at 2 to 4 m/s counted for as much as half a real punch
    const float strong = PieceOn("PUNCHSWING_OFF") ? full * fmaxf(0, fminf(1.f, (own - 2.5f) / 3.5f)) : full;
    if (!(strong > 0.4f)) return;
    const Vec3 mid = PvpAxis(part, at), way = VNorm(VAdd(VNorm(arm), VNorm(Minus(mid, at)), 0.5f));
    PunchLands(h, part, at, {way.x * into, way.y * into, way.z * into}, fminf(strong, 30.f));
}
static void OnPunched(Rd& r) {  // from g_who
    const int part = r.u8();
    const Vec3 l = PvV(r), v = PvV(r);
    const float strong = r.f();
    const int whom = r.u8();
    if (r.bad || part > kPvHead || !PvSane(l, 1.f) || !PvSane(v, 61.f) || !(strong > 0 && strong <= 31.f) || !PunchOn()) return;
    PN.got++;
    if (whom != MyNumber()) {
        const int slot = SlotOf(whom);
        if (slot <= 0 || slot >= kMaxPlayers || slot == g_who) return;
        Who who(slot);
        if (PvpSeen()) PunchSeen(part, v, strong);
        return;
    }
    static double felt = -1e9;
    static int logs = 0;
    if (LogMore(logs, 60)) LOG("your friend punched you, part %d, strength %.1f (166)", part, strong);
    if (NowSec() - felt < 0.08) return;
    felt = NowSec();
    for (int h = 0; h < 2; h++) BuzzHand(h, fminf(1.f, 0.3f + strong / 14.f), 0.1f);
}
static void PunchFrame() {
    if (PN.tried || !HB.tried || !PV.tried || !PV.ok || !PT.ok) return;
    PN.tried = true;
    Il2CppClass *C = FindClass("Footlong", "HandCollider"), *Hit = FindClass("UnityEngine", "Collision"), *VE = FindClass("Footlong", "VelocityEstimator"), *IH = FindClass("Footlong", "InteractionHand");
    if (Hit) PN.mCol = FindMethod(Hit, "get_collider", 0), PN.mContact = FindMethod(Hit, "GetContact", 1), PN.mRel = FindMethod(Hit, "get_relativeVelocity", 0);
    if (VE) PN.mEst = FindMethod(VE, "GetVelocityEstimate", 0);
    if (IH) PN.offEst = FieldOff(IH, "velocityEstimator");
    if (C) PN.offHand = FieldOff(C, "hand"), PN.offTimes = FieldOff(C, "punchDamageMultiplier"), PN.offFist = FieldOff(C, "punchFistDamageMultiplier");
    const MethodInfo* m = C ? FindMethod(C, "OnCollisionEnter", 1) : nullptr;
    PN.ok = m && MethodPtr(m) && PN.mContact && PN.offHand && PN.offTimes && PN.offFist && PN.offEst && PT.mGrip && PV.mId;
    for (const MethodInfo* x : {PN.mCol, PN.mRel, PN.mEst}) PN.ok &= x && MethodPtr(x);
    if (PN.ok) SwapMethodPtr(m, (void*)hk_HandHit, (void**)&orig_HandHit);
    LOG("your fists hit your friends as they hit a Sosig: %s (166)", !PN.ok ? "something missing" : PunchOn() ? "available" : "switched off");
}
