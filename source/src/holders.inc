// ==== rounds in clips and speedloaders (66/67) ====
// Only magazines were told round by round (WatchRounds)
static struct {
    bool tried = false, clipOk = false, loaderOk = false;
    Il2CppObject *clipType = nullptr, *loaderType = nullptr;
    size_t offClipHolder = 0, offClipVrb = 0;                                                         // StripperClip
    size_t offSlots = 0, offLoaderVrb = 0, offLock = 0, offLockTo = 0, offSlotHolder = 0;             // RevolverSpeedloader, its RoundSlot
} HL;
static bool HoldersMissing() { return !HL.clipOk || !HL.loaderOk; }  // FeaturesOff

static void ResolveHolders() {
    HL.tried = true;
    if (TEST_SWITCH("HOLDERS_OFF")) return;
    if (Il2CppClass* C = FindClass("Footlong", "StripperClip")) {
        HL.offClipHolder = FieldOff(C, "_roundHolder"), HL.offClipVrb = FieldOff(C, "_virtualRigidbody");
        HL.clipOk = HL.offClipHolder && HL.offClipVrb && (HL.clipType = TypeObj(C));
    }
    Il2CppClass *L = FindClass("Footlong", "RevolverSpeedloader"), *S = L ? NestedIn("Footlong", "RevolverSpeedloader", "RoundSlot") : nullptr;
    if (L && S) {
        HL.offSlots = FieldOff(L, "_roundSlots"), HL.offLoaderVrb = FieldOff(L, "_virtualRigidbody");
        HL.offLock = FieldOff(L, "_lockPosNrm"), HL.offLockTo = FieldOff(L, "_targetLockPosNrm"), HL.offSlotHolder = FieldOff(S, "_roundHolder");
        HL.loaderOk = HL.offSlots && HL.offLoaderVrb && HL.offLock && HL.offLockTo && HL.offSlotHolder && (HL.loaderType = TypeObj(L));
    }
    LOG("rounds in clips: %s, in speedloaders: %s", HL.clipOk ? "told at once" : "missing", HL.loaderOk ? "told at once" : "missing");
}

// 66: whether that clip is this item itself
static bool CarrierIsItem(Il2CppObject* o, size_t off, Il2CppObject* key) {
    static const bool fix = !TEST_SWITCH("CLIPSHOW_OFF");
    Il2CppObject* v = RefAt(o, off);
    if (fix && !v && NA.vrbType) v = GetComponent(CallObj0(H.mCompGameObject, o), NA.vrbType);
    return v == key;
}
// The clip or speedloader this item is (null: neither)
static Il2CppObject* RoundCarrierOf(NetItem& n, bool* loader) {
    if (!HL.tried) ResolveHolders();
    *loader = n.carrier == 2;
    if (!n.carrier) return nullptr;
    if (n.carrier > 0) {
        Il2CppObject* c = n.carrierObj ? il2cpp_gchandle_get_target(n.carrierObj) : nullptr;
        if (UAlive(c)) return c;
        FreeHandle(n.carrierObj);
        n.carrier = -1;
    }
    Il2CppObject* go = !n.lookalike && UAlive(n.key) ? KeyGo(n.key) : nullptr;
    if (!UAlive(go)) return nullptr;
    n.carrier = 0;
    for (int k = 1; k <= 2; k++) {
        if (!(k == 1 ? HL.clipOk : HL.loaderOk)) continue;
        void* arr = GetComponentsDeep(go, k == 1 ? HL.clipType : HL.loaderType);
        for (uint32_t i = 0, c = arr ? il2cpp_array_length(arr) : 0; i < c; i++) {
            Il2CppObject* o = (Il2CppObject*)ArrayAt(arr, i);
            if (!UAlive(o) || !CarrierIsItem(o, k == 1 ? HL.offClipVrb : HL.offLoaderVrb, n.key)) continue;  // one that's in this gun: an item of its own
            n.carrier = (int8_t)k, n.carrierObj = il2cpp_gchandle_new(o, false);
            *loader = k == 2;
            return o;
        }
    }
    return nullptr;
}
static void FreeCarrier(NetItem& n) {
    FreeHandle(n.carrierObj);
    n.carrier = -1;
}
static std::vector<Il2CppObject*> CarrierHolders(NetItem& n, Il2CppObject** loaderOut = nullptr) {
    std::vector<Il2CppObject*> out;
    bool loader = false;
    Il2CppObject* c = RoundCarrierOf(n, &loader);
    if (!c) return out;
    if (!loader) {
        out.push_back(RefAt(c, HL.offClipHolder));
        return out;
    }
    if (loaderOut) *loaderOut = c;
    Il2CppObject* slots = RefAt(c, HL.offSlots);
    for (uint32_t i = 0, k = slots ? il2cpp_array_length(slots) : 0; i < k && i < 16; i++) {
        Il2CppObject* s = (Il2CppObject*)ArrayAt(slots, i);
        out.push_back(s ? RefAt(s, HL.offSlotHolder) : nullptr);
    }
    return out;
}

