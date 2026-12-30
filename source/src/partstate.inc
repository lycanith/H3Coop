// ==== how every moving part of a gun stands, the same for both ====
// The moving parts (H3K2) are only looks: transforms
// STATE, from the owner

static bool PuppetHere(int hand, uint32_t gun) {  // this hand of yours is a puppet on that gun: their game does it all
    uint32_t g = gun;
    return PuppetOn() && MyPuppet(hand, &g) && g == gun;
}

enum { SK_SELECTOR = 1, SK_SAFETY, SK_DOOR, SK_HAMMER, SK_BARREL, SK_ROLLING, SK_LINEAR, SK_STOCK = 8, SK_FOLD, SK_SIGHT, SK_TANGENT, SK_COVER, SK_PRISM, SK_WHEEL, SK_REVOLVER, SK_PUMP, SK_STOCKLOCK, SK_MAX };
enum { SO_OPEN = 1 };
struct StateKind {            // where the game keeps it
    const char* name = nullptr;
    Il2CppObject* type = nullptr;       // a script of its own (else a part of the gun: StateLook)
    size_t via[3] = {}, off[3] = {};    // the numbers; via: in an object it holds
    bool whole[3] = {};                 // an int
    float most = 1000;                  // what's above says nothing more: a pump goes on past 1 as it's worked
    size_t open = 0, still = 0;         // a bool "it's open"; a speed that's put to 0
    bool shut = false;                  // that bool says "it's shut"
    size_t stillVia = 0;
    bool draws = false;                 // shown from here, not from H3K2
    const MethodInfo *draw = nullptr, *full = nullptr;
    size_t drawn[3] = {};               // the Transforms it moves
    bool ok = false;
};
static struct {
    bool tried = false, ok = false;
    StateKind k[SK_MAX];
    size_t gHammers = 0, hMany = 0, hFrom = 0;       // BreachLoadingFirearm.hammers, HammerCollection._multiHammers, Hammer._droppedFromPosNrm
    size_t gDoor = 0, gRolling = 0, gLinear = 0;
    const MethodInfo *mBarrelIs = nullptr, *mBarrelOff = nullptr;  // DerringerLinearBarrel: are the barrels a body of their own
    Il2CppObject* selfType = nullptr;                // SelfLoadingFirearm (it has the selectors)
    struct { Il2CppObject* type = nullptr; size_t gun = 0, index = 0; } drives[2];  // scripts that work a selector by themselves (SelectorDriven)
    const MethodInfo *mDirect = nullptr, *mTarget = nullptr, *mClick = nullptr;                         // FCGSelector
    const MethodInfo *mAngle = nullptr, *mPos = nullptr, *mNotch = nullptr;                             // FCGLeverSelectorInteraction
    size_t lRef = 0, lAxis = 0, lRange = 0, lEnd = 0, lTr = 0, lScale = 0, lTip = 0;  // lTip: which point of the hand, left; right is the next one
    const MethodInfo* mTip = nullptr;  // InteractionHand.ControllerRefTransform
    bool lever = false;
    size_t dAxis = 0, dRange = 0, dEject = 0, dLatch = 0;                                               // Trapdoor
    size_t rCocked = 0;                              // Revolver.singleActionHammerPosition
    size_t handSide = 0;
} PST;
static bool StateOn() {
    static int off = -1;
    if (off < 0) off = TEST_SWITCH("PARTSTATE_OFF");
    return !off && PST.ok;
}
static bool HandShown() { static const bool off = TEST_SWITCH("HANDSHOWN_OFF"); return !off; }
static bool LeverHand() { static const bool off = TEST_SWITCH("LEVERHAND_OFF"); return !off && PST.lever; }
static bool BarrelPushOn() { static const bool off = TEST_SWITCH("BARRELPUSH_OFF"); return !off; }
static bool BarrelDriven() { return BarrelPushOn() && SF2.ok; }

static void StateResolve() {
    if (PST.tried) return;
    PST.tried = true;
    ResolveHeld(), ResolveShare();  // the force on a barrel
    SafetyOn(), DoorOn();
    std::string gone;
    auto field = [&](Il2CppClass* c, const char* f) { size_t o = c ? FieldOff(c, f) : 0; if (!o) gone += std::string(gone.empty() ? "" : ", ") + f; return o; };
    Il2CppClass *V = FindClass("Footlong", "VerletIntegrator"), *G = FindClass("Footlong", "BreachLoadingFirearm");
    const size_t vPos = field(V, "position"), vVel = field(V, "velocity");
    auto mod = [](const char* n) { return FindClass("Footlong.FirearmModules", n); };
    if (SF.ok) {
        StateKind& k = PST.k[SK_SELECTOR];
        Il2CppClass *Gs = FindClass("Footlong", "SelfLoadingFirearm"), *F = Gs ? FieldClass(Gs, "fireControlGroup") : nullptr, *A = F ? FieldClass(F, "selectors") : nullptr, *S = A ? ElementClass(FieldClass(A, "selectors")) : nullptr;
        if (Gs) PST.selfType = TypeObj(Gs);
        k.name = "selector", k.off[0] = field(S, "posNrm"), k.off[1] = field(S, "targetPosNrm"), k.draws = true;
        if (S) k.draw = FindMethod(S, "UpdateAnimation", 0), PST.mDirect = FindMethod(S, "SetPositionDirect", 1), PST.mTarget = FindMethod(S, "SetTargetPosition", 3), PST.mClick = FindMethod(S, "PlaySound", 1);
        k.ok = PST.selfType && k.off[0] && k.off[1] && k.draw;
        auto drive = [](int i, Il2CppClass* C, size_t gun, size_t index) { PST.drives[i].gun = gun, PST.drives[i].index = index, PST.drives[i].type = C && gun && index ? TypeObj(C) : nullptr; };
        if (Il2CppClass* D = FindClass("Footlong", "SPASActionLock")) drive(0, D, field(D, "_firearm"), field(D, "_selectorIndex"));
        if (Il2CppClass* D = FindClass("Footlong", "FCGGripSafety")) drive(1, D, field(D, "firearm"), field(D, "selectorIndex"));
        if (Il2CppClass* L = FindClass("Footlong", "FCGLeverSelectorInteraction")) {
            PST.lRef = field(L, "_referenceSpaceTransform"), PST.lAxis = field(L, "_selectorAxis"), PST.lRange = field(L, "_selectorPositionRange"), PST.lEnd = field(L, "_selectorPoint"), PST.lTr = field(L, "_selectorTransform"), PST.lScale = field(L, "_movementScale"), PST.lTip = field(L, "_referencePointLeft");
            if (Il2CppClass* H = FindClass("Footlong", "InteractionHand")) PST.mTip = FindMethod(H, "ControllerRefTransform", 1);
            LOG("a safety lever for the hand (AK): how far it goes with your hand %s, which point of the hand %s (120)", PST.lScale ? "by the game's own number" : "MISSING", PST.lTip && PST.mTip ? "by the game's own" : "MISSING");
            PST.mAngle = FindMethod(L, "PositionFromIndex", 1), PST.mPos = FindMethod(L, "PosNrmFromAngle", 1), PST.mNotch = FindMethod(L, "ProcessPosNrm", 1);
            PST.lever = SF.lever && k.ok && PST.lRef && PST.lAxis && PST.lRange && PST.lEnd && PST.lTr && PST.mAngle && PST.mPos && PST.mNotch && PST.mDirect && PST.mTarget;
        }
    }
    if (Il2CppClass* S = mod("Safety")) {
        StateKind& k = PST.k[SK_SAFETY];
        k.name = "safety", k.off[0] = field(S, "_pos"), k.off[1] = field(S, "_targetPos"), k.ok = SF.simple && k.off[0] && k.off[1];
    }
    if (Il2CppClass* D = mod("Trapdoor")) {
        StateKind& k = PST.k[SK_DOOR];
        k.name = "trapdoor", k.via[0] = field(D, "trapdoorIntegrator"), k.off[0] = vPos, k.off[1] = field(D, "<leverPos>k__BackingField"), k.off[2] = field(D, "ejectorPos");
        k.open = field(D, "trapdoorOpen"), k.stillVia = k.via[0], k.still = vVel, k.draws = true, k.draw = FindMethod(D, "UpdateTransforms", 0), k.full = FindMethod(D, "IsFullyOpen", 0);
        k.drawn[0] = field(D, "trapdoorTransform"), k.drawn[1] = field(D, "ejectorTransform"), k.drawn[2] = field(D, "leverTransform");
        PST.dAxis = field(D, "trapdoorMotionAxis"), PST.dRange = field(D, "trapdoorAngleRange"), PST.dEject = field(D, "trapdoorEjectPosNrm"), PST.dLatch = field(D, "trapdoorLeverReleasePosNrm");
        PST.gDoor = field(G, "trapdoor");
        k.ok = PST.gDoor && k.via[0] && vPos && vVel && k.off[1] && k.off[2] && k.open && k.draw && k.full && k.drawn[0] && k.drawn[1] && k.drawn[2] && PST.dAxis && PST.dRange && PST.dEject && PST.dLatch;
    }
    if (Il2CppClass* B = mod("RollingBlock")) {
        StateKind& k = PST.k[SK_ROLLING];
        k.name = "rolling block", k.off[0] = field(B, "<PositionNrm>k__BackingField"), k.off[1] = field(B, "oldPositionNrm"), k.off[2] = field(B, "ejectorPosNrm"), k.open = field(B, "open");
        k.draws = true, k.draw = FindMethod(B, "UpdateTransforms", 0), k.full = FindMethod(B, "IsFullyOpen", 0), k.drawn[0] = field(B, "transform"), k.drawn[1] = field(B, "ejectorTransform");
        PST.gRolling = field(G, "rollingBlock");
        k.ok = PST.gRolling && k.off[0] && k.off[1] && k.off[2] && k.open && k.draw && k.full && k.drawn[0] && k.drawn[1];
    }
    if (Il2CppClass* L = mod("DerringerLinearBarrel")) {  // barrels that slide forward: the Sharps Pepperbox
        StateKind& k = PST.k[SK_LINEAR];
        k.name = "sliding barrels", k.off[0] = field(L, "<ReleaseLeverPosition>k__BackingField"), k.open = field(L, "<Locked>k__BackingField"), k.shut = true, k.full = FindMethod(L, "IsFullyOpen", 0);
        PST.gLinear = field(G, "derringerLinearBarrel");
        PST.mBarrelIs = FindMethod(L, "get_BarrelPhysicsEnabled", 0), PST.mBarrelOff = FindMethod(L, "BarrelDisablePhysics", 0);
        k.ok = PieceOn("LINEAROPEN_OFF") && PST.gLinear && k.off[0] && k.open && k.full;
    }
    if (Il2CppClass* H1 = mod("Hammer")) {
        StateKind& k = PST.k[SK_HAMMER];
        Il2CppClass* C = mod("HammerCollection");
        k.name = "hammer", k.off[0] = field(H1, "_posNrm"), PST.hFrom = field(H1, "_droppedFromPosNrm"), PST.gHammers = field(G, "hammers"), PST.hMany = field(C, "_multiHammers");
        k.ok = k.off[0] && PST.hFrom && PST.gHammers && PST.hMany && TD.one;
    }
    auto script = [&](int kind, const char* name, const char* cls, const char* a, const char* b, const char* c) {
        Il2CppClass* C = FindClass("Footlong", cls);
        StateKind& k = PST.k[kind];
        k.name = name;
        if (!C) { gone += std::string(gone.empty() ? "" : ", ") + cls; return; }
        k.type = TypeObj(C);
        const char* f[3] = {a, b, c};
        k.ok = true;
        for (int i = 0; i < 3; i++) if (f[i]) k.off[i] = field(C, f[i]), k.ok &= k.off[i] != 0;
    };
    script(SK_STOCK, "sliding stock", "AdjustableStock", "_stockPos", nullptr, nullptr);
    script(SK_FOLD, "folding stock", "FoldingStock", "_stockSim", "_targetStockPos", nullptr);
    script(SK_SIGHT, "folding sight", "FoldingSight", "foldedPosNrm", "targetFoldedPosNrm", nullptr);
    script(SK_TANGENT, "tangent sight", "TangentSight", "pos", "targetIndex", "curIndex");
    script(SK_COVER, "dust cover", "DustCover", "posNrm", nullptr, nullptr);
    script(SK_PRISM, "scope's lever", "ScopeRotatingPrismLever", "posNrm", nullptr, nullptr);     // their own Update sets the scope by it, once
    script(SK_WHEEL, "scope's ring", "ScopeMagnificationWheel", "posNrm", nullptr, nullptr);
    script(SK_REVOLVER, "revolver's hammer", "Revolver", "hammerPosNrm", nullptr, nullptr);       // only when it's taken over: StateTaken
    if (Il2CppClass* C = FindClass("Footlong", "Revolver")) PST.rCocked = field(C, "singleActionHammerPosition");
    PST.k[SK_REVOLVER].ok &= PST.rCocked != 0;
    if (!TEST_SWITCH("NEWPARTS_OFF")) {  // 147: their own scripts move all that goes with them, from these numbers
        script(SK_PUMP, "pump switch", "SPASPumpHandle", "_posNrm", "_targetPosNrm", nullptr);
        script(SK_STOCKLOCK, "stock's lock", "ARStockFrictionLock", "_posNrm", "_targetPosNrm", nullptr);
        PST.k[SK_PUMP].most = 1;
    }
    StateKind& f = PST.k[SK_FOLD];
    f.via[0] = f.stillVia = f.off[0], f.off[0] = vPos, f.still = vVel, f.ok = f.ok && vPos && vVel;
    PST.k[SK_TANGENT].whole[1] = PST.k[SK_TANGENT].whole[2] = true;
    if (Il2CppClass* C = FindClass("Footlong", "DustCover")) PST.k[SK_COVER].still = field(C, "velNrm");
    if (Il2CppClass* H1 = FindClass("Footlong", "InteractionHand")) PST.handSide = FieldOff(H1, "xrHand");
    std::string on;
    for (auto& k : PST.k) if (k.ok) PST.ok = true, on += std::string(on.empty() ? "" : ", ") + k.name;
    LOG("how the parts of a gun stand, told to the friend: %s%s%s (120)", !PST.ok ? "nothing" : on.c_str(), gone.empty() ? "" : "; missing: ", gone.c_str());
    LOG("your hand on the safety lever of the friend's gun: %s; on their open barrel: %s (120)", LeverHand() ? "it follows your hand" : "a step a grab",
        BarrelDriven() ? "turned by your hand's force" : "only shut");
}

