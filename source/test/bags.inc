// Tenth scenario of net_test ("bags"): a backpack with things in it, the level's, the same in both games

static FClass kBag{"Bag"}, kBagPart{"BagGridStorage"}, kGridC{"GridStorage"}, kGStored{"GridStored"}, kGPage{"SavedState"}, kGItem{"SavedItem"},
    kGList{"List`1"}, kWSlot{"WearableSlot"};
enum { O_BAG_GRIDS = 0x20, O_BAG_OPEN = 0x28, O_BAG_LOCK = 0x29, O_GRID_LIST = 0x20, O_GRID_SIZE = 0x28, O_GRID_HAND = 0x30, O_GS_MIN = 0x20,
       O_GS_SIZE = 0x28, O_GS_ST = 0x40, O_PG_ITEMS = 0x20, O_GI_CONT = 0x20, O_GI_MIN = 0x28, O_GI_SIZE = 0x30, O_GI_POS = 0x38, O_GI_ROT = 0x48,
       O_ST_IN = 0x50 };
static const MethodInfo *mLCtor, *mLAdd, *mLRemove;
static int g_fullSaves = 0, g_bigSaves = 0, g_bagOpens = 0;
static FObj* g_wornSlot;
static const int kBagW = 4, kBagH = 3;

static FObj* NewGList() { FObj* l = New(&kGList); *(void**)((char*)l + 0x10) = MkArray({}); *(int*)((char*)l + 0x18) = 0; return l; }
static int GCount(FObj* l) { return *(int*)((char*)l + 0x18); }
static FObj* GAt(FObj* l, int i) { return ((FObj**)(*(char**)((char*)l + 0x10) + 0x20))[i]; }
static void GSet(FObj* l, const std::vector<FObj*>& v) { *(void**)((char*)l + 0x10) = MkArray(v); *(int*)((char*)l + 0x18) = (int)v.size(); }
static std::vector<FObj*> GAll(FObj* l) { std::vector<FObj*> v; for (int i = 0; i < GCount(l); i++) v.push_back(GAt(l, i)); return v; }
static FObj* GridOfBag(FObj* go, int p) {
    FObj* b = CompOf(go, &kBag); if (!b) return nullptr;
    return FLD(((FObj**)(FLD(b, O_BAG_GRIDS, char*) + 0x20))[p], 0x20, FObj*);
}
static FObj* StOf(FObj* gs) { return *(FObj**)((char*)gs + O_GS_ST + 8); }
static std::vector<FObj*> g_gridStored;  // all ever made
static void StoreThing(FObj* grid, FObj* st, int x, int y) {
    FObj* gs = New(&kGStored);
    int* m = (int*)((char*)gs + O_GS_MIN); m[0] = x, m[1] = y, m[2] = 1, m[3] = 1;
    *(FObj**)((char*)gs + O_GS_ST + 8) = st; *(float*)((char*)gs + O_GS_ST + 0x20) = 100;
    FLD(gs, 0x18, FObj*) = grid;
    FObj* l = FLD(grid, O_GRID_LIST, FObj*); std::vector<FObj*> v = GAll(l); v.push_back(gs); GSet(l, v);
    st->inStorage = true; FLD(st, O_ST_IN, FObj*) = grid; st->go->active = false;
    g_gridStored.push_back(gs);
}
static void AddBag(FObj* go) {
    FObj* b = New(&kBag); b->go = go;
    std::vector<FObj*> parts;
    for (int p = 0; p < 2; p++) {
        FObj *e = New(&kBagPart), *g = New(&kGridC), *in = New(&kInter);
        g->go = in->go = go; FLD(in, O_IN_GRAB, bool) = true;
        FLD(g, O_GRID_LIST, FObj*) = NewGList(); FLD(g, O_GRID_SIZE, int) = kBagW; FLD(g, O_GRID_SIZE + 4, int) = kBagH; FLD(g, O_GRID_HAND, FObj*) = in;
        FLD(e, 0x20, FObj*) = g; parts.push_back(e); go->comps.push_back(in);
    }
    FLD(b, O_BAG_GRIDS, void*) = MkArray(parts);
    go->comps.push_back(b);
}
static std::string ThingText(const std::string& name, int id, int x, int y) {
    char b[200]; snprintf(b, sizeof(b), "{\"rectMin\":[%d,%d],\"ItemDef\":\"hp://core/%s\",\"id\":%d}", x, y, name.c_str(), id); return b;
}
static FObj* ThingFrom(const std::string& s) {
    int x = 0, y = 0, id = 0; char nm[64] = ""; if (sscanf(s.c_str(), "{\"rectMin\":[%d,%d],\"ItemDef\":\"hp://core/%63[^\"]\",\"id\":%d}", &x, &y, nm, &id) != 4) return nullptr;
    FObj* it = New(&kGItem); it->name = s; FObj* c = New(&kState); c->name = std::string(nm) + ";" + std::to_string(id);
    FLD(it, O_GI_CONT, FObj*) = c; FLD(it, O_GI_MIN, int) = x; FLD(it, O_GI_MIN + 4, int) = y; FLD(it, O_GI_SIZE, int) = 1; FLD(it, O_GI_SIZE + 4, int) = 1;
    FLD(it, O_GI_ROT + 12, float) = 1; return it;
}
static std::string NameOf(FObj* st) { return FLD(st, O_ST_DEF, FObj*)->name; }
static bool g_bagLockFailed = false;
static FObj* StOfBag(FObj* bagComp) { for (FObj* st : g_world) if (Live(st) && CompOf(st->go, &kBag) == bagComp) return st; return nullptr; }
static Il2CppObject* BagsInvoke(const MethodInfo* m, void* self, void** a, Il2CppObject** exc) {
    *exc = nullptr; FObj* o = (FObj*)self; static char box[0x30]; box[0x10] = 1;
    if (m == mLCtor) { GSet(o, {}); return nullptr; }
    if (m == mLAdd) { auto v = GAll(o); v.push_back((FObj*)a[0]); GSet(o, v); return nullptr; }
    if (m == mLRemove) { auto v = GAll(o); v.erase(v.begin() + *(int*)a[0]); GSet(o, v); return nullptr; }
    if (m == SG.mSaveState) {
        auto v = GAll(FLD(o, O_GRID_LIST, FObj*)); g_bigSaves += v.size() > 1;
        std::vector<FObj*> out; for (FObj* gs : v) { int* q = (int*)((char*)gs + O_GS_MIN); out.push_back(ThingFrom(ThingText(NameOf(StOf(gs)), VrbOf(StOf(gs))->ammo, q[0], q[1]))); }
        FObj *pg = New(&kGPage), *l = NewGList(); GSet(l, out); FLD(pg, O_PG_ITEMS, FObj*) = l; return (Il2CppObject*)pg;
    }
    if (m == SG.mStore) { int* q = (int*)a[1]; StoreThing(o, (FObj*)a[0], q[0], q[1]); return nullptr; }
    if (m == SG.mDispose || m == SG.mMass) return nullptr;
    if (m == SG.mDestroyStored) { FObj* st = *(FObj**)((char*)self + 8); if (Live(st)) Kill(st->go); return nullptr; }
    if (m == SG.mGetStorable) return (Il2CppObject*)CompOf(((FObj**)((char*)a[0] + 0x20))[0], &kStorable);
    if (m == SG.mToWorld) { memcpy(box + 0x10, a[0], 12); return (Il2CppObject*)box; }
    if (m == BG.mSetLocked && m) {  // as the game: the flag, held still or not, the backpack's colliders off while it hangs
        bool v = *(bool*)a[0]; if (FLD(o, O_BAG_LOCK, bool) == v) return nullptr;
        FLD(o, O_BAG_LOCK, bool) = v; FLD(o, O_BAG_LOCK + 1, bool) = v; if (FObj* st = StOfBag(o)) VrbOf(st)->kin = v; return nullptr;
    }
    if (m == BG.mSetOpen && m) { FLD(o, O_BAG_OPEN, bool) = *(bool*)a[0]; g_bagOpens++; return nullptr; }
    if (m == mDeser && a[1] == (void*)SG.itemType) { char b[16384]; Utf16ToUtf8((Il2CppString*)a[0], b, sizeof(b)); return (Il2CppObject*)ThingFrom(b); }
    Il2CppObject* r = f_invoke(m, self, a, exc);
    if (m == mSave && r) if (CompOf((FObj*)a[0], &kBag)) {  // the game writes down what's in it as well
        std::string in;
        for (int p = 0; p < 2; p++) for (FObj* gs : GAll(FLD(GridOfBag((FObj*)a[0], p), O_GRID_LIST, FObj*))) {
            int* q = (int*)((char*)gs + O_GS_MIN); in += NameOf(StOf(gs)) + " " + std::to_string(VrbOf(StOf(gs))->ammo) + " " + std::to_string(p) + " " + std::to_string(q[0]) + " " + std::to_string(q[1]) + ",";
        }
        g_fullSaves += !in.empty();
        ((FObj*)r)->name += ";in=" + in;
    }
    if (m == mRestore && r) {
        FObj* go = ((FObj**)((char*)r + 0x20))[0]; std::string s = ((FObj*)a[0])->name;
        if (s.compare(0, 8, "Item_Bag") == 0) {
            AddBag(go); size_t at = s.find(";in=");
            for (size_t i = at == std::string::npos ? s.size() : at + 4; i < s.size();) {
                char nm[64]; int id, p, x, y; size_t e = s.find(',', i); if (e == std::string::npos) break;
                if (sscanf(s.c_str() + i, "%63s %d %d %d %d", nm, &id, &p, &x, &y) == 5) { static std::vector<std::string> keep; keep.push_back(nm); StoreThing(GridOfBag(go, p), MakeItem(keep.back().c_str(), go->pos, id), x, y); }
                i = e + 1;
            }
        }
    }
    return r;
}

