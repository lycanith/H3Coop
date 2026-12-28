// Fifth scenario of net_test
static FClass kStation{"PneumaticStation"}, kBox{"PneumaticContainer"}, kFacC{"Facility"}, kFacPar{"FacP"}, kTimeC{"TimeManager"}, kTimePar{"TimeP"},
    kLootList{"List"}, kGrind{"SosigGrinder"}, kHubC{"HubManager"}, kStormC{"TimeStormWeather"}, kGravC{"GravityStormWeather"}, kVol{"Volume"};
static FObj *g_facility, *g_timeMgr, *g_station[2], *g_grind, *g_stormObj, *g_gravObj;
#include "mapr.inc"  // 15: the friend's exploration and icon on your map
static bool g_chAlarmed = false;
#include "chipr.inc"  // 93: chip slots
static FClass kLeverC{"LeverAphysical"}, kHandleC{"InteractionAphysical"};
static FObj *g_lever[5], *g_handle[5], *g_tippy, *g_spout, *g_knob;  // 3, 4: the tippy machine's, on the same spot (3 fills, 4 makes a round)
static int g_leverDraws = 0, g_tippyParts = 0;
static FClass kTippyC{"TippyTerminal"}, kAtmC{"ATM"};  // ATM: withdrawMenu 0x20, withdrawTransform 0x28
static FObj* g_atm;
// 103: an alarm button: PhysicsButton 0x28, agentPressing 0x54, pressProgress 0x5c; its button: part 0x20, axis 0x28, pressed 0x79
static FClass kAlarmC{"SecurityAlarmButton"}, kPhysBtn{"PhysicsButton"}, kBtnRb{"Rigidbody"}; static FObj *g_alarmB, *g_physB, *g_btnRb; static int g_alarmsSet = 0; static bool g_btnHand = false;
static void RunAlarmBtn(double dt) {  // what the game does each frame
    FObj* part = FLD(g_physB, 0x20, FObj*); bool& in = FLD(g_physB, 0x79, bool); float& pr = FLD(g_alarmB, 0x5c, float); bool& wait = FLD(g_alarmB, 0x60, bool);
    if (!g_btnRb->kin) part->pos.y = g_btnHand ? fmaxf(-0.02f, part->pos.y - 0.2f * (float)dt) : fminf(0, part->pos.y + 0.2f * (float)dt);
    in = part->pos.y < (in ? -0.005f : -0.01f);
    if (!in) wait = false, pr = fmaxf(0, pr - (float)dt * 2); else if (!wait) { pr += (float)dt / 0.5f; if (pr >= 1) pr = 0, wait = true, g_alarmsSet++; }
}
static FClass kSpawnerL{"ItemSpawner"}; static FObj* g_spawnerL;  // metalRemaining 0x20, spawnFlash 0x24, fillFlash 0x28
static void HoldLever(int i, bool on) { FLD(FLD(g_handle[i], 0x20, FObj*), 0x60, char*) = on ? MkList({g_handle[i]}) : MkList({}); }
static FClass kAudioL{"Audio"}, kParamsL{"SoundParams"}, kPlayingL{"PlayingSound"};
static FakeMI g_stopL{(void*)31, "Stop", 0};
static FObj* g_audioL;
static FClass kExtruderL{"SosigExtruder"}; static FObj* g_extruderL; static int g_exVfx = 0, g_exSounds = 0;  // 61: the dispenser above the grinder
static int g_grindSounds = 0, g_grindStops = 0; static bool g_grindSoundRight = false;  // beside each pod; 1 is too far from its pod to count
static std::vector<FObj*> g_boxItems[2];
static std::vector<std::string> g_paid;  // what this game's Facility counts as extracted
static double g_tubeT[2];
static int g_grindVfx = 0; static double g_grindVfxEnd = 0, g_grindSoundEnd = 0;  // when each was told to stop
static int g_stopped = 0, g_starts = 0, g_vfx = 0;
static FakeMI g_listAdd = {nullptr, "Add", 1};
struct FakeSlow { float scale, start, dur, in, out; bool move; int merge; };
static std::vector<FakeSlow> g_slow;
static FObj* g_slowList;
static void AddSlow(FakeSlow s) {  // List<Slowdown>
    g_slow.push_back(s);
    char* arr = (char*)calloc(1, 0x20 + sizeof(FakeSlow) * g_slow.size());
    memcpy(arr + 0x20, g_slow.data(), sizeof(FakeSlow) * g_slow.size());
    *(void**)((char*)g_slowList + 0x10) = arr; *(int*)((char*)g_slowList + 0x18) = (int)g_slow.size();
}
static int StationOf(void* o) { return o == g_station[0] ? 0 : 1; }
static FObj* BoxOf(int i) { return FLD(g_station[i], 0x28, FObj*); }
static void PodLeaves(int i) {  // ContainerLeave
    FObj* s = g_station[i]; if (!BoxOf(i) || FLD(s, 0x31, bool) || FLD(s, 0x30, bool) || FLD(s, 0x32, bool)) return;
    FLD(s, 0x30, bool) = true; g_tubeT[i] = NowSec();
}
static void PodComes(int i) { FObj* s = g_station[i]; if (BoxOf(i)) return; FLD(s, 0x28, FObj*) = New(&kBox); FLD(s, 0x31, bool) = true; g_tubeT[i] = NowSec(); }
static void Extract(int i) {  // Facility.ExtractLoot, then the pod is gone
    for (FObj* st : g_boxItems[i]) { g_paid.push_back(FLD(st, O_ST_DEF, FObj*)->name); Kill(st->go); }
    g_boxItems[i].clear(); BoxOf(i)->cached = nullptr; FLD(g_station[i], 0x28, FObj*) = nullptr;
}
static void RunPods() {
    for (int i = 0; i < 2; i++) {
        FObj* s = g_station[i]; double t = NowSec() - g_tubeT[i];
        if (FLD(s, 0x31, bool) && t > 0.4) FLD(s, 0x31, bool) = false;
        if (FLD(s, 0x30, bool) && t > 0.3) FLD(s, 0x30, bool) = false, FLD(s, 0x32, bool) = true;
        if (FLD(s, 0x32, bool) && t > 0.7) { FLD(s, 0x32, bool) = false; Extract(i); }
    }
}
// Sec boxes, each with a chip in it: 0 the host pulls, 1 the friend shoots, 2 the host only touches and the friend pulls, 3 nobody
static FClass kNodeC{"SecurityNode"};
static FObj *g_node[4], *g_chip[4];  // g_chip: the Storable; the friend's copies are other objects
static int g_powerSets = 0, g_chipFalls = 0;
static const char* kChipDef[4] = {"Item_ChipA", "Item_ChipB", "Item_ChipC", "Item_ChipD"};
static void MakeNodes() {
    for (int i = 0; i < 4; i++) {
        FObj* n = g_node[i] = New(&kNodeC); n->go = New(&kGO); n->go->pos = {120.f + 5 * i, 1, 50}; FLD(n, 0x28, bool) = true; FLD(n, 0x2c, float) = 0.1f;
        g_chip[i] = MakeItem(kChipDef[i], {120.f + 5 * i, 1, 50.1f}, 1); VrbOf(g_chip[i])->kin = true;
        n->go->comps = {n, CompOf(g_chip[i]->go, &kInter)};
    }
    H.mGetParent = MI(+[](Il2CppObject* t, const MethodInfo*) -> Il2CppObject* { for (int i = 0; i < 4; i++) if (g_chip[i]->go == (FObj*)t) return (Il2CppObject*)g_node[i]->go; return nullptr; });
    if (getenv("CHIPS_OFF")) return;
    W.nodeOk = true; W.nodeType = (Il2CppObject*)&kNodeC; W.offPowered = 0x28 - 0x18 + offsetof(FObj, f); W.offPullDist = 0x2c - 0x18 + offsetof(FObj, f); W.mSetPower = MI(120); W.mRemoveFuse = MI(121);
}
// 44: relay boxes
static FClass kSockC{"DetachablePlugSocket"}, kPlugC{"DetachablePlug"}, kPlugColC{"DetachablePlugCollider"}, kColC{"Collider"};
static FObj *g_rsock[2], *g_plug[2];
static int g_relayIns = 0, g_relayOuts = 0;
static bool SockHas(int i) { return FLD(g_rsock[i], 0x50, bool); }
static void PlugIn(FObj* so, FObj* plug) {  // OnTriggerEnter: PluggedIn pulls it in
    FLD(so, 0x80, FObj*) = CompOf(plug->go, &kPlugColC); FLD(plug, 0x28, bool) = true; FLD(so, 0x50, bool) = true; plug->go->pos = so->go->pos; }
static void PlugOut(FObj* so) {  // OnTriggerExit
    FObj* pc = FLD(so, 0x80, FObj*); if (!pc) return; FLD(FLD(pc, 0x20, FObj*), 0x28, bool) = false; FLD(so, 0x50, bool) = false; FLD(so, 0x80, FObj*) = nullptr; }