// ==== the parts of an item ====

struct StateAt { double t; float v[3]; uint8_t flags; };
struct StatePart {
    uint8_t kind = 0, index = 0;
    GcHandle part = 0, on = 0;     // the script or module; the Unity object it lives with
    StateAt said = {};             // owner: told last
    static const int kKept = 10;
    StateAt at[kKept];             // friend: heard, by the owner's clock
    int n = 0;
    float shown[3] = {}, base = 0; // friend: put onto the copy last; where it was when the copy was first looked at
    uint8_t shownFlags = 0;
    double shownAt = -1e9;
    bool led = false;  // led: shown as your hand had it, a frame ago
};
struct StateItem {
    GcHandle key = 0;
    double lookAt = -1e9;
    bool looked = false, was = false;  // was: the friend's, a frame ago
    std::vector<StatePart> parts;
    double sentAt = -1e9, changedAt = -1e9;
    uint32_t epoch = 0, seq = 0;
};
static std::unordered_map<uint32_t, StateItem> g_state;
static uint32_t g_stateLevel = 0;
static int g_stateGot = 0;
static std::vector<std::pair<GcHandle, bool>> g_stateOpen;  // copies shown open just now: the gun, fully or not (handles are g_state's)

static void StateFree(StateItem& s) {
    for (auto& p : s.parts) FreeHandle(p.part), FreeHandle(p.on);
    FreeHandle(s.key);
}
static void StateForget() {
    for (auto& s : g_state) StateFree(s.second);
    g_state.clear(), g_stateOpen.clear();
}
static StatePart& StatePartOf(StateItem& s, uint8_t kind, uint8_t index) {
    for (auto& p : s.parts) if (p.kind == kind && p.index == index) return p;
    s.parts.emplace_back();
    s.parts.back().kind = kind, s.parts.back().index = index;
    return s.parts.back();
}
static Il2CppObject* StateObj(const StatePart& p) {
    return p.part && p.on && UAlive(il2cpp_gchandle_get_target(p.on)) ? il2cpp_gchandle_get_target(p.part) : nullptr;
}
// The SPAS's action lock and the 1911s' grip safety are selectors too
static bool SelectorDriven(Il2CppObject* go, Il2CppObject* gun, int index) {
    static const bool off = TEST_SWITCH("DRIVENSEL_OFF");
    for (auto& d : PST.drives) {
        void* a = d.type && !off ? GetComponentsDeep(go, d.type) : nullptr;
        for (uint32_t i = 0, c = a ? il2cpp_array_length(a) : 0; i < c; i++) {
            Il2CppObject* o = (Il2CppObject*)ArrayAt(a, i);
            if (UAlive(o) && RefAt(o, d.gun) == gun && *(int*)((char*)o + d.index) == index) return true;
        }
    }
    return false;
}
// Which parts an item has
static bool StateLook(NetItem& n, StateItem& s, double now) {
    s.lookAt = now, s.looked = true;
    for (auto& p : s.parts) FreeHandle(p.part), FreeHandle(p.on), p.part = p.on = 0;
    FreeHandle(s.key);
    s.key = il2cpp_gchandle_new(n.key, false);
    Il2CppObject* go = KeyGo(n.key);
    if (!UAlive(go) || IsRoundGo(go)) return false;
    auto add = [&](int kind, int index, Il2CppObject* o, Il2CppObject* on) {
        if (!o || !PST.k[kind].ok || index > 7) return;
        for (int i = 0; i < 3; i++) if (PST.k[kind].via[i] && !RefAt(o, PST.k[kind].via[i])) return;
        StatePart& p = StatePartOf(s, (uint8_t)kind, (uint8_t)index);
        p.part = il2cpp_gchandle_new(o, false), p.on = il2cpp_gchandle_new(on, false);
        p.shownAt = -1e9, p.led = false;
        const float is = PST.k[kind].whole[0] || PST.k[kind].via[0] ? 0 : FloatAt(o, PST.k[kind].off[0]);
        p.base = std::isfinite(is) ? is : 0;
    };
    auto first = [&](Il2CppObject* type) -> Il2CppObject* {
        void* a = type ? GetComponentsDeep(go, type) : nullptr;
        Il2CppObject* o = a && il2cpp_array_length(a) ? (Il2CppObject*)ArrayAt(a, 0) : nullptr;
        return UAlive(o) ? o : nullptr;
    };
    if (PST.k[SK_SELECTOR].ok) {
        Il2CppObject *g = first(PST.selfType), *f = g ? RefAt(g, SF.gFcg) : nullptr, *set = f ? RefAt(f, SF.fSet) : nullptr;
        void* all = set ? RefAt(set, SF.setAll) : nullptr;
        for (uint32_t i = 0, c = all ? il2cpp_array_length(all) : 0; i < c && i < 4; i++) {
            static int logs = 0;
            if (!SelectorDriven(go, g, (int)i)) add(SK_SELECTOR, (int)i, (Il2CppObject*)ArrayAt(all, i), g);
            else if (LogMore(logs, 20)) NLOG("%s: the gun works its selector %u by itself: left to it (120)", NN(n), i);
        }
    }
    Il2CppObject* breech = first(AC.gunType);
    if (Il2CppObject* g = breech) {
        const int type = AC.offType ? *(int*)((char*)g + AC.offType) : -1;
        if (type == BT_TRAPDOOR && PST.gDoor) add(SK_DOOR, 0, RefAt(g, PST.gDoor), g);
        if (type == BT_ROLLING && PST.gRolling) add(SK_ROLLING, 0, RefAt(g, PST.gRolling), g);
        if (type == BT_LINEAR && PST.gLinear) add(SK_LINEAR, 0, RefAt(g, PST.gLinear), g);
        if (Il2CppObject* hs = PST.k[SK_HAMMER].ok ? RefAt(g, PST.gHammers) : nullptr) {
            void* many = RefAt(hs, PST.hMany);
            const uint32_t c = many ? il2cpp_array_length(many) : 0;
            if (!c) add(SK_HAMMER, 0, RefAt(hs, TD.one), g);
            for (uint32_t i = 0; i < c && i < 4; i++) add(SK_HAMMER, (int)i, (Il2CppObject*)ArrayAt(many, i), g);
        }
    }
    for (int i = 0; i < 2 && PST.k[SK_SAFETY].ok; i++) {
        Il2CppObject* g = SF.gun[i] == AC.gunType ? breech : first(SF.gun[i]);
        if (g && BoolAt(g, SF.gHas[i])) add(SK_SAFETY, 0, RefAt(g, SF.gSafety[i]), g);
    }
    for (int k = SK_STOCK; k < SK_MAX; k++) {
        void* a = PST.k[k].ok ? GetComponentsDeep(go, PST.k[k].type) : nullptr;
        int index = 0;
        for (uint32_t i = 0, c = a ? il2cpp_array_length(a) : 0; i < c && index < 4; i++) {
            Il2CppObject* o = (Il2CppObject*)ArrayAt(a, i);
            if (UAlive(o) && NetItemAt(CallObj0(H.mCompTransform, o)) == &n) add(k, index++, o, o);  // a sight on a scope that's an item itself is that one's
        }
    }
    static int logs = 0;
    std::string l;
    for (auto& p : s.parts) if (p.part) l += std::string(l.empty() ? "" : ", ") + PST.k[p.kind].name;
    if (!l.empty() && LogMore(logs, 40)) NLOG("%s: the same for both from now on: %s (120)", NN(n), l.c_str());
    return true;
}
static char* StateSlot(Il2CppObject* o, const StateKind& k, int i) {
    if (!k.off[i]) return nullptr;
    Il2CppObject* b = k.via[i] ? RefAt(o, k.via[i]) : o;
    return b ? (char*)b + k.off[i] : nullptr;
}
static StateAt StateRead(Il2CppObject* o, const StateKind& k) {
    StateAt s = {};
    for (int i = 0; i < 3; i++) {
        char* p = StateSlot(o, k, i);
        const float v = !p ? 0 : k.whole[i] ? (float)*(int*)p : *(float*)p;
        s.v[i] = !std::isfinite(v) || fabsf(v) >= 1000 ? 0 : v > k.most ? k.most : v;
    }
    if (k.open && *(bool*)((char*)o + k.open) != k.shut) s.flags = SO_OPEN;
    return s;
}
static bool StateDiffers(const StateAt& a, const StateAt& b, float by = 0.002f);
static uint32_t g_stateItem = 0;  // whose part is written just now (for the log)
static void StateWrite(Il2CppObject* o, const StateKind& k, const StateAt& s) {
    const StateAt was = StateRead(o, k);
    static int logs = 0;
    if (StateDiffers(was, s, 0.25f) && LogMore(logs, 60)) NLOG("a gun's %s was set in one jump here, as the friend has it: %.2f %.2f to %.2f %.2f (%s) (11)", k.name ? k.name : "part", was.v[0], was.v[1], s.v[0], s.v[1], NetById(g_stateItem) ? NN(*NetById(g_stateItem)) : "?");
    for (int i = 0; i < 3; i++) {
        char* p = StateSlot(o, k, i);
        if (p && k.whole[i]) *(int*)p = (int)lroundf(s.v[i]);
        else if (p) *(float*)p = s.v[i];
    }
    if (k.open) *(bool*)((char*)o + k.open) = !(s.flags & SO_OPEN) == k.shut;
    Il2CppObject* b = k.stillVia ? RefAt(o, k.stillVia) : o;
    if (k.still && b) FloatAt(b, k.still) = 0;
}
static bool StateDiffers(const StateAt& a, const StateAt& b, float by) {
    return a.flags != b.flags || fabsf(a.v[0] - b.v[0]) > by || fabsf(a.v[1] - b.v[1]) > by || fabsf(a.v[2] - b.v[2]) > by;
}
// Told by its owner with H3R1, so not with H3K2 as well (SendParts)
static bool StateDraws(NetItem& n, Il2CppObject* t) {
    if (!StateOn()) return false;
    auto f = g_state.find(n.id);
    if (f == g_state.end()) return false;
    for (auto& p : f->second.parts) {
        const StateKind& k = PST.k[p.kind];
        Il2CppObject* o = k.draws ? StateObj(p) : nullptr;
        if (!o) continue;
        for (size_t d : k.drawn) if (d && RefAt(o, d) == t) return true;
        void* arr = p.kind == SK_SELECTOR ? RefAt(o, SF.trs) : nullptr;
        for (uint32_t i = 0, c = arr ? il2cpp_array_length(arr) : 0; i < c && i < 8; i++)
            if (Il2CppObject* a = (Il2CppObject*)ArrayAt(arr, i)) if (RefAt(a, SF.tr) == t) return true;
    }
    return false;
}

