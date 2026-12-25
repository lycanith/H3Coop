// ==== backpacks and other bags ====
// Included by h3coop.cpp after grids.inc
// Who owns what: the bag itself belongs to whoever had it last, like any shared item

static std::vector<SharedGrid> g_bags;
static std::vector<SharedGrid>& BagGrids() { return g_bags; }

struct BagApi {
    bool tried = false, ok = false;
    Il2CppObject* type = nullptr;
    size_t offGrids = 0, offGrid = 0, offOpen = 0, offLocked = 0, offClose = 0, offHand = 0;
    const MethodInfo *mSetOpen = nullptr, *mSetLocked = nullptr;
} BG;

static void ResolveBags() {
    BG.tried = true;
    Il2CppClass *B = FindClass("Footlong", "Bag"), *G = FindClass("Footlong", "GridStorage");
    if (!B || !G) return;
    BG.offGrids = FieldOff(B, "storageGrids");
    BG.offGrid = FieldOff(ElementClass(FieldClass(B, "storageGrids")), "grid");
    BG.offOpen = FieldOff(B, "_open");
    BG.offLocked = FieldOff(B, "_worldLocked");
    BG.offClose = FieldOff(B, "autoCloseDistance");
    BG.offHand = FieldOff(G, "interactable");
    BG.mSetOpen = FindMethod(B, "SetOpen", 3);
    BG.mSetLocked = FindMethod(B, "SetWorldLocked", 1);
    BG.ok = SG.podOk && BG.offGrids && BG.offGrid;  // podOk: everything an open grid needs
    if (BG.ok) BG.type = TypeObj(B);
    LOG("backpacks: what's in them %s, open or closed %s", BG.ok ? "is shared thing by thing" : "goes with the bag, as it was then",
        BG.ok && BG.offOpen && BG.mSetOpen ? "too" : "isn't shown");
}

// The Bag script on a shared item, if it is one
static Il2CppObject* BagOf(NetItem& n) {
    if (!BG.type || n.lookalike || !UAlive(n.key)) return nullptr;
    if (n.bagKey != n.key) {
        n.bagKey = n.key;
        n.isBag = UAlive(GetComponent(KeyGo(n.key), BG.type));
    }
    Il2CppObject* b = n.isBag ? GetComponent(KeyGo(n.key), BG.type) : nullptr;
    return UAlive(b) ? b : nullptr;
}
static Il2CppObject* BagPage(Il2CppObject* bag, int page) {
    void* arr = bag ? *(void**)((char*)bag + BG.offGrids) : nullptr;
    Il2CppObject* e = arr && page >= 0 && (uint32_t)page < il2cpp_array_length(arr) ? (Il2CppObject*)ArrayAt(arr, page) : nullptr;
    Il2CppObject* grid = RefAt(e, BG.offGrid);
    return UAlive(grid) ? grid : nullptr;
}
static Il2CppObject* BagGrid(uint32_t id, int page) {
    NetItem* n = NetById(id);
    return n ? BagPage(BagOf(*n), page) : nullptr;
}
// Put away in a storage, a tube or another bag: it's part of that now, so nothing in it changes here
static bool BagPutAway(uint32_t id) {
    NetItem* n = NetById(id);
    Il2CppObject* st = n && UAlive(n->key) ? KeyStorable(n->key) : nullptr;
    Il2CppObject* in = st ? RefAt(st, NA.offInStorage) : nullptr;
    const char* c = in ? il2cpp_class_get_name(il2cpp_object_get_class(in)) : nullptr;
    return c && !strcmp(c, "GridStorage");
}

// The snapshot of a shared item
static bool SaveShared(NetItem& n, std::string* json, Pose* root, bool alone) {
    std::vector<std::pair<GcHandle, GcHandle>> was;
    Il2CppObject* bag = BagOf(n);
    for (int p = 0; p < 16; p++) {
        Il2CppObject* grid = BagPage(bag, p);
        if (!grid) break;
        Il2CppObject *list = RefAt(grid, EA.offStored), *none = list ? EmptyListLike(list) : nullptr;
        if (!none) continue;
        was.push_back({il2cpp_gchandle_new(grid, false), il2cpp_gchandle_new(list, false)});
        StoreRef(grid, (char*)grid + EA.offStored, none);
    }
    bool ok = SaveItem(n.key, json, root, alone);
    for (auto& w : was) {
        Il2CppObject* grid = il2cpp_gchandle_get_target(w.first);
        StoreRef(grid, (char*)grid + EA.offStored, il2cpp_gchandle_get_target(w.second));
        FreeHandle(w.first), FreeHandle(w.second);
    }
    return ok;
}