static int Bags(bool host, double secs) {
    NA.mIsHeld = MI(f_isHeld);
    il2cpp_runtime_invoke = BagsInvoke;
    il2cpp_class_get_methods = [](Il2CppClass* k, void** it) -> const MethodInfo* {
        uintptr_t i = (uintptr_t)*it; *it = (void*)(i + 1);
        if (k == (Il2CppClass*)&kGList) return i == 0 ? mLCtor : i == 1 ? mLAdd : i == 2 ? mLRemove : nullptr;
        return k == (Il2CppClass*)&kFirearm && !i ? (const MethodInfo*)&g_getBarrels : nullptr;
    };
    mLCtor = (const MethodInfo*)new FakeMI{(void*)200, ".ctor", 0}; mLAdd = (const MethodInfo*)new FakeMI{(void*)201, "Add", 1}; mLRemove = (const MethodInfo*)new FakeMI{(void*)202, "RemoveAt", 1};
    U.mGetActiveScene = MI(+[](const MethodInfo*) -> uint64_t { return 1; }); U.mSceneGetName = MI(+[](uint64_t, const MethodInfo*) { return MkStr("Level"); });
    const uint32_t scene = ActiveSceneHash();
    TB.tried = true; SG.podOk = true; EA.offStored = O_GRID_LIST; NA.offInStorage = O_ST_IN;
    SG.itemType = (Il2CppObject*)&kGItem; SG.offContents = O_GI_CONT; SG.offMin = O_GI_MIN; SG.offSize = O_GI_SIZE; SG.offPos = O_GI_POS; SG.offRot = O_GI_ROT;
    SG.offItems = O_PG_ITEMS; SG.offGsMin = O_GS_MIN; SG.offGsSize = O_GS_SIZE; SG.offGsStorage = O_GS_ST; SG.offStStorable = 8; SG.offStMass = 0x20; SG.offGridSize = O_GRID_SIZE;
    SG.mSaveState = MI(210); SG.mStore = MI(211); SG.mDispose = MI(212); SG.mMass = MI(213); SG.mDestroyStored = MI(214); SG.mGetStorable = MI(215); SG.mToWorld = MI(216);
    g_gridOps = {RealReady, RealRead, RealJson, RealPut, RealDrop, RealClear, RealPages, RealElsewhere, RealSend, RealInHand, RealDestroy, RealSwallowed, RealWaiting, RealIdOf, RealRefuse};
    BG.tried = true; BG.ok = !getenv("BAGS_OFF");
    if (BG.ok) { BG.type = (Il2CppObject*)&kBag; BG.offGrids = O_BAG_GRIDS; BG.offGrid = 0x20; BG.offOpen = O_BAG_OPEN; BG.offLocked = O_BAG_LOCK; BG.offHand = O_GRID_HAND; BG.mSetOpen = MI(217); BG.mSetLocked = MI(218); }
    g_wornSlot = New(&kWSlot);

    FObj* first = MakeItem("Item_Bag", {host ? 40.f : 40.03f, 0, 0}, 1); AddBag(first->go);
    const char* kinds[] = {"Item_Can", "Item_Box", "Item_Tin"};
    const int kThings = 12;
    for (int i = 0; i < kThings; i++) StoreThing(GridOfBag(first->go, i / 8), MakeItem(kinds[i % 3], {40, 0, 0}, 100 + i), i % 8 % kBagW, i % 8 / kBagW);

    struct timespec ts; double t0 = atof(getenv("BAGS_T0") ? getenv("BAGS_T0") : "0");
    auto clock = [&]() { clock_gettime(CLOCK_BOOTTIME, &ts); return (double)ts.tv_sec + ts.tv_nsec / 1e9 - t0; };
    auto rnd = [](double a, double b) { return a + (b - a) * (rand() % 1000) / 1000.0; };
    auto shared = [](FObj* st) { return NetByKey((Il2CppObject*)VrbOf(st)); };
    double next = host ? 0.6 : 0, heldAt = 0, lastRecv = -1e9, gap = 0;
    int took = 0, put = 0, fromFriend = 0, worn = 0, carried = 0, blocked = 0; bool wearing = false;
    int goneKnown = 0; bool goneOld = false;
    const double stop = secs - 4.0;
    while (clock() < secs) {
        double t = clock();
        if (t > 0) {
            if (!host && !g_havePeer) g_havePeer = ResolvePeer();
            if (t - lastRecv > gap) lastRecv = t, gap = rnd(0, 0.08), Receive();
            if (g_havePeer) {
                static uint32_t seq = 0; StatePacket sp = {}; memcpy(sp.magic, "H3C1", 4); sp.version = kProtocol; sp.seq = ++seq; sp.sceneHash = scene;
                SendNoLoss(&sp, sizeof(sp));
            }
            SendEvents(false);
        }
        g_smooth[1] = {-0.3f, 1.2f, 0.4f, 0, 0, 0, 1}; g_smooth[2] = {0.3f, 1.2f, 0.4f, 0, 0, 0, 1};
        FObj* bag = Find("Item_Bag");
        for (int h = 0; h < 2; h++) if (FObj* st = FLD(g_hand[h], O_HOLD, FObj*)) {
            if (!Live(st)) Drop(h);
            else st->go->pos = {g_handT[h]->pos.x, g_handT[h]->pos.y, g_handT[h]->pos.z + 0.1f};
        }
        FObj *inBagHand = FLD(g_hand[0], O_HOLD, FObj*), *thing = FLD(g_hand[1], O_HOLD, FObj*);
        if (wearing && (!bag || !bag->inStorage)) wearing = false;
        if (host && bag && !shared(bag)) {
            Hover(0, bag);
            if (t > 0.6) Grab(0, bag);
        } else if (bag && shared(bag) && t > next && t < stop) {
            next = t + rnd(0.05, 0.35);
            int what = rand() % 10;
            bool theirs = !shared(bag)->mine, reach = bag->go->active && !bag->inStorage;
            FObj* grid = GridOfBag(bag->go, rand() % 2); FObj* list = FLD(grid, O_GRID_LIST, FObj*);
            if (what < 4 && !thing) {  // a thing out of it
                if (reach && GCount(list)) {
                    if (!FLD(FLD(grid, O_GRID_HAND, FObj*), O_IN_GRAB, bool)) { blocked++; }
                    else {
                        auto v = GAll(list); int i = rand() % (int)v.size(); FObj* st = StOf(v[i]);
                        if (!FLD(InterOf(st), O_IN_GRAB, bool)) blocked++;
                        else { v.erase(v.begin() + i); GSet(list, v); st->inStorage = false; FLD(st, O_ST_IN, FObj*) = nullptr; st->go->active = true; Grab(1, st); heldAt = t; took++; fromFriend += theirs && HeldByPeer(*shared(bag)); }
                    }
                }
            } else if (what < 7) {
                if (!thing) {  // one off the floor
                    std::vector<FObj*> lie; for (auto* st : g_world) if (Live(st) && st != bag && VrbOf(st)->ammo >= 100 && !st->inStorage && st->go->active && shared(st) && GrabAllowed(st)) lie.push_back(st);
                    if (!lie.empty()) { Grab(1, lie[rand() % lie.size()]); heldAt = t; }
                } else if (t - heldAt > 0.3) {
                    int x = rand() % kBagW, y = rand() % kBagH; bool room = reach;
                    for (FObj* gs : GAll(list)) { int* m = (int*)((char*)gs + O_GS_MIN); if (m[0] == x && m[1] == y) room = false; }
                    Drop(1);
                    if (room) StoreThing(grid, thing, x, y), put++;
                    else thing->go->pos = {(float)rnd(0, 3), 0, (float)rnd(0, 3)};
                }
            } else if (wearing) {  // off the back, into the hand
                wearing = false; bag->inStorage = false; FLD(bag, O_ST_IN, FObj*) = nullptr; bag->go->active = true; Grab(0, bag);
            } else if (inBagHand == bag) {
                if (what == 7) { FObj* b = CompOf(bag->go, &kBag); FLD(b, O_BAG_OPEN, bool) = !FLD(b, O_BAG_OPEN, bool); }
                else if (what == 8) { Drop(0); bag->go->pos = {(float)rnd(0, 3), 0, (float)rnd(0, 3)}; }
                else { Drop(0); wearing = bag->inStorage = true; FLD(bag, O_ST_IN, FObj*) = g_wornSlot; bag->go->active = false; FLD(CompOf(bag->go, &kBag), O_BAG_OPEN, bool) = false; worn++; next = t + rnd(0.2, 0.8); }
            } else if (reach && GrabAllowed(bag)) { if (Grab(0, bag)) carried++; }
        }
        static bool planted = false, letDown = false;
        if (t >= stop + 1.0 && !planted && bag && shared(bag) && !shared(bag)->mine && shared(bag)->following) {
            // 64: the friend's now, but it hung in the air when it was ours: the flag, and its colliders off
            planted = true; FObj* b = CompOf(bag->go, &kBag); FLD(b, O_BAG_LOCK, bool) = true; FLD(b, O_BAG_LOCK + 1, bool) = true;
        }
        if (planted && !letDown && t >= stop + 2.0 && bag) {
            letDown = true; FObj* b = CompOf(bag->go, &kBag);
            bool ok = !FLD(b, O_BAG_LOCK, bool) && !FLD(b, O_BAG_LOCK + 1, bool) && VrbOf(bag)->kin;
            printf("  %-66s %s\n", "a copy left hanging in the air from when it was ours: let down, colliders back, still held still (64)", ok ? "OK" : "FAIL");
            if (!ok) g_bagLockFailed = true;
        }
        if (t >= stop) {  // everything down
            if (wearing && bag) { wearing = false; bag->inStorage = false; FLD(bag, O_ST_IN, FObj*) = nullptr; bag->go->active = true; }
            for (int h = 0; h < 2; h++) if (FLD(g_hand[h], O_HOLD, FObj*)) Drop(h);
        }
        ItemsFrame((Il2CppObject*)g_player, scene, true, 0.011f);
        GridsFrame();
        MsgPump();
        {  // a copy of the friend's let go of just now is still theirs for a moment
            static size_t seen = 0;
            if (g_goneCopies.size() > seen) goneKnown += RecentlyGoneCopy(il2cpp_gchandle_get_target(g_goneCopies.back().h));
            seen = g_goneCopies.size();
            for (auto& gc : g_goneCopies) goneOld |= NowSec() - gc.at > 3.6;
        }
        for (FObj* gs : g_gridStored) {  // a bag that's gone takes along what's in it
            FObj *st = StOf(gs), *grid = FLD(gs, 0x18, FObj*);
            if (Live(st) && st->inStorage && FLD(st, O_ST_IN, FObj*) == grid && !Live(grid->go)) Kill(st->go);
        }
        for (int i = 0; i < kThings; i++) {  // where each thing is, whenever that changes: to read along in err.txt
            static std::string was[kThings]; std::string s;
            for (auto* st : g_world) if (Live(st) && VrbOf(st)->ammo == 100 + i) {
                NetItem* n = shared(st); char b[80]; snprintf(b, sizeof(b), " %s%s", st->inStorage ? "bag" : FLD(g_hand[1], O_HOLD, FObj*) == st ? "HAND" : "floor", n ? n->mine ? "/mine" : "/theirs" : ""); s += b;
                if (n) { snprintf(b, sizeof(b), " #%x", n->id); s += b; }
            }
            if (s != was[i]) fprintf(stderr, "THING %.3f %d:%s\n", clock(), 100 + i, (was[i] = s).c_str());
        }
        usleep(11000);
    }
    int failures = 0;
    auto check = [&](bool ok, const char* what) { printf("  %-66s %s\n", what, ok ? "OK" : "FAIL"); if (!ok) failures++; };
    printf("%s (bags): %d taken out (%d from the friend's hands), %d put in, carried %d times, worn %d times\n", host ? "host" : "join", took, fromFriend, put, carried, worn);
    int n[kThings] = {}, doubled = 0, lost = 0;
    for (auto* st : g_world) if (Live(st) && VrbOf(st)->ammo >= 100 && VrbOf(st)->ammo < 100 + kThings) n[VrbOf(st)->ammo - 100]++;
    for (int i = 0; i < kThings; i++) { if (n[i] != 1) printf("  thing %d: %d instead of 1\n", 100 + i, n[i]); doubled += n[i] > 1; lost += n[i] < 1; }
    check(goneKnown >= 1 && !goneOld, "a copy of the friend's let go of just now stays theirs to the storage for 3 s (51)");
    check(took > 0 && put > 0 && took + put + carried + worn > 5, "everything was played");  // drawn at random: few of one kind is fine
    check(!doubled, "nothing is there twice");
    check(!lost, "...and nothing is lost");
    check(Count("Item_Bag") == 1, "one backpack");
    check(!g_bagLockFailed, "(64, above, where it was a copy)");
    check(!blocked, "things can always be taken out of it, whoever holds it");
    check(BG.ok ? !g_fullSaves && !g_bigSaves : true, "its snapshot is empty; one thing is written down at a time");
    std::string in; FObj* bag = Find("Item_Bag");
    for (int p = 0; bag && p < 2; p++) for (int y = 0; y < kBagH; y++) for (int x = 0; x < kBagW; x++)
        for (FObj* gs : GAll(FLD(GridOfBag(bag->go, p), O_GRID_LIST, FObj*))) { int* m = (int*)((char*)gs + O_GS_MIN); if (m[0] == x && m[1] == y) in += " " + std::to_string(VrbOf(StOf(gs))->ammo) + "@" + std::to_string(p) + "," + std::to_string(x) + "," + std::to_string(y); }
    printf("BAG%s%s\n", in.c_str(), bag && FLD(CompOf(bag->go, &kBag), O_BAG_OPEN, bool) ? " open" : " shut");
    printf(failures ? "SOME FAILED\n" : "ALL OK\n");
    _exit(failures ? 1 : 0);
}
