// Mapr: what the friend explores shows on your map too, and the friend is on it
// Nothing new is sent

struct V3i { int32_t x, y, z; };

struct MaprApi {
    bool tried = false, ok = false, iconOk = false;
    size_t offExpl = 0, offLevelGen = 0, offGenLevel = 0, offOnExplore = 0, offSpawned = 0, offPlayerIcon = 0, offOldCell = 0, offViewAt = 0, offViewSize = 0;
    bool catchOk = false;  // catch-up: MAPRCATCH_OFF
    const MethodInfo *mToCell = nullptr, *mToCellF = nullptr, *mExplore = nullptr, *mInvoke = nullptr;
    Il2CppObject* mapType = nullptr;
} MP;

struct MaprIcon { GcHandle map = 0, icon = 0; int who = 1; };
static struct {
    uint64_t level = ~0ull;  // where the cells below count
    V3i cell[kMaxPlayers] = {{INT32_MIN, 0, 0}, {INT32_MIN, 0, 0}, {INT32_MIN, 0, 0}, {INT32_MIN, 0, 0}};  // each friend's
    int news = 0, logs = 0;  // cells new to this map because of the friend
    double lastScan[kMaxPlayers] = {-10, -10, -10, -10};
    uintptr_t listeners[kMaxPlayers] = {};  // Facility.onExplore at the last search (only compared)
    std::vector<MaprIcon> icons;
    bool iconTold = false;
} g_mp;

// ==== the Mapr in the friend's hand ====

static struct {
    bool ok = false;
    size_t offMap = 0, offInter = 0, offLoaded = 0, offPos = 0, offZoom = 0;
    const MethodInfo *mUpdate = nullptr, *mSetOn = nullptr, *mDisplay = nullptr, *mMap = nullptr;
} MS;
struct MaprSeen { GcHandle h = 0; bool theirs = false, shown = false, bad = false; double asked = -10; int who = 1; };
static std::vector<MaprSeen> g_maprs;
static int g_maprWho = 1;  // whose it was, as last asked
// Whether it's the friend's and in their hands
static bool (*g_maprTheirs)(Il2CppObject* mapr) = [](Il2CppObject* m) {
    NetItem* n = NetItemAt(CallObj0(H.mCompTransform, m));
    if (!n || n->lookalike || n->mine) return false;
    Who who(g_maprWho = n->who);
    return HeldByPeer(*n) && PeerLive();
};
typedef void (*MaprUpdateFn)(Il2CppObject*, const MethodInfo*);
static MaprUpdateFn orig_MaprUpdate = nullptr;
static Il2CppObject* MaprLevelOf(Il2CppObject* fac);
static Vec3 MaprFeet();