// ==== the packets ====

static const char kStateMagic[4] = {'H', '3', 'R', '1'};
enum { RP_STATE = 1, RP_HAND = 2 };
#pragma pack(push, 1)
struct RHead { char magic[4]; uint32_t session, level; uint8_t what; uint32_t id, epoch; };
struct RState { uint32_t t, seq; uint8_t count; };                          // t: the owner's clock, as StatePacket.at
struct RPart { uint8_t kind, index, flags; float v[3]; };
struct RSay { uint32_t t; float v[3]; };
struct RHand { uint8_t kind, index, hand, flags; uint16_t hold; float on[3]; uint8_t count; };  // on: the hand's place on a barrel
#pragma pack(pop)
static RHead StateHead(uint8_t what, uint32_t id, uint32_t epoch) {
    RHead h;
    memcpy(h.magic, kStateMagic, 4);
    h.session = g_mySession, h.level = g_netLevel, h.what = what, h.id = id, h.epoch = epoch;
    return h;
}
static void (*g_stateTap)(const char*, size_t) = nullptr;
static void StateSend(const char* buf, size_t n) {
    if (g_stateTap) g_stateTap(buf, n);
    else if (g_mySession) NetSend(buf, n);
}
static uint32_t StateClock() { return (uint32_t)(int64_t)(g_time.frames * 1e4); }
static double StateTheirClock(uint32_t t) { return g_trackBase + (int32_t)(t - g_trackWas) * 1e-4; }

static void StateTell(NetItem& n, StateItem& s, double now) {  // owner
    RPart e[16];
    int c = 0;
    bool differs = false, rest = true;
    StateAt is[16];
    for (auto& p : s.parts) {
        Il2CppObject* o = StateObj(p);
        if (!o || c >= 16) continue;
        StateAt a = StateRead(o, PST.k[p.kind]);
        differs |= StateDiffers(a, p.said);
        rest &= !a.flags && fabsf(a.v[0]) < 0.002f && fabsf(a.v[1]) < 0.002f;
        e[c] = {p.kind, p.index, a.flags, {a.v[0], a.v[1], a.v[2]}}, is[c++] = a;
    }
    if (!c) return;
    if (differs) s.changedAt = now;
    const double since = now - s.sentAt;
    if (since < (differs ? 1.0 / 31 : now - s.changedAt < 1.5 ? 0.2 : rest ? 1e9 : 3.0)) return;
    s.sentAt = now;
    c = 0;
    for (auto& p : s.parts) if (StateObj(p) && c < 16) p.said = is[c++];
    char buf[sizeof(RHead) + sizeof(RState) + sizeof(e)];
    const RHead h = StateHead(RP_STATE, n.id, n.epoch);
    const RState r = {StateClock(), ++s.seq, (uint8_t)c};
    memcpy(buf, &h, sizeof(h)), memcpy(buf + sizeof(h), &r, sizeof(r)), memcpy(buf + sizeof(h) + sizeof(r), e, sizeof(RPart) * (size_t)c);
    StateSend(buf, sizeof(h) + sizeof(r) + sizeof(RPart) * (size_t)c);
}
static bool StateKeep() { return PieceOn("STATEKEEP_OFF"); }
static void StateHear(NetItem& n, const RState& r, const RPart* e) {
    if (n.mine || !StateOn()) return;
    StateItem& s = g_state[n.id];
    const double t = StateTheirClock(r.t);
    for (int i = 0; i < r.count; i++) {
        if (!e[i].kind || e[i].kind >= SK_MAX || e[i].index > 7) continue;
        StateAt a = {t, {e[i].v[0], e[i].v[1], e[i].v[2]}, e[i].flags};
        bool sane = true;
        for (float v : a.v) sane &= std::isfinite(v) && fabsf(v) <= 1000;
        if (!sane) continue;
        StatePart& p = StatePartOf(s, e[i].kind, e[i].index);
        if (p.n && fabs(t - p.at[p.n - 1].t) > 60) p.n = 0;  // their game was started again
        if (p.n && t <= p.at[p.n - 1].t) continue;           // overtaken
        auto put = [&](const StateAt& x) {
            if (p.n == StatePart::kKept) memmove(p.at, p.at + 1, sizeof(StateAt) * (size_t)--p.n);
            p.at[p.n++] = x;
        };
        //  0.65: from where it stands on the copy NOW
        if (Il2CppObject* o = !p.n && e[i].kind == SK_SELECTOR && StateKeep() ? StateObj(p) : nullptr; o && std::isfinite(FloatAt(o, PST.k[SK_SELECTOR].off[0]))) p.base = FloatAt(o, PST.k[SK_SELECTOR].off[0]);
        if (!p.n && e[i].kind == SK_SELECTOR && std::isfinite(p.base)) put({t - 0.034, {p.base, p.base, 0}, 0});
        // nothing is said while nothing moves: it stood where it was until just before
        if (p.n && t - p.at[p.n - 1].t > 0.12) { StateAt b = p.at[p.n - 1]; b.t = t - 0.034; put(b); }
        put(a);
        g_stateGot++;
    }
}
static bool StateThen(const StatePart& p, double t, StateAt& o) {  // as it was at that moment of their clock
    if (!p.n) return false;  // never told: it's as the copy was made, `base`
    int i = p.n - 1;
    while (i > 0 && p.at[i].t > t) i--;
    o = p.at[i];
    if (i + 1 < p.n && t > o.t) {
        const StateAt& b = p.at[i + 1];
        const float f = (float)((t - o.t) / (b.t - o.t));
        for (int k = 0; k < 3; k++) if (!PST.k[p.kind].whole[k]) o.v[k] += (b.v[k] - o.v[k]) * f;
        if ((b.flags & SO_OPEN) && !(o.flags & SO_OPEN)) o.flags = b.flags;  // it's open as soon as it moves
    }
    return true;
}
static double StatePlay() { return g_track.pace >= 0 ? g_track.play : 1e18; }

// ==== your own hand, shown at once ====

struct MyLead {
    uint32_t gun = 0;
    uint8_t kind = 0, index = 0;
    float v = 0, scale = 1;                  // scale: how long its way is
    double at = -1e9, offSince = -1, left = -1;  // left: the hand is off it since
    double nearSince = -1;                   // theirs stands where yours is since (a tenth of a second: not only on its way past)
    bool gave = false;
    float from = 0;                          // where it was shown when it gave way
    double gaveAt = -1e9;
    std::vector<std::pair<double, float>> was;
};
static MyLead g_myLead[2];
// How long theirs may take to come after your hand: there and back, what they show and we show late (0.1 s), and some more
static double LeadWait() {
    static const bool off = TEST_SWITCH("LEADWAIT_OFF");
    return off ? 0.35 : fmax(0.35, fmin(1.0, g_trip + 0.25));
}
// Your hand has it at v, theirs is told to be at `theirs`
static bool LeadSet(int hand, uint32_t gun, int kind, int index, float v, float theirs, float scale, double now) {
    MyLead& l = g_myLead[hand];
    if (l.gun != gun || l.kind != kind || l.index != index || l.left >= 0) l = MyLead(), l.gun = gun, l.kind = (uint8_t)kind, l.index = (uint8_t)index;
    l.v = v, l.scale = scale, l.at = now;
    l.was.push_back({now, v});
    while (l.was.size() > 1 && now - l.was[1].first > LeadWait()) l.was.erase(l.was.begin());
    float lo = v, hi = v;
    for (auto& w : l.was) lo = fminf(lo, w.second), hi = fmaxf(hi, w.second);
    const float off = theirs < lo ? lo - theirs : theirs > hi ? theirs - hi : 0;
    if (off < (l.gave ? 0.05f : 0.1f) * scale) l.offSince = -1, l.gave = false;
    else if (l.offSince < 0) l.offSince = now;
    else if (!l.gave && now - l.offSince > 0.25) {
        l.gave = true, l.from = v, l.gaveAt = now;
        static int logs = 0;
        NetItem* n = NetById(gun);
        if (n && LogMore(logs, 40)) NLOG("the %s of your friend's %s stands elsewhere than your hand has it (%.2f, not %.2f): theirs is shown (120)", kind == SK_BARREL ? "barrel" : PST.k[kind].name ? PST.k[kind].name : "part", NN(*n), theirs, v);
    }
    return !l.gave && HandShown();
}
static void LeadEnd(int hand, double now) {
    MyLead& l = g_myLead[hand];
    if (l.gun && l.left < 0) l.left = now;
}
// What a part is shown as: theirs, or your hand's
static bool LeadShown(uint32_t gun, const StatePart& p, float& v, double now) {
    if (!HandShown()) return false;
    for (auto& l : g_myLead) {
        if (l.gun != gun || l.kind != p.kind || l.index != p.index) continue;
        if (l.left < 0 && now - l.at > 0.1) l.left = now;
        const bool near = fabsf(v - l.v) < 0.05f * l.scale;
        l.nearSince = !near ? -1 : l.nearSince < 0 ? now : l.nearSince;
        if (!l.gave && l.left >= 0 && ((near && now - l.nearSince > 0.1) || now - l.left > LeadWait())) l.gave = true, l.from = l.v, l.gaveAt = now;
        if (!l.gave) return v = l.v, true;
        const float f = (float)((now - l.gaveAt) / 0.1);
        if (f < 1) return v = l.from + (v - l.from) * f, true;
        if (l.left >= 0) l = MyLead();
        return false;
    }
    return false;
}

// ==== the friend's gun here ====