static void MakeRelays(bool host) {
    for (int i = 0; i < 2; i++) {
        FObj* so = g_rsock[i] = New(&kSockC); so->go = New(&kGO); so->go->pos = {150.f + 2 * i, 1, 50}; so->go->comps = {so}; FLD(so, 0x78, int) = 3;
        FObj* go = New(&kGO, "Module_Relay(Clone)"); go->pos = {160.f + i, 0, 50};
        FObj *p = g_plug[i] = New(&kPlugC), *pc = New(&kPlugColC), *c = New(&kColC);
        p->go = pc->go = c->go = go; go->comps = {p, pc, c}; FLD(pc, 0x20, FObj*) = p; FLD(pc, 0x28, int) = 3;
    }
    PlugIn(g_rsock[host ? 0 : 1], g_plug[0]);
    if (getenv("RELAY44_OFF")) return;
    RL.tried = RL.ok = true; RL.socketType = (Il2CppObject*)&kSockC; RL.plugType = (Il2CppObject*)&kPlugC; RL.plugColType = (Il2CppObject*)&kPlugColC; RL.colliderType = (Il2CppObject*)&kColC;
    auto o = [](int off) { return (size_t)(off - 0x18 + offsetof(FObj, f)); };
    RL.offHasPlug = o(0x50); RL.offSockType = o(0x78); RL.offPlugCol = o(0x80); RL.offColPlug = o(0x20); RL.offColType = o(0x28); RL.offPlugged = o(0x28);
    RL.mEnter = MI(150); RL.mExit = MI(151); g_relaySettle = 1.5;
}
static FClass kPropL{"BreakableProp"}, kPropTypeL{"BreakableProp"}; static FObj *g_propL, *g_grinds7[8]; static int g_searches = 0, g_propBreaks = 0; static bool g_scan7 = false, g_hub7 = false;  // 7 (SpreadScan)
static bool LevelInvoke(const MethodInfo* m, void* self, void** a, Il2CppObject** out) {
    *out = nullptr;
    if (!m) return false;
    if (MaprInvoke(m, self, a, out)) return true;  // 15 (mapr.inc)
    if (m == LV.mShow) { g_leverDraws++; return true; }
    if (g_propL && m == W.mBreak) { FLD((FObj*)self, 0x20, bool) = true; g_propBreaks++; return true; }
    if (m == TP.mPlay) { g_tippyParts++; return true; }
    if (ChiprInvoke(m, self, a, out)) return true;  // 93 (chipr.inc)
    if (m == AT.mOpen || m == AT.mClose) { FLD((FObj*)self, 0x20, FObj*)->active = m == AT.mOpen; return true; }
    if (m == (const MethodInfo*)&g_listAdd) { std::string s = ((FObj*)a[0])->name; g_paid.push_back(s.substr(0, s.find(';'))); return true; }
    if (m == TB.mStored) { int i = self == BoxOf(0) ? 0 : 1; *out = (Il2CppObject*)MkList(g_boxItems[i]); return true; }
    if (m == TB.mPlay) { if (g_extruderL && self == FLD(g_extruderL, 0x28, FObj*)) g_exVfx++; else g_grindVfx++; return true; }
    if (g_audioL && m == FX.mParamsCtor) return true;  // only in this scenario: gear has its own
    if (g_audioL && m == FX.mPlay) {  // Audio.PlaySound(guid, params): only the grinder's loop is played here
        Vec3 w = FLD((FObj*)a[1], 0x18, Vec3);
        if (((uint8_t*)a[0])[0] == 0x90) { g_exSounds += FLD((FObj*)a[1], 0x10, FObj*) == g_extruderL->go; *out = (Il2CppObject*)New(&kPlayingL); return true; }  // the dispenser's
        g_grindSounds++; g_grindSoundRight = ((uint8_t*)a[0])[0] == 0x67 && ((uint8_t*)a[0])[15] == 0x76 && fabsf(w.z - 60) < 0.01f && FLD((FObj*)a[1], 0x10, FObj*) == g_grind->go;
        *out = (Il2CppObject*)New(&kPlayingL); return true; }
    if (m == TB.mStop) { g_grindVfxEnd = NowSec(); return true; }
    if (g_audioL && m == (const MethodInfo*)&g_stopL) { g_grindStops++; g_grindSoundEnd = NowSec(); return true; }
    if (m == TB.mLeave) { PodLeaves(StationOf(self)); return true; }
    if (m == TB.mSummon) { PodComes(StationOf(self)); return true; }
    if (m == WE.mSlow) { AddSlow({*(float*)a[0], (float)NowSec(), *(float*)a[1], *(float*)a[2], *(float*)a[3], *(bool*)a[4], 99}); return true; }
    if (m == RL.mEnter) { FObj* c = (FObj*)a[0]; if (!FLD((FObj*)self, 0x80, FObj*)) PlugIn((FObj*)self, FLD(CompOf(c->go, &kPlugColC), 0x20, FObj*)); g_relayIns++; return true; }
    if (m == RL.mExit) { FObj* pc = FLD((FObj*)self, 0x80, FObj*); if (pc && pc->go == ((FObj*)a[0])->go) PlugOut((FObj*)self); g_relayOuts++; return true; }
    if (m == W.mSetPower) { FLD((FObj*)self, 0x28, bool) = *(bool*)a[0]; g_powerSets++; return true; }
    if (m == W.mRemoveFuse) {  // SecurityNode.RemoveFuse
        FObj* go = ((FObj*)a[2])->go; if (a[0] || *(bool*)a[1]) { fprintf(stderr, "FAIL: a hand or a hit that isn't there\n"); return true; }
        VrbOf(CompOf(go, &kStorable))->kin = false; go->pos.y = 0; FLD((FObj*)self, 0x28, bool) = false; g_chipFalls++; return true; }
    if (m == WE.mStopAll) { g_stopped++; return true; }
    if (m == WE.mStart) { g_starts++; return true; }
    if (m == WE.mVfx) { g_vfx++; *out = (Il2CppObject*)New(&kObj); return true; }
    if (m == WE.mStormMain || m == WE.mGravMain) { *out = (Il2CppObject*)New(&kObj); return true; }
    if (m == WE.mParticles) { ((FObj*)a[0])->active = *(bool*)a[1]; return true; }
    return false;
}
// 7: a level of its own, scanned by WorldFrame itself: how many searches one frame makes
static void* LevelFind(Il2CppObject* type, int inactive, int sort, const MethodInfo* m) {
    g_searches++;
    if (g_scan7 && type == (Il2CppObject*)&kPropL) return MkArray({g_propL});
    if (g_scan7 && type == (Il2CppObject*)&kGrind) return MkArray({g_grinds7[0], g_grinds7[1], g_grinds7[2], g_grinds7[3], g_grinds7[4], g_grinds7[5], g_grinds7[6], g_grinds7[7]});
    if (type == (Il2CppObject*)&kStation) return MkArray({g_station[0], g_station[1]});
    if (type == (Il2CppObject*)&kLeverC) return MkArray({g_lever[0], g_lever[1], g_lever[2], g_lever[4], g_lever[3]});
    if (type == (Il2CppObject*)&kTippyC) return MkArray({g_tippy});
    if (type == (Il2CppObject*)&kAtmC) return MkArray({g_atm});
    if (type == (Il2CppObject*)&kAlarmC) return MkArray({g_alarmB});
    if (type == (Il2CppObject*)&kSpawnerL) return MkArray({g_spawnerL});
    if (type == (Il2CppObject*)&kHandleC) return IsHost() ? MkArray({g_handle[0], g_handle[1], g_handle[2], g_handle[3], g_handle[4]}) : MkArray({g_handle[4], g_handle[3], g_handle[2], g_handle[1], g_handle[0]});  // each game finds them in its own order
    if (type == (Il2CppObject*)&kAudioL) return MkArray({g_audioL});
    if (type == (Il2CppObject*)&kSockC) return MkArray({g_rsock[0], g_rsock[1]});
    if (type == (Il2CppObject*)&kPlugC) return MkArray({g_plug[0], g_plug[1]});
    if (type == (Il2CppObject*)&kNodeC) return MkArray({g_node[0], g_node[1], g_node[2], g_node[3]});
    if (type == (Il2CppObject*)&kGrind) return MkArray({g_grind});
    if (type == (Il2CppObject*)&kExtruderL) return MkArray({g_extruderL});
    if (type == (Il2CppObject*)&kStormC) return MkArray({g_stormObj});
    if (type == (Il2CppObject*)&kGravC) return MkArray({g_gravObj});
    if (type == (Il2CppObject*)&kHubC) return g_hub7 ? MkArray({g_propL}) : MkArray({});
    return f_findByType(type, inactive, sort, m);
}