static NetItem::RoundList ClipShown(NetItem& n, const NetItem::RoundList& told);  // clips.inc: without those your hand has just pushed in
static void ApplyCarrier(NetItem& n) {
    if (!NA.chambersOk || n.mine || n.carried.empty()) return;
    Il2CppObject* loader = nullptr;
    std::vector<Il2CppObject*> hs = CarrierHolders(n, &loader);
    if (loader) *(float*)((char*)loader + HL.offLock) = *(float*)((char*)loader + HL.offLockTo) = 1;
    bool changed = false;
    size_t rounds = 0;
    for (size_t i = 0; i < hs.size() && i < n.carried.size(); i++) {
        rounds += n.carried[i].size();
        if (hs[i]) changed |= WriteHolder(hs[i], loader ? n.carried[i] : ClipShown(n, n.carried[i]));
    }
    static int logs = 0;
    if (changed && LogMore(logs, 40)) LOG("your friend's %s (a %s) has %d round(s) in it now: here too (66/67)", NN(n), loader ? "speedloader" : "clip", (int)rounds);
}

// ==== how a bunch of rounds lies ====
static void FollowBunch(NetItem& n, double now) {
    static const bool off = TEST_SWITCH("BUNCHLINE_OFF");
    if (off || n.lookalike || !NA.throwableType || !NA.offThrowGroup || !NA.offBunchHand || !NA.mBunchAlign || !NA.mBunchRows) return;
    if (n.kind != n.bunchKind) n.bunchKind = n.kind, n.bunchKindAt = now;
    enum { FAN, ROWS } as;
    if (n.kind == NK_LEFT || n.kind == NK_RIGHT) as = FAN, n.bunchHand = n.kind == NK_RIGHT;
    else if (n.kind == NK_BODY || (n.kind == NK_WORLD && now - n.bunchKindAt > 1.0)) as = ROWS;
    else return;
    const uint8_t want = (uint8_t)(as * 2 + n.bunchHand);
    if (want == n.bunchShown && n.madeAt == n.bunchMade) return;
    n.bunchShown = want, n.bunchMade = n.madeAt;
    Il2CppObject* go = KeyGo(n.key);
    Il2CppObject* t = UAlive(go) ? GetComponent(go, NA.throwableType) : nullptr;
    Il2CppObject* group = UAlive(t) ? RefAt(t, NA.offThrowGroup) : nullptr;
    if (!UAlive(group)) return;  // nothing in a bunch
    *(int32_t*)((char*)group + NA.offBunchHand) = n.bunchHand;  // XRHand: 0 left, 1 right
    bool ease = false;
    void* a[1] = {&ease};
    SafeInvoke(NA.mBunchAlign, group, a, "laying a bunch as in a hand");  // also stops one that's still sliding together
    if (as == ROWS) SafeInvoke(NA.mBunchRows, group, nullptr, "lining up a bunch");
    static int logs = 0;
    if (LogMore(logs, 40)) LOG("your friend's bunch with %s is %s: shown so here (99)", NN(n), as == ROWS ? "put away, in rows" : n.bunchHand ? "in their right hand" : "in their left hand");
}