static bool CoverLook();
static bool CoverShown(uint32_t gun, int index, float theirs, float& v, double now);
static void CoverForget(uint32_t gun);
static bool PartLooked(int kind);  // partlook.inc: your hand's place is drawn for this kind
static bool PartWorked(int kind);  // ...or the game's own script does it here, with your hand
static void PartDraw(int kind, Il2CppObject* o, float v);
static void HammerDraw(Il2CppObject* h, float at);  // the looks alone: a copy's hammer set between two places would fall, and fire
static void StateShow(NetItem& n, StateItem& s, double now) {
    const double play = StatePlay();
    g_stateItem = n.id;
    for (auto& p : s.parts) {
        const StateKind& k = PST.k[p.kind];
        Il2CppObject* o = StateObj(p);
        StateAt a = {play, {p.base, p.kind == SK_SELECTOR ? p.base : 0, 0}, 0};
        const bool told = o && StateThen(p, play, a);
        const bool looks = PartLooked(p.kind), worked = PartWorked(p.kind), led = o && (k.draws || p.kind == SK_HAMMER || looks || worked) && LeadShown(n.id, p, a.v[0], now), was = p.led;
        p.led = led;
        if (o && p.kind == SK_COVER && CoverLook()) {  // evenly, not only once theirs stands still ( its Update only places it, and has its sounds)
            float v = a.v[0];
            if (!CoverShown(n.id, p.index, a.v[0], v, now) && !told) continue;
            if (fabsf(FloatAt(o, k.off[0]) - v) > 1e-4f) StateWrite(o, k, {0, {v, 0, 0}, 0});
            continue;
        }
        if (!o || !(told || led || was)) continue;
        if (worked && led) continue;  // that script has it from your hand
        if (p.kind == SK_HAMMER && (led || was)) {
            HammerDraw(o, a.v[0]);
            if (led || !told) continue;
        }
        if (looks && (led || was)) {
            PartDraw(p.kind, o, a.v[0]);
            continue;
        }
        if (k.draws) {
            if (led) {
                if (p.kind == SK_SELECTOR) a.v[1] = a.v[0];
                else if (p.kind == SK_ROLLING) a.flags = a.v[0] > 0.001f ? SO_OPEN : 0, a.v[1] = a.v[0];
                else a.flags = a.v[0] > 0.001f ? SO_OPEN : 0, a.v[1] = a.v[0] > 0.001f ? 1.f : 0.f;
            }
            if (k.open && !(a.flags & SO_OPEN)) a.v[0] = a.v[1] = 0;  // its lever runs back with a click of its own: that's theirs to play
            StateAt w = a;
            if (k.open && !AC.breechOk) w.flags = 0;  // its own Update can't be held: it stays shut inside
            StateAt had = {0, {p.shown[0], p.shown[1], p.shown[2]}, p.shownFlags};
            const bool alone = k.open && (a.flags & SO_OPEN) && !AC.breechOk;  // its own Update shuts it again in every frame
            if (!StateDiffers(a, had, 0.0002f) && now - p.shownAt < 0.25 && !alone) { if (!k.open || !(a.flags & SO_OPEN)) continue; }
            else {
                p.shownAt = now, p.shownFlags = a.flags;
                memcpy(p.shown, a.v, sizeof(p.shown));
                StateWrite(o, k, w);
                SafeCall(k.draw, o, nullptr, "showing a part of your friend's gun");
            }
            if (k.open && (w.flags & SO_OPEN)) g_stateOpen.push_back({p.on, BoxedBool(SafeInvoke(k.full, o, nullptr, "is your friend's gun open"))});
            continue;
        }
        if (p.kind == SK_REVOLVER) continue;
        if (p.kind == SK_LINEAR) {  // open only while its own Update is held: that would take the barrels off as a body
            if (!AC.breechOk) continue;
            if (a.flags != StateRead(o, k).flags) StateWrite(o, k, a);
            if (a.flags & SO_OPEN) g_stateOpen.push_back({p.on, BoxedBool(SafeInvoke(k.full, o, nullptr, "is your friend's gun open"))});
            continue;
        }
        // the others: only once theirs stands still, or that script would do more than show it
        if (now - p.shownAt < 0.5 || (p.n > 1 && play - p.at[p.n - 1].t < 0.15 && StateDiffers(p.at[p.n - 1], p.at[p.n - 2]))) continue;
        a = p.at[p.n - 1];
        p.shownAt = now;
        if (!StateDiffers(StateRead(o, k), a)) continue;
        StateWrite(o, k, a);
        if (p.kind == SK_HAMMER) FloatAt(o, PST.hFrom) = a.v[0];
    }
}
static void StateTaken(NetItem& n, StateItem& s) {  // it's yours now, as theirs stood
    CoverForget(n.id);
    g_stateItem = n.id;
    std::string l;
    for (auto& p : s.parts) {
        const StateKind& k = PST.k[p.kind];
        Il2CppObject* o = StateObj(p);
        if (o && p.n) {
            StateAt a = p.at[p.n - 1];
            if (p.kind == SK_REVOLVER) {  // as Revolver.SetHammerCocked does it; never down: that's a shot
                const float up = FloatAt(o, PST.rCocked);
                if (up > 0.01f && a.v[0] >= up - 0.01f && FloatAt(o, k.off[0]) < up) FloatAt(o, k.off[0]) = a.v[0] = up;
                else a.v[0] = 0;
            } else if (p.kind == SK_SELECTOR && PST.mDirect) {
                a.v[0] = a.v[1] = roundf(a.v[1]);
                // SetPositionDirect only tells the bolt if the rounded place is another one than before
                StateWrite(o, k, {0, {a.v[0] + 1, a.v[0] + 1, 0}, 0});
                void* v[1] = {&a.v[0]};
                SafeCall(PST.mDirect, o, v, "setting a selector");
            } else StateWrite(o, k, a);
            if (p.kind == SK_HAMMER) FloatAt(o, PST.hFrom) = a.v[0];
            if (k.draw) SafeCall(k.draw, o, nullptr, "showing a part of your gun");
            char b[64];
            if (a.flags || fabsf(a.v[0]) > 0.01f) snprintf(b, sizeof(b), "%s%s %.2f", l.empty() ? "" : ", ", k.name, a.v[0]), l += b;
        }
        p.n = 0, p.said = StateAt(), p.shownAt = -1e9, p.led = false;
        if (p.kind == SK_SELECTOR && StateKeep()) p.said.v[0] = -999;  // nothing told yet by you: a gun that stands on 0 and is made on 1 was never told
    }
    s.changedAt = s.sentAt = -1e9;
    static int logs = 0;
    if (!l.empty() && LogMore(logs, 40)) NLOG("%s is yours now, as it stood in their hand: %s (120)", NN(n), l.c_str());
}
static bool StateOpen(Il2CppObject* gun, bool* full) {
    for (auto& g : g_stateOpen) if (il2cpp_gchandle_get_target(g.first) == gun) return *full = g.second, true;
    return false;
}
// The Sharps Pepperbox (120, "glitched around a bunch")
static bool LinearHeld(Il2CppObject* gun, bool* full) {
    if (!PST.gLinear || !PST.mBarrelIs || !PST.mBarrelOff || !AC.offType || *(int*)((char*)gun + AC.offType) != BT_LINEAR || !PieceOn("LINEARBODY_OFF")) return false;
    Il2CppObject* l = RefAt(gun, PST.gLinear);
    NetItem* n = l ? NetItemAt(CallObj0(H.mCompTransform, gun)) : nullptr;
    if (!n || n->mine) return false;
    if (BoxedTrue(SafeInvoke(PST.mBarrelIs, l, nullptr, "looking at a gun's barrels"))) {
        SafeCall(PST.mBarrelOff, l, nullptr, "joining a copy's barrels to it");
        HeldSwap(*n);
        static int logs = 0;
        if (LogMore(logs, 20)) NLOG("your friend's %s: its barrels were a body of their own here, joined to it again (120)", NN(*n));
    }
    const StateKind& k = PST.k[SK_LINEAR];
    if (*(bool*)((char*)l + k.open)) return false;  // locked
    *full = BoxedBool(SafeInvoke(k.full, l, nullptr, "is your friend's gun open"));
    return true;
}
static bool StateOpens(Il2CppObject* gun) {
    if (!StateOn() || !AC.offType || !UAlive(gun)) return false;
    const int t = *(int*)((char*)gun + AC.offType);
    return (t == BT_TRAPDOOR && PST.k[SK_DOOR].ok) || (t == BT_ROLLING && PST.k[SK_ROLLING].ok) || (t == BT_LINEAR && PST.k[SK_LINEAR].ok);
}
// Their hand works the stock, a sight or a scope's lever or ring of this gun just now: only a hand moves those
static bool StateByHand(uint32_t gun) {
    static const bool off = TEST_SWITCH("STOCKCLOCK_OFF");
    auto f = off || !StateOn() ? g_state.end() : g_state.find(gun);
    if (f == g_state.end()) return false;
    const double play = StatePlay();
    for (auto& p : f->second.parts) {
        if (p.kind != SK_STOCK && p.kind != SK_FOLD && p.kind != SK_SIGHT && p.kind != SK_TANGENT && p.kind != SK_PRISM && p.kind != SK_WHEEL) continue;
        for (int i = p.n - 1; i > 0 && p.at[i].t > play - 0.1; i--) if (StateDiffers(p.at[i], p.at[i - 1])) return true;
    }
    return false;
}
static float StateTheirs(uint32_t gun, int kind, int index) {  // where theirs is shown to be just now, without your hand
    auto f = g_state.find(gun);
    StateAt a = {};
    if (f != g_state.end()) for (auto& p : f->second.parts) if (p.kind == kind && p.index == index && !StateThen(p, StatePlay(), a)) a.v[0] = p.base;
    return a.v[0];
}

// Its lever keeps the bolt from going back further than 66 mm, on one's own gun and in the holder's game
static float BoltBlocked(NetItem& gun, Il2CppObject* firearm, float from, float end) {
    static struct { bool tried = false; size_t events = 0, pos = 0, way = 0, which = 0, props = 0, caught = 0; int size = 0; const MethodInfo* mIf = nullptr; } BB;
    if (!UAlive(firearm) || !SafetyOn() || !SF.places || !PieceOn("BOLTBLOCK_OFF")) return end;
    if (!BB.tried) {
        BB.tried = true;
        Il2CppClass *S = FindClass("Footlong.FirearmModules", "FireControlGroup/SelectorPosition"), *V = S ? ElementClass(FieldClass(S, "boltBlockEvents")) : nullptr;
        if (V) BB.events = FieldOff(S, "boltBlockEvents"), BB.caught = FieldOff(S, "forciblyEngagedBoltCatches"), BB.pos = FieldOff(V, "_boltPosNrm"), BB.way = FieldOff(V, "_directionality");
        Il2CppClass* W = V ? ElementClass(FieldClass(S, "selectorProperties")) : nullptr;  // each block has a property that may ask something: a cocked hammer, say
        if (W) BB.which = FieldOff(S, "boltBlockEventPropertyIndices"), BB.props = FieldOff(S, "selectorProperties"), BB.mIf = FindMethod(W, "CheckConditionals", 1), BB.size = (int)FieldOff(W, "conditionals") - 0x10 + 8;
        LOG("a safety that blocks the bolt blocks it under your hand on a friend's gun too: %s (120)", BB.events && BB.pos && BB.way && BB.which && BB.props && BB.mIf ? "yes" : "no, something wasn't found");
    }
    if (!BB.events || !BB.pos || !BB.way || !BB.which || !BB.props || !BB.mIf) return end;
    Il2CppObject *g = RefAt(firearm, SF.gFcg), *set = g ? RefAt(g, SF.fSet) : nullptr;
    void* all = set ? RefAt(set, SF.setAll) : nullptr;
    for (uint32_t i = 0, n = all ? il2cpp_array_length(all) : 0; i < n && i < 4; i++) {
        Il2CppObject* s = (Il2CppObject*)ArrayAt(all, i);
        void* places = s ? RefAt(s, SF.places) : nullptr;
        const int at = (int)roundf(StateTheirs(gun.id, SK_SELECTOR, (int)i));
        if (!places || at < 0 || at >= (int)il2cpp_array_length(places)) continue;
        Il2CppObject* p = (Il2CppObject*)ArrayAt(places, (uint32_t)at);
        // a Skorpion on safe: the selector holds its bolt catch up, and that keeps a closed bolt shut; no other gun has it
        if (void* c = p && BB.caught ? RefAt(p, BB.caught) : nullptr; c && il2cpp_array_length(c) && from < 0.02f) end = fminf(end, 0.01f);
        void *ev = p ? RefAt(p, BB.events) : nullptr, *which = p ? RefAt(p, BB.which) : nullptr, *props = p ? RefAt(p, BB.props) : nullptr;
        for (uint32_t k = 0, c = ev ? il2cpp_array_length(ev) : 0; k < c && k < 8; k++) {
            Il2CppObject* e = (Il2CppObject*)ArrayAt(ev, k);
            const float to = e && *(int*)((char*)e + BB.way) != 2 ? FloatAt(e, BB.pos) : end;  // 2: only on its way forward
            const int q = which && k < il2cpp_array_length(which) ? ((int*)((char*)which + 0x20))[k] : -1;
            if (!props || q < 0 || q >= (int)il2cpp_array_length(props) || !(to >= 0) || to >= end) continue;
            void* a[1] = {g};
            if (!BoxedTrue(SafeInvoke(BB.mIf, (char*)props + 0x20 + q * BB.size, a, "does a safety block the bolt"))) continue;
            if (from <= to + 0.02f) end = fminf(end, to);
        }
    }
    return end;
}
// How a part of theirs was shown to you as your hand moved it, in whole places (a trapdoor: 1 open); -1: not known
static int StateSeen(uint32_t gun, int kind, int index) {
    auto f = g_state.find(gun);
    if (f == g_state.end() || !StateOn() || !PieceOn("SAMEWAY_OFF")) return -1;
    for (auto& p : f->second.parts) {
        StateAt a = {};
        if (p.kind != kind || p.index != index || !p.n || !StateThen(p, StatePlay(), a)) continue;
        if (kind == SK_DOOR || kind == SK_ROLLING) return a.flags & SO_OPEN ? 1 : 0;
        return a.v[1] > -0.5f && a.v[1] < 100 ? (int)lroundf(a.v[1]) : -1;
    }
    return -1;
}
static int SafetySeen(uint32_t gun, int index) { return index >= 8 ? StateSeen(gun, SK_SAFETY, 0) : StateSeen(gun, SK_SELECTOR, index); }  // 8: a safety of its own, SafetyOf
static int DoorSeen(uint32_t gun) { return StateSeen(gun, SK_DOOR, 0); }

// ==== your hand on a part of theirs, told (no puppet) ====

