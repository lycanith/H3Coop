// Each is a trigger of its own that Unity calls (OnTriggerEnter), and the rule is in there: how fast, which way
enum { SL_CARRIER, SL_HANDLE, SL_EJECT, SL_KINDS, kCarrierWhat = 25, kHandleWhat, kEjectWhat };
typedef void (*SlapFn)(Il2CppObject*, Il2CppObject*, const MethodInfo*);
struct SlapKind {
    const char *cls, *says, *off;
    bool ok;
    Il2CppObject* type;
    SlapFn orig;
    double at;
};
static SlapKind g_slaps[SL_KINDS] = {{"MagazineCarrierHoldOpenReleaseTrigger", "shell release", "CARRIERSLAP_OFF"},
                                     {"CyclicBoltHandleSlapInteraction", "cocking handle", "HANDLESLAP_OFF"},
                                     {"RevolverEjectorTrigger", "ejector rod", "EJECTSLAP_OFF"}};
static struct { size_t carrier = 0, press = 0, handle = 0, lock = 0, locks = 0, pos = 0, past = 0, going = 0, speed = 0, takes = 0; const MethodInfo* mPress = nullptr; } SLO;
static bool SlapsOn(int k) { return g_slaps[k].ok && g_slaps[k].orig && PieceOn(g_slaps[k].off); }

// The handle's lock, and whether it's locked (the game's BoltHandleLocking.Enabled)
static bool HandleLocked(Il2CppObject* t, Il2CppObject** handle) {
    Il2CppObject* h = *handle = RefAt(t, SLO.handle);
    void* all = UAlive(h) ? RefAt(h, SLO.locks) : nullptr;
    const int i = *(int*)((char*)t + SLO.lock);
    Il2CppObject* l = all && i >= 0 && i < (int)il2cpp_array_length(all) ? (Il2CppObject*)ArrayAt(all, i) : nullptr;
    return l && fabsf(*(float*)((char*)h + SLO.pos)) >= *(float*)((char*)l + SLO.past);
}
// The game's own call on the copy: was it a slap?
static bool SlapTried(int k, Il2CppObject* self, Il2CppObject* other, const MethodInfo* m, Wr& w) {
    char* t = (char*)self;
    SlapFn orig = g_slaps[k].orig;
    if (k == SL_CARRIER) {
        Il2CppObject* c = RefAt(self, SLO.carrier);
        if (!UAlive(c)) return false;
        float &till = *(float*)((char*)c + SLO.press), was = till;
        till = 0;
        orig(self, other, m);
        const bool slap = till > 0;
        till = was;
        return slap;
    }
    if (k == SL_HANDLE) {
        Il2CppObject* h;
        HandleLocked(self, &h);
        if (!UAlive(h)) return false;
        float &pos = *(float*)((char*)h + SLO.pos), was = pos;
        pos = 1;  // 1: locked, whatever this copy's stands at: their game looks whether theirs is
        orig(self, other, m);
        const bool slap = pos == 0;
        pos = was;
        return slap;
    }
    bool &going = *(bool*)(t + SLO.going), was = going;
    float &speed = *(float*)(t + SLO.speed), &takes = *(float*)(t + SLO.takes), speedWas = speed, takesWas = takes;
    going = false;
    orig(self, other, m);
    const bool slap = going;
    w.f(speed), w.f(takes);
    going = was, speed = speedWas, takes = takesWas;
    return slap;
}
static NetItem* SlapGun(int k, Il2CppObject* self, int* nth) {  // the gun in the friend's hand it belongs to, and the how manieth it is there
    if (!NetOn()) return nullptr;
    for (auto& i : g_net) {
        if (!GunInTheirHand(i)) continue;
        void* all = GetComponentsDeep(KeyGo(i.key), g_slaps[k].type);
        for (uint32_t j = 0, n = all ? il2cpp_array_length(all) : 0; j < n && j < 8; j++)
            if ((Il2CppObject*)ArrayAt(all, j) == self) return *nth = (int)j, &i;
    }
    return nullptr;
}
template <int K> static void hk_Slap(Il2CppObject* self, Il2CppObject* other, const MethodInfo* m) {
    int nth = 0;
    NetItem* n = SlapsOn(K) ? SlapGun(K, self, &nth) : nullptr;
    if (!n && TouchLeftOut(self, other, g_slaps[K].says)) return;
    if (!n) return g_slaps[K].orig(self, other, m);
    if (PieceOn("TOUCHTHEIRS_OFF") && TheirsTouches(other)) return;
    Wr w;
    w.u8((uint8_t)nth);
    const bool slap = SlapTried(K, self, other, m, w);
    static int logs = 0;
    if (LogMore(logs, 40)) NLOG("the %s of your friend's %s was touched: %s (120)", g_slaps[K].says, NN(*n), slap ? "slapped, their game is asked" : "too slow, the wrong way, or not by a hand");
    if (!slap || NowSec() - g_slaps[K].at < 0.15) return;
    g_slaps[K].at = NowSec();
    Who who(n->who);
    if (!PartnerAsk(kCarrierWhat + K, *n, w.s)) NLOG("...but their game cannot be asked now (120)");
}
template <int K> static bool SlapDo(NetItem& gun, Rd& in, int, Wr&, uint8_t& why) {  // owner
    const int nth = in.u8();
    const float speed = K == SL_EJECT ? in.f() : 0, takes = K == SL_EJECT ? in.f() : 0;
    void* all = !in.bad && SlapsOn(K) && UAlive(gun.key) ? GetComponentsDeep(KeyGo(gun.key), g_slaps[K].type) : nullptr;
    Il2CppObject* t = all && nth < (int)il2cpp_array_length(all) ? (Il2CppObject*)ArrayAt(all, nth) : nullptr;
    why = PW_PIECE;
    if (!UAlive(t)) return false;
    if (K == SL_CARRIER) {
        Il2CppObject* c = RefAt(t, SLO.carrier);
        if (!UAlive(c)) return false;
        SafeInvoke(SLO.mPress, c, nullptr, "your friend's slap on a shell release");
    } else if (K == SL_HANDLE) {
        Il2CppObject* h;
        if (!HandleLocked(t, &h)) return false;
        *(float*)((char*)h + SLO.pos) = 0;  // what the game's own slap writes
    } else {
        bool& going = *(bool*)((char*)t + SLO.going);
        if (going || !(speed > 0 && speed < 100) || !(takes > 0.001f && takes < 5)) return false;
        *(float*)((char*)t + SLO.speed) = speed, *(float*)((char*)t + SLO.takes) = takes, going = true;
    }
    NLOG("%s: your friend slapped its %s (120)", NN(gun), g_slaps[K].says);
    return true;
}
template <int K> static void SlapAnswer(uint32_t, uint32_t gun, int result, uint8_t, Rd&) {
    NetItem* n = NetById(gun);
    NLOG("the %s of your friend's %s: %s (120)", g_slaps[K].says, n ? NN(*n) : "gun", result == PA_YES ? "slapped" : K == SL_HANDLE ? "it isn't locked back in their game" : "nothing happens in their game");
}
static const int kSlapDo = (PartnerAddWhat({kCarrierWhat, "shell release", "CARRIERSLAP_OFF", SlapDo<SL_CARRIER>, SlapAnswer<SL_CARRIER>}),
                            PartnerAddWhat({kHandleWhat, "cocking handle slapped", "HANDLESLAP_OFF", SlapDo<SL_HANDLE>, SlapAnswer<SL_HANDLE>}),
                            PartnerAddWhat({kEjectWhat, "ejector rod", "EJECTSLAP_OFF", SlapDo<SL_EJECT>, SlapAnswer<SL_EJECT>}));