static float g_maprZoom[kMaxPlayers] = {};  // each friend's, on the Mapr they hold; 0: never heard
static void MaprTellZoom(float z);
static void MaprSetOn(Il2CppObject* self, bool on) {
    void* a[1] = {&on};
    SafeCall(MS.mSetOn, self, a, "switching the friend's Mapr");
}
static void hk_MaprUpdate(Il2CppObject* self, const MethodInfo* mi) {
    MaprSeen* s = nullptr;
    for (size_t i = 0; i < g_maprs.size() && !s;) {
        Il2CppObject* o = il2cpp_gchandle_get_target(g_maprs[i].h);
        if (o == self) { s = &g_maprs[i]; break; }
        if (UAlive(o)) { i++; continue; }
        il2cpp_gchandle_free(g_maprs[i].h);
        g_maprs.erase(g_maprs.begin() + i);
    }
    if (!s) {
        g_maprs.emplace_back();
        s = &g_maprs.back();
        s->h = il2cpp_gchandle_new(self, false);
    }
    double now = NowSec();
    if (now - s->asked > 0.1) s->asked = now, s->theirs = g_maprTheirs(self), s->who = g_maprWho;
    Who who(s->who);
    Il2CppObject* inter = RefAt(self, MS.offInter);
    bool here = UAlive(inter) && CallBool0(NA.mIsHeld, inter);
    if (!s->theirs || here || s->bad) {
        if (s->shown && !here) MaprSetOn(self, false);  // taken by you: the game has just switched it on itself
        s->shown = false;
        orig_MaprUpdate(self, mi);
        if (Il2CppObject* map = here && !s->theirs ? RefAt(self, MS.offMap) : nullptr; UAlive(map)) MaprTellZoom(*(float*)((char*)map + MS.offZoom));
        return;
    }
    Il2CppObject* map = RefAt(self, MS.offMap);
    if (!UAlive(map)) return;
    if (!s->shown) {
        s->shown = true;
        MaprSetOn(self, true);
        static int said = 0;
        if (LogMore(said, 10)) LOG("map: your friend holds their Mapr: its map shows here too");
    }
    *(bool*)((char*)self + MS.offLoaded) = true;  // its sound for a loaded map is the friend's game's to play
    if (g_maprZoom[g_who] > 0 && PieceOn("MAPRZOOM_OFF")) *(float*)((char*)map + MS.offZoom) = g_maprZoom[g_who];  // UpdateMapInteraction keeps it within the map's own bounds
    bool no = false;
    int zoom = 0;
    void* a[2] = {&no, &zoom};
    if (!SafeCall(MS.mDisplay, self, nullptr, "the friend's Mapr") || !SafeCall(MS.mMap, self, a, "the friend's Mapr")) {
        s->bad = true;  // not again every frame
        LOG("map: your friend's Mapr can't be shown here");
        return;
    }
    Il2CppObject* lvl = Alive(g_here.fac) ? MaprLevelOf(g_here.fac) : nullptr;
    if (!lvl || !MP.mToCellF) return;
    Vec3 p = ((Vec3(*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(MP.mToCellF))(lvl, MaprFeet(), MP.mToCellF);
    float z = *(float*)((char*)map + MS.offZoom);
    *(Vec3*)((char*)map + MS.offPos) = {-p.x * z, -p.y * z, -p.z * z};  // as UpdateMapInteraction does for this game's player
}
static void ResolveMaprShow(Il2CppClass* Map) {
    if (TEST_SWITCH("MAPRSHOW_OFF")) return;
    Il2CppClass* K = FindClass("Footlong", "Mapr");
    if (!K || !Map) return;
    MS.offMap = FieldOff(K, "map"), MS.offInter = FieldOff(K, "interactable"), MS.offLoaded = FieldOff(K, "hasMapLoaded");
    MS.offPos = FieldOff(Map, "<Position>k__BackingField"), MS.offZoom = FieldOff(Map, "zoom");
    MS.mUpdate = FindMethod(K, "Update", 0), MS.mSetOn = FindMethod(K, "SetOn", 1);
    MS.mDisplay = FindMethod(K, "UpdateDisplay", 0), MS.mMap = FindMethod(K, "UpdateMapInteraction", 2);
    MS.ok = MS.offMap && MS.offInter && MS.offLoaded && MS.offPos && MS.offZoom && MS.mUpdate && MethodPtr(MS.mUpdate) && MS.mSetOn &&
            MS.mDisplay && MS.mMap && NA.mIsHeld && H.mCompTransform;
    if (MS.ok) SwapMethodPtr(MS.mUpdate, (void*)hk_MaprUpdate, (void**)&orig_MaprUpdate);
    MS.ok = MS.ok && orig_MaprUpdate;
}

static void ResolveMapr() {
    MP.tried = true;
    if (TEST_SWITCH("MAPR_OFF")) { LOG("map support: off (MAPR_OFF)"); return; }
    Il2CppClass* Fac = FindClass("Footlong", "Facility");
    Il2CppClass* Gen = FindClass("Footlong.PCG", "GridLevelGenerator");
    Il2CppClass* Lvl = FindClass("Footlong.PCG", "GeneratedLevel");
    Il2CppClass* Ex = NestedIn("Footlong", "Facility", "Exploration");
    MP.offExpl = FieldOff(Fac, "<exploration>k__BackingField");
    MP.offLevelGen = FieldOff(Fac, "levelGen");
    MP.offOnExplore = FieldOff(Fac, "onExplore");
    MP.offSpawned = FieldOff(Fac, "doneSpawningPlayer");
    MP.offGenLevel = FieldOff(Gen, "level");
    MP.mToCell = FindMethod(Lvl, "WorldToCellPos", 1);
    MP.mToCellF = FindMethod(Lvl, "WorldToCellPosFloat", 1);
    MP.mExplore = FindMethod(Ex, "ExploreCell", 2);
    MP.offOldCell = FieldOff(Fac, "oldPlayerCell");
    MP.ok = MP.offExpl && MP.offLevelGen && MP.offGenLevel && MP.offSpawned && MP.mToCell && MP.mExplore;
    MP.catchOk = MP.ok && MP.offOldCell && !TEST_SWITCH("MAPRCATCH_OFF");
    if (Il2CppClass* Map = FindClass("Footlong", "FacilityMap3D")) {
        MP.mapType = il2cpp_type_get_object(il2cpp_class_get_type(Map));
        il2cpp_gchandle_new(MP.mapType, false);
        MP.offPlayerIcon = FieldOff(Map, "playerIcon");
        if (!TEST_SWITCH("MAPRVIEW_OFF")) MP.offViewAt = FieldOff(Map, "viewportLocalPosition"), MP.offViewSize = FieldOff(Map, "viewportSize");
        ResolveMaprShow(Map);
    }
    NurseryReady();  // g_mInstantiateIn
    MP.iconOk = MP.ok && !TEST_SWITCH("MAPRICON_OFF") && MP.mapType && MP.offPlayerIcon && MP.mToCellF && g_mInstantiateIn &&
                H.mFindByType && H.mCompTransform && H.mGetParent && H.mSetLocalPos && H.mGetLocalScale && U.mSetLocalScale &&
                H.mRendEnabled && H.mSetRendEnabled;
    LOG("map support: what your friend explores %s; your friend on the map %s; what they explored before you came %s; the Mapr in their hand %s",
        MP.ok ? "available" : "missing", MP.iconOk ? "available" : "missing", MP.catchOk ? "available" : "missing",
        MS.ok ? "available" : "missing");
}

// The friend's feet, from their head (the game explores by its player's position)
static Vec3 MaprFeet() {
    float up = g_remote.headUp > 0.02f ? g_remote.headUp : 1.5f;
    return {g_remote.head.px, g_remote.head.py - up, g_remote.head.pz};
}

static Il2CppObject* MaprLevelOf(Il2CppObject* fac) {
    Il2CppObject* gen = RefAt(fac, MP.offLevelGen);
    return Alive(gen) ? RefAt(gen, MP.offGenLevel) : nullptr;
}

// Facility.onExplore, as the game calls it for a new cell: the maps redraw what's explored
static void MaprRedraw(Il2CppObject* fac) {
    Il2CppObject* act = MP.offOnExplore ? RefAt(fac, MP.offOnExplore) : nullptr;
    if (!act) return;  // no map listening
    if (!MP.mInvoke) MP.mInvoke = FindMethod(il2cpp_object_get_class(act), "Invoke", 0);
    if (MP.mInvoke) SafeCall(MP.mInvoke, act, nullptr, "redrawing the map");
}

// Explores, in this game's map, the cell the friend is in. levelKey: this level (cells of an earlier one don't count)
static void MaprExplore(Il2CppObject* fac, uint64_t levelKey, Vec3 feet) {
    if (!MP.ok || !Alive(fac) || !*(bool*)((char*)fac + MP.offSpawned)) return;
    if (!isfinite(feet.x) || !isfinite(feet.y) || !isfinite(feet.z)) return;
    Il2CppObject* ex = RefAt(fac, MP.offExpl);
    Il2CppObject* lvl = MaprLevelOf(fac);
    if (!ex || !lvl) return;  // the game makes the exploration once its player is in
    if (levelKey != g_mp.level) {
        if (g_mp.news && g_mp.level != ~0ull) LOG("map: %d parts of the last level shown because your friend explored them", g_mp.news);
        g_mp.level = levelKey;
        for (auto& x : g_mp.cell) x = {INT32_MIN, 0, 0};
        g_mp.news = g_mp.logs = 0;
    }
    V3i c = ((V3i(*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(MP.mToCell))(lvl, feet, MP.mToCell);
    V3i& was = g_mp.cell[g_who];
    if (c.x == was.x && c.y == was.y && c.z == was.z) return;
    was = c;
    bool isNew = false;
    void* a[2] = {&c, &isNew};
    if (!SafeCall(MP.mExplore, ex, a, "exploring where your friend is")) return;
    if (!isNew) return;
    g_mp.news++;
    if (LogMore(g_mp.logs, 5))
        LOG("map: your friend explored a new part of the level (cell %d, %d, %d): your map shows it too", c.x, c.y, c.z);
    MaprRedraw(fac);
}

static Il2CppObject* MaprTransform(Il2CppObject* comp) { return CallObj0(H.mCompTransform, comp); }

// 173: one colour for each seat, the same in every game
static const Color kSeatColor[kMaxPlayers] = {{0.48f, 0.7f, 0.92f, 1.f}, {0.93f, 0.69f, 0.45f, 1.f}, {0.55f, 0.82f, 0.56f, 1.f}, {0.89f, 0.6f, 0.79f, 1.f}};  // the host blue, then orange, green, pink
static const Color kSeatBold[kMaxPlayers] = {{0.28f, 0.6f, 1.f, 1.f}, {1.f, 0.58f, 0.16f, 1.f}, {0.36f, 0.9f, 0.36f, 1.f}, {1.f, 0.42f, 0.8f, 1.f}};
static bool SeatColorsOn() { return PieceOn("MAPRCOLOR_OFF"); }
static std::string SeatHex(int number) {
    const Color& c = kSeatColor[number & (kMaxPlayers - 1)];
    char t[8];
    snprintf(t, sizeof(t), "#%02X%02X%02X", (int)(c.r * 255), (int)(c.g * 255), (int)(c.b * 255));
    return t;
}
static void MaprPaint(Il2CppObject* rend, int number) {  // a material of its own: the game's marker material stays as it is
    static const MethodInfo *mMat = nullptr, *mHas = nullptr;
    static bool tried = false;
    if (!tried) tried = true, mMat = FindMethod(FindClass("UnityEngine", "Renderer"), "get_material", 0), mHas = U.Material ? FindMethod(U.Material, "HasProperty", 1, "System.String") : nullptr;
    Il2CppObject* mat = SeatColorsOn() && mMat && U.mSetColorByName && UAlive(rend) ? SafeInvoke(mMat, rend, nullptr, "a player's colour on the map") : nullptr;
    if (!UAlive(mat)) return;
    Color c = kSeatBold[number & (kMaxPlayers - 1)];
    int took = 0;
    for (const char* name : {"_BaseColor", "_Color", "_TintColor", "_EmissionColor", "_MainColor"}) {
        Il2CppString* s = il2cpp_string_new(name);
        void* h[1] = {s};
        if (mHas && !BoxedTrue(SafeInvoke(mHas, mat, h, "a player's colour on the map"))) continue;
        void* a[2] = {s, &c};
        took += SafeCall(U.mSetColorByName, mat, a, "a player's colour on the map");
    }
    static int logs = 0;
    if (LogMore(logs, 6)) LOG("map: player %d's marker is %s (%d) (173)", number, SeatHex(number).c_str(), took);
}

// The friend's icon on every map. show: together in this level
static bool MaprInView(Il2CppObject* map, Il2CppObject* icon) {
    Il2CppObject* t = MaprTransform(map);
    if (!H.mGetLossyScale || !UAlive(t)) return true;
    Vec3 l = *(Vec3*)((char*)map + MP.offViewAt), size = *(Vec3*)((char*)map + MP.offViewSize);
    Vec3 s = ((Vec3(*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mGetLossyScale))(t, H.mGetLossyScale);
    Pose m = ReadPose(t), p = ReadPose(icon);
    Vec3 c = QRot({m.qx, m.qy, m.qz, m.qw}, {l.x * s.x, l.y * s.y, l.z * s.z});
    return fabsf(p.px - m.px - c.x) <= size.x * 0.5f && fabsf(p.py - m.py - c.y) <= size.y * 0.5f && fabsf(p.pz - m.pz - c.z) <= size.z * 0.5f;
}

static void MaprIcons(Il2CppObject* fac, bool show, Vec3 feet, double now) {
    if (!MP.iconOk) return;
    // A map that's switched on adds itself to Facility.onExplore, which makes that a new object: only then is there a map to look for
    const uintptr_t listeners = show && MP.offOnExplore ? (uintptr_t)RefAt(fac, MP.offOnExplore) : 0;
    const bool look = !MP.offOnExplore || listeners != g_mp.listeners[g_who] || now - g_mp.lastScan[g_who] > 30.0;
    if (show && look && now - g_mp.lastScan[g_who] > 2.0 && SearchTurn()) {  // 7: not in one frame with another search
        g_mp.lastScan[g_who] = now, g_mp.listeners[g_who] = listeners;
        Il2CppObject* type = MP.mapType;
        void* arr = ((void* (*)(Il2CppObject*, int, int, const MethodInfo*))MethodPtr(H.mFindByType))(type, 0, 0, H.mFindByType);
        uint32_t n = arr ? il2cpp_array_length(arr) : 0;
        for (uint32_t i = 0; i < n && g_mp.icons.size() < 48; i++) {
            Il2CppObject* map = (Il2CppObject*)ArrayAt(arr, i);
            if (!UAlive(map)) continue;
            bool known = false;
            for (auto& m : g_mp.icons) known |= m.who == g_who && il2cpp_gchandle_get_target(m.map) == map;
            Il2CppObject* mine = RefAt(map, MP.offPlayerIcon);
            if (known || !UAlive(mine)) continue;
            Il2CppObject* parent = CallObj0(H.mGetParent, MaprTransform(mine));
            if (!UAlive(parent)) continue;
            bool ws = false;
            void* a[3] = {mine, parent, &ws};
            Il2CppObject* icon = SafeInvoke(g_mInstantiateIn, nullptr, a, "drawing your friend on the map");
            if (!UAlive(icon)) continue;
            g_mp.icons.push_back({il2cpp_gchandle_new(map, false), il2cpp_gchandle_new(icon, false), g_who});
            MaprPaint(icon, TheirNumber()), MaprPaint(mine, MyNumber());
            if (!g_mp.iconTold) LOG("map: your friend is drawn on it");
            g_mp.iconTold = true;
        }
    }
    Il2CppObject* lvl = show ? MaprLevelOf(fac) : nullptr;
    for (size_t i = 0; i < g_mp.icons.size();) {
        MaprIcon& m = g_mp.icons[i];
        if (m.who != g_who) { i++; continue; }
        Il2CppObject* map = il2cpp_gchandle_get_target(m.map);
        Il2CppObject* icon = il2cpp_gchandle_get_target(m.icon);
        Il2CppObject* mine = UAlive(map) ? RefAt(map, MP.offPlayerIcon) : nullptr;
        if (!UAlive(map) || !UAlive(icon) || !UAlive(mine)) {  // the level is gone, or the Mapr
            il2cpp_gchandle_free(m.map);
            il2cpp_gchandle_free(m.icon);
            g_mp.icons.erase(g_mp.icons.begin() + i);
            continue;
        }
        i++;
        // by where theirs is, not yours: the friend's own Mapr is centred on them, and you may be far off it
        bool byView = MP.offViewAt && MP.offViewSize;
        bool on = lvl && (byView || ((bool (*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mRendEnabled))(mine, H.mRendEnabled));
        if (on) {
            Il2CppObject* t = MaprTransform(icon);
            Vec3 p = ((Vec3(*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(MP.mToCellF))(lvl, feet, MP.mToCellF);
            ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(H.mSetLocalPos))(t, p, H.mSetLocalPos);
            Vec3 s = ((Vec3(*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mGetLocalScale))(MaprTransform(mine), H.mGetLocalScale);
            const float big = PieceOn("MAPRBIG_OFF") ? 1.f : 0.8f;
            s = {s.x * big, s.y * big, s.z * big};
            ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(U.mSetLocalScale))(t, s, U.mSetLocalScale);
            on = !byView || MaprInView(map, t);
        }
        ((void (*)(Il2CppObject*, bool, const MethodInfo*))MethodPtr(H.mSetRendEnabled))(icon, on, H.mSetRendEnabled);
    }
}

// ==== Catch-up: the cells each player explored, sent when the two come together (15a) ====

static const uint8_t kNmMapr = 43;  // 32 to EC_GRID are the save's; dispatched in shareditems.inc's ReadMessage, before the save's messages
static_assert(kNmMapr > EC_GRID, "that number is one of the shared save's messages");
static const size_t kMaprMaxCells = 6000;
static struct {
    uint64_t level = ~0ull;  // where `mine` counts
    std::vector<V3i> mine;   // cells this game's own player has been in, in this level
    std::unordered_set<uint64_t> seen;
    V3i last = {INT32_MIN, 0, 0};
    int sends = 0, logs = 0;
} g_mc;
struct MaprCaught {  // per friend
    bool wasTogether = false;
    uint64_t sentKey = 0;  // (level, the friend's game, the message stream) the list was last sent for
    // received: their list, until this game is in that level
    bool have = false;
    int32_t seed = 0;
    uint32_t stage = 0;
    double got = 0;
    std::vector<V3i> cells;
    size_t at = 0;
    int news = 0;
};
static PerFriend<MaprCaught> g_maprCaught;
#define MC g_maprCaught[g_who]

static uint64_t MaprCellKey(V3i c) {
    return (uint64_t)(uint16_t)c.x << 32 | (uint64_t)(uint16_t)c.y << 16 | (uint64_t)(uint16_t)c.z;
}

// Notes the cell this game's own player is in (the game's own oldPlayerCell). levelKey: this level
static void MaprRecordOwn(Il2CppObject* fac, uint64_t levelKey) {
    if (!MP.catchOk || !Alive(fac)) return;
    if (levelKey != g_mc.level) {
        g_mc.level = levelKey;
        g_mc.mine.clear();
        g_mc.seen.clear();
        g_mc.last = {INT32_MIN, 0, 0};
        for (int s = 1; s < kMaxPlayers; s++) g_maprCaught[s].sentKey = 0, g_maprCaught[s].wasTogether = false;
    }
    if (!*(bool*)((char*)fac + MP.offSpawned) || !RefAt(fac, MP.offExpl)) return;  // oldPlayerCell isn't set yet
    V3i c = *(V3i*)((char*)fac + MP.offOldCell);
    if (c.x == g_mc.last.x && c.y == g_mc.last.y && c.z == g_mc.last.z) return;
    g_mc.last = c;
    if (c.x < -32768 || c.x > 32767 || c.y < -32768 || c.y > 32767 || c.z < -32768 || c.z > 32767) return;
    if (g_mc.mine.size() < kMaprMaxCells && g_mc.seen.insert(MaprCellKey(c)).second) g_mc.mine.push_back(c);
}

// Sends this game's own cells (NM 43: kind 0, player, seed, stage, count, cells as 3 x int16)
static void MaprSendCells(int32_t seed, uint32_t stage) {
    if (!MP.catchOk || g_mc.mine.empty()) return;
    Wr w;
    w.u8(kNmMapr);
    w.u8(0);
    w.u8((uint8_t)MyNumber());  // who explored them
    w.u32((uint32_t)seed);
    w.u32(stage);
    w.u16((uint16_t)g_mc.mine.size());
    for (auto& c : g_mc.mine) w.u16((uint16_t)c.x), w.u16((uint16_t)c.y), w.u16((uint16_t)c.z);
    MsgSendBulk(w.s);
    if (LogMore(g_mc.sends, 6)) LOG("map: told your friend the %d parts of this level you have explored", (int)g_mc.mine.size());
}

static void MaprTellZoom(float z) {  // kind 1: how far you've zoomed, while you hold yours
    static float was = 0;
    static double at = -10;
    const double now = NowSec();
    if (!SaneF(z) || !(z > 0) || !PieceOn("MAPRZOOM_OFF") || now - at < (fabsf(z - was) > 0.01f * z ? 0.08 : 3.0)) return;
    was = z, at = now;
    Wr w;
    w.u8(kNmMapr), w.u8(1), w.u8((uint8_t)MyNumber()), w.f(z), w.f(0);
    EachFriend([&] { if (PeerLive()) { To to(g_who); MsgSend(w.s); } });
}
// NM 43 from the friend (its first byte already read)
static void OnMaprMsg(Rd& r) {
    uint8_t kind = r.u8();
    r.u8();
    if (kind == 1) {
        const float z = r.f();
        if (!r.bad && SaneF(z) && z > 0 && z < 1000.f) g_maprZoom[g_who] = z;
        return;
    }
    int32_t seed = (int32_t)r.u32();
    uint32_t stage = r.u32();
    uint16_t n = r.u16();
    if (r.bad || kind != 0 || !r.need((size_t)n * 6)) return;
    if (!MC.have || MC.seed != seed || MC.stage != stage) {
        MC.cells.clear();
        MC.at = 0;
        MC.news = 0;
    }
    MC.have = true, MC.seed = seed, MC.stage = stage, MC.got = NowSec();
    for (uint16_t i = 0; i < n && MC.cells.size() < kMaprMaxCells; i++) {
        V3i c;
        c.x = (int16_t)r.u16(), c.y = (int16_t)r.u16(), c.z = (int16_t)r.u16();
        MC.cells.push_back(c);
    }
}

// Explores, a few a frame, the friend's cells, once this game is in the level they're about
static void MaprApplyCaught(Il2CppObject* fac, int32_t seed, uint32_t stage) {
    if (!MC.have || !MP.catchOk) return;
    if (MC.seed != seed || MC.stage != stage) {
        if (NowSec() - MC.got > 120) MC.have = false, MC.cells.clear();  // a level we never came to
        return;
    }
    if (!Alive(fac) || !*(bool*)((char*)fac + MP.offSpawned)) return;
    Il2CppObject* ex = RefAt(fac, MP.offExpl);
    if (!ex || !MaprLevelOf(fac)) return;
    int done = 0, news = 0;
    for (; MC.at < MC.cells.size() && done < 64; MC.at++, done++) {
        V3i c = MC.cells[MC.at];
        bool isNew = false;
        void* a[2] = {&c, &isNew};
        if (!SafeCall(MP.mExplore, ex, a, "exploring what your friend explored")) continue;  // one the game refuses isn't tried again
        news += isNew;
    }
    MC.news += news;
    if (news) MaprRedraw(fac);
    if (MC.at < MC.cells.size()) return;
    if (LogMore(g_mc.logs, 6))
        LOG("map: %d parts of this level your friend explored earlier are on your map too (%d of them new here)",
            (int)MC.cells.size(), MC.news);
    MC.have = false;
    MC.cells.clear();
    MC.at = 0;
    MC.news = 0;
}

// Both in the same level of the same run, the friend's game fresh
static bool MaprTogether(uint32_t scene) {
    return PeerLive() && E.peerSession && NowSec() - g_lastRecv < 1.0 && g_remote.sceneHash == scene && g_here.fac &&
           g_here.state == 1 && !g_here.loading && g_peerAt.live && g_peerAt.seed == g_here.seed &&
           g_peerAt.stage == g_here.stage && !(g_remote.flags & 4);
}

static void MaprFrame(uint32_t scene) {
    if (g_cfg.mode == Config::OFF || !g_cfg.syncEnemies) return;
    if (!MP.tried && !g_here.fac) return;  // looked up once in a level
    if (!MP.tried) ResolveMapr();
    if (!MP.ok) return;
    uint64_t key = (uint64_t)scene << 32 ^ g_levelSeedNow ^ (uint64_t)(uint32_t)g_here.seed << 20;
    Il2CppObject* here = g_here.fac && g_here.state == 1 && !g_here.loading && Alive(g_here.fac) ? g_here.fac : nullptr;
    if (here && MP.catchOk) {  // catch-up (15a)
        uint32_t stage = PackStage(g_here.stage);
        MaprRecordOwn(here, key ^ stage);
        EachFriend([&] {
            const bool together = MaprTogether(scene);
            uint64_t sk = (key ^ stage) * 31 + ((uint64_t)E.peerSession << 20 ^ M.epoch);
            To to(g_who);
            if (together && (!MC.wasTogether || MC.sentKey != sk)) MaprSendCells(g_here.seed, stage), MC.sentKey = sk;
            MC.wasTogether = together;
            MaprApplyCaught(here, g_here.seed, stage);
        });
    }
    EachFriend([&] {
        Il2CppObject* fac = MaprTogether(scene) ? here : nullptr;
        Vec3 feet = MaprFeet();
        if (fac) MaprExplore(fac, key, feet);
        if (fac || !g_mp.icons.empty()) MaprIcons(fac, fac != nullptr, feet, NowSec());
    });
}