struct MyHand {
    uint32_t gun = 0, epoch = 0;
    RHand h = {};
    std::vector<RSay> say;
    int ends = 0;
    double sentAt = -1e9, saidAt = -1e9;
    float most = 0, least = 0;
};
static MyHand g_myHand[2];
static uint16_t g_handHold = 0;
static void HandTell(int hand, NetItem& n, int kind, int index, Vec3 on, Vec3 v, double now) {
    MyHand& m = g_myHand[hand];
    if (m.gun != n.id || m.h.kind != kind || m.h.index != index || m.ends) {
        m = MyHand(), m.gun = n.id, m.h.kind = (uint8_t)kind, m.h.index = (uint8_t)index, m.h.hand = (uint8_t)(hand + 1), m.h.hold = ++g_handHold;
        m.most = m.least = v.x;
    }
    m.epoch = n.epoch, m.h.on[0] = on.x, m.h.on[1] = on.y, m.h.on[2] = on.z;
    m.most = fmaxf(m.most, v.x), m.least = fminf(m.least, v.x);
    if (m.say.empty() || now - m.saidAt > 0.0155) {
        if (m.say.size() >= 4) m.say.erase(m.say.begin());
        m.say.push_back({StateClock(), {v.x, v.y, v.z}}), m.saidAt = now;
    } else m.say.back() = {StateClock(), {v.x, v.y, v.z}};
}
static void HandOut(int hand, double now) {
    LeadEnd(hand, now);
    MyHand& m = g_myHand[hand];
    if (!m.gun || m.ends) return;
    m.ends = 3, m.h.flags = PF_END;
    NetItem* n = NetById(m.gun);
    if (m.h.kind != SK_SELECTOR || m.say.empty()) return;
    Ev e = {};
    e.type = EV_PARTEND, e.a = m.gun, e.b = m.h.hold | (uint32_t)m.h.index << 16 | (uint32_t)m.h.hand << 24, e.pad[0] = m.h.kind;
    memcpy(&e.f[0], &m.epoch, 4);
    e.f[1] = m.say.back().v[0];
    PushEvent(e);
    if (n) NLOG("your hand led the safety of your friend's %s: %.2f to %.2f, left at %.2f (120)", NN(*n), m.least, m.most, e.f[1]);
}
static void HandSendFrame(double now) {
    for (auto& m : g_myHand) {
        if (!m.gun || m.say.empty() || now - m.sentAt < (m.h.kind == SK_SELECTOR ? 1.0 / 62 : 1.0 / 31)) continue;  // a flick of a safety is over in a tenth of a second
        m.sentAt = now;
        m.h.count = (uint8_t)m.say.size();
        char buf[sizeof(RHead) + sizeof(RHand) + 4 * sizeof(RSay)];
        const RHead h = StateHead(RP_HAND, m.gun, m.epoch);
        memcpy(buf, &h, sizeof(h)), memcpy(buf + sizeof(h), &m.h, sizeof(m.h)), memcpy(buf + sizeof(h) + sizeof(m.h), m.say.data(), sizeof(RSay) * m.say.size());
        StateSend(buf, sizeof(h) + sizeof(m.h) + sizeof(RSay) * m.say.size());
        if (m.ends && !--m.ends) m = MyHand();
    }
}
static bool BarrelGo(int hand, NetItem& n, Vec3 on, Vec3 to, float shown, float theirs, float range, double now) {
    if (!PuppetHere(hand, n.id)) HandTell(hand, n, SK_BARREL, 0, on, to, now);
    return LeadSet(hand, n.id, SK_BARREL, 0, shown, theirs, range, now);
}

// ==== the friend's hand on a part of yours ====

struct TheirHand {
    uint32_t gun = 0;
    uint8_t kind = 0, index = 0;
    uint16_t hold = 0, done = 0;   // done: that hold is over, whatever still comes of it
    double heard = -1e9;
    Vec3 on = {};
    HeldTrack track;               // want: the place it pulls to (a barrel, as the gun sees it), or the selector's number in x
    float last = 0;                // the selector's rounded place, for its click
    bool began = false, logged = false, own = false;  // own: your own hand is on it too
    double ownAt = -1e9;
};
static PerFriend<TheirHand[2]> g_theirHandsOf;
#define g_theirHands g_theirHandsOf[g_who]  // their left, right; a row per player when there are more
static float HandUnit(int kind) { return kind == SK_SELECTOR ? 0.1f : 1.f; }  // HeldHear takes 0.75 between two packets for a jump: a safety has a place per 1
static bool HandFresh(const TheirHand& h, double now) { return h.gun && h.hold != h.done && now - h.heard < 0.3; }
static bool BarrelPushed(uint32_t id, double now) {
    return AnyFriend([&] {
        for (auto& h : g_theirHands) if (h.kind == SK_BARREL && h.gun == id && HandFresh(h, now)) return true;
        return false;
    });
}
static Vec3 TheirPull(const TheirHand& h, double ahead) {
    const double last = h.track.at[h.track.n - 1].t;
    double t = g_track.pace >= 0 ? g_track.play + ahead : last;
    if (h.kind == SK_SELECTOR && t > last) t = last;  // a safety never runs on by itself: it would click over a place and back
    const HeldAt a = HeldLook(h.track, t);
    return {a.want.px / HandUnit(h.kind), a.want.py, a.want.pz};
}
static void OnHandPacket(NetItem& n, uint32_t epoch, const RHand& r, const RSay* s) {
    if (!n.mine || epoch != n.epoch || r.hand < 1 || r.hand > 2) return;
    TheirHand& h = g_theirHands[r.hand - 1];
    if (h.gun == n.id && (h.done == r.hold || (int16_t)(r.hold - h.hold) < 0)) return;
    HeldAt a[4];
    for (int i = 0; i < r.count; i++) {
        const RSay say = s[i];  // they're packed: only copies of what's in them
        const float x = say.v[0], y = say.v[1], z = say.v[2];
        if (!(fabsf(x) < 100.f && fabsf(y) < 100.f && fabsf(z) < 100.f)) return;
        const Pose p = {x * HandUnit(r.kind), y, z, 0, 0, 0, 1};
        a[i] = {StateTheirClock(say.t), p, p, {0, 0, 0}, false};
    }
    const Vec3 on = {r.on[0], r.on[1], r.on[2]};
    if (!(fabsf(on.x) < 5.f && fabsf(on.y) < 5.f && fabsf(on.z) < 5.f)) return;
    if (h.gun != n.id || h.hold != r.hold) {
        const uint16_t done = h.gun == n.id ? h.done : 0;
        h = TheirHand(), h.gun = n.id, h.kind = r.kind, h.index = r.index, h.hold = r.hold, h.done = done;
    }
    h.on = on;
    HeldHear(h.track, a, r.count, g_track.pace >= 0 ? g_track.play : -1);
    h.heard = NowSec();
    if ((r.flags & PF_END) && r.kind == SK_BARREL) h.done = h.hold;
}
static void OnStatePacket(const char* buf, size_t n) {
    RHead h;
    if (n < sizeof(h) || !PST.tried) return;
    memcpy(&h, buf, sizeof(h));
    if (!E.peerSession || h.session != E.peerSession || h.level != g_netLevel) return;
    NetItem* it = NetById(h.id);
    if (!it || it->lookalike) return;
    buf += sizeof(h), n -= sizeof(h);
    if (h.what == RP_STATE) {
        RState r;
        RPart e[16];
        if (n < sizeof(r)) return;
        memcpy(&r, buf, sizeof(r));
        if (r.count > 16 || n != sizeof(r) + sizeof(RPart) * r.count || h.epoch < it->epoch) return;
        memcpy(e, buf + sizeof(r), sizeof(RPart) * r.count);
        StateHear(*it, r, e);
    } else if (h.what == RP_HAND) {
        RHand r;
        RSay s[4];
        if (n < sizeof(r)) return;
        memcpy(&r, buf, sizeof(r));
        if (r.count < 1 || r.count > 4 || n != sizeof(r) + sizeof(RSay) * r.count) return;
        memcpy(s, buf + sizeof(r), sizeof(RSay) * r.count);
        OnHandPacket(*it, h.epoch, r, s);
    }
}

// The big safety lever: put where their hand has it, with the game's own method and click
static Il2CppObject* SelectorOf(uint32_t id, int index) {
    auto f = g_state.find(id);
    if (f != g_state.end()) for (auto& p : f->second.parts) if (p.kind == SK_SELECTOR && p.index == index) return StateObj(p);
    return nullptr;
}
static bool SafetyShow(int hand, uint32_t gun, int index, float v, double now) { return LeadSet(hand, gun, SK_SELECTOR, index, v, StateTheirs(gun, SK_SELECTOR, index), 1, now); }
static void SafetyDrop(uint32_t gun, int index) {  // their game says no
    for (auto& l : g_myLead) if (l.gun == gun && l.kind == SK_SELECTOR && l.index == index && !l.gave) l.gave = true, l.from = l.v, l.gaveAt = NowSec(), l.left = l.gaveAt;
}
static bool SafetyClickHere(uint32_t gun, int index, bool back) {  // heard at once; theirs is left out when it comes
    Il2CppObject* s = PST.mClick && PieceOn("SAFETYNOW_OFF") ? SelectorOf(gun, index) : nullptr;
    if (!s) return false;
    void* a[1] = {&back};
    g_ownClickNow = gun;
    SafeInvoke(PST.mClick, s, a, "the click of a safety under your hand");
    g_ownClickNow = 0;
    return true;
}
static bool OwnHandOnSafety(NetItem& n, int index) {
    SafetyLever o;
    return SafetyOf(n, {}, index, o) && UAlive(o.gp) && (PuppetHandOn(o.gp) || (BX.mHeld && BoxedBool(SafeInvoke(BX.mHeld, o.gp, nullptr, "is your hand on the safety"))));
}
static bool SafetyOwn(TheirHand& h, NetItem& n, double now) {
    if (now - h.ownAt > 0.1) h.own = OwnHandOnSafety(n, h.index), h.ownAt = now;
    return h.own;
}
static void SafetyClick(TheirHand& h, Il2CppObject* s, float now) {
    now = roundf(now);
    if (now == h.last) return;
    bool back = now < h.last;
    void* a[1] = {&back};
    if (PST.mClick) SafeInvoke(PST.mClick, s, a, "a safety's click");
    h.last = now;
}
static void SafetyFollow(TheirHand& h, double now) {
    NetItem* n = NetById(h.gun);
    Il2CppObject* s = n && n->mine && PST.lever ? SelectorOf(h.gun, h.index) : nullptr;
    if (!s) return;
    const size_t pos = PST.k[SK_SELECTOR].off[0];
    if (!h.began) h.began = true, h.last = roundf(FloatAt(s, pos));
    float v = TheirPull(h, 0).x;
    void* places = RefAt(s, SF.places);
    const float top = places && il2cpp_array_length(places) ? (float)(il2cpp_array_length(places) - 1) : 0;
    v = v < 0 ? 0 : v > top ? top : v;
    if (fabsf(v - FloatAt(s, pos)) < 0.0005f || SafetyOwn(h, *n, now)) return;  // your own hand goes first
    void* a[1] = {&v};
    if (!SafeCall(PST.mDirect, s, a, "moving a safety")) return;
    SafetyClick(h, s, v);
    static int logs = 0;
    if (!h.logged && LogMore(logs, 40)) NLOG("%s: your friend's hand moves its safety lever (120)", NN(*n));
    h.logged = true;
}
static void SafetyLeft(TheirHand& h, float v) {  // off it: to the nearest place, if the gun lets it
    NetItem* n = NetById(h.gun);
    Il2CppObject* s = n && n->mine && PST.lever ? SelectorOf(h.gun, h.index) : nullptr;
    h.done = h.hold;
    if (!s || !std::isfinite(v) || OwnHandOnSafety(*n, h.index)) return;
    void* places = RefAt(s, SF.places);
    const float top = places && il2cpp_array_length(places) ? (float)(il2cpp_array_length(places) - 1) : 0;
    float to = roundf(v < 0 ? 0 : v > top ? top : v);
    if (!h.began) h.began = true, h.last = roundf(FloatAt(s, PST.k[SK_SELECTOR].off[0]));
    int hand = *(int*)((char*)s + SF.last);
    bool force = false;
    void* a[3] = {&hand, &to, &force};
    const bool yes = BoxedBool(SafeInvoke(PST.mTarget, s, a, "leaving a safety"));
    const float is = FloatAt(s, PST.k[SK_SELECTOR].off[1]);
    SafetyClick(h, s, is);
    NLOG("%s: your friend's hand left its safety at %.2f: it's at %.0f%s (120)", NN(*n), v, is, yes ? "" : ", the gun won't have it elsewhere");
}
static void OnPartEnd(const Ev& e) {
    NetItem* n = NetById(e.a);
    uint32_t epoch;
    memcpy(&epoch, &e.f[0], 4);
    const int hand = (int)(e.b >> 24);
    if (!n || !n->mine || n->epoch != epoch || e.pad[0] != SK_SELECTOR || hand < 1 || hand > 2 || !PST.tried) return;
    TheirHand& h = g_theirHands[hand - 1];
    const uint16_t hold = (uint16_t)e.b;
    if (h.gun != e.a || h.hold != hold) h = TheirHand(), h.gun = e.a, h.kind = SK_SELECTOR, h.index = (uint8_t)(e.b >> 16), h.hold = hold;  // every packet of it was lost
    if (h.done == h.hold) return;
    SafetyLeft(h, e.f[1]);
}