static void InstallSlaps() {
    static const SlapFn hooks[SL_KINDS] = {hk_Slap<SL_CARRIER>, hk_Slap<SL_HANDLE>, hk_Slap<SL_EJECT>};
    Il2CppClass* T[SL_KINDS];
    for (int k = 0; k < SL_KINDS; k++) T[k] = FindClass("Footlong", g_slaps[k].cls);
    if (Il2CppClass* C = T[SL_CARRIER] ? FieldClass(T[SL_CARRIER], "_carrier") : nullptr) {
        SLO.carrier = FieldOff(T[SL_CARRIER], "_carrier"), SLO.press = FieldOff(C, "_holdOpenReleasePress"), SLO.mPress = FindMethod(C, "PressHoldOpen", 0);  // a BoolTimer: its time comes first
        g_slaps[SL_CARRIER].ok = SLO.carrier && SLO.press && SLO.mPress;
    }
    if (Il2CppClass* H = T[SL_HANDLE] ? FieldClass(T[SL_HANDLE], "_boltHandle") : nullptr) {
        Il2CppClass* L = ElementClass(FieldClass(H, "lockingInteractions"));
        SLO.handle = FieldOff(T[SL_HANDLE], "_boltHandle"), SLO.lock = FieldOff(T[SL_HANDLE], "_lockingInteractionIndex"), SLO.locks = FieldOff(H, "lockingInteractions");
        SLO.pos = FieldOff(H, "posNrm"), SLO.past = L ? FieldOff(L, "lockThresholdNrm") : 0;
        g_slaps[SL_HANDLE].ok = SLO.handle && SLO.lock && SLO.locks && SLO.pos && SLO.past;
    }
    if (Il2CppClass* E_ = T[SL_EJECT]) {
        SLO.going = FieldOff(E_, "ejecting"), SLO.speed = FieldOff(E_, "ejectVel"), SLO.takes = FieldOff(E_, "_ejectTime");
        g_slaps[SL_EJECT].ok = SLO.going && SLO.speed && SLO.takes;
    }
    for (int k = 0; k < SL_KINDS; k++) {
        SlapKind& s = g_slaps[k];
        const MethodInfo* enter = s.ok ? FindMethod(T[k], "OnTriggerEnter", 1) : nullptr;
        s.type = TypeObj(T[k]);
        s.ok = s.ok && s.type && enter && MethodPtr(enter);
        if (s.ok) SwapMethodPtr(enter, (void*)hooks[k], (void**)&s.orig);
        LOG("slapping the %s of your friend's gun, by the game's own rule: %s (120)", s.says, !s.ok ? "missing" : PieceOn(s.off) ? "on" : "switched off");
    }
}