static int SpreadScan() {
    int failures = 0;
    auto check = [&](bool ok, const char* what) { printf("  %-76s %s\n", what, ok ? "OK" : "FAIL"); if (!ok) failures++; };
    auto stateWas = R.offGrState; auto hubWas = R.Hub; uint32_t sceneWas = g_runScene; bool propWas = W.propOk;
    W.tried = VD.tried = true; W.propOk = true; W.propType = (Il2CppObject*)&kPropL; W.offBroken = 0x20 - 0x18 + offsetof(FObj, f); W.mBreak = MI(170);
    g_propL = New(&kPropTypeL); g_propL->go = New(&kGO); g_propL->go->pos = {3, 0, 3};
    R.Hub = (Il2CppClass*)&kHubC; R.offGrState = 0x60 - 0x18 + offsetof(FObj, f); g_runScene = 9; g_sceneSince = NowSec();
    for (auto*& g : g_grinds7) { g = New(&kGrind); g->go = New(&kGO); g->go->pos = {200, 0, 200}; FLD(g, 0x60, uint8_t) = 1; }
    g_scan7 = true;
    std::vector<VendoHere> vendos; vendos.swap(g_vendos);  // chipr.inc's
    int worst = 0, before = 0; bool usedEarly = false;
    for (double t0 = NowSec(); NowSec() - t0 < 2.6;) {
        g_searches = 0;
        WorldFrame(9);
        if (g_searches > worst) worst = g_searches;
        if (!before++) {  // the friend broke it, and says so while this game still looks around
            Ev e = {}; e.type = EV_WORLD; e.a = WK_PROP; e.b = 1; e.f[0] = 3; e.f[2] = 3; memcpy(&e.f[3], &g_w.level, 4);
            OnWorldEvent(e);
            usedEarly = g_propBreaks > 0;
        }
        usedEarly |= g_propBreaks && !g_w.scans;
        usleep(11000);
    }
    int kept = 0, linked = 0;
    for (auto* g : g_grinds7) kept += FLD(g, 0x60, uint8_t);
    for (auto& l : g_syncLevers) linked += l.lever != 0;
    printf("  (searches of the scene in one frame, at most: %d)\n", worst);
    check(worst <= 1, "a level's start: never more than one search of the scene in a frame (7)");
    check(g_propBreaks == 1 && !usedEarly, "...what the friend broke meanwhile breaks here, once, after everything was looked for");
    check(g_tubes.size() == 2 && g_grinders.size() == 8 && g_dispensers.size() == 1 && g_we.storm && g_we.gravity && g_alarmBtns.size() == 1 && g_atms.size() == 1,
          "...and everything is found all the same");
    check(!LV.ok || ((int)g_syncLevers.size() == 5 && linked == 5), "...each handle with its lever");
    check(kept == 0, "...and the grinders outside the Hub let nobody keep anything (69)");
    // and in the Hub, whose grinders let you keep things all the time: they mustn't take every frame's search
    g_hub7 = true; g_runScene = 10; g_sceneSince = NowSec();
    for (auto* g : g_grinds7) FLD(g, 0x60, uint8_t) = 1;
    for (double t0 = NowSec(); NowSec() - t0 < 1.5; usleep(11000)) WorldFrame(10);
    kept = 0;
    for (auto* g : g_grinds7) kept += FLD(g, 0x60, uint8_t);
    check(kept == 8 && (!LV.ok || g_syncLevers.size() == 5), "...in the Hub its grinders stay as they are, and the levers are found too");
    g_hub7 = false;
    ForgetWorld(); g_w = {}; g_early.clear();
    vendos.swap(g_vendos);
    g_scan7 = false; R.offGrState = stateWas; R.Hub = hubWas; g_runScene = sceneWas; W.propOk = propWas; W.mBreak = nullptr; g_leverLevel = 0;
    return failures;
}