// Our copy of a bag goes: the things in it first (they're objects of their own, switched off)
static void EmptyBag(NetItem& n) {
    Il2CppObject* bag = BagOf(n);
    for (int p = 0; p < 16; p++) {
        Il2CppObject* grid = BagPage(bag, p);
        if (!grid) break;
        for (int k = 0, c = 0; k < 400; k++) {
            char* s = (char*)ListAt(RefAt(grid, EA.offStored), 0, &c);
            if (!s) break;
            int* m = (int*)(s + SG.offGsMin);
            DropFromOpen(grid, m[0], m[1]);
            int left = 0;
            ListAt(RefAt(grid, EA.offStored), 0, &left);
            if (left >= c) break;  // it didn't work
        }
    }
}

// What a hand needs to take things out of a bag stays usable, also while the friend holds the bag
static void BagHandles(NetItem& n, std::vector<Il2CppObject*>& keep) {
    Il2CppObject* bag = BagOf(n);
    for (int p = 0; p < 16; p++) {
        Il2CppObject* grid = BagPage(bag, p);
        if (!grid) break;
        if (Il2CppObject* in = RefAt(grid, BG.offHand)) keep.push_back(in);
        Il2CppObject* list = RefAt(grid, EA.offStored);
        int c = 0;
        ListAt(list, 0, &c);
        for (int i = 0; i < c; i++) {
            char* s = (char*)ListAt(list, i, &c);
            Il2CppObject* st = s ? *(Il2CppObject**)(s + SG.offGsStorage + SG.offStStorable) : nullptr;
            Il2CppObject* go = UAlive(st) ? CallObj0(H.mCompGameObject, st) : nullptr;
            for (Il2CppObject* type : {NA.interactableType, NA.throwType}) {
                void* arr = type && UAlive(go) ? GetComponentsDeep(go, type) : nullptr;
                for (uint32_t k = 0, m = arr ? il2cpp_array_length(arr) : 0; k < m; k++) keep.push_back((Il2CppObject*)ArrayAt(arr, k));
            }
        }
    }
}

static SharedGrid* BagShare(uint32_t id) {
    for (auto& g : g_bags)
        if (g.bag == id) return &g;
    if (g_bags.size() >= 64) return nullptr;
    SharedGrid g;
    g.pod = true;  // real things in an open grid
    g.bag = id;
    g.since = NowSec();
    g_bags.push_back(g);
    return &g_bags.back();
}
static void ForgetBag(size_t i) {
    FreeCells(g_bags[i]);
    FreeHandle(g_bags[i].obj);
    g_bags.erase(g_bags.begin() + i);
}

static void OnBagGrid(uint32_t id, const std::string& body) {
    if (!BG.ok || body.empty() || !NetById(id)) return;
    SharedGrid* g = BagShare(id);
    if (!g || !GridHeard(*g)) return;
    if ((uint8_t)body[0] == GO_ASK) {  // joiner: I have the bag, but never heard what's in it
        if (GridBoss(*g)) g->with[g_who] = 0;
        return;
    }
    if ((uint8_t)body[0] == GO_RESET) g->in.clear();
    GridWaits(*g, body);
}

// Makes a stored thing lie in the world, at the bag, as yours
static bool SpillFromBag(uint32_t id, const std::string& json) {
    NetItem* n = NetById(id);
    Il2CppObject* item = n ? FromText(json, SG.itemType) : nullptr;
    std::string js = item ? ToText(RefAt(item, SG.offContents), NA.compoundStateType) : std::string();
    if (js.empty()) return false;
    Pose at = UAlive(n->key) ? GoPose(KeyGo(n->key)) : n->cur;
    at.py += 0.25f;
    Il2CppObject* key = nullptr;
    RestoreItem(js, at, &key);
    if (!key) return false;
    NetRegister(key, nullptr, "fell out of a bag");
    return true;
}

// The friend's bag is gone (they put it into the storage, or it was destroyed)
static void BagGone(uint32_t id) {
    for (size_t i = 0; i < g_bags.size(); i++) {
        if (g_bags[i].bag != id) continue;
        while (!GridBoss(g_bags[i]) && BagGrid(id, 0) && !g_bags[i].in.empty()) {
            FromFriend m = std::move(g_bags[i].in.front());
            g_bags[i].in.pop_front();
            Who w(m.who);
            HandleGrid(g_bags[i], m.s);
        }
        std::vector<GCell> open;
        for (auto& c : g_bags[i].cells)
            if (c.pend) open.push_back(c);
        for (auto& c : open) {
            GridLog(g_bags[i], c.left || c.pend == GP_TAKE ? "gone with the bag before you had it:" : "the bag was gone; it falls out:", c);
            if (c.left || c.pend == GP_TAKE) {
                if (c.pend == GP_TAKE && c.taken) g_gridOps.destroy(c.taken);
            } else if (c.pend == GP_PUT) {
                SpillFromBag(id, c.json);
            }
        }
        ForgetBag(i);
        return;
    }
}

