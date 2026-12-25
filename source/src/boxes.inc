// ==== the boxes that lie in the facility ====
// They're the same StoreBox as in the shop, but not for sale, and a shared item like any other from the moment a hand has one

static bool ItemBoxes() {
    static const bool off = TEST_SWITCH("LOOTBOX_OFF");
    return !off && BoxTags() && IB.ok;
}

struct ItemBox {
    uint32_t item = 0;       // its shared number
    uintptr_t key = 0;       // which body was looked at (only compared, never used)
    bool isBox = false;
    bool mine = false;
    uint32_t session = 0;    // the friend's game that knows its tag
    ShopBox b;               // only what the tag needs of it
    bool shows = false;      // the copy's own flags are ours for now; what they were
    bool wasSale = false, wasSold = false, wasTag = false;
};
static std::vector<ItemBox> g_itemBoxes;
static std::unordered_map<uint32_t, BoxTag> g_itemTags;  // told, but the item isn't here yet

static ItemBox* ItemBoxById(uint32_t id) {
    for (auto& x : g_itemBoxes)
        if (x.item == id && x.isBox) return &x;
    return nullptr;
}
static ShopBox* ItemBoxShop(uint32_t id, bool* mine) {  // stores.inc: a friend pulls the tag of one you hold
    ItemBox* x = ItemBoxes() ? ItemBoxById(id) : nullptr;
    *mine = x && x->mine;
    return x ? &x->b : nullptr;
}
// The copy's own flags back, its tag in again (unless it's one whose tag always hangs out)
static void ItemBoxRest(ItemBox& x) {
    TearSound(x.b, false);
    if (!x.shows) return;
    x.shows = false;
    Il2CppObject* box = il2cpp_gchandle_get_target(x.b.h);
    if (!UAlive(box)) return;
    *(bool*)((char*)box + IB.offSale) = x.wasSale;
    *(bool*)((char*)box + SH.offSold) = x.wasSold;
    *(bool*)((char*)box + SH.offTag) = x.wasTag;
}
static void ItemBoxDrop(ItemBox& x) {
    if (!x.isBox) return;
    ItemBoxRest(x);
    FreeHandle(x.b.h);
    x.isBox = false;
}
static void ItemBoxFind(ItemBox& x, NetItem& n) {
    ItemBoxDrop(x);
    BoxTag had = x.b.tag;  // their box made anew here: its tag is as last told
    x.key = (uintptr_t)n.key;
    x.b = ShopBox();
    x.b.item = n.id;
    x.mine = n.mine;
    Il2CppObject* go = KeyGo(n.key);
    void* arr = UAlive(go) ? GetComponentsDeep(go, SH.boxType) : nullptr;
    for (uint32_t i = 0, c = arr ? il2cpp_array_length(arr) : 0; i < c && !x.isBox; i++) {
        Il2CppObject* box = (Il2CppObject*)ArrayAt(arr, i);
        if (!UAlive(box) || RefAt(box, SH.offStorable) != KeyStorable(n.key)) continue;
        x.b.h = il2cpp_gchandle_new(box, false);
        x.isBox = true;
        Il2CppObject* def = RefAt(box, SH.offContents);
        if (UAlive(def)) ObjName(def, x.b.name, sizeof(x.b.name));
    }
    if (x.isBox && !n.mine && had.known) TakeTag(x.b, had);
    auto t = g_itemTags.find(n.id);
    if (t == g_itemTags.end()) return;
    if (x.isBox && !n.mine) TakeTag(x.b, t->second);
    g_itemTags.erase(t);
}

// The friend's box: its tag as they have it
static void ItemBoxShow(ItemBox& x, Il2CppObject* box, double now, float dt) {
    if (!(x.b.tag.flags & BT_SHOWN)) return ItemBoxRest(x);
    if (!x.shows) {
        x.shows = true;
        x.wasSale = *(bool*)((char*)box + IB.offSale);
        x.wasSold = *(bool*)((char*)box + SH.offSold);
        x.wasTag = *(bool*)((char*)box + SH.offTag);
        x.b.tagNews = true;
    }
    // for sale and sold: left alone by OnUpdate, and nobody can buy it
    *(bool*)((char*)box + IB.offSale) = *(bool*)((char*)box + SH.offSold) = *(bool*)((char*)box + SH.offTag) = true;
    Il2CppObject* group = RefAt(box, SH.offTagGroup);
    if (UAlive(group) && !GoActive(group)) {
        SafeInvoke(IB.mEnableTag, box, nullptr, "hanging out a box's tag");
        x.b.tagNews = true;
    }
    TagFrame(x.b, box, false, false, now, dt);
}