// ==== the barrel, by speed, in every step of the physics (hk_LocoFixed) ====

struct OwnBarrel { Pose rest = {}; bool have = false; HingeWay way; double busyAt = -1e9; const char* busy = nullptr; bool ownHand = false, puppet = false; };
static std::unordered_map<uint32_t, OwnBarrel> g_ownBarrels;
static float g_barrelMost = 0;
static void OwnBarrelRest(uint32_t id, const Pose& rest) { OwnBarrel& b = g_ownBarrels[id]; b.rest = rest, b.have = true; }
static void BarrelTurn(Il2CppObject* rb, Il2CppObject* gunRb, const Pose& gun, const Pose& barrel, const HingeWay& w, float want, float most) {
    const Vec3 ax = QRot({gun.qx, gun.qy, gun.qz, gun.qw}, w.axis);
    const Vec3 v = VAdd(RbVec(H.mRbGetAng, rb), RbVec(H.mRbGetAng, gunRb), -1.f);
    float d = want - VDot(v, ax);
    d = !std::isfinite(d) ? 0 : d > most ? most : d < -most ? -most : d;
    if (fabsf(d) < 1e-4f) return;
    const Vec3 turn = {ax.x * d, ax.y * d, ax.z * d}, com = HF.mCom ? OutOfPose(barrel, RbVec(HF.mCom, rb)) : PosOf(barrel), r = VAdd(com, OutOfPose(gun, w.at), -1.f);
    // about its hinge, not its middle: or the joint would eat three quarters of it
    RbPush(SF2.mTorque, rb, turn), RbPush(SF2.mForce, rb, VCross(turn, r));
    g_barrelMost = fmaxf(g_barrelMost, fabsf(want));
}
static bool BarrelPuppet(Il2CppObject* body) {  // a puppet of theirs is on its forend: the game's own joint moves it, nothing of ours
    Il2CppObject* go = UAlive(body) ? CallObj0(H.mCompGameObject, body) : nullptr;
    void* points = BX.pointType && UAlive(go) ? GetComponentsDeep(go, BX.pointType) : nullptr;
    for (uint32_t i = 0, c = points ? il2cpp_array_length(points) : 0; i < c; i++) if (PuppetHandOn((Il2CppObject*)ArrayAt(points, i))) return true;
    return false;
}
static void BarrelStep(uint32_t id, const TheirHand* hand, float step) {
    NetItem* n = NetById(id);
    ActItem* a = n && n->mine ? ActFor(id) : nullptr;
    Il2CppObject *gun = a ? ActGun(*a, *n) : nullptr, *h = HingeOf(gun);
    auto o = g_ownBarrels.find(id);
    // taken over while it was open: they said where it is when shut
    if (h && a->haveRest && (o == g_ownBarrels.end() || !o->second.have)) OwnBarrelRest(id, a->rest), o = g_ownBarrels.find(id);
    if (!h || o == g_ownBarrels.end() || !o->second.have || BoxedBool(SafeInvoke(AC.mLocked, h, nullptr, "reading a break action"))) return;
    OwnBarrel& b = o->second;
    Il2CppObject *body = RefAt(h, AC.offBarrel), *rb = VrbBody(body), *gunRb = VrbBody(KeyVrb(n->key)), *tr = BarrelTr(h);
    if (!UAlive(rb) || !UAlive(gunRb) || rb == gunRb || !UAlive(tr)) return;
    const double now = NowSec();
    if (now - b.busyAt > 0.1) b.busy = BarrelBusy(gun), b.busyAt = now, b.ownHand = b.busy && strstr(b.busy, "hand"), b.puppet = BarrelPuppet(body);
    if (b.puppet || (b.busy && !b.ownHand)) return;  // a shell is halfway in: it isn't shut through it
    const Pose g = GunPose(gun), w = ReadPose(tr), is = PoseRel(g, w);
    const HingeWay way = HingeBetween(b.rest, is);
    if (way.ok) b.way = way;
    if (!b.way.ok) return;  // never seen more than a crack open: the game's own spring has it
    float want = -8;        // rad/s, shut
    if (hand) {
        const float on = HingeAngleTo(b.way, OutOfPose(is, hand->on), TheirPull(*hand, step));  // degrees from here to the hand
        const float speed = on * 0.0174533f * 0.35f / step * (b.ownHand ? 0.5f : 1.f);          // your own hand on it: both count
        want = speed > 20 ? 20 : speed < -20 ? -20 : speed;
        static double said = -1e9;
        static uint32_t saidGun = 0;
        if (saidGun != id || now - said > 2.0) NLOG("your friend's hand moves the open barrel of your %s, from %.0f of %.0f degrees open (120)", NN(*n), HingeAngleTo(b.way, OutOfPose(b.rest, hand->on), OutOfPose(is, hand->on)), b.way.open);
        saidGun = id, said = now;
    } else if (b.ownHand) return;
    if (std::isfinite(want)) BarrelTurn(rb, gunRb, g, w, b.way, want, 6);
}
static void PartStep(double, float step) {  // h3coop.cpp, DogStep
    if (!BarrelDriven() || !(step > 0) || !AC.hingeOk) return;
    const double now = NowSec();
    uint32_t had = 0;  // two hands on one barrel: the first
    EachFriend([&] { for (int i = 0; i < 2; i++) {
        const TheirHand& h = g_theirHands[i];
        if (h.kind == SK_BARREL && HandFresh(h, now) && h.track.n && had != h.gun) had = h.gun, BarrelStep(h.gun, &h, step);
    } });
    for (auto& a : g_actItems) if (a.second.closeAt > 0 && a.second.driveAt >= a.second.closeAt) BarrelStep(a.first, nullptr, step);
}

// ==== your hand on their safety lever: the lever's own rule, on the copy (partmore.inc's hold) ====

struct MyLever { GcHandle script = 0; bool ok = false; Vec3 end = {}, spot = {}, axis = {}; float angle = 0, lo = 0, hi = 0, top = 1, last = 0, clicked = 0; };
static MyLever g_myLever[2];
// Shutting the trapdoor of your friend's rifle and going on past its hinge, your hand came out at the other end of the circle
static bool TurnsOn() { return PieceOn("TURNON_OFF"); }
static float AngleSigned(Vec3 a, Vec3 b, Vec3 axis) {  // Vector3.SignedAngle, degrees
    const float l = sqrtf(VDot(a, a) * VDot(b, b));
    if (!(l > 1e-15f)) return 0;
    const float c = VDot(a, b) / l, deg = acosf(c > 1 ? 1.f : c < -1 ? -1.f : c) * 57.29578f;
    return VDot(axis, VCross(a, b)) < 0 ? -deg : deg;
}
// from where their gun belongs, not from the copy as something shoves it: a lever never moves by what the copy does
static Pose LeverRef(NetItem& n, Il2CppObject* ref) { return PoseMul(HeldSeat(n), PoseRel(GoPose(KeyGo(n.key)), ReadPose(ref))); }
// 0.65 FCGLeverSelectorInteraction.Awake takes _selectorPoint TIMES _movementScale as the point the hand moves
static bool LeverScaled() { return PieceOn("LEVERSCALE_OFF"); }
static Vec3 LeverTip(int hand, Il2CppObject* l, Vec3 to) {
    Il2CppObject* ih = LeverScaled() && PST.lTip && PST.mTip && g_netPlayer ? HandOf(g_netPlayer, hand) : nullptr;
    if (!UAlive(ih)) return to;
    int which = *(int*)((char*)l + PST.lTip + (hand ? 4 : 0));
    void* a[1] = {&which};
    Il2CppObject* t = SafeInvoke(PST.mTip, ih, a, "the tip of your hand");
    return UAlive(t) ? GetPos(t) : to;
}
static bool LeverGrab(int hand, NetItem& n, PartHold& p, Vec3 to) {  // the first frame
    MyLever& m = g_myLever[hand];
    FreeHandle(m.script);
    m = MyLever();
    Il2CppObject *go = KeyGo(n.key), *sel = SelectorOf(n.id, (int)p.which), *l = nullptr;
    void* arr = LeverHand() && sel && UAlive(go) ? GetComponentsDeep(go, SF.lever) : nullptr;
    for (uint32_t i = 0, c = arr ? il2cpp_array_length(arr) : 0; i < c && i < 8 && !l; i++) {
        Il2CppObject* o = (Il2CppObject*)ArrayAt(arr, i);
        if (UAlive(o) && *(int*)((char*)o + SF.lIndex) == (int)p.which) l = o;
    }
    Il2CppObject *ref = l ? RefAt(l, PST.lRef) : nullptr, *t = l ? RefAt(l, PST.lTr) : nullptr;
    if (!UAlive(ref) || !UAlive(t)) return false;
    const Pose r = ReadPose(ref), w = ReadPose(t);
    float v = FloatAt(sel, PST.k[SK_SELECTOR].off[0]);
    void* a[1] = {&v};
    Il2CppObject* got = SafeInvoke(PST.mAngle, l, a, "reading a safety lever");
    const float* range = (const float*)((char*)l + PST.lRange);
    void* places = RefAt(sel, SF.places);
    if (!got) return false;
    m.angle = BoxedFloat(got), m.lo = fminf(range[0], range[1]), m.hi = fmaxf(range[0], range[1]), m.top = places ? (float)(il2cpp_array_length(places) - 1) : 1;
    m.axis = *(Vec3*)((char*)l + PST.lAxis), m.spot = InPose(LeverRef(n, ref), LeverTip(hand, l, to));
    Vec3 end = *(Vec3*)((char*)l + PST.lEnd);
    const float scale = LeverScaled() && PST.lScale ? FloatAt(l, PST.lScale) : 1;
    if (SaneF(scale) && scale > 0.01f) end = {end.x * scale, end.y * scale, end.z * scale};
    m.end = InPose(r, OutOfPose(w, end));
    if (!SaneF(m.angle) || !(m.hi > m.lo) || VDot(m.axis, m.axis) < 0.01f) return false;
    m.script = il2cpp_gchandle_new(l, false), m.ok = true, m.clicked = roundf(v);
    return true;
}
static bool LeverLead(int hand, NetItem& n, PartHold& p, Vec3 to, double now) {
    MyLever& m = g_myLever[hand];
    Il2CppObject *l = m.ok && m.script ? il2cpp_gchandle_get_target(m.script) : nullptr, *ref = UAlive(l) ? RefAt(l, PST.lRef) : nullptr;
    if (!UAlive(ref)) return false;
    // as the game does it [V
    Vec3 way = VAdd(InPose(LeverRef(n, ref), LeverTip(hand, l, to)), m.spot, -1.f);
    way = VAdd(way, m.axis, -VDot(way, m.axis));
    float by = AngleSigned(m.end, VAdd(m.end, way), m.axis);
    if (TurnsOn()) by = m.last = TurnOn(by, m.last);
    float angle = m.angle + by;
    angle = angle < m.lo ? m.lo : angle > m.hi ? m.hi : angle;
    void* v1[1] = {&angle};
    float v = BoxedFloat(SafeInvoke(PST.mPos, l, v1, "turning a safety lever"));
    void* v2[1] = {&v};
    v = BoxedFloat(SafeInvoke(PST.mNotch, l, v2, "a safety lever's notches"));
    if (!SaneF(v)) return true;
    v = v < 0 ? 0 : v > m.top ? m.top : v;
    if (roundf(v) != m.clicked) SafetyClickHere(n.id, (int)p.which, roundf(v) < m.clicked), m.clicked = roundf(v);
    LeadSet(hand, n.id, SK_SELECTOR, (int)p.which, v, StateTheirs(n.id, SK_SELECTOR, (int)p.which), m.top, now);
    if (!PuppetHere(hand, n.id)) HandTell(hand, n, SK_SELECTOR, (int)p.which, {}, {v, 0, 0}, now);
    return true;
}

// ==== your hand on their trapdoor: shown at once, within what the door could do now ====