// Our object for the bag was made anew (their snapshot changed, or it got lost): what's in it again
static void RefillBag(SharedGrid& g) {
    for (size_t i = 0; i < g.cells.size();) {
        GCell& c = g.cells[i];
        if (c.pend && !c.left) c.away = true;  // put in when the answer comes
        if (c.away || c.left || g_gridOps.put(g, c)) {
            if (!c.away && !c.left) NoteCell(g, c);
            i++;
            continue;
        }
        if (GridBoss(g)) SendGridId(g, GO_REMOVE, c.serial);
        else {
            if (g.missing.empty()) g.missingAt = NowSec();
            g.missing.push_back(c);
        }
        EraseCell(g, &c);
    }
}

static void OnBagOpen(Rd& r, NetItem& n) {
    bool open = r.u8() != 0;
    if (!r.bad) n.bagWant = open;
}
static void BagLook(NetItem& n, Il2CppObject* bag, double now) {  // open or closed, hanging in the air
    if (!BG.offOpen || !BG.mSetOpen) return;
    bool open = *((bool*)bag + BG.offOpen), hangs = BG.offLocked && *((bool*)bag + BG.offLocked);
    if (n.mine) {
        if (n.bagHangs != hangs) {
            n.bagHangs = hangs;
            NLOG("%s %s", NN(n), hangs ? "hangs in the air now (the game's own button for that)" : "doesn't hang in the air any more");
        }
        n.bagWant = -1;
        if (!GroupSession() || (n.bagTold == (int8_t)open && n.bagToldTo == SessionsHere())) return;
        n.bagTold = open, n.bagToldTo = SessionsHere();
        Wr w;
        w.u8(NM_BAG), w.u32(n.id), w.u32(n.epoch), w.u32(g_netLevel), w.u8(open);
        MsgSend(w.s);
        return;
    }
    n.bagTold = -1;
    // Left over from when it was yours: it would hang in the air the next time you let go of it
    if (hangs) {
        static int logs = 0;
        if (LogMore(logs, 10)) NLOG("%s hung in the air from when it was yours: let down (its own way), still your friend's", NN(n));
        if (BG.mSetLocked && !TEST_SWITCH("BAGLOCK_OFF")) {
            bool no = false;
            void* a[1] = {&no};
            SafeCall(BG.mSetLocked, bag, a, "letting a bag down");
        }
        *((bool*)bag + BG.offLocked) = false;  // in case the game wouldn't
        if (n.following && UAlive(n.key) && !GetVrbKinematic(n.key)) SetVrbKinematic(n.key, true);
    }
    if (n.bagWant < 0 || open == (n.bagWant == 1) || n.stored || now - n.bagTried < 0.5) return;
    if (n.bagWant == 1 && BG.offClose && g_netPlayer && U.mPlayerHead) {  // it shuts by itself when you're further away
        Pose h = ReadPose(CallObj0(U.mPlayerHead, g_netPlayer)), b = GoPose(KeyGo(n.key));
        float far = 0.9f * *(float*)((char*)bag + BG.offClose);
        if (Dist2({h.px, h.py, h.pz}, {b.px, b.py, b.pz}) > far * far) return;
    }
    n.bagTried = now;
    bool want = n.bagWant == 1, yes = true;
    void* a[3] = {&want, &yes, &yes};
    SafeCall(BG.mSetOpen, bag, a, "opening a bag");
}

static void BagsFrame(double now) {
    if (!BG.ok) return;
    for (size_t i = 0; i < g_bags.size();) {
        NetItem* n = NetById(g_bags[i].bag);
        if (n && !n->lookalike) i++;
        else ForgetBag(i);
    }
    for (auto& n : g_net)
        if (Il2CppObject* b = BagOf(n)) {
            BagLook(n, b, now);
            BagShare(n.id);
        }
    const bool together = PeerLive() && GroupSession() && g_remote.sceneHash == ActiveSceneHash();
    for (size_t i = 0; i < g_bags.size(); i++) {
        SharedGrid& g = g_bags[i];
        NetItem* n = NetById(g.bag);
        GridRuled(g);
        if (!BagGrid(g.bag, 0)) continue;  // on its way
        Il2CppObject* had = g.obj ? il2cpp_gchandle_get_target(g.obj) : nullptr;
        if (had != n->key) {
            FreeHandle(g.obj);
            g.obj = il2cpp_gchandle_new(n->key, false);
            if (had && g.on) RefillBag(g);
        }
        if (GridBoss(g)) {
            GridTell(g, !BagPutAway(g.bag), false);
        } else if (!g.on && g.in.empty() && together && now - g.since > 2.0) {
            g.since = now;
            Wr w;
            w.u8(GO_ASK);
            g_gridOps.send(g, w.s);
        }
        if (!g.on && now - g.scanned > 0.1) {  // not shared yet: still, what comes out of it isn't loot
            g.scanned = now;
            std::vector<GEntry> none;
            g_gridOps.swallowed(g, none);
        }
        RunGrid(g, now);
    }
}