static void ItemBoxesFrame(Il2CppObject* player, double now) {
    if (!NA.ok || !g_cfg.shareItems || g_cfg.mode == Config::OFF || (R.ok && g_here.loading)) return;
    if (!SH.tried) ResolveStores();
    if (!ItemBoxes()) return;
    static double last = now;
    float dt = (float)(now - last);
    last = now;
    for (size_t i = 0; i < g_itemBoxes.size();) {  // gone, or a new place
        NetItem* n = NetById(g_itemBoxes[i].item);
        if (n && !n->lookalike) { i++; continue; }
        ItemBoxDrop(g_itemBoxes[i]);
        if (i + 1 < g_itemBoxes.size()) g_itemBoxes[i] = std::move(g_itemBoxes.back());
        g_itemBoxes.pop_back();
    }
    std::vector<uint32_t> take;
    for (auto& n : g_net) {
        if (n.lookalike || !UAlive(n.key)) continue;
        ItemBox* x = nullptr;
        for (auto& y : g_itemBoxes)
            if (y.item == n.id) x = &y;
        if (!x) g_itemBoxes.emplace_back(), x = &g_itemBoxes.back(), x->item = n.id;
        if (x->key != (uintptr_t)n.key) ItemBoxFind(*x, n);
        if (!x->isBox) continue;
        Il2CppObject* box = il2cpp_gchandle_get_target(x->b.h);
        if (!UAlive(box)) { x->key = 0; continue; }
        if (x->mine != n.mine) {  // it changed hands
            x->mine = n.mine;
            ItemBoxRest(*x);
            x->b.tag.flags = 0;
            x->b.tagNews = x->b.tagTold = false;
            x->b.pulledAt = -1e9;
        }
        int tagHand = TagHand(player, box);
        if (!n.mine) {
            if (tagHand >= 0 && !KeptByPeer(n)) take.push_back(n.id);  // a bought one that lies there: its tag always hangs out
            else if (tagHand >= 0) TagPullBegin(x->b, box, tagHand, now);  // they hold it: you pull its tag all the same
            if (KeptByPeer(n)) TagPullFrame(x->b, box, now);
            if (PeerLive() && GroupSession()) ItemBoxShow(*x, box, now, dt);
            else ItemBoxRest(*x);
            continue;
        }
        x->b.lastPose = GoPose(CallObj0(H.mCompGameObject, box));
        if (tagHand >= 0) x->b.pulledAt = now;
        if (!PeerLive() || !GroupSession()) { x->session = 0; continue; }
        if (x->session != GroupSession()) x->session = GroupSession(), x->b.tagTold = false, x->b.tag.flags = 0;
        Il2CppObject* group = RefAt(box, SH.offTagGroup);
        bool out = *(bool*)((char*)box + SH.offTag) && UAlive(group) && GoActive(group);
        if (out) {
            TagFrame(x->b, box, true, tagHand >= 0, now, dt);
        } else if (x->b.tag.flags & BT_SHOWN) {  // let go of: it's in again
            x->b.tag.flags = 0;
            SendTag(x->b, now);
        }
    }
    for (uint32_t id : take) MakeMine(id);
}

// Your item is gone (OwnItems, before the friend is told so): a box you tore open?
static void GiftBurst(uint32_t item);  // gifts.inc
static void GiftOpenedHere(uint32_t item, const Pose& at);
static void TellBurst(NetItem& n) {
    ItemBox* x = ItemBoxes() ? ItemBoxById(n.id) : nullptr;
    if (!x || !x->mine || NowSec() - x->b.pulledAt > 0.5) return;
    if (g_opened.size() >= 8) g_opened.erase(g_opened.begin());
    g_opened.push_back({{x->b.lastPose.px, x->b.lastPose.py, x->b.lastPose.pz}, NowSec()});  // what lies there now is new, and shared: stores.inc
    Wr w = ShopMsg(SM_ITEMOPEN);
    w.u32(n.id);
    w.pose(x->b.lastPose);
    MsgSend(w.s);
    LOG("box: you tore open the one with %s; it bursts for your friend too", x->b.name);
    GiftOpenedHere(n.id, x->b.lastPose);
}

static void OnItemBoxMsg(uint8_t what, Rd& r) {
    uint32_t id = r.u32();
    ItemBox* x = ItemBoxById(id);
    NetItem* n = NetById(id);
    if (what == SM_ITEMTAG) {
        BoxTag t;
        if (!ReadTag(r, &t) || !ItemBoxes() || (n && n->mine)) return;
        if (x) { if (!TagPullOf(x->b)) TakeTag(x->b, t); }
        else if (g_itemTags.size() < 32 || g_itemTags.count(id)) g_itemTags[id] = t;
        return;
    }
    Pose p = r.pose();
    g_itemTags.erase(id);
    if (r.bad || !ItemBoxes() || !x || !n || n->mine || !UAlive(n->key)) return;
    LOG("box: your friend tore open the one with %s: it bursts here too", x->b.name);
    ItemBoxRest(*x);
    BurstBox(x->b, p);  // the copy itself goes with the word that the item is gone, right behind this one
    GiftBurst(id);
}