// The door's own grab point lies ON its hinge in the prefab
struct MyDoor { bool ok = false; Vec3 pivot = {}, spot = {}, axis = {}, shift = {}; float from = 0, last = 0; };
static MyDoor g_myDoor[2];
static void DoorLead(int hand, NetItem& n, Vec3 to, bool first, double now) {
    if (!StateOn() || !PST.k[SK_DOOR].ok) return;
    MyDoor& m = g_myDoor[hand];
    Il2CppObject *g = nullptr, *d = DoorOf(n, &g), *t = d ? RefAt(d, TD.tr) : nullptr;
    if (!UAlive(t)) return;
    const Pose gun = ReadPose(KeyTransform(n.key));
    Il2CppObject *v = RefAt(d, TD.spin), *up = H.mGetParent ? CallObj0(H.mGetParent, t) : nullptr;
    if (first) {
        const Pose w = ReadPose(UAlive(up) ? up : t);
        const int axis = *(int*)((char*)d + PST.dAxis);
        Vec3 ax = {axis == 0 ? 1.f : 0.f, axis == 1 ? 1.f : 0.f, axis == 2 ? 1.f : 0.f};
        ax = QRot({w.qx, w.qy, w.qz, w.qw}, ax);
        m.axis = QRot(QInv({gun.qx, gun.qy, gun.qz, gun.qw}), ax), m.pivot = InPose(gun, GetPos(t)), m.spot = InPose(gun, to), m.from = BoolAt(d, TD.open) ? FloatAt(v, TD.pos) : 0, m.ok = true, m.shift = {}, m.last = 0;
        auto arm = [&](Vec3 p) { p = VAdd(p, m.pivot, -1.f), p = VAdd(p, m.axis, -VDot(p, m.axis)); return VDot(p, p); };
        Il2CppObject* e = RefAt(d, TD.end);
        const Vec3 end = UAlive(e) ? InPose(gun, GetPos(e)) : m.spot;
        if (arm(end) > 0.02f * 0.02f && arm(m.spot) < 0.16f * arm(end) && PieceOn("DOORARM_OFF")) {
            m.shift = VAdd(end, m.spot, -1.f), m.spot = end;
            NLOG("your hand has the trapdoor of your friend's %s at its hinge: it turns by how far your hand goes (120)", NN(n));
        }
    }
    if (!m.ok) return;
    const float range = FloatAt(d, PST.dRange);
    if (fabsf(range) < 1) return;
    const Vec3 a = VAdd(m.spot, m.pivot, -1.f), b = VAdd(VAdd(InPose(gun, to), m.shift), m.pivot, -1.f);
    float deg = TurnAbout(&m.axis.x, &a.x, &b.x);
    if (TurnsOn()) deg = m.last = TurnOn(deg, m.last);
    const float turned = deg / range;
    float x = m.from + turned;
    Il2CppObject *all = RefAt(g, TD.gHammers), *h = all ? RefAt(all, TD.one) : nullptr;
    const bool back = h && (BoxedBool(SafeInvoke(TD.mHalf, h, nullptr, "looking at a hammer")) || BoxedBool(SafeInvoke(TD.mCocked, h, nullptr, "looking at a hammer")));
    const float theirs = StateTheirs(n.id, SK_DOOR, 0), latch = FloatAt(d, PST.dLatch), eject = FloatAt(d, PST.dEject);
    if (m.from <= 0 && theirs <= 0 && (!back || turned * fabsf(range) < 10)) x = 0;       // shut: only with the hammer back, and a pull
    if (m.from > 0 && !back && x < latch) x = latch;                                      // it doesn't go over the latch
    const bool loaded = !n.chambers.empty() && n.chambers[0].has;
    if (loaded && m.from < eject && x > eject) x = eject;                                  // the case holds it, till their game throws it out
    x = !std::isfinite(x) || x < 0 ? 0 : x > 1 ? 1 : x;
    LeadSet(hand, n.id, SK_DOOR, 0, x, theirs, 1, now);
}

// ==== your hand cocks the hammer of their rifle (points 6: trapdoor; also derringers and the like: every BreachLoadingFirearm) ====
enum { PH_HAMMER = PH_TURN + 4, kHammerWhat = 18, HW_HAND = 16 };
static struct {
    bool tried = false, ok = false;
    size_t gp = 0, vec = 0, trs = 0, tr = 0, has[2] = {}, at[3] = {}, applied = 0;  // at: safe, half cock, cocked; has: the first two may be missing
    const MethodInfo *mSet = nullptr, *mPos = nullptr, *mSound[3] = {};
} HM;
static bool HammerOn() {
    if (HM.tried) return HM.ok;
    if (!StateOn() || !PST.k[SK_HAMMER].ok) return false;  // where theirs stands isn't known: nothing to pull
    HM.tried = true;
    Il2CppClass *C = FindClass("Footlong.FirearmModules", "Hammer"), *A = C ? ElementClass(FieldClass(C, "_transforms")) : nullptr;
    if (C && A) {
        HM.gp = FieldOff(C, "_grabPoint"), HM.vec = FieldOff(C, "_cockVector"), HM.trs = FieldOff(C, "_transforms"), HM.tr = FieldOff(A, "transform");
        HM.has[0] = FieldOff(C, "_hasSafePos"), HM.has[1] = FieldOff(C, "_hasHalfCock"), HM.at[0] = FieldOff(C, "_safePos"), HM.at[1] = FieldOff(C, "_halfCockPos"), HM.at[2] = FieldOff(C, "_cockedPos");
        HM.mSet = FindMethod(C, "SetPosition", 1), HM.mPos = FindMethod(A, "SetPos", 1), HM.applied = AppliedPos(A);
        HM.mSound[0] = FindMethod(C, "PlaySafeSound", 0), HM.mSound[1] = FindMethod(C, "PlayHalfCockSound", 0), HM.mSound[2] = FindMethod(C, "PlayCockSound", 1);
        HM.ok = HM.gp && HM.vec && HM.trs && HM.tr && HM.has[0] && HM.has[1] && HM.at[0] && HM.at[1] && HM.at[2] && HM.mSet && HM.mPos;
    }
    LOG("the hammer of the friend's rifle: %s (120)", HM.ok ? "your hand can cock it" : "only they can cock it");
    return HM.ok;
}
static void HammerDraw(Il2CppObject* h, float at) {
    void* all = HM.ok && h ? RefAt(h, HM.trs) : nullptr;
    void* a[1] = {&at};
    for (uint32_t i = 0, c = all ? il2cpp_array_length(all) : 0; i < c && i < 8; i++)
        if (Il2CppObject* t = (Il2CppObject*)ArrayAt(all, i)) if (UAlive(RefAt(t, HM.tr))) SetPosAgain(t, HM.mPos, HM.applied, a, "showing a hammer");
}
static Il2CppObject* HammerAt(uint32_t id, int index) {
    auto f = PST.tried && HammerOn() ? g_state.find(id) : g_state.end();
    if (f != g_state.end()) for (auto& p : f->second.parts) if (p.kind == SK_HAMMER && p.index == index) return StateObj(p);
    return nullptr;
}
static float HammerPlace(Il2CppObject* h, int step) {  // 1 safe, 2 half cock, 3 cocked; 0: it has none
    if (step < 1 || step > 3 || (step < 3 && !BoolAt(h, HM.has[step - 1]))) return 0;
    const float at = FloatAt(h, HM.at[step - 1]);
    return at > 0.01f && at <= 1 ? at : 0;
}
static int HammerPassed(Il2CppObject* h, float x) {  // the highest place that is behind it
    for (int s = 3; s > 0; s--) if (const float at = HammerPlace(h, s)) if (x >= at - 0.001f) return s;
    return 0;
}
static bool HammerDo(NetItem& gun, Rd& in, int, Wr&, uint8_t& why) {  // owner
    const int index = in.u8(), step = in.u8();
    Il2CppObject *h = in.bad ? nullptr : HammerAt(gun.id, index), *gp = h ? RefAt(h, HM.gp) : nullptr;
    float to = h ? HammerPlace(h, step) : 0;
    if (!(to > 0)) return why = PW_PIECE, false;
    if (UAlive(gp) && (PuppetHandOn(gp) || (BX.mHeld && BoxedBool(SafeInvoke(BX.mHeld, gp, nullptr, "is a hand on the hammer"))))) return why = HW_HAND, false;
    if (FloatAt(h, PST.k[SK_HAMMER].off[0]) >= to - 0.001f) return true;  // never down
    void* a[1] = {&to};
    if (!SafeCall(HM.mSet, h, a, "cocking a hammer")) return why = PW_PIECE, false;
    bool empty = false;
    void* b[1] = {&empty};
    if (HM.mSound[step - 1]) SafeInvoke(HM.mSound[step - 1], h, step == 3 ? b : nullptr, "a hammer's click");
    return true;
}
struct MyHammer { Vec3 spot = {}; float from = 0, most = 0; int asked = 0; };
static MyHammer g_myHammer[2];
static bool HammerReach(NetItem& gun, Vec3 hand, PartSpot& s) {
    float best = 1e9f;
    for (int i = 0; i < 4; i++) {
        Il2CppObject *h = HammerAt(gun.id, i), *gp = h ? RefAt(h, HM.gp) : nullptr;
        if (!UAlive(gp) || ReachSkips(gp) || StateTheirs(gun.id, SK_HAMMER, i) >= FloatAt(h, HM.at[2]) - 0.01f) continue;  // cocked: nothing left to pull
        void* all = RefAt(h, HM.trs);
        Il2CppObject *a = all && il2cpp_array_length(all) ? (Il2CppObject*)ArrayAt(all, 0) : nullptr, *t = a ? RefAt(a, HM.tr) : nullptr;
        const Vec3 at = GetPos(CallObj0(H.mCompTransform, gp));
        const float d = Dist2(at, hand);
        if (!UAlive(t) || d >= best) continue;
        best = d, s.part = s.at = t, s.gp = gp, s.where = at, s.which = (uint32_t)i;
    }
    return best < 1e9f;
}
static void HammerHeldBy(NetItem& gun, PartHold& p, int hand, double now) {
    Vec3 to, from;
    Il2CppObject* h = HammerAt(gun.id, (int)p.which);
    if (!h || !PartnerPull(p, hand, &to, &from)) return PartnerLetGo(hand);
    MyHammer& m = g_myHammer[hand];
    const Vec3 at = InPose(ReadPose(KeyTransform(gun.key)), to), way = *(Vec3*)((char*)h + HM.vec);
    const float theirs = StateTheirs(gun.id, SK_HAMMER, (int)p.which), l = VDot(way, way);
    if (!p.user) p.user = 1, m = MyHammer(), m.spot = at, m.from = m.most = theirs, m.asked = HammerPassed(h, theirs);
    if (!(l > 1e-8f)) return PartnerLetGo(hand);
    float x = m.from + VDot(VAdd(at, m.spot, -1.f), way) / l;
    x = !std::isfinite(x) || x < 0 ? 0 : x > 1 ? 1 : x;
    m.most = fmaxf(m.most, x);
    const int step = HammerPassed(h, m.most);
    const float held = step ? HammerPlace(h, step) : 0;
    x = HammerFeel(h, x, HM.has, HM.at);  // insides.inc
    if (x < held) x = held;  // the sear has it
    if (step > m.asked && !PuppetHere(hand, gun.id)) {  // this very hand
        Wr w;
        w.u8((uint8_t)p.which), w.u8((uint8_t)step);
        if (!PartnerAsk(kHammerWhat, gun, w.s)) return PartnerLetGo(hand);
        m.asked = step;
    }
    // theirs only stands at the places: that's no reason to give way
    LeadSet(hand, gun.id, SK_HAMMER, (int)p.which, x, theirs >= held - 0.01f ? x : theirs, 1, now);
}
static void HammerLeft(NetItem* gun, PartHold& p, int hand, int, double now) {
    Il2CppObject* h = gun ? HammerAt(gun->id, (int)p.which) : nullptr;
    const int step = h ? HammerPassed(h, g_myHammer[hand].most) : 0;
    if (h && p.user) {  // it runs back to the place behind it
        const float at = step ? HammerPlace(h, step) : 0;
        LeadSet(hand, gun->id, SK_HAMMER, (int)p.which, at, at, 1, now);
        NLOG("your hand left the hammer of your friend's %s: %s (120)", NN(*gun), step == 3 ? "cocked" : step == 2 ? "at half cock" : step == 1 ? "at its safe place" : "not far enough, it's down again");
    }
    HandOut(hand, now);
}
static void HammerAnswer(uint32_t, uint32_t gun, int result, uint8_t why, Rd&) {
    NetItem* n = NetById(gun);
    if (result != PA_YES) NLOG("the hammer of your friend's %s stays as it is: %s (120)", n ? NN(*n) : "rifle", why == HW_HAND ? "a hand of theirs is on it" : "not now");
}

