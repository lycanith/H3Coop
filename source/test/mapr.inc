// 15, in the "level" scenario
#include <set>
static FClass kExplM{"Exploration"}, kGenM{"GridLevelGenerator"}, kGLvlM{"GeneratedLevel"}, kMapM{"FacilityMap3D"},
    kIconM{"MeshRenderer"}, kActM{"Action"};
static std::set<int> g_mpCells, g_mcCells;  // catch-up cells are on floor y = 7
static int g_mpRedraws = 0;
static FObj *g_mpMap, *g_mpIcon, *g_mpParent, *g_mpClone;
static FClass kMaprC{"Mapr"};
static FObj* g_mapr; static int g_msSwitches = 0, g_msSounds = 0, g_msDrawn = 0, g_msOrig = 0; static bool g_msPressed = false, g_msTheirs = false;
static bool ScanrInvoke(const MethodInfo* m, void* self, void** a, Il2CppObject** out);  // below
static bool MaprInvoke(const MethodInfo* m, void* self, void** a, Il2CppObject** out) {
    if (ScanrInvoke(m, self, a, out)) return true;
    if (m && self && self == g_mapr) {  // the Mapr in a hand
        if (m == MS.mSetOn) { FLD(g_mapr, 0x40, bool) = *(bool*)a[0]; g_msSwitches++; return true; }
        if (m == MS.mDisplay) { if (!FLD(g_mapr, 0x41, bool)) FLD(g_mapr, 0x41, bool) = true, g_msSounds++; return true; }
        if (m == MS.mMap) { g_msDrawn++; g_msPressed |= *(bool*)a[0] || *(int*)a[1]; FLD(FLD(g_mapr, 0x20, FObj*), 0x40, Vec3) = {-1, -1, -1}; return true; }  // centred on this game's player
    }
    if (MP.mExplore && m == MP.mExplore) {  // Exploration.ExploreCell(cell, ref isNew)
        V3i c = *(V3i*)a[0];
        *(bool*)a[1] = (c.y == 7 ? g_mcCells : g_mpCells).insert(c.x * 1000 + c.z).second;
        return true;
    }
    if (MP.mInvoke && m == MP.mInvoke) { g_mpRedraws++; return true; }  // Facility.onExplore -> SetExplorationDirty
    if (g_mpIcon && m == g_mInstantiateIn && a[0] == g_mpIcon) {  // Instantiate(playerIcon, parent, false)
        g_mpClone = New(&kIconM); g_mpClone->go = New(&kGO); FLD(g_mpClone->go, 0x60, FObj*) = (FObj*)a[1];
        *out = (Il2CppObject*)g_mpClone;
        return true;
    }
    return false;
}
static void ScanrSetup();  // below
static void MaprSetup() {
    ScanrSetup();
    if (getenv("MAPR_OFF")) return;
    MP.tried = MP.ok = MP.iconOk = true;
    MP.catchOk = !getenv("MAPRCATCH_OFF"); MP.offOldCell = 0x80;
    MP.offExpl = 0x60; MP.offLevelGen = 0x68; MP.offOnExplore = 0x70; MP.offSpawned = 0x78; MP.offGenLevel = 0x20; MP.offPlayerIcon = 0x28;
    // GeneratedLevel: cells of 4 m (WorldToCellPos), and the map's own units (WorldToCellPosFloat)
    MP.mToCell = MI(+[](Il2CppObject*, Vec3 p, const MethodInfo*) { return V3i{(int)floorf(p.x / 4), (int)floorf(p.y / 3), (int)floorf(p.z / 4)}; });
    MP.mToCellF = MI(+[](Il2CppObject*, Vec3 p, const MethodInfo*) { return Vec3{p.x / 4, p.y / 3, p.z / 4}; });
    MP.mExplore = MI(160); MP.mInvoke = MI(161); MP.mapType = (Il2CppObject*)&kMapM;
    if (!g_mInstantiateIn) g_mInstantiateIn = MI(162);
    FObj* gen = New(&kGenM); FLD(gen, 0x20, FObj*) = New(&kGLvlM);
    FLD(g_facility, 0x60, FObj*) = New(&kExplM); FLD(g_facility, 0x68, FObj*) = gen; FLD(g_facility, 0x70, FObj*) = New(&kActM);
    FLD(g_facility, 0x78, bool) = true;
    g_mpCells.insert(2 * 1000 + 15);  // cell 2 this game's player has explored already
    g_mcCells.insert(12 * 1000 + 20);  // ...and one of those the friend explored before
    g_mpParent = New(&kGO);
    g_mpMap = New(&kMapM); g_mpIcon = New(&kIconM); g_mpIcon->go = New(&kGO); FLD(g_mpIcon->go, 0x60, FObj*) = g_mpParent;
    FLD(g_mpIcon->go, 0x88, Vec3) = {0.5f, 0.5f, 0.5f}; FLD(g_mpIcon, 0x20, bool) = true;  // its size, and shown
    FLD(g_mpMap, 0x28, FObj*) = g_mpIcon;
}
// The pieces of Unity only the icon uses, given for the call alone (other parts of this scenario go without them)
template <class F> static void MaprCall(F f) {
    auto h = H; auto sc = U.mSetLocalScale;
    H.mFindByType = MI(+[](Il2CppObject* type, int, int, const MethodInfo*) -> void* { return type == (Il2CppObject*)&kMapM ? MkArray({g_mpMap}) : MkArray({}); });
    H.mGetParent = MI(+[](Il2CppObject* t, const MethodInfo*) { return (Il2CppObject*)FLD((FObj*)t, 0x60, FObj*); });
    H.mGetLocalScale = MI(+[](Il2CppObject* t, const MethodInfo*) { return FLD((FObj*)t, 0x88, Vec3); });
    U.mSetLocalScale = MI(+[](Il2CppObject* t, Vec3 v, const MethodInfo*) { FLD((FObj*)t, 0x88, Vec3) = v; });
    H.mRendEnabled = MI(+[](Il2CppObject* r, const MethodInfo*) { return FLD((FObj*)r, 0x20, bool); });
    H.mSetRendEnabled = MI(+[](Il2CppObject* r, bool on, const MethodInfo*) { FLD((FObj*)r, 0x20, bool) = on; });
    f();
    H = h; U.mSetLocalScale = sc;
}
// SCANR_OFF=1: as before, the copy stays dark
static FClass kScanrC{"Scanr"}, kScannableC{"Scannable"};
static FObj *g_scanr, *g_scannable;
static int g_srOrig = 0, g_srFinished = 0, g_srBootSounds = 0, g_srOffSounds = 0, g_srDisplays = 0;
static int g_srBursts = 0;
static double g_srLast = 0;
enum { SR_ON = 0x40, SR_BOOTING = 0x41, SR_BOOT = 0x44, SR_DONE = 0x48, SR_SCAN = 0x50, SR_WAIT = 0x58, SR_PROG = 0x5c };
static void SrBootUp(FObj* o) {  // what Scanr.UpdateBootUp does
    if (FLD(o, SR_ON, bool)) {
        if (FLD(o, SR_DONE, bool)) return;
        if (!FLD(o, SR_BOOTING, bool)) FLD(o, SR_BOOTING, bool) = true, g_srBootSounds++;
        float& b = FLD(o, SR_BOOT, float); b = fminf(1, b + 0.011f / 0.5f);
        if (b >= 1) FLD(o, SR_BOOTING, bool) = false, FLD(o, SR_DONE, bool) = true;
    } else if (FLD(o, SR_BOOTING, bool) || FLD(o, SR_DONE, bool)) {
        g_srOffSounds++;
        memset((char*)o + SR_ON, 0, 0x20);  // the state, all of it
    }
}
static bool ScanrInvoke(const MethodInfo* m, void* self, void** a, Il2CppObject** out) {
    if (m && m == SR.mScanned) { static bool yes, no = false; yes = true; *out = nullptr; char* b = (char*)calloc(1, 0x20); b[0x10] = g_srFinished ? yes : no; *out = (Il2CppObject*)b; return true; }
    if (m && m == SR.mFinish) { g_srBursts++; return true; }
    if (!g_scanr || self != g_scanr) return false;
    if (m == SR.mBootUp) { SrBootUp(g_scanr); return true; }
    if (m == SR.mDisplay) { g_srDisplays++; return true; }
    return false;
}
static void ScanrSetup() {
    g_scanr = New(&kScanrC); g_scanr->go = New(&kGO);
    g_scannable = New(&kScannableC); g_scannable->go = New(&kGO); g_scannable->go->pos = {70, 1.5f, 30};
    if (getenv("SCANR_OFF")) return;
    SR.tried = SR.ok = true; SR.type = (Il2CppObject*)&kScanrC; SR.scanType = (Il2CppObject*)&kScannableC;
    SR.sOn = SR_ON; SR.sBooting = SR_BOOTING; SR.sBoot = SR_BOOT; SR.sDone = SR_DONE; SR.sScan = SR_SCAN; SR.sWait = SR_WAIT; SR.sProg = SR_PROG;
    if (!getenv("SCANRDONE_OFF")) { SR.offVfx = 0x68; SR.vfxOn = 0x20; SR.mFinish = MI(173); SR.mScanned = MI(174); }
    FLD(g_scanr, 0x68, FObj*) = New(&kScanrC); FLD(FLD(g_scanr, 0x68, FObj*), 0x20, bool) = true;
    SR.mBootUp = MI(170); SR.mDisplay = MI(171); SR.mUpdate = MI(172);
    SR.mScanPos = MI(+[](Il2CppObject* s, const MethodInfo*) { return ((FObj*)s)->go->pos; });
    g_scanrIdOf = [](Il2CppObject* o) -> uint32_t { return o == (Il2CppObject*)g_scanr ? 777 : 0; };
    g_scanrMine = [](uint32_t id) -> int { return id == 777 ? (IsHost() ? 1 : 0) : -1; };
    orig_ScanrUpdate = [](Il2CppObject* self, const MethodInfo*) {  // Scanr.Update as the game runs it (the owner's)
        FObj* o = (FObj*)self; g_srOrig++;
        SrBootUp(o);
        if (FLD(o, SR_DONE, bool) && FLD(o, SR_ON, bool) && g_srLast > 6.2) {  // the trigger is pulled at the thing
            FLD(o, SR_SCAN, FObj*) = g_scannable;
            float& p = FLD(o, SR_PROG, float); p += 0.011f / 1.0f;
            if (p >= 1) g_srFinished++, p = 0, FLD(o, SR_SCAN, FObj*) = nullptr, FLD(o, SR_WAIT, bool) = true;  // ScanManager.Scanned
        }
    };
}
template <class F> static void ScanrCall(F f) {
    auto fb = H.mFindByType;
    H.mFindByType = MI(+[](Il2CppObject* type, int, int, const MethodInfo*) -> void* {
        return type == (Il2CppObject*)&kScanrC ? MkArray({g_scanr}) : type == (Il2CppObject*)&kScannableC ? MkArray({g_scannable}) : MkArray({});
    });
    f();
    H.mFindByType = fb;
}
template <class C> static void ScanrTest(bool host, double t, C& check) {
    if (!g_scanr) return;
    static bool d[6];
    static float maxBoot = 0, hostProg = 0;
    g_srLast = t;
    if (host) FLD(g_scanr, SR_ON, bool) = t > 5.5 && t < 7.8;  // the host's player turns it on, and off again
    if (t > 5.0 && t < 8.8) ScanrCall([&] { ScanrFrame(NowSec()); if (SR.ok) hk_ScanrUpdate((Il2CppObject*)g_scanr, nullptr); });
    bool off = getenv("SCANR_OFF");
    if (!host && t > 5.6 && t < 6.2 && FLD(g_scanr, SR_BOOTING, bool)) maxBoot = fmaxf(maxBoot, FLD(g_scanr, SR_BOOT, float));
    if (!d[0] && t > 6.15) {
        d[0] = true;
        if (host) check(off || (FLD(g_scanr, SR_DONE, bool) && g_srOrig > 0), "the host's Scanr is on and has booted (its own Update runs)");
        else if (off) check(!FLD(g_scanr, SR_ON, bool) && !g_srDisplays, "SCANR_OFF: the friend's Scanr stays dark here (as before)");
        else check(FLD(g_scanr, SR_ON, bool) && maxBoot > 0.3f && g_srBootSounds == 1 && g_srDisplays > 20 && g_srOrig == 0,
                   "the friend turned their Scanr on: the copy here boots too, with its sound, and its screen is drawn (15b)");
    }
    if (!d[1] && t > 6.8) {
        d[1] = true;
        if (host) hostProg = FLD(g_scanr, SR_PROG, float);
        else if (!off) {
            float pr = FLD(g_scanr, SR_PROG, float);
            printf("  (Scanr: the copy scans %s, %.2f)\n", FLD(g_scanr, SR_SCAN, FObj*) == g_scannable ? "the same thing" : "something else", pr);
            check(FLD(g_scanr, SR_SCAN, FObj*) == g_scannable && pr > 0.3f && pr < 0.75f && FLD(g_scanr, SR_DONE, bool),
                  "...the friend scans a thing: the copy scans the same one here (found by where it is), as far along (15b)");
        }
    }
    if (!d[2] && t > 8.4) {
        d[2] = true;
        if (!host && !off && !getenv("SCANRDONE_OFF")) check(g_srBursts == 1, "...the friend's scan finished: its burst shows here, once (15b)");
        if (host) check(off || g_srFinished == 1, "the host's scan finished once, in its own game");
        else if (!off) check(!FLD(g_scanr, SR_ON, bool) && !FLD(g_scanr, SR_SCAN, FObj*) && g_srOffSounds == 1 && g_srOrig == 0 && g_srFinished == 0,
                             "...turned off: dark here too, with its sound; the copy never ran a scan of its own (15b)");
    }
}
template <class C> static void MaprCatchTest(bool host, double t, C& check) {
    static const uint32_t stage = 0x10002;
    static int before = 0;
    static bool sent1 = false, sent2 = false, sent3 = false, done = false;
    if (host) {  // the host's own player walks through three parts of the level, before the joiner is "there"
        if (t > 3.8 && t < 4.15) {
            int i = (int)((t - 3.8) / 0.1);
            FLD(g_facility, 0x80, V3i) = V3i{10 + i, 7, 20};  // Facility.Update's oldPlayerCell
            MaprRecordOwn((Il2CppObject*)g_facility, 99);
        }
        if (!sent1 && t > 4.2) sent1 = true, MaprSendCells(5, stage);
        if (!sent2 && t > 4.3) sent2 = true, MaprSendCells(5, stage);  // again: came together once more
        if (!sent3 && t > 4.7) {  // a list about another level: not explored there
            sent3 = true;
            auto keep = g_mc.mine; g_mc.mine = {V3i{20, 7, 20}}; MaprSendCells(6, stage); g_mc.mine = keep;
        }
        if (!done && t > 4.25) { done = true; check(MP.catchOk ? g_mc.mine.size() == 4 : g_mc.mine.empty(), "the host noted the parts its own player walked through (15a)"); }
        return;
    }
    if (t > 3.75 && !before) before = g_mpRedraws + 1;
    if (t > 3.8 && t < 5.2) MaprApplyCaught((Il2CppObject*)g_facility, 5, stage);
    if (!done && t > 5.1) {
        done = true;
        if (getenv("MAPRCATCH_OFF") || getenv("MAPR_OFF")) { check(g_mcCells.size() == (getenv("MAPR_OFF") ? 0u : 1u), "MAPRCATCH_OFF: nothing the friend explored before comes (as before)"); return; }
        printf("  (catch-up: %d cells, %d redrawn)\n", (int)g_mcCells.size(), g_mpRedraws - before + 1);
        check(g_mcCells.size() == 4 && g_mcCells.count(10020) && g_mcCells.count(13020) && g_mpRedraws - before + 1 == 1,
              "what the friend explored before you came is on your map: 3 new parts, one already known, redrawn once (15a)");
        check(!g_mcCells.count(20020), "...a list about another level isn't explored here (15a)");
    }
}
// MAPRSHOW_OFF=1: as before, it stays dark
template <class C> static void MaprHandTest(C& check) {
    static bool done = false;
    if (done || getenv("MAPR_OFF")) return;
    done = true;
    g_mapr = New(&kMaprC); g_mapr->go = New(&kGO); FObj* map = New(&kMapM); FLD(g_mapr, 0x20, FObj*) = map; FLD(g_mapr, 0x30, FObj*) = New(&kInter);
    FLD(map, 0x4c, float) = 2;  // its zoom
    if (!getenv("MAPRSHOW_OFF")) { MS.ok = true; MS.offMap = 0x20; MS.offInter = 0x30; MS.offLoaded = 0x41; MS.offPos = 0x40; MS.offZoom = 0x4c; MS.mSetOn = MI(175); MS.mDisplay = MI(176); MS.mMap = MI(177); }
    orig_MaprUpdate = [](Il2CppObject*, const MethodInfo*) { g_msOrig++; };  // nobody here holds it: nothing
    g_maprTheirs = [](Il2CppObject*) { return g_msTheirs; };
    auto fac = g_here.fac; auto rem = g_remote; g_here.fac = (Il2CppObject*)g_facility; g_remote.head = {8, 7.5f, 40, 0, 0, 0, 1}; g_remote.headUp = 1.5f;
    auto frames = [&](int n) { for (auto& s : g_maprs) s.asked = -10; for (int i = 0; i < n; i++) if (MS.ok) hk_MaprUpdate((Il2CppObject*)g_mapr, nullptr); else orig_MaprUpdate((Il2CppObject*)g_mapr, nullptr); };
    bool& on = FLD(g_mapr, 0x40, bool); Vec3& at = FLD(map, 0x40, Vec3);
    frames(5); bool dark = !on && g_msOrig == 5;
    g_msTheirs = true; frames(10);
    printf("  (the friend's Mapr: on %d, drawn %d, centred %.1f %.1f %.1f)\n", on, g_msDrawn, at.x, at.y, at.z);
    check(dark && on && g_msSwitches == 1 && g_msDrawn == 10 && !g_msPressed && g_msSounds == 0 && g_msOrig == 5 && fabsf(at.x + 4) < 1e-3f && fabsf(at.y + 4) < 1e-3f && fabsf(at.z + 20) < 1e-3f,
          "the friend takes their Mapr: its map is on here too, centred on them (15)");
    g_msTheirs = false; frames(5);
    check(!on && (!MS.ok || (g_msSwitches == 2 && g_msOrig == 10)), "...put away: dark again");
    g_msTheirs = true; frames(2); FLD(g_mapr, 0x30, FObj*)->held = true; on = true; g_msTheirs = false; int sw = g_msSwitches; frames(3);
    check(on && g_msSwitches == sw && (!MS.ok || g_msOrig == 13), "...you take it out of their hand: on, and the game's own again");
    g_here.fac = fac; g_remote = rem;
    // the icon: a window of 0.4 m round the map's middle, the friend in it, your own icon not shown
    if (!getenv("MAPRVIEW_OFF")) MP.offViewAt = 0x30, MP.offViewSize = 0x3c;
    if (!g_mpMap->go) g_mpMap->go = New(&kGO);
    bool was = FLD(g_mpIcon, 0x20, bool); FLD(g_mpIcon, 0x20, bool) = false; Vec3 keepPos = g_mpMap->go->pos; FLD(g_mpMap, 0x3c, Vec3) = {0.4f, 0.4f, 0.4f}; g_mpMap->go->pos = {5, 0.1f, 5};
    auto ls = H.mGetLossyScale; H.mGetLossyScale = MI(+[](Il2CppObject*, const MethodInfo*) { return Vec3{1, 1, 1}; });
    bool in = false, out = true;
    MaprCall([&] { MaprIcons((Il2CppObject*)g_facility, true, {20, 0, 20}, NowSec()); in = g_mpClone && FLD(g_mpClone, 0x20, bool); MaprIcons((Il2CppObject*)g_facility, true, {24, 0, 20}, NowSec()); out = g_mpClone && FLD(g_mpClone, 0x20, bool); });
    check(in && !out, "the friend's icon shows wherever they're in the map's window, also with yours outside it, and never outside (15)");
    MP.offViewAt = MP.offViewSize = 0; H.mGetLossyScale = ls; g_mpMap->go->pos = keepPos; FLD(g_mpIcon, 0x20, bool) = was;
    MaprCall([&] { MaprIcons((Il2CppObject*)g_facility, false, {0, 0, 0}, NowSec()); });
}
template <class C> static void MaprTest(bool host, double t, C& check) {
    if (!host && t > 9.0) MaprHandTest(check);
    MaprCatchTest(host, t, check);
    ScanrTest(host, t, check);
    if (host || !g_facility) return;
    static bool done1 = false, done2 = false;
    static Vec3 feet = {1, 0.2f, 61};
    bool walking = t > 1.0 && t < 3.0;
    if (walking) feet.x = 1 + 20 * (float)(t - 1.0) / 2.0f;  // through cells 0..5 (z 61: cell 15)
    if (walking || (t > 3.0 && t < 3.5)) MaprCall([&] { MaprExplore((Il2CppObject*)g_facility, 7, feet); MaprIcons((Il2CppObject*)g_facility, true, feet, NowSec()); });
    if (t > 3.5 && t < 3.6) MaprCall([&] { MaprIcons((Il2CppObject*)g_facility, false, feet, NowSec()); });  // the friend left the level
    if (!done1 && t > 3.2) {
        done1 = true;
        if (getenv("MAPR_OFF")) { check(g_mpCells.empty() && !g_mpClone, "MAPR_OFF: the friend's walk explores nothing here, no icon (as before)"); return; }
        printf("  (map: %d cells explored, %d redrawn)\n", (int)g_mpCells.size(), g_mpRedraws);
        check(g_mpCells.size() == 6 && g_mpRedraws == 5, "the friend walked through 6 parts of the level: all explored on this map, the 5 new ones redrawn once each (15)");
        Vec3 p = g_mpClone ? g_mpClone->go->pos : Vec3{0, 0, 0}, s = g_mpClone ? FLD(g_mpClone->go, 0x88, Vec3) : Vec3{0, 0, 0};
        check(g_mpClone && FLD(g_mpClone->go, 0x60, FObj*) == g_mpParent && fabsf(p.x - feet.x / 4) < 1e-3f && fabsf(p.z - 61.f / 4) < 1e-3f &&
                  fabsf(s.x - 0.4f) < 1e-3f && FLD(g_mpClone, 0x20, bool),
              "...and the friend is on the map: a copy of your icon beside it, where they are, a little smaller (15)");
    }
    if (!done2 && t > 3.7 && !getenv("MAPR_OFF")) {
        done2 = true;
        check(g_mpClone && !FLD(g_mpClone, 0x20, bool), "...hidden once the friend isn't in this level");
    }
}
