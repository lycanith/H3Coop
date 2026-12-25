// The presents in the Hub (gifts.inc)
static FClass kMaker{"MeatmasGiftSpawner"}, kGiftC{"Gift"}, kCall{"Action"}, kTextList{"List`1"};
enum { O_GM_GIFTS = 0x20, O_GM_OPEN = 0x28, O_G_ID = 0x20, O_G_BOX = 0x28, O_G_MORE = 0x30, O_BX_CALL = 0xa8 };
static FObj *g_maker = nullptr, *g_giftObj[2]; static int g_giftSaves = 0, g_giftWritten = 0;
static FakeMI g_addText = {(void*)33, "Add", 1};
static const char* const kGiftId[2] = {"cap", "rifle"};
static bool GiftHas(const char* id) {
    char* l = FLD(g_maker, O_GM_OPEN, char*); char s[32];
    for (int i = 0; i < *(int*)(l + 0x18); i++) { Utf16ToUtf8(((Il2CppString**)(*(char**)(l + 0x10) + 0x20))[i], s, sizeof(s)); if (!strcmp(s, id)) return true; }
    return false;
}
static void GiftAdd(void* text) {
    char* l = FLD(g_maker, O_GM_OPEN, char*); std::vector<FObj*> v; for (int i = 0; i < *(int*)(l + 0x18); i++) v.push_back(((FObj**)(*(char**)(l + 0x10) + 0x20))[i]);
    v.push_back((FObj*)text); l = MkList(v); *(FClass**)l = &kTextList; FLD(g_maker, O_GM_OPEN, char*) = l;
}
// Each box's wrapping: one of six by chance as it starts, in each game another one, and a copy's anew (GIFTWRAP_OFF: fails)
static FClass kWrap{"MaterialRandomizer"}, kWrapMat{"Material"}, kWrapRend{"MeshRenderer"};
enum { O_WR_RENDS = 0x20, O_WR_MATS = 0x28, O_WR_IS = 0x30, O_WR_ON = 0x20 };
static std::vector<FObj*> g_wrapNew, g_wrapMats; static int g_wrapNext = 0;
static void WrapSet(FObj* w, int i) { FLD(w, O_WR_IS, int32_t) = i; FLD(((FObj**)(FLD(w, O_WR_RENDS, char*) + 0x20))[0], O_WR_ON, FObj*) = g_wrapMats[i]; }
static void GiftWrapOn(FObj* st) {
    if (!g_maker) return;
    if (g_wrapMats.empty()) for (int i = 0; i < 6; i++) g_wrapMats.push_back(New(&kWrapMat));
    FObj *w = New(&kWrap), *r = New(&kWrapRend); w->go = r->go = st->go; st->go->comps.push_back(w);
    FLD(w, O_WR_RENDS, void*) = MkArray({r}); FLD(w, O_WR_MATS, void*) = MkArray(g_wrapMats); g_wrapNew.push_back(w);
}
static void WrapsStart() { for (FObj* w : g_wrapNew) WrapSet(w, g_wrapNext++ % 6); g_wrapNew.clear(); }
static int WrapOf(FObj* box) {  // what's drawn; -1: not what it says it is
    FObj* w = box ? CompOf(box->go, &kWrap) : nullptr; if (!w) return -1;
    const int i = FLD(w, O_WR_IS, int32_t); return FLD(((FObj**)(FLD(w, O_WR_RENDS, char*) + 0x20))[0], O_WR_ON, FObj*) == g_wrapMats[i] ? i : -1;
}
static int Pages() { int n = 0; for (FObj* p : g_pages) n += Live(p) && Live(p->go); return n; }
static void GiftBoxOpens(FObj* box) {  // StoreBox.OnOpened -> Gift.OnOpened
    if (!g_maker) return;
    FObj* call = FLD(box, O_BX_CALL, FObj*);
    for (int i = 0; i < 2; i++) if (call && FLD(call, 0x20, FObj*) == g_giftObj[i]) {
        GiftAdd(MkStr(kGiftId[i])); g_giftWritten++;
        Vec3 p = FLD(g_giftObj[i], O_G_BOX, FObj*)->go->pos; FObj* o = MakeItem("Item_Extra", {p.x + 0.2f, p.y, p.z}, 0); hk_StorableStart((Il2CppObject*)o, nullptr);
        if (i) MakeItem("Item_Page(Clone)", {p.x - 0.3f, p.y, p.z}, 0);
        FLD(g_giftObj[i], O_G_BOX, FObj*) = nullptr;
    }
}
static bool GiftsInvoke(const MethodInfo* m, void* self, void** a, Il2CppObject** out) {
    if (!g_maker) return false;
    if (m == (const MethodInfo*)&g_addText) { *out = nullptr; GiftAdd(a[0]); return true; }
    if (m == GF.mSave) { *out = nullptr; g_giftSaves++; return true; }
    return false;
}
static int StoresGifts(bool host, double secs) {
    int failures = 0;
    auto check = [&](bool ok, const char* what) { printf("  %-84s %s\n", what, ok ? "OK" : "FAIL"); if (!ok) failures++; };
    g_wrapNext = host ? 1 : 3;
    g_maker = New(&kMaker); std::vector<FObj*> gs; char* l = MkList({}); *(FClass**)l = &kTextList; FLD(g_maker, O_GM_OPEN, char*) = l;
    for (int i = 0; i < 2; i++) {
        FObj *st = MakeItem("Item_LootBox", {5.f + i, 0, 5}, 0), *b = g_lootBoxes.back(), *call = New(&kCall), *g = New(&kGiftC);
        FLD(call, 0x20, FObj*) = g; FLD(b, O_BX_CALL, FObj*) = call; FLD(g, O_G_ID, Il2CppString*) = MkStr(kGiftId[i]); FLD(g, O_G_BOX, FObj*) = b;
        if (FObj* sr = CompOf(st->go, &kSerRoot)) sr->active = false;
        if (i) FLD(g, O_G_MORE, void*) = MkArray({g});
        g_giftObj[i] = g; gs.push_back(g);
    }
    FLD(g_maker, O_GM_GIFTS, void*) = MkArray(gs);
    NA.mBehEnabled = MI(+[](Il2CppObject* c, const MethodInfo*) { return ((FObj*)c)->active; });
    GF.tried = GF.ok = true; GF.type = (Il2CppObject*)&kMaker; GF.offGifts = O_GM_GIFTS; GF.offOpened = O_GM_OPEN; GF.offId = O_G_ID; GF.offBox = O_G_BOX; GF.offCall = O_BX_CALL; GF.mSave = MI(210);
    GF.offMore = O_G_MORE; GF.wrapType = (Il2CppObject*)&kWrap; GF.offWrapRends = O_WR_RENDS; GF.offWrapMats = O_WR_MATS; GF.offWrap = O_WR_IS;
    U.mSetSharedMaterial = MI(+[](Il2CppObject* r, Il2CppObject* m, const MethodInfo*) { FLD((FObj*)r, O_WR_ON, FObj*) = (FObj*)m; });
    NA.throwableType = (Il2CppObject*)&kReachT; NA.offThrowGroup = 0x60;
    static auto oldFind = H.mFindByType;
    H.mFindByType = MI(+[](Il2CppObject* t, int i, int s, const MethodInfo* m) -> void* { return t == (Il2CppObject*)&kMaker ? MkArray({g_maker}) : t == (Il2CppObject*)&kReachT ? MkArray(g_pages) : ((void* (*)(Il2CppObject*, int, int, const MethodInfo*))MethodPtr(oldFind))(t, i, s, m); });
    static auto oldMethods = il2cpp_class_get_methods;
    il2cpp_class_get_methods = [](Il2CppClass* k, void** it) -> const MethodInfo* { if (k == (Il2CppClass*)&kTextList) { if (*it) return nullptr; *it = (void*)1; return (const MethodInfo*)&g_addText; } return oldMethods(k, it); };
    auto boxes = [] { int n = 0; for (FObj* b : g_lootBoxes) n += Live(b) && Live(b->go); return n; };
    auto boxOf = [](int i) { FObj* b = FLD(g_giftObj[i], O_G_BOX, FObj*); return Live(b) ? b : nullptr; };
    double start = NowSec(); std::vector<bool> done(40); double pullSince = 0; bool pulling = false;
    auto at = [&](int i, double t) { if (done[i] || NowSec() - start + (host ? 0 : 0.2) < t) return false; done[i] = true; return true; };
    auto open = [&](int i) { if (FObj* b = boxOf(i)) { GrabTag(1, b); pulling = true; pullSince = NowSec(); } };
    while (NowSec() - start < secs) {
        if (!host && !g_havePeer) g_havePeer = ResolvePeer();
        Receive();
        g_pull = pulling ? fminf(1.f, (float)(NowSec() - pullSince) / 0.8f) : 0;
        for (int h = 0; h < 2; h++) if (FObj* st = FLD(g_hand[h], O_HOLD, FObj*)) st->go->pos = {g_handT[h]->pos.x, g_handT[h]->pos.y, g_handT[h]->pos.z + 0.1f};
        TagsUpdate();
        WrapsStart();
        if (g_havePeer) {
            static uint32_t seq = 0; StatePacket sp = {}; memcpy(sp.magic, "H3C1", 4); sp.version = kProtocol; sp.seq = ++seq; sp.sceneHash = 7;
            SendNoLoss(&sp, sizeof(sp));
        }
        for (int h = 0; h < 2; h++) g_smooth[1 + h] = {g_handT[h]->pos.x, g_handT[h]->pos.y, g_handT[h]->pos.z, 0, 0, 0, 1};
        SendEvents(false);
        ItemsFrame((Il2CppObject*)g_player, 7, true, 0.011f);
        g_searchTurn = true; StoresFrame((Il2CppObject*)g_player, 7);
        MsgPump();
        if (at(0, 3.0)) check(boxes() == 2 && boxOf(0) && boxOf(1), "3030: the Hub's presents: both games have both boxes"), check(WrapOf(boxOf(0)) == 1 && WrapOf(boxOf(1)) == 2, "3255: ...wrapped the same in both games");
        if (host) {
            if (at(1, 5.4)) {
                FObj* b = boxOf(0); FObj* sr = b ? CompOf(b->go, &kSerRoot) : nullptr;
                check(boxes() == 2 && b && FLD(b, O_BX_CALL, FObj*), "3031: the friend took one: it's one box, a real one, and still that present here");
                check(sr && !sr->active, "3032: ...which the Hub doesn't save, as before");
                check(WrapOf(b) == 1, "3256: ...and still wrapped as it was before they took it");
            }
            if (at(2, 6.0)) if (FObj* b = boxOf(0)) Hover(0, FLD(b, O_BX_ST, FObj*)), Grab(0, FLD(b, O_BX_ST, FObj*));
            if (at(3, 7.2)) open(0);
            if (at(4, 8.6)) { pulling = false; check(g_boxOpens == 1 && g_giftWritten == 1 && GiftHas("cap") && Count("Item_Prize") == 1 && Count("Item_Extra") == 1, "3033: we open the box the friend took first: it's written down, and what's in it is there once"); }
            if (at(5, 9.4)) if (FObj* b = boxOf(1)) Hover(0, FLD(b, O_BX_ST, FObj*)), Grab(0, FLD(b, O_BX_ST, FObj*));
            if (at(6, 10.6)) open(1);
            if (at(7, 12.4)) { pulling = false; check(g_giftWritten == 2 && Count("Item_Prize") == 2 && Count("Item_Extra") == 2 && !boxes(), "3034: the other one, all by ourselves: opened once"); }
            if (at(8, 12.6)) check(Pages() == 1 && !g_wrongBody, "3257: ...with a page beside it that no pocket takes");
        } else {
            if (at(1, 3.6)) Hover(0, FLD(boxOf(0), O_BX_ST, FObj*));
            if (at(2, 3.8)) Grab(0, FLD(boxOf(0), O_BX_ST, FObj*));
            if (at(3, 5.6)) Drop(0);
            if (at(4, 9.2)) check(GiftHas("cap") && g_giftSaves == 1 && !g_giftWritten && boxes() == 1, "3035: the friend opened it: our game knows, writes it down, and our box is gone");
            if (at(5, 9.3)) check(Count("Item_Prize") == 1 && Count("Item_Extra") == 1, "3036: ...what was in it is here once");
            if (at(6, 12.8)) check(GiftHas("rifle") && !boxes() && Count("Item_Prize") == 2 && Count("Item_Extra") == 2 && !g_boxOpens, "3037: the friend opened the second: ours is gone, nothing twice");
            if (at(7, 12.85)) check(g_bursts == 2 && !g_wrongBody, "3258: both burst here too"), check(Pages() == 1, "3259: the page out of it is here as well, once");
        }
        usleep(11000);
    }
    printf(failures ? "SOME FAILED\n" : "ALL OK\n");
    _exit(failures ? 1 : 0);
}