// ==== your hand on the dust cover of their gun ====
enum { PH_COVER = PH_TURN + 5, kCoverWhat = 19, CV_HAND = 17 };  // it was 16, PW_PIECE's: "it's shut already" was logged as "a hand of theirs is on it"
static struct {
    bool tried = false, ok = false;
    size_t points = 0, target = 0, time = 0, step = 0;  // step: from one grab point to the next in the array
    size_t gp = 0, canOpen = 0, openTime = 0, canShut = 0, shutTime = 0;
} DC;
static bool CoverOn() {
    if (DC.tried) return DC.ok;
    if (!StateOn() || !PST.k[SK_COVER].ok) return false;
    DC.tried = true;
    Il2CppClass *C = FindClass("Footlong", "DustCover"), *G = C ? ElementClass(FieldClass(C, "grabPoints")) : nullptr;
    if (C && G) {
        auto in = [&](const char* f) { const size_t o = FieldOff(G, f); return o >= 0x10 ? o - 0x10 + 1 : 0; };  // a struct in an array has no header; +1: found
        DC.points = FieldOff(C, "grabPoints"), DC.target = FieldOff(C, "holdMoveTarget"), DC.time = FieldOff(C, "moveTargetTime");
        DC.gp = in("grabPoint"), DC.canOpen = in("canOpen"), DC.openTime = in("openTime"), DC.canShut = in("canClose"), DC.shutTime = in("closeTime");
        DC.ok = DC.points && DC.target && DC.time && DC.gp && DC.canOpen && DC.openTime && DC.canShut && DC.shutTime;
        DC.step = (DC.shutTime - 1 + 4 + 7) & ~(size_t)7;  // closeTime is its last field
    }
    LOG("the dust cover of the friend's gun: %s (120)", DC.ok ? "your hand can hold and shut it" : "only they can");
    return DC.ok;
}
static Il2CppObject* CoverAt(uint32_t id, int index) {
    auto f = PST.tried && CoverOn() ? g_state.find(id) : g_state.end();
    if (f != g_state.end()) for (auto& p : f->second.parts) if (p.kind == SK_COVER && p.index == index) return StateObj(p);
    return nullptr;
}
static char* CoverPoint(Il2CppObject* c, uint32_t i) {
    void* all = c ? RefAt(c, DC.points) : nullptr;
    return all && i < il2cpp_array_length(all) ? (char*)all + 0x20 + i * DC.step : nullptr;
}
static int CoverWay(const char* p, float at) {  // what the button does: -1 shuts it, 1 opens it, 0 nothing
    const bool open = *(const bool*)(p + DC.canOpen - 1), shut = *(const bool*)(p + DC.canShut - 1);
    return shut && at > 0.01f && (!open || at >= 0.5f) ? -1 : open && at < 0.99f ? 1 : 0;
}
static bool CoverReach(NetItem& gun, Vec3 hand, PartSpot& s) {
    float best = 1e9f;
    for (int i = 0; i < 2; i++) {
        Il2CppObject* c = CoverAt(gun.id, i);
        const float at = c ? StateTheirs(gun.id, SK_COVER, i) : 0;
        for (uint32_t k = 0; k < 4; k++) {
            char* p = CoverPoint(c, k);
            Il2CppObject* gp = p ? *(Il2CppObject**)(p + DC.gp - 1) : nullptr;
            if (!UAlive(gp) || ReachSkips(gp) || !CoverWay(p, at)) continue;
            Il2CppObject* t = CallObj0(H.mCompTransform, gp);
            const Vec3 w = GetPos(t);
            if (!UAlive(t) || Dist2(w, hand) >= best) continue;
            best = Dist2(w, hand), s.part = s.at = t, s.gp = gp, s.where = w, s.which = (uint32_t)(i * 8 + k);
        }
    }
    s.behind = 0.01f;  // the bolt's handle and a grip go first
    return best < 1e9f;
}
static bool CoverDo(NetItem& gun, Rd& in, int, Wr& out, uint8_t& why) {  // owner
    const uint32_t which = in.u8();
    Il2CppObject* c = in.bad ? nullptr : CoverAt(gun.id, (int)(which / 8));
    char* p = CoverPoint(c, which % 8);
    const int way = p ? CoverWay(p, FloatAt(c, PST.k[SK_COVER].off[0])) : 0;
    if (!way) return why = PW_PIECE, false;
    Il2CppObject* gp = *(Il2CppObject**)(p + DC.gp - 1);
    if (UAlive(gp) && BX.mHeld && BoxedBool(SafeInvoke(BX.mHeld, gp, nullptr, "is a hand on the dust cover"))) return why = CV_HAND, false;
    const float secs = *(float*)(p + (way < 0 ? DC.shutTime : DC.openTime) - 1);
    FloatAt(c, DC.time) = std::isfinite(secs) && secs >= 0 && secs < 5 ? secs : 0.2f;
    FloatAt(c, DC.target) = (float)way;
    out.u8(way > 0);
    return true;
}
// What your button does is seen at once, as long as the game itself takes for it, and stays until theirs stands there too
static bool CoverLook() {
    static const bool off = TEST_SWITCH("COVERLOOK_OFF");
    return !off;
}
struct MyCover { uint32_t gun = 0; int index = 0; float from = 0, to = 0, secs = 0.2f, back = 0; double since = 0, backAt = -1; };
static MyCover g_myCover[2];
static MyCover* CoverLed(uint32_t gun, int index) {
    for (auto& c : g_myCover) if (c.gun && c.gun == gun && c.index == index) return &c;
    return nullptr;
}
static void CoverForget(uint32_t gun) { for (auto& c : g_myCover) if (!gun || c.gun == gun) c = MyCover(); }
static float CoverAtNow(const MyCover& c, double now) { return c.secs > 0.001f ? c.from + (c.to - c.from) * fminf(1.f, (float)(now - c.since) / c.secs) : c.to; }
static void CoverBack(MyCover& c, double now) { if (c.backAt < 0) c.back = CoverAtNow(c, now), c.backAt = now; }
static bool CoverShown(uint32_t gun, int index, float theirs, float& v, double now) {
    MyCover* c = CoverLed(gun, index);
    if (!c) return false;
    if (c->backAt < 0) {
        v = CoverAtNow(*c, now);
        if (fabsf(v - c->to) > 1e-4f) return true;
        if (fabsf(theirs - c->to) < 0.02f) {
            NLOG("the dust cover of your friend's gun: shown at once, theirs stood there too after %.0f ms (120)", (now - c->since) * 1000);
            return *c = MyCover(), true;
        }
        if (now - c->since < c->secs + 1.5) return true;
        NLOG("the dust cover of your friend's gun didn't go along in their game: theirs is shown (120)");
        CoverBack(*c, now);
    }
    const float f = (float)((now - c->backAt) / 0.15);
    if (f >= 1) return *c = MyCover(), false;
    return v = c->back + (theirs - c->back) * f, true;
}
static bool g_coverKey[2];
static void CoverHeldBy(NetItem& gun, PartHold& p, int hand, double now) {
    Vec3 to, from;
    if (!PartnerPull(p, hand, &to, &from)) return PartnerLetGo(hand);
    const bool key = HandButton(hand, 1, now), pushed = key && !g_coverKey[hand] && p.user;
    g_coverKey[hand] = key, p.user = 1;
    if (!pushed) return;
    Il2CppObject* c = CoverLook() ? CoverAt(gun.id, (int)(p.which / 8)) : nullptr;
    char* at = CoverPoint(c, p.which % 8);
    MyCover* l = c ? CoverLed(gun.id, (int)(p.which / 8)) : nullptr;
    const float is = l && l->backAt < 0 ? l->to : StateTheirs(gun.id, SK_COVER, (int)(p.which / 8));
    const int way = at ? CoverWay(at, is) : 0;
    if (c && !way) return;  // it stands there already, or is on its way: nothing to ask for
    Wr w;
    w.u8((uint8_t)p.which);
    if (!PartnerAsk(kCoverWhat, gun, w.s)) return PartnerLetGo(hand);
    if (!way) return;
    const float secs = *(float*)(at + (way < 0 ? DC.shutTime : DC.openTime) - 1);
    MyCover& m = l ? *l : g_myCover[hand];
    m = MyCover();
    m.gun = gun.id, m.index = (int)(p.which / 8), m.from = FloatAt(c, PST.k[SK_COVER].off[0]), m.to = way > 0 ? 1.f : 0.f, m.since = now;
    m.secs = std::isfinite(secs) && secs >= 0 && secs < 5 ? secs : 0.2f;  // as CoverDo
}
static void CoverLeft(NetItem*, PartHold&, int hand, int, double now) { HandOut(hand, now); }
static void CoverAnswer(uint32_t, uint32_t gun, int result, uint8_t why, Rd& in) {
    NetItem* n = NetById(gun);
    const bool open = result == PA_YES && in.u8();
    if (result == PA_NO && why != PW_PIECE)  // PW_PIECE: it stood there already, theirs shows it in a moment
        for (auto& c : g_myCover) if (c.gun == gun) CoverBack(c, NowSec());
    NLOG("the dust cover of your friend's %s: %s (120)", n ? NN(*n) : "gun", result == PA_YES ? open ? "you open it" : "you shut it" : why == CV_HAND ? "a hand of theirs is on it" : why == PW_PIECE ? "it stood there already" : "not now");
}
static const int kCoverPart = PartnerAddPart({PH_COVER, "dust cover", "DUSTCOVER_OFF", CoverReach, nullptr, CoverHeldBy, CoverLeft, 0.06f, 0.25f});
static const int kCoverDo = PartnerAddWhat({kCoverWhat, "dust cover", "DUSTCOVER_OFF", CoverDo, CoverAnswer});
static const int kHammerPart = PartnerAddPart({PH_HAMMER, "hammer", "HAMMERHAND_OFF", HammerReach, nullptr, HammerHeldBy, HammerLeft, 0.06f, 0.25f});
static const int kHammerDo = PartnerAddWhat({kHammerWhat, "hammer", "HAMMERHAND_OFF", HammerDo, HammerAnswer});

// ==== a frame (PartMoreFrame, after the copies are placed) ====

static void PartLookResolve();
static void PartLookForget();
static void PartLookFrame(double now);
static void StateFrame(double now) {
    StateResolve(), PartLookResolve();
    g_stateOpen.clear();
    if (g_stateLevel != g_netLevel) {
        StateForget(), g_ownBarrels.clear();
        EachFriend([] { for (auto& h : g_theirHands) h = TheirHand(); });
        for (auto& m : g_myHand) m = MyHand();
        for (auto& l : g_myLead) l = MyLead();
        CoverForget(0), PartLookForget();
        g_stateLevel = g_netLevel;
    }
    EachFriend([] {
        PER_FRIEND(uint32_t, peer, 0);
        if (peer != E.peerSession) for (auto& h : g_theirHands) h = TheirHand();  // their holds are counted anew
        peer = E.peerSession;
    });
    if (!PST.ok && !BarrelDriven()) return;
    const bool together = g_havePeer && PeerLive();
    static double pruned = -1e9;
    if (now - pruned > 1.0) {
        pruned = now;
        for (auto i = g_state.begin(); i != g_state.end();)
            if (NetById(i->first)) ++i;
            else StateFree(i->second), i = g_state.erase(i);
        for (auto i = g_ownBarrels.begin(); i != g_ownBarrels.end();)
            if (NetById(i->first)) ++i;
            else i = g_ownBarrels.erase(i);
    }
    PartLookFrame(now);
    bool looked = false;
    for (auto& n : g_net) {
        if (!StateOn()) break;
        if (n.lookalike || !n.id || !UAlive(n.key)) continue;
        auto f = g_state.find(n.id);
        StateItem* s = f == g_state.end() ? nullptr : &f->second;
        const bool other = s && s->key && il2cpp_gchandle_get_target(s->key) != n.key;  // made anew: what was heard counts for it too
        if (!s || !s->looked || other) {
            if (looked) continue;
            if (!s) s = &g_state[n.id];
            looked = StateLook(n, *s, now);
        }
        if (s->parts.empty()) continue;
        if (!n.mine) {
            s->was = true;
            if (!n.stored) StateShow(n, *s, now);
            continue;
        }
        if (s->was) s->was = false, StateTaken(n, *s);
        if (together) StateTell(n, *s, now);
    }
    EachFriend([&] { for (auto& h : g_theirHands) {
        if (h.kind != SK_SELECTOR || !h.gun || h.hold == h.done || !h.track.n) continue;
        if (now - h.heard > 1.5) SafetyLeft(h, h.track.at[h.track.n - 1].want.px / HandUnit(SK_SELECTOR));  // nothing more came, not even the end
        else SafetyFollow(h, now);
    } });
    if (together) HandSendFrame(now);
}