// Both pretend games count from the same moment, the joiner `later` seconds after the host
static double SameStart(bool host, double later) {
    const double now = NowSec();
    if (host) { if (FILE* f = fopen("../start.new", "w")) { fprintf(f, "%.6f", now); fclose(f); rename("../start.new", "../start"); } return now; }
    for (int i = 0; i < 300; i++, usleep(10000)) if (FILE* f = fopen("../start", "r")) { double at = 0; const bool ok = fscanf(f, "%lf", &at) == 1; fclose(f); if (ok) return at + later; }
    return NowSec();
}
static int Level(bool host, double secs) {
    il2cpp_class_get_parent = [](Il2CppClass* k) { return k == (Il2CppClass*)&kFacC ? (Il2CppClass*)&kFacPar : k == (Il2CppClass*)&kTimeC ? (Il2CppClass*)&kTimePar :
        NonUnity(k) || k == (Il2CppClass*)&kFacPar || k == (Il2CppClass*)&kTimePar || k == (Il2CppClass*)&kLootList ? (Il2CppClass*)nullptr : (Il2CppClass*)&kUnityObj; };
    il2cpp_class_get_field_from_name = [](Il2CppClass* k, const char*) { return k == (Il2CppClass*)&kFacPar || k == (Il2CppClass*)&kTimePar ? (FieldInfo*)k : (FieldInfo*)nullptr; };
    il2cpp_field_static_get_value = [](FieldInfo* f, void* v) { *(FObj**)v = f == (FieldInfo*)&kFacPar ? g_facility : g_timeMgr; };
    il2cpp_class_get_methods = [](Il2CppClass* k, void** it) -> const MethodInfo* {
        if (*it || (k != (Il2CppClass*)&kFirearm && k != (Il2CppClass*)&kLootList && k != (Il2CppClass*)&kPlayingL)) return nullptr;
        *it = (void*)1; if (k == (Il2CppClass*)&kPlayingL) return (const MethodInfo*)&g_stopL; return k == (Il2CppClass*)&kLootList ? (const MethodInfo*)&g_listAdd : (const MethodInfo*)&g_getBarrels; };
    static const Il2CppAssembly* asms[1] = {nullptr};
    il2cpp_domain_get = []() -> Il2CppDomain* { return nullptr; };
    il2cpp_domain_get_assemblies = [](Il2CppDomain*, size_t* n) -> const Il2CppAssembly** { *n = 1; return asms; };
    il2cpp_assembly_get_image = [](const Il2CppAssembly*) -> const Il2CppImage* { return nullptr; };
    il2cpp_class_from_name = [](const Il2CppImage*, const char*, const char* n) { return !strcmp(n, "HubManager") ? (Il2CppClass*)&kHubC : (Il2CppClass*)nullptr; };
    il2cpp_class_get_type = [](Il2CppClass* k) { return (const Il2CppType*)k; };
    il2cpp_type_get_object = [](const Il2CppType* t) { return (Il2CppObject*)t; };
    H.mFindByType = MI(LevelFind); g_sandAfter = 7.3; g_sandEvery = 0.5;
    NA.offInStorage = 0x70;
    TB.tried = TB.ok = TB.payOk = true; TB.type = (Il2CppObject*)&kStation; TB.grinderType = (Il2CppObject*)&kGrind; TB.Facility = (Il2CppClass*)&kFacC;
    TB.offCan = 0x20; TB.offBox = 0x28; TB.offClosing = 0x30; TB.offArriving = 0x31; TB.offLeaving = 0x32; TB.offLoot = 0x20; TB.offGrinding = 0x20;
    TB.mPresent = MI(+[](Il2CppObject* o, const MethodInfo*) { return FLD((FObj*)o, 0x28, FObj*) != nullptr && !FLD((FObj*)o, 0x31, bool); });
    TB.mSummon = MI(101); TB.mLeave = MI(102); TB.mStored = MI(103); TB.mPlay = MI(104); TB.mStop = MI(105); TB.offThrottle = 0x24; TB.offGrindVfx = 0x28;
    WE.tried = WE.timeOk = WE.stormOk = WE.gravOk = true; WE.Time = (Il2CppClass*)&kTimeC; WE.Storm = (Il2CppClass*)&kStormC; WE.Gravity = (Il2CppClass*)&kGravC;
    WE.offList = 0x20; WE.sdScale = 0; WE.sdStart = 4; WE.sdLong = 8; WE.sdIn = 12; WE.sdOut = 16; WE.sdMove = 20; WE.sdMerge = 24; WE.sdSize = 28;
    WE.mNow = MI(+[](const MethodInfo*) { return (float)NowSec(); });
    WE.mSlow = MI(110); WE.mStopAll = MI(111); WE.mStart = MI(112); WE.mVfx = MI(113); WE.mStormMain = MI(114); WE.mGravMain = MI(115); WE.mParticles = MI(116);
    WE.stSlowest = 0x20; WE.stFastest = 0x24; WE.stSlowVfx = 0x28; WE.stFastVfx = 0x30; WE.offWeight = 0x20;
    WE.grIncVfx = 0x20; WE.grDecVfx = 0x28; WE.grIncPart = 0x30; WE.grDecPart = 0x38; WE.grMul = 0x40; WE.grInc = 0x44; WE.grEase = 0x48;
    g_facility = New(&kFacC); g_timeMgr = New(&kTimeC); g_grind = New(&kGrind);
    g_grind->go = New(&kGO); g_grind->go->pos = {0.4f, 0, 60}; FLD(g_grind, 0x28, FObj*) = New(&kVol);
    FLD(g_facility, 0x20, FObj*) = New(&kLootList);
    g_slowList = New(&kObj); FLD(g_timeMgr, 0x20, FObj*) = g_slowList; g_slowList->mon = nullptr; g_slowList->cached = nullptr;
    for (int i = 0; i < 2; i++) {
        g_station[i] = New(&kStation); g_station[i]->go = New(&kGO); g_station[i]->go->pos = {10.f * i, 0, 30};
        FLD(g_station[i], 0x20, bool) = true; FLD(g_station[i], 0x28, FObj*) = New(&kBox);
    }
    MakeNodes();
    MakeRelays(host);
    MaprSetup();  // 15 (mapr.inc)
    ChiprSetup(host);  // 93 (chipr.inc)
    for (int i = 0; i < 3; i++) {
        g_lever[i] = New(&kLeverC); g_lever[i]->go = New(&kGO); g_lever[i]->go->pos = {10.f * i + 1.2f + 5.f * i, 1, 30};
        g_handle[i] = New(&kHandleC); FLD(g_lever[i], 0x20, FObj*) = g_handle[i]; FLD(g_lever[i], 0x2c, bool) = true;
    }
    for (int i = 3; i < 5; i++) {
        g_lever[i] = New(&kLeverC); g_lever[i]->go = New(&kGO); g_lever[i]->go->pos = {40, 1, 30};
        g_handle[i] = New(&kHandleC); g_handle[i]->go = New(&kGO); g_handle[i]->go->pos = {40, 1, 30};
        FLD(g_handle[i], 0x20, FObj*) = New(&kObj); FLD(FLD(g_handle[i], 0x20, FObj*), O_IN_GRAB, bool) = true; HoldLever(i, false);
        FLD(g_lever[i], 0x20, FObj*) = g_handle[i]; FLD(g_lever[i], 0x2c, bool) = true;
    }
    LV.mShow = MI(160);
    // a lever away from the pods (one that starts something), moved by hand
    g_handle[2]->go = New(&kGO); g_handle[2]->go->pos = g_lever[2]->go->pos; FLD(g_handle[2], 0x20, FObj*) = New(&kObj); HoldLever(2, false);
    LV.tried = LV.ok = true; LV.handleType = (Il2CppObject*)&kHandleC; LV.leverType = (Il2CppObject*)&kLeverC;
    LV.offInter = 0x20; LV.offPos = 0x58; LV.offVel = 0x5c; LV.offRest = 0x48; LV.offHands = 0x60; LV.offLever = 0x20; LV.offCan = 0x2c;
    if (getenv("LEVERS_OFF")) LV.ok = false;
    g_tippy = New(&kTippyC); g_tippy->go = New(&kGO); g_tippy->go->pos = {40, 1, 30}; FLD(g_tippy, 0x20, int) = 5;
    g_atm = New(&kAtmC); g_atm->go = New(&kGO); g_atm->go->pos = {44, 1, 30}; FLD(g_atm, 0x20, FObj*) = New(&kGO); FLD(g_atm, 0x20, FObj*)->active = false;
    FLD(g_atm, 0x28, FObj*) = New(&kGO); FLD(g_atm, 0x28, FObj*)->pos = {44, 1, 30.3f};
    g_spawnerL = New(&kSpawnerL); g_spawnerL->pos = {120, 1, 50}; IT.spawnerType = (Il2CppObject*)&kSpawnerL;
    AT.tried = true; AT.ok = !getenv("ATM_OFF"); AT.type = (Il2CppObject*)&kAtmC; AT.offMenu = 0x20; AT.offOut = 0x28; AT.mOpen = MI(140); AT.mClose = MI(141);
    g_alarmB = New(&kAlarmC); g_alarmB->go = New(&kGO); g_alarmB->go->pos = {48, 1, 30}; g_physB = New(&kPhysBtn); g_btnRb = New(&kBtnRb); FObj* bpart = New(&kObj); bpart->go = New(&kGO); bpart->go->comps = {g_btnRb};
    FLD(g_alarmB, 0x28, FObj*) = g_physB; FLD(g_physB, 0x20, FObj*) = bpart; FLD(g_physB, 0x28, int) = 1;
    AB.tried = true; AB.ok = !getenv("ALARMBTN_OFF"); AB.type = (Il2CppObject*)&kAlarmC; AB.rbType = (Il2CppObject*)&kBtnRb; AB.offButton = 0x28; AB.offAgent = 0x54; AB.offProg = 0x5c; AB.offPart = 0x20; AB.offAxis = 0x28; AB.offPressed = 0x79;
    TP.tried = true; TP.ok = !getenv("TIPPY_OFF"); TP.type = (Il2CppObject*)&kTippyC; TP.offMetal = 0x20; TP.offSpawn = 0x24; TP.offFill = 0x28;
    TP.offFillLever = 0x30; TP.offSpawnLever = 0x38; TP.offSpout = 0x40; TP.offKnob = 0x48; TP.offLoadable = 0x50; TP.offParticle = 0x58; TP.offFollow = 0x60; TP.offActivated = 0x38;
    TP.dlGo = 0x20; TP.dlLoad = 0x28; TP.dlItems = 0x30; TP.dlIndex = 0x38; TP.kPos = 0x20; TP.kIndex = 0x24; TP.mPlay = MI(161); TP.offBodies = 0x68;
    FLD(g_tippy, 0x30, FObj*) = g_lever[3]; FLD(g_tippy, 0x38, FObj*) = g_lever[4];
    g_spout = New(&kGO); g_spout->pos = {40.5f, 1, 30}; FLD(g_tippy, 0x40, FObj*) = g_spout;
    g_knob = New(&kObj); FLD(g_tippy, 0x48, FObj*) = g_knob; FLD(g_tippy, 0x58, FObj*) = New(&kVol); FLD(g_tippy, 0x58, FObj*)->go = New(&kGO);
    g_audioL = New(&kAudioL); TB.offGrindSound = 0x30; for (int i = 0; i < 16; i++) FLD(g_grind, 0x30 + i, uint8_t) = 0x67 + i;
    g_runScene = 7;
    g_extruderL = New(&kExtruderL); g_extruderL->go = New(&kGO); g_extruderL->go->pos = {0.2f, 2.6f, 60.3f}; FLD(g_extruderL, 0x28, FObj*) = New(&kVol);
    TB.extruderType = (Il2CppObject*)&kExtruderL; TB.offExVfx = 0x28; TB.offExSound = 0x30; TB.offExMouth = 0x40; FLD(g_extruderL, 0x40, FObj*) = g_extruderL->go;  // its opening: 2.6 m up
    for (int i = 0; i < 16; i++) FLD(g_extruderL, 0x30 + i, uint8_t) = 0x90 + i;
    FX.soundOk = true; FX.Audio = (Il2CppClass*)&kAudioL; FX.SoundParams = (Il2CppClass*)&kParamsL; FX.mParamsCtor = MI(132); FX.mPlay = MI(133);
    FX.spTransform = 0x10; FX.spWorld = 0x18;
    TB.leverType = (Il2CppObject*)&kLeverC; TB.offLever = 0x20; TB.offCanAct = 0x2c; TB.offHandlePos = 0x58; TB.offHandleVel = 0x5c;
    g_stormObj = New(&kStormC); FLD(g_stormObj, 0x20, float) = 0.2f; FLD(g_stormObj, 0x24, float) = 1.5f; FLD(g_stormObj, 0x28, FObj*) = New(&kVol); FLD(g_stormObj, 0x30, FObj*) = New(&kVol);
    g_gravObj = New(&kGravC); for (int o = 0x20; o <= 0x38; o += 8) FLD(g_gravObj, o, FObj*) = New(&kVol); FLD(g_gravObj, 0x40, float) = 1;
    FObj* farGun = nullptr; FObj* enemysGun = nullptr; FObj *trayRoot = nullptr, *trayGun = nullptr;
    auto paid = [](const char* n) { int c = 0; for (auto& s : g_paid) c += s == n; return c; };
    auto mine = [](const char* n) { FObj* st = MakeItem(n, {0, 1, 30}, 3); NetRegister((Il2CppObject*)VrbOf(st), nullptr, "picked up"); return st; };
    int failures = 0;
    auto check = [&](bool ok, const char* what) { printf("  %-76s %s\n", what, ok ? "OK" : "FAIL"); if (!ok) failures++; };
    failures += SpreadScan();  // 7 (both games: the clocks stay together)
    double start = SameStart(host, 0.2); std::vector<bool> done(256);  /* 200 on: chipr.inc */ bool scanned = false; bool leverOff = false;
    auto at = [&](int i, double t) { if (done[i] || NowSec() - start + (host ? 0 : 0.2) < t) return false; done[i] = true; return true; };
    FLD((FObj*)g_enemies[0].sosig, 0x38, FObj*) = New(&kObj); S.mBodyDead = MI(+[](Il2CppObject*, const MethodInfo*) { return false; }); S.offWearing = 0x60;  // alive
    float gravEase = 0; FObj *a1 = nullptr, *a2 = nullptr;
    auto grav = [&](float off) -> float& { return FLD(g_gravObj, (int)off, float); };
    while (NowSec() - start < secs) {
        double t = NowSec() - start + (host ? 0 : 0.2);  // the same clock for both
        if (!host && !g_havePeer) g_havePeer = ResolvePeer();
        Receive();
        // 62: the host goes to the Hub for a while (its game loads another scene: nothing of this one)
        bool away = host && t > 11.0 && t < 13.0;
        if (g_havePeer) {
            static uint32_t seq = 0; StatePacket sp = {}; memcpy(sp.magic, "H3C1", 4); sp.version = kProtocol; sp.seq = ++seq; sp.sceneHash = away ? 8 : 7;
            sp.head = {0, 1, 60, 0, 0, 0, 1}; if (g_localGrinding || (host && t > 13.0 && t < 13.5)) sp.flags |= 4;  // 61: back from the Hub's grinder, still saying so
            if (host && t > 13.0) sp.head.py = t < 13.6 ? 4.2f : 1.65f;  // 61: the game puts who comes out with their feet at the opening first, then lowers them
            SendNoLoss(&sp, sizeof(sp));
        }
        SendEvents(false);
        if (away) { usleep(11000); continue; }
        RunPods();
        ItemsFrame((Il2CppObject*)g_player, 7, true, 0.011f);
        g_w.level = g_netLevel; g_searchTurn = true;  // WorldFrame's
        if (host && t < 0.35) {  // 78: this box is off in the host's game from the start; the friend's question came early
            FLD(g_node[3], 0x28, bool) = false;
            static bool asked = false; if (!asked) { asked = true; Ev q = {}; q.type = EV_WORLD; q.a = WK_ASK; memcpy(&q.f[3], &g_w.level, 4); OnWorldEvent(q); }
        }
        if (!scanned && t > 0.4) { scanned = true; ScanTubes(); ScanWeather(); ScanWorld(7); g_w.scans = 1; ReplayEarlyWorld(); }
        ThingsFrame(NowSec());
        bool together = PeerLive() && E.peerSession && g_remote.sceneHash == 7;
        TubeFrame(NowSec(), together);
        GrinderFrame(together);
        LeverSyncFrame(NowSec(), g_w.level, together);
        TippyFrame(NowSec(), g_w.level, together);
        AtmFrame(NowSec(), g_w.level, together);
        AlarmBtnFrame(NowSec(), g_w.level, together);
        if (!g_w.since) g_w.since = NowSec();
        RelaysFrame(7);
        ChiprScene(host, t, at, check);  // 93 (chipr.inc)
        ChiprFrame(7);
        {  // 44: relay boxes
            auto inAt = [](int p, int so) { return FLD(g_plug[p], 0x28, bool) && g_plug[p]->go->active && Dist(g_plug[p]->go->pos, g_rsock[so]->go->pos) < 0.01f; };
            bool on = kRelayDispatched && !getenv("RELAY44_OFF");
            if (!host && at(84, 3.5)) check(!on || (SockHas(0) && !SockHas(1) && inAt(0, 0) && g_relayIns == 1 && g_relayOuts == 1),
                "relay boxes filled differently at the start: the joiner's relays are put where the host's are (44)");
            if (!host && at(85, 4.0)) PlugOut(g_rsock[0]);           // the joiner pulls its relay out
            if (!host && at(86, 4.6)) PlugIn(g_rsock[1], g_plug[0]); // ...and plugs it into the other socket
            if (host && at(85, 6.3)) check(!on || (!SockHas(0) && SockHas(1) && inAt(0, 1) && !FLD(g_plug[1], 0x28, bool) && g_relayIns == 1 && g_relayOuts == 1),
                "the friend moved a relay from one socket to another: the same here, with the same relay (44)");
            if (host && at(86, 7.0)) PlugOut(g_rsock[1]);            // the host pulls it out again
            if (!host && at(87, 8.6)) check(!on || (!SockHas(0) && !SockHas(1) && !g_plug[0]->go->active && g_relayIns == 1 && g_relayOuts == 2),
                "...the host pulled it out: out here too, and our relay hidden (the host has it); nothing sent back and forth");
            if (!host && on && at(89, 8.72)) { g_rl.peer ^= 1; RelaysFrame(7); check(g_plug[0]->go->active && g_rl.hidden.empty(), "the friend's game is gone with the relay they pulled out: ours is back (44)"); }
            if (!on && at(88, 8.7)) check(true, kRelayDispatched ? "(RELAY44_OFF: relay boxes as before)" : "(relay boxes: off until shareditems.inc reads NM 42)");
        }
        WeatherFrame(NowSec(), together);
        MsgPump();
        MaprTest(host, t, check);  // 15 (mapr.inc)
        {  // lever 2: the friend pulls it down and lets go (it springs back); then the host pulls it and leaves it down
            float& lp = FLD(g_handle[2], 0x58, float); float& lv = FLD(g_handle[2], 0x5c, float); bool can = FLD(g_lever[2], 0x2c, bool);
            static bool sawMid = false, firedHere = false;
            if (!host && t > 2.0 && t < 2.6) { HoldLever(2, true); lp = fminf(1, (float)(t - 2.0) / 0.6f); lv = 1.6f; }
            if (!host && t >= 2.6 && t < 3.5) { HoldLever(2, false); lp = fmaxf(0, lp - 0.03f); lv = lp > 0 ? -2.f : 0.f; }
            if (host && t > 2.2 && t < 2.55 && lp > 0.2f && lp < 0.95f) sawMid = true;
            if (host && t > 2.0 && t < 3.0 && lp > 0.9f && can) firedHere = true;
            {  // 103: an alarm button; the host presses it until the alarm, then lets go too early
                static double last = 0; double n = NowSec(); RunAlarmBtn(last ? fmin(0.04, n - last) : 0); last = n;  // this ring is full in 0.5 s, the game's in 2
                if (host) g_btnHand = (t > 3.4 && t < 4.4) || (t > 6.0 && t < 6.35);
                static float top = 0, top2 = 0, deep = 0; float pr = FLD(g_alarmB, 0x5c, float);
                if (t < 5.5) top = fmaxf(top, pr), deep = fminf(deep, FLD(g_physB, 0x20, FObj*)->pos.y); else if (t < 7.2) top2 = fmaxf(top2, pr);
                if (at(94, 5.39) || at(95, 7.39)) fprintf(stderr, "alarm button: alarms %d top %.3f %.3f deep %.4f pr %.3f kin %d y %.4f\n", g_alarmsSet, top, top2, deep, pr, g_btnRb->kin, FLD(g_physB, 0x20, FObj*)->pos.y);
                if (at(90, 5.4)) check(g_alarmsSet == (host ? 1 : 0) && deep < -0.015f && (host || (top > 0.5f && top < 1)), host ? "the host presses an alarm button: the alarm once (103)" : "...it goes in here too and its ring fills; the host's game sets the alarm off (103)");
                static float was = 0, step = 0, partIn = 0; float y = FLD(g_physB, 0x20, FObj*)->pos.y;
                if (!host && t > 3.0 && t < 5.3) { float d = fabsf(y - was); if (d > step) step = d; if (y < -0.001f && y > -0.0095f && g_btnRb->kin) partIn++; }
                was = y;
                if (!host && at(96, 5.45)) printf("  (alarm button: worst step %.4f of 0.02, %d frames shown on its way)\n", step, (int)partIn), check(step < 0.0065f && partIn >= 5, "...the button glides in and out here, also before it counts as pressed (103)");
                if (at(91, 7.4)) check(g_alarmsSet == (host ? 1 : 0) && top2 > 0.2f && top2 < 0.95f && pr < 0.01f && !g_btnRb->kin && fabsf(FLD(g_physB, 0x20, FObj*)->pos.y) < 0.001f, "let go of too early: no alarm, and the button springs back (103)");
                if (host && t > 7.6 && t < 7.9) check(!g_btnRb->kin || done[92], "...and nothing comes back as a press of the friend's (103)"), done[92] = true;
            }
            if (at(97, 8.6)) {  // N4: packets lost for 0.6 s while the friend's hand is on it
                AlarmBtn& b = g_alarmBtns[0]; float in = -0.018f; Ev e = {}; e.type = EV_ALARMBTN; memcpy(&e.a, &in, 4); e.b = 3u << 16; e.f[0] = b.at.x; e.f[1] = b.at.y; e.f[2] = b.at.z;
                OnAlarmBtnEvent(e); AlarmBtnFrame(NowSec(), g_w.level, true); bool held = g_btnRb->kin;
                b.got -= 0.6; AlarmBtnFrame(NowSec(), g_w.level, true);
                check(held && g_btnRb->kin, "nothing heard of the friend's hand on an alarm button for 0.6 s: it doesn't spring back (N4)");
                b.got -= 2; AlarmBtnFrame(NowSec(), g_w.level, true);
                check(!g_btnRb->kin, "...nothing for much longer: it does");
                OnAlarmBtnEvent(e); AlarmBtnFrame(NowSec(), g_w.level, true); held = g_btnRb->kin; e.a = e.b = 0; OnAlarmBtnEvent(e); AlarmBtnFrame(NowSec(), g_w.level, true);
                check(held && !g_btnRb->kin, "...and at once when they let go");
            }
            if (at(93, 7.9)) {  // 104: coins
                NetItem *mine = nullptr, *theirs = nullptr; auto* child = IT.mIsChildOf; IT.mIsChildOf = MI(+[](Il2CppObject* a, Il2CppObject* b, const MethodInfo*) { return a == b; });
                for (auto& n : g_net) if (UAlive(n.key) && !n.lookalike && KeyVrb(n.key) == n.key) (n.mine ? mine : theirs) = &n;
                static int paid; paid = 0; orig_CoinSlot = [](Il2CppObject*, Il2CppObject*, const MethodInfo*) { paid++; };
                if (theirs) { hk_CoinSlot(nullptr, theirs->key, nullptr); check(paid == 0, "a coin of the friend's in the slot isn't paid here as well (104)"); }
                if (mine) {
                    hk_CoinSlot(nullptr, mine->key, nullptr); check(paid == (theirs || !paid ? 1 : paid), "...your own is (104)");
                    auto* was = NA.mBehEnabled; int tries = mine->saveTries; bool dirty = mine->dirty; uint32_t f = M.nextFseq;
                    NA.mBehEnabled = MI(+[](Il2CppObject*, const MethodInfo*) { return false; });
                    SendSpawnOrState(*mine, NM_STATE, nullptr);
                    check(mine->dirty && mine->saveTries == tries && M.nextFseq == f, "a coin the slot is swallowing: the friend keeps the real copy (104)");
                    NA.mBehEnabled = was; mine->dirty = dirty;
                }
                IT.mIsChildOf = child; check(mine || theirs, "(there was an item to try the coin slot with)");
            }
            {  // 70: the tippy machine
                int& metal = FLD(g_tippy, 0x20, int); float& sp = FLD(g_tippy, 0x24, float); float& fl = FLD(g_tippy, 0x28, float);
                sp = fmaxf(0, sp - 0.011f * 2); fl = fmaxf(0, fl - 0.011f * 2);  // the flashes fade, as UpdateVFX does
                static bool sawSpawn = false, sawFill = false;
                if (host && sp > 0.5f) sawSpawn = true;
                if (!host && fl > 0.5f) sawFill = true;
                if (!host && at(60, 3.0)) {  // the friend makes a round: it comes out of the side
                    metal = 4, sp = 1;
                }
                if (!host && at(109, 6.2)) sp = 1, hk_StorableStart((Il2CppObject*)MakeItem("Item_TippyRound", {40.6f, 1, 30}, 4), nullptr);
                if (host && at(100, 6.8)) check(Count("Item_TippyRound") == 1, "...the round that came out of its side is here, before anyone picks it up (70)");
                if (host && at(61, 3.8)) check(metal == 5 && sawSpawn, "the friend made a round at a tippy machine: its flash here too, but our own metal stays (70)");
                if (host && at(62, 4.0)) metal = 2, fl = 1;  // we fill a magazine
                if (!host && at(63, 4.8)) check(metal == 4 && sawFill, "...and the host filled a magazine: the same here, our metal stays");
                if (host && at(101, 4.0)) FLD(g_knob, 0x24, int) = 2, FLD(g_knob, 0x20, float) = 2.f;
                if (!host && at(102, 4.8)) check(FLD(g_knob, 0x24, int) == 2 && FLD(g_knob, 0x20, float) == 2.f, "...and turned the knob: it's turned here too");
                // the friend pulls the lever that makes a round: that one moves here, not the other one, and both are theirs
                float &p3 = FLD(g_handle[3], 0x58, float), &p4 = FLD(g_handle[4], 0x58, float);
                auto grab = [](int i) -> bool& { return FLD(FLD(g_handle[i], 0x20, FObj*), O_IN_GRAB, bool); };
                static bool right = false, locked = false, wrong = false, counted = false;
                if (!host && t > 5.0 && t < 5.7) HoldLever(4, true), p4 = fminf(1, (float)(t - 5.0) / 0.3f);
                if (!host && t >= 5.7 && t < 5.9) HoldLever(4, false), p4 = 0;
                if (host && t > 5.2 && t < 5.8) { FLD(g_lever[4], 0x38, bool) |= p4 > 0.95f && FLD(g_lever[4], 0x2c, bool); right |= p4 > 0.6f; wrong |= p3 > 0.01f; counted |= FLD(g_lever[4], 0x38, bool); }
                if (host && at(103, 5.55)) locked = !grab(3) && !grab(4);
                if (host && at(104, 7.9)) check(right && !wrong && !counted, "the friend pulls one of a tippy machine's two levers: that one moves here, without making a round here (70)");
                if (host && at(105, 7.91)) check(locked && grab(3) && grab(4), "...neither of the two can be grabbed here meanwhile; afterwards both can");
                // their hand on a lever: the lever goes smoothly and the hand sits on it
                if (host && at(106, 9.7)) {
                    size_t k = 0; while (k + 1 < g_syncLevers.size() && g_syncLevers[k].part != 2) k++;
                    LeverEntry e = {{g_syncLevers[k].at.x, g_syncLevers[k].at.y, g_syncLevers[k].at.z}, 1.f, 0, (uint8_t)g_syncLevers[k].part, 2, {0, 0.1f, 0}, {0, 0, 0, 32767}};
                    char b[12 + sizeof(e)]; memcpy(b, kLeverMagic, 4); memcpy(b + 4, &E.peerSession, 4); memcpy(b + 8, &g_leverLevel, 4); memcpy(b + 12, &e, sizeof(e));
                    SyncLever& l = g_syncLevers[k]; Il2CppObject* o = il2cpp_gchandle_get_target(l.h); float& p = *(float*)((char*)o + LV.offPos); float was = p;
                    Vec3 hp = GetPos(CallObj0(H.mCompTransform, o)); Pose s[3]; int draws = g_leverDraws; float first = -1; bool up = true;
                    for (int i = 0; i < 24; i++) {
                        if (i % 3 == 0) OnLeverPacket(b, sizeof(b));
                        s[0] = s[1] = s[2] = Pose{hp.x + 0.2f, hp.y, hp.z, 0, 0, 0, 1}; float before = p; LeverHands(s, 0.011f); if (!i) first = p; up &= p >= before;
                    }
                    check(first < was + 0.4f && up && p > 0.99f && g_leverDraws >= draws + 24, "a lever the friend moves goes smoothly, every frame, not in steps");
                    check(fabsf(s[2].px - hp.x) < 0.001f && fabsf(s[2].py - hp.y - 0.1f) < 0.001f && s[1].px > hp.x + 0.19f, "...and the hand that holds it sits exactly on it (the other one is left alone)");
                    printf("  (lever: from %.2f, first %.2f, last %.2f, %d draws, only up %d)\n", was, first, p, g_leverDraws - draws, up);
                    p = was; l.got = l.busy = -1e9; l.glue = 0; LeversFrame(true);
                }
                // filling what the friend put in the bay: it's ours first, then its rounds are drawn for them
                if (host && at(107, 9.8)) {
                    auto* child = IT.mIsChildOf; IT.mIsChildOf = MI(+[](Il2CppObject* a, Il2CppObject* b, const MethodInfo*) { return a == b; });
                    FObj* it = Find("Item_TippyRound"); NetItem* n = it ? NetByKey((Il2CppObject*)VrbOf(it)) : nullptr;
                    if (n && !n->mine) {
                        uint32_t id = n->id; FObj* d = New(&kObj); FLD(d, 0x20, FObj*) = (FObj*)KeyGo(n->key); FLD(g_tippy, 0x50, FObj*) = d;
                        bool found = TippyItem((Il2CppObject*)g_tippy) == n;
                        for (auto& l : g_syncLevers) if (l.part == 1) l.heldAt = NowSec();
                        TippyFrame(NowSec(), g_w.level, true); n = NetById(id); bool took = n && n->mine;
                        fl = 1; TippyFrame(NowSec(), g_w.level, true); n = NetById(id);
                        check(found && took && n && NowSec() - n->fed < 0.5, "you fill what the friend put in the bay: it's yours first, so its rounds stay in (70)");
                        for (auto& l : g_syncLevers) if (l.part == 1) l.heldAt = -1e9;
                        FLD(g_tippy, 0x50, FObj*) = nullptr;
                    } else check(false, "(the friend's round is still here to try the bay with)");
                    IT.mIsChildOf = child;
                    {  // a copy in the bay was made anew: the machine lets go of the old one, or it never looks again
                        FObj *a = MakeItem("Item_Knife", {46, 1, 30}, 0), *b = MakeItem("Item_Knife", {46, 1, 31}, 0), *c = MakeItem("Item_Knife", {46, 1, 32}, 0), *d = New(&kObj);
                        FLD(d, 0x20, FObj*) = b->go; FLD(g_tippy, 0x50, FObj*) = d; char* l = MkList({VrbOf(a), VrbOf(b), VrbOf(c)}); FLD(g_tippy, 0x68, char*) = l;
                        TippyFrame(NowSec(), g_w.level, true); FObj** v = (FObj**)(*(char**)(l + 0x10) + 0x20);
                        bool kept = FLD(g_tippy, 0x50, FObj*) == d && *(int*)(l + 0x18) == 3; Kill(b->go); TippyFrame(NowSec(), g_w.level, true);
                        check(kept && !FLD(g_tippy, 0x50, FObj*) && *(int*)(l + 0x18) == 2 && v[0] == VrbOf(a) && v[1] == VrbOf(c) && !v[2], "a tippy machine lets go of a copy that was made anew, and only of that (70)");
                        FLD(g_tippy, 0x50, FObj*) = nullptr; FLD(g_tippy, 0x68, char*) = nullptr; Kill(a->go); Kill(c->go);
                    }
                }
                if (!host && at(108, 10.4)) check(g_tippyParts >= 1, "...and the friend sees the machine's particles on it");
                FObj* menu = FLD(g_atm, 0x20, FObj*);
                if (!host && at(64, 3.2)) menu->active = true;   // 71: the friend opens an ATM's withdraw menu
                if (host && at(65, 3.9)) check(menu->active && NearAtm({44, 1.1f, 30.3f}) && !NearAtm({44, 1, 32}), "the friend opened an ATM's withdraw menu: open here too; its coins are known (71)");
                if (host && at(66, 4.2)) menu->active = false;   // we close it
                if (!host && at(67, 4.9)) check(!menu->active, "...and the host closed it: closed here too");
            }
            if (host && at(52, 2.6)) check(sawMid, "the friend pulls a lever: it moves here too, as it goes (65)");
            if (host && at(53, 4.0)) check(!firedHere && lp < 0.02f, "...without firing here, and it springs back with theirs");
            if (host && at(54, 5.9)) check(can, "...and it can be pulled here again afterwards");
            if (host && t > 6.0 && t < 6.5) { HoldLever(2, true); lp = fminf(0.7f, 0.7f * (float)(t - 6.0) / 0.4f); lv = 1.f; }
            if (host && t >= 6.5 && t < 6.6) { HoldLever(2, false); lv = 0; }
            if (!host && at(55, 7.8)) check(fabsf(lp - 0.7f) < 0.02f && !can, "the host leaves a lever down: it stays down here too, and can't fire here");
            FObj* li = FLD(g_handle[2], 0x20, FObj*); bool& grabOk = FLD(li, O_IN_GRAB, bool);
            if (at(79, 0.5)) grabOk = true;
            static bool noGrabWhileTheirs = false;
            if (host && at(80, 2.4)) noGrabWhileTheirs = !grabOk;
            if (host && at(81, 5.0)) check(noGrabWhileTheirs && grabOk, "while the friend holds a lever it can't be grabbed here; afterwards it can (65)");
            // both take hold of it in the same moment: the joiner's hand lets go, the host keeps it
            if (t > 8.5 && t < 9.2 && (host || !li->forceDrops)) { HoldLever(2, true); lp = 0.3f + 0.2f * (float)(t - 8.5); lv = host ? 0.3f : -0.3f; }
            if (!host && li->forceDrops && t > 8.5 && t < 9.2) HoldLever(2, false);
            if (t >= 9.2 && t < 9.3) HoldLever(2, false);
            if (at(82, 9.6)) check(host ? li->forceDrops == 0 : li->forceDrops >= 1, host ? "both took hold of a lever at once: the host keeps it (65)" : "...and the joiner's hand lets go of it");
        }
        auto off = [&](int i) { return !FLD(g_node[i], 0x28, bool); };
        if (host) {
            if (at(40, 1.9)) Hover(0, g_chip[0]);
            if (at(41, 2.0)) Grab(0, g_chip[0]);
            if (at(42, 2.15)) FLD(g_node[0], 0x28, bool) = false;  // GrabbingFuseCoroutine: far enough out
            if (at(43, 2.8)) { Drop(0); g_chip[0]->go->pos = {121, 0, 52}; }
            if (at(44, 3.2)) Hover(0, g_chip[2]);
            if (at(45, 3.3)) { Grab(0, g_chip[2]); g_chip[2]->go->pos = {130, 1, 50.12f}; }
            if (at(46, 3.5)) { Drop(0); g_chip[2]->go->pos = {130, 1, 50.1f}; }
            if (at(47, 4.8)) check(!off(2), "a chip that was only touched: its box still has power");
            if (at(48, 9.5)) {
                check(off(0) && off(1) && off(2) && off(3), "Sec chips pulled or shot out by either: the same boxes are off (host)");
                check(g_chipFalls == 1 && g_powerSets == 1, "...the one the friend shot fell out here too, once; nothing came back as an echo");
                bool one = true; for (auto* d : kChipDef) one &= Count(d) == 1; check(one, "...every chip is there once (host)");
            }
        } else {
            if (at(40, 3.0)) { g_chip[1]->go->pos.y = 0; VrbOf(g_chip[1])->kin = false; FLD(g_node[1], 0x28, bool) = false; }  // shot
            if (at(83, 2.0)) check(off(3), "a Sec box off in the host's game from the start, asked about before the host looked: off here too (78)");
            if (at(41, 5.2)) if (FObj* c = Find("Item_ChipC")) Hover(0, c);
            if (at(42, 5.3)) if (FObj* c = Find("Item_ChipC")) check(Grab(0, c), "the chip the host let go of can be taken");
            if (at(43, 6.3)) Drop(0);
            if (at(49, 6.4)) if (FObj* c = Find("Item_ChipB")) Hover(0, c);
            if (at(46, 6.5)) if (FObj* c = Find("Item_ChipB")) Grab(0, c);  // the one that was shot out, picked up
            if (at(47, 6.8)) Drop(0);
            if (at(44, 7.0)) SendThing({0, WK_ASK, 0, {0, 0, 0}});  // as if we had just come in: all of it told again
            if (at(45, 9.5)) {
                check(off(0) && off(1) && off(2), "Sec chips pulled or shot out by either: the same boxes are off (friend)");
                printf("  (chip falls %d, power sets %d)\n", g_chipFalls, g_powerSets);
                check(g_chipFalls == 1 && g_powerSets == 2, "...each once, also when it's told again (78: and the one off from the start)");
                bool one = true; for (auto* d : kChipDef) one &= Count(d) == 1; check(one, "...every chip is there once (friend)");
            }
        }
        if (host) {
            if (at(0, 1.0)) { g_boxItems[0].push_back(mine("Item_Host1")); AddSlow({0.5f, (float)NowSec(), 2, 0.1f, 0.1f, true, 5}); }
            // GravityStormWeather.MainCoroutine: up in a second, there for a while, down in a second
            if (t > 1.5 && t < 4.0) gravEase = fminf(1, gravEase + 0.011f); else if (t >= 4.0) gravEase = fmaxf(0, gravEase - 0.011f);
            grav(0x40) = 1 + gravEase; grav(0x48) = gravEase; FLD(g_gravObj, 0x44, bool) = true; FLD(FLD(g_gravObj, 0x20, FObj*), 0x20, float) = gravEase * 0.8f;
            if (at(1, 4.9)) check(!BoxOf(0), "the friend sent the pod off: it left here too");
            if (!FLD(g_lever[0], 0x2c, bool)) leverOff = true;
            if (at(50, 4.9)) check(FLD(g_handle[0], 0x58, float) == 1.f && leverOff && FLD(g_handle[1], 0x58, float) == 0.f, "...and its lever swung over here too, without sending it off again; not another pod's (55)");
            if (at(51, 8.0)) check(FLD(g_lever[0], 0x2c, bool) && FLD(g_lever[1], 0x2c, bool), "...and it can be pulled again afterwards");
            if (at(2, 4.95)) check(paid("Item_Host1") == 1 && paid("Item_Fr1") == 1 && paid("Item_Fr2") == 0, "what both had in it is paid once; what the friend took out again isn't");
            if (at(3, 5.0)) { check(g_slow.size() == 2 && g_slow[1].merge == 99, "time the friend slowed is slow here too, once"); check(paid("Item_End") == 0, "what's in the other pod isn't paid yet"); PodComes(0); }
            if (at(4, 5.4)) {  // far from any spawner
                farGun = MakeItem("Item_Far", {50, 0, 50}, 5); hk_StorableStart((Il2CppObject*)farGun, nullptr);
                enemysGun = MakeItem("Item_Enemys", {60, 0, 50}, 5); hk_StorableStart((Il2CppObject*)enemysGun, nullptr);
                FObj* sosig = (FObj*)g_enemies[0].sosig; FLD(FLD(FLD(FLD(sosig, 0x40, FObj*), 0x50, FObj*), 0x58, FObj*), 0x60, FObj*) = enemysGun;
            }
            if (at(5, 6.0)) FLD(g_grind, 0x20, bool) = true;  // into the grinder
            if (at(14, 6.9)) { check(g_grindVfx == 0 && FLD(g_grind, 0x24, float) == 0, "your own grinder is left to the game"); FLD(g_grind, 0x20, bool) = false; }
            if (at(6, 6.3)) check(paid("Item_End") == 1 && paid("Item_Fr1") == 1, "the level ends: what the friend has in the last pod is paid, once");
            if (at(8, 0.3)) MakeItem("Item_Early", {70, 0, 50}, 4);  // loaded before you met: nobody was told
            if (at(7, 7.4)) check(g_stopped == 0, "the host's storms are left alone");
            if (at(9, 0.31)) MakeItem("Item_Both", {75, 0, 50}, 4);
            if (at(10, 9.2)) { check(Count("Item_Mine") == 1, "sandbox: what only the friend had is here now"); check(Count("Item_Both") == 1, "sandbox: what both had isn't doubled"); }
            // turns up in the spawner's tray, part of it (not free), and is taken out 1.4 s later
            if (at(11, 5.6)) {
                trayRoot = MakeItem("Item_TrayHolder", {90, 0, 50}, 4); trayGun = MakeItem("Item_InTray", {90, 0.1f, 50}, 4);
                FObj* comp = New(&kCompound); FLD(comp, O_COMP_ROOT, FObj*) = VrbOf(trayRoot);
                FLD(VrbOf(trayGun), O_VRB_PARENT, FObj*) = comp;
                hk_StorableStart((Il2CppObject*)trayGun, nullptr);
            }
            if (at(12, 7.0)) FLD(VrbOf(trayGun), O_VRB_PARENT, FObj*) = nullptr;  // taken out
            static FObj* falls = nullptr;  // 79: the spawner drops it from the air: 1.5 m down in 0.6 s
            if (at(77, 5.6)) { falls = MakeItem("Item_Falls", {121, 2.0f, 50.5f}, 4); hk_StorableStart((Il2CppObject*)falls, nullptr); }
            if (falls && t > 5.6 && t < 6.3) falls->go->pos.y = fmaxf(0.5f, 2.0f - 2.5f * (float)(t - 5.6));
            if (at(68, 5.6)) {  // 58: a vending machine spawns a gun with a scope on: one joined body, never "free"
                FObj* holder = MakeItem("Item_SpawnedGun", {120, 0.5f, 50.5f}, 4); FObj* spawned = MakeItem("Item_SpawnedScope", {120, 0.6f, 50.5f}, 4);
                FObj* comp = New(&kCompound); FLD(comp, O_COMP_ROOT, FObj*) = VrbOf(holder);
                FLD(VrbOf(spawned), O_VRB_PARENT, FObj*) = comp;
                hk_StorableStart((Il2CppObject*)spawned, nullptr);
            }
            // turned up after the first comparison, but wasn't shared: only the comparisons later find it, twice in a row
            if (at(13, 7.4)) NetNoteStorableStart((Il2CppObject*)MakeItem("Item_PutLater", {95, 0, 50}, 4));
        } else {
            if (at(0, 1.0)) { a1 = mine("Item_Fr1"); g_boxItems[0].push_back(a1); g_boxItems[1].push_back(mine("Item_End")); }
            if (at(1, 1.6)) { a2 = mine("Item_Fr2"); g_boxItems[0].push_back(a2); }
            if (at(2, 1.8)) check(g_slow.size() == 1 && g_slow[0].scale == 0.5f && g_vfx == 1, "the host's time storm slows time here too, with its look");
            if (at(3, 2.2)) g_boxItems[0].pop_back();
            if (at(4, 3.0)) PodLeaves(0);
            if (at(50, 8.0)) check(FLD(g_handle[0], 0x58, float) == 0.f && FLD(g_lever[0], 0x2c, bool), "the lever we pulled ourselves isn't swung by the mod");
            if (at(5, 3.3)) AddSlow({0.3f, (float)NowSec(), 1, 0.1f, 0.1f, false, 6});
            if (at(6, 3.6)) check(fabsf(grav(0x40) - 2) < 0.05f && fabsf(FLD(FLD(g_gravObj, 0x20, FObj*), 0x20, float) - 0.8f) < 0.05f && g_stopped == 2, "the host's gravity storm is here too, as strong; our own are held back");
            if (at(7, 6.4)) { check(BoxOf(0) && !FLD(g_station[0], 0x31, bool), "the host called a new pod: it came here too"); check(grav(0x40) == 1 && grav(0x48) == 0, "the gravity storm ended with the host's"); }
            if (at(14, 5.8)) check(FLD(g_grind, 0x24, float) == 0 && g_grindVfx == 0, "nobody in the grinder: it stands still");
            static int vfxBefore = -1; if (at(75, 12.95)) vfxBefore = g_grindVfx;
            if (at(76, 13.75)) check(vfxBefore >= 0 && g_grindVfx == vfxBefore, "the host arrives here out of a grinder: this grinder doesn't run as if they were leaving (61)");
            if (at(77, 13.7)) check(g_exVfx == 1 && g_exSounds == 1, "...but comes out of the dispenser at the top: its effects and sound play here, once (61)");
            if (at(126, 13.72)) { uint64_t g[2]; memcpy(g, (char*)g_extruderL + 0x30, 16); check(DispenserSound(g[0], g[1]) && !DispenserSound(g[0] + 1, g[1]), "3818: the sound of the dispenser that presses you out isn't sent as well: their game plays it by itself (PRESSONCE_OFF)"); }
            static bool hidden = false, peeked = false; static float top = 0;
            if (t > 13.3 && t < 16 && !away && PressLook() && !FriendInDispenser(NowSec()) && Pressing(NowSec())) { Pose q[3] = {g_remote.head, g_remote.left, g_remote.right}; PressOut(q, NowSec()); hidden = true; if (PressLinks()) { top = fmaxf(top, q[0].py); for (Pose& s : q) peeked |= s.py > g_pressMouth.y + 0.31f; } else { top = fmaxf(top, PressInside(q[0].py)); peeked |= PressInside(q[1].py) != q[1].py; } }
            if (t > 13.3 && t < 15 && !away && !PressLook()) { bool in = FriendInDispenser(NowSec()); float y = g_remote.head.py + g_arriveFrom * (float)fmax(0.0, 1.0 - (NowSec() - g_arriveAt) / kArriveTime); hidden |= in; if (!in) { peeked |= y > 2.65f; top = fmaxf(top, y); } }
            if (at(125, 15.0)) check(hidden && !peeked && top > 2.2f, "...hidden until their head is below the opening, then coming down out of it, never higher than inside the machine, 0.3 m over it (61)");
            if (at(121, 7.9)) check(g_grindSoundEnd > 0 && g_grindVfxEnd - g_grindSoundEnd > 0.2 && g_grindVfxEnd - g_grindSoundEnd < 0.45, "...its effects end 0.3 s after the sound is told to, as it fades out (61)");
            if (at(15, 6.7)) check(FLD(g_grind, 0x24, float) == 1 && g_grindVfx == 1, "the host goes through the grinder: it's at work here too");
            if (at(52, 6.75)) check(g_grindSounds == 1 && g_grindSoundRight && !g_grindStops, "...and its sound plays here, at the grinder (41)");
            if (at(16, 7.4)) FLD(g_grind, 0x24, float) = 0;  // what the game does when nobody is in it
            if (at(17, 7.5)) check(FLD(g_grind, 0x24, float) == 0 && g_grindVfx == 1, "...and stops again");
            if (at(53, 7.55)) check(g_grindSounds == 1 && g_grindStops == 1, "...and so does its sound, once");
            if (at(8, 7.6)) { check(g_slow.size() == 2, "a slowdown isn't sent back and forth"); check(Count("Item_Far") == 1, "what turned up far from a spawner in the sandbox is here"); check(Count("Item_Enemys") == 0, "what an enemy brought along isn't doubled"); }
            if (at(9, 0.3)) { MakeItem("Item_Both", {75, 0, 50}, 4); MakeItem("Item_Mine", {80, 0, 50}, 4); }
            if (at(10, 9.2)) { check(Count("Item_Early") == 1, "sandbox: what only the host had from the start is here now"); check(Count("Item_Both") == 1 && Count("Item_Mine") == 1, "sandbox: what both had isn't doubled"); }
            if (at(11, 6.5)) check(Count("Item_InTray") == 0, "sandbox: still in the tray, part of something: not shared yet");
            static FObj* orphan = nullptr;
            if (at(71, 9.6)) {  // 63: our copy of the host's gun is forgotten, but its object stays (as after a tug-of-war)
                FObj* g = Find("Item_Far"); NetItem* n = g ? NetByKey((Il2CppObject*)VrbOf(g)) : nullptr;
                if (n && !n->mine) { orphan = g; NoteLeftover(n->key); RemoveNet(n->id, false); }
            }
            if (at(72, 11.2)) check(orphan && !Live(orphan), "a copy's object left behind without its copy is removed: no ghost double (63)");
            if (at(69, 12.9)) {
                NetItem* n = nullptr; FObj* g = Find("Item_SpawnedGun");
                if (g) n = NetByKey((Il2CppObject*)VrbOf(g));
                check(n && n->mine, "the host left the sandbox: its gun left lying here is ours to look after, not frozen for good (62)");
            }
            static float fallTop = -1, fallEnd = -1;
            if (FObj* f = t > 6.0 && t < 9.5 ? Find("Item_Falls") : nullptr) { if (fallTop < 0) fallTop = f->go->pos.y; fallEnd = f->go->pos.y; }
            if (at(78, 9.6)) check(fallTop > 1.2f && fabsf(fallEnd - 0.5f) < 0.02f, "sandbox: what the spawner dropped from the air falls here too, and lands where it did (79)");
            if (at(68, 7.15)) check(Count("Item_SpawnedGun") == 1, "sandbox: a gun a vending machine spawned with a scope on is here at once, not only once picked up (58)");
            if (at(12, 8.6)) check(Count("Item_InTray") == 1, "sandbox: taken out of the tray a while later: shared then, without being picked up");
            if (at(13, 10.5)) { check(Count("Item_PutLater") == 1, "sandbox: compared again later: what the host has unshared is here too"); check(Count("Item_InTray") == 1 && Count("Item_Both") == 1, "...and nothing doubled by comparing again"); }
        }
        usleep(11000);
    }

    printf(failures ? "SOME FAILED\n" : "ALL OK\n");
    _exit(failures ? 1 : 0);
}
